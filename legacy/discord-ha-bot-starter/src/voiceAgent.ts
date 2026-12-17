import os from "node:os";
import pg from "pg";
import {
  Client,
  EmbedBuilder,
  Events,
  GatewayIntentBits,
  type Guild
} from "discord.js";
import {
  VoiceConnectionStatus,
  entersState,
  getVoiceConnection,
  joinVoiceChannel
} from "@discordjs/voice";
import { config } from "./config.js";
import { getGuildSettings } from "./guildSettings.js";
import { log } from "./logger.js";
import { bounded, LeaseElectorCore, monotonicClock } from "./runtime/leaseCore.js";
import { buildPgConnectionOptions } from "./runtime/pgSsl.js";

const { Pool } = pg;
const LEASE_NAME = "discord-voice";
const MAX_CONSECUTIVE_ZERO_READY_SYNCS = 3;
const VOICE_STUCK_CONNECTING_TIMEOUT_MS = 20_000;

const sleep = (ms: number) => new Promise((resolve) => setTimeout(resolve, ms));

type Lease = {
  holder_id: string;
  epoch: string;
  lease_until: Date;
};

type VoiceTarget = {
  guild_id: string;
  startup_voice_channel_id: string;
};

/**
 * Voice HA deliberately uses its own tiny PostgreSQL pool.
 * Lease health should not wait behind message-history/cache traffic.
 */
const voiceOperationMs = Math.min(4_000, Math.max(1_000, config.VOICE_FAILSAFE_MS - 500));

const voiceDb = new Pool({
  ...buildPgConnectionOptions(
    config.DATABASE_URL,
    config.DATABASE_SSL,
    config.DATABASE_SSL_REJECT_UNAUTHORIZED
  ),
  max: 1,
  idleTimeoutMillis: 30_000,
  connectionTimeoutMillis: voiceOperationMs,
  query_timeout: voiceOperationMs,
  statement_timeout: voiceOperationMs,
  keepAlive: true,
  keepAliveInitialDelayMillis: 5_000
});

// The voice HA pool is independent from the main DB pool. Supabase/pooler can
// reset idle TLS connections on both pools at the same time. The main pool has
// its own error listener in db.ts; without an equivalent listener here, an
// idle-client ECONNRESET is emitted as an unhandled `error` event and reaches
// process.uncaughtException, taking the whole Nifibot node down. pg-pool
// discards the broken idle client automatically, so log and let the next voice
// query create/use a healthy connection.
voiceDb.on("error", (error: Error) => {
  log.warn(
    {
      err: {
        name: error.name,
        message: error.message,
        code: (error as Error & { code?: unknown }).code
      }
    },
    "Voice PostgreSQL idle pooled connection dropped; keeping Nifibot online"
  );
});

async function configuredTargets(): Promise<VoiceTarget[]> {
  const result = await voiceDb.query<VoiceTarget>(
    `
    SELECT guild_id, startup_voice_channel_id
    FROM guild_settings
    WHERE startup_voice_channel_id IS NOT NULL
    ORDER BY guild_id
    `
  );
  return result.rows;
}

async function sendVoiceSystemLog(
  client: Client,
  guildId: string,
  embed: EmbedBuilder,
  signal?: AbortSignal
): Promise<void> {
  if (signal?.aborted || !client.token) return;
  const settings = await getGuildSettings(guildId).catch(() => null);
  if (signal?.aborted || !client.token) return;
  if (!settings?.logging_enabled || !settings.startup_log_enabled) return;

  const channelId =
    settings.voice_log_channel_id ??
    settings.member_log_channel_id ??
    settings.log_channel_id;
  if (!channelId) return;

  const channel = await client.channels.fetch(channelId).catch(() => null);
  if (signal?.aborted || !client.token || !channel?.isSendable()) return;

  await channel.send({ embeds: [embed], allowedMentions: { parse: [] } }).catch((error: unknown) => {
    if (signal?.aborted || !client.token) return;
    log.warn(
      { err: error, guildId, channelId },
      "Failed to send voice HA lifecycle log"
    );
  });
}

export class VoiceHaAgent {
  private stopping = false;
  private owner = false;
  private epoch: string | null = null;
  private elector: LeaseElectorCore | null = null;
  private ownershipSignal: AbortSignal | null = null;
  private shutdownSignal = new AbortController();
  private targets: VoiceTarget[] = [];
  private joinedGuildIds = new Set<string>();
  private loopPromise: Promise<void> | null = null;
  private client: Client | null = null;
  private syncInFlight: Promise<void> | null = null;
  private pendingSync: { targets: VoiceTarget[]; signal: AbortSignal } | null = null;
  private consecutiveZeroReadySyncs = 0;
  private yieldCooldownUntil = 0;
  private connectingSince = new Map<string, number>();
  private guardedNetworking = new WeakSet<object>();
  private teardownInFlight: Promise<void> | null = null;

  private teardownOwnership(): Promise<void> {
    this.clearOwnership();
    if (!this.teardownInFlight) {
      this.teardownInFlight = this.stopVoiceWorkload()
        .then(() => this.stopClient())
        .finally(() => {
          this.teardownInFlight = null;
        });
    }
    return this.teardownInFlight;
  }

  private attachNetworkingErrorHandler(
    state: unknown,
    guildId: string,
    channelId: string
  ): void {
    const networking = (
      state as {
        networking?: {
          on?: (event: string, listener: (error: Error) => void) => void;
        };
      } | null
    )?.networking;
    if (!networking || typeof networking.on !== "function" || this.guardedNetworking.has(networking)) {
      return;
    }
    this.guardedNetworking.add(networking);
    networking.on("error", (error: Error) => {
      log.warn(
        { err: error, node: config.NODE_ID, guildId, channelId },
        "Voice HA networking error"
      );
    });
  }

  private safeDestroyConnection(connection: ReturnType<typeof getVoiceConnection>): void {
    if (!connection) return;
    this.connectingSince.delete(connection.joinConfig.guildId);
    try {
      if (connection.state.status !== VoiceConnectionStatus.Destroyed) {
        connection.destroy();
      }
    } catch (error) {
      log.warn({ err: error, node: config.NODE_ID }, "Voice connection destroy failed");
    }
  }

  async yieldLease(reason = "Voice HA yielded lease"): Promise<void> {
    if (!this.elector) return;
    this.yieldCooldownUntil = monotonicClock.now() + Math.max(config.VOICE_STANDBY_POLL_MS * 2, 5_000);
    this.elector.yield(reason);
    await this.elector.waitForLost().catch(() => undefined);
    await this.elector.waitForRelease().catch(() => undefined);
  }

  async start(): Promise<void> {
    if (!config.VOICE_HA_ENABLED) {
      log.info({ node: config.NODE_ID }, "Independent voice HA is disabled");
      return;
    }

    if (this.loopPromise) return;
    this.loopPromise = this.run();

    log.info(
      {
        node: config.NODE_ID,
        leaseMs: config.VOICE_LEASE_MS,
        renewMs: config.VOICE_RENEW_MS
      },
      "Independent voice HA agent started"
    );
  }

  async stop(): Promise<void> {
    this.stopping = true;
    this.shutdownSignal.abort(); this.elector?.stop();
    await this.stopVoiceWorkload();

    if (this.loopPromise) {
      await this.loopPromise.catch(() => undefined);
      this.loopPromise = null;
    }

    await this.elector?.waitForLost().catch(() => undefined);
    await this.elector?.waitForRelease().catch(() => undefined);
    await voiceDb.end().catch(() => undefined);
  }

  private async ensureClient(signal: AbortSignal): Promise<Client> {
    if (signal.aborted || this.stopping) throw new Error("Voice gateway startup cancelled.");
    if (this.client?.isReady()) return this.client;

    if (this.client) {
      void this.client.destroy().catch(() => {});
      this.client = null;
    }

    const client = new Client({
      intents: [GatewayIntentBits.Guilds, GatewayIntentBits.GuildVoiceStates]
    });
    // Publish the in-progress client so abort/shutdown can destroy a login
    // that never settles. Late events cannot replace a newer gateway.
    this.client = client;
    const cancel = () => {
      void client.destroy().catch(() => undefined);
      if (this.client === client) { this.client = null; }
    };
    signal.addEventListener("abort", cancel, { once: true });

    client.once(Events.ClientReady, (readyClient) => {
      if (this.client !== client || signal.aborted || this.stopping) return;
      log.info(
        {
          node: config.NODE_ID,
          user: readyClient.user.tag
        },
        "Voice-only Discord gateway ready"
      );
    });

    client.on(Events.Error, (error) => {
      log.warn({ err: error, node: config.NODE_ID }, "Voice-only Discord client error");
    });

    client.on(Events.ShardError, (error, shardId) => {
      log.warn({ err: error, shardId, node: config.NODE_ID }, "Voice-only Discord shard error");
    });

    const deadline = monotonicClock.now() + config.VOICE_READY_TIMEOUT_MS;
    try {
      const loginBudget = deadline - monotonicClock.now();
      if (loginBudget <= 0) {
        throw new Error("Voice-only Discord gateway did not become ready before its deadline.");
      }
      await bounded(client.login(config.DISCORD_TOKEN), loginBudget, monotonicClock, signal);
      while (!client.isReady() && monotonicClock.now() < deadline && !signal.aborted && !this.stopping) {
        const remaining = deadline - monotonicClock.now();
        if (remaining <= 0) break;
        await bounded(sleep(Math.min(100, remaining)), remaining, monotonicClock, signal).catch(() => undefined);
      }
      if (!client.isReady() || signal.aborted || this.stopping || this.client !== client)
        throw new Error("Voice-only Discord gateway did not become ready before its deadline.");
      return client;
    } catch (error) { cancel(); throw error; }
    finally { signal.removeEventListener("abort", cancel); }
  }

  private async stopClient(): Promise<void> {
    const client = this.client;
    this.client = null;
    if (client) await client.destroy().catch(() => undefined);
  }

  private async tryAcquire(): Promise<Lease | null> {
    const result = await voiceDb.query<Lease>(
      `
      INSERT INTO cluster_leases AS current
        (lease_name, holder_id, lease_until, epoch, updated_at)
      VALUES
        ($1, $2, clock_timestamp() + ($3::int * interval '1 millisecond'), 1, clock_timestamp())
      ON CONFLICT (lease_name) DO UPDATE
      SET holder_id = EXCLUDED.holder_id,
          lease_until = EXCLUDED.lease_until,
          epoch = current.epoch + 1,
          updated_at = clock_timestamp()
      WHERE current.lease_until <= clock_timestamp()
      RETURNING holder_id, epoch, lease_until
      `,
      [LEASE_NAME, config.NODE_ID, config.VOICE_LEASE_MS]
    );

    return result.rows[0] ?? null;
  }

  private async renew(epoch: string): Promise<boolean> {

    const result = await voiceDb.query(
      `
      UPDATE cluster_leases
      SET lease_until = clock_timestamp() + ($4::int * interval '1 millisecond'),
          updated_at = clock_timestamp()
      WHERE lease_name = $1
        AND holder_id = $2
        AND epoch = $3::bigint
        AND lease_until > clock_timestamp()
      RETURNING lease_until
      `,
      [LEASE_NAME, config.NODE_ID, epoch, config.VOICE_LEASE_MS]
    );

    return result.rowCount === 1;
  }

  private async release(epoch: string): Promise<void> {

    await voiceDb.query(
      `
      UPDATE cluster_leases
      SET lease_until = clock_timestamp(),
          updated_at = clock_timestamp()
      WHERE lease_name = $1
        AND holder_id = $2
        AND epoch = $3::bigint
      `,
      [LEASE_NAME, config.NODE_ID, epoch]
    );
  }

  private async guildForTarget(client: Client, target: VoiceTarget): Promise<Guild | null> {
    return (
      client.guilds.cache.get(target.guild_id) ??
      (await client.guilds.fetch(target.guild_id).catch(() => null))
    );
  }

  private currentOwner(signal: AbortSignal): boolean {
    return !signal.aborted && !this.stopping && this.owner && this.ownershipSignal === signal && !!this.elector?.isLeader();
  }
  private async joinTarget(client: Client, target: VoiceTarget, signal: AbortSignal): Promise<boolean> {
    if (!this.currentOwner(signal)) return false;
    const guild = await this.guildForTarget(client, target);
    if (!this.currentOwner(signal)) return false;
    if (!guild) {
      log.warn(
        { node: config.NODE_ID, guildId: target.guild_id },
        "Voice HA target guild is unavailable to this bot"
      );
      return false;
    }

    const channel =
      guild.channels.cache.get(target.startup_voice_channel_id) ??
      (await guild.channels
        .fetch(target.startup_voice_channel_id)
        .catch(() => null));
    if (!this.currentOwner(signal)) return false;

    if (!channel?.isVoiceBased()) {
      log.warn(
        {
          node: config.NODE_ID,
          guildId: target.guild_id,
          channelId: target.startup_voice_channel_id
        },
        "Voice HA target channel is missing or is not voice-based"
      );
      return false;
    }

    const existing = getVoiceConnection(guild.id);
    if (existing && existing.joinConfig.channelId === channel.id) {
      if (existing.state.status === VoiceConnectionStatus.Ready) {
        this.connectingSince.delete(guild.id);
        this.joinedGuildIds.add(guild.id);
        return true;
      }
      if (
        existing.state.status === VoiceConnectionStatus.Connecting ||
        existing.state.status === VoiceConnectionStatus.Signalling
      ) {
        const now = monotonicClock.now();
        const startedAt = this.connectingSince.get(guild.id) ?? now;
        if (!this.connectingSince.has(guild.id)) {
          this.connectingSince.set(guild.id, startedAt);
        }
        if (now - startedAt < VOICE_STUCK_CONNECTING_TIMEOUT_MS) {
          this.joinedGuildIds.add(guild.id);
          return false;
        }
        log.warn(
          {
            node: config.NODE_ID,
            guildId: guild.id,
            channelId: channel.id,
            status: existing.state.status,
            stuckMs: Math.round(now - startedAt)
          },
          "Voice HA connection stuck in connecting/signalling state; destroying and recreating"
        );
        this.connectingSince.delete(guild.id);
      }
    }

    if (existing) this.safeDestroyConnection(existing);

    let connection: ReturnType<typeof joinVoiceChannel> | null = null;
    try {
      connection = joinVoiceChannel({
        channelId: channel.id,
        guildId: guild.id,
        adapterCreator: guild.voiceAdapterCreator,
        selfDeaf: true,
        selfMute: false
      });
      this.connectingSince.set(guild.id, monotonicClock.now());
      this.attachNetworkingErrorHandler(connection.state, guild.id, channel.id);
      connection.on("stateChange", (_oldState, newState) => {
        this.attachNetworkingErrorHandler(newState, guild.id, channel.id);
        if (newState.status === VoiceConnectionStatus.Ready || newState.status === VoiceConnectionStatus.Destroyed) {
          this.connectingSince.delete(guild.id);
        } else if (
          (newState.status === VoiceConnectionStatus.Connecting ||
            newState.status === VoiceConnectionStatus.Signalling) &&
          !this.connectingSince.has(guild.id)
        ) {
          this.connectingSince.set(guild.id, monotonicClock.now());
        }
      });
      connection.on("error", (error: Error) => {
        log.warn(
          {
            err: error,
            node: config.NODE_ID,
            guildId: guild.id,
            channelId: channel.id
          },
          "Voice HA connection error"
        );
      });
      this.joinedGuildIds.add(guild.id);

      await entersState(
        connection,
        VoiceConnectionStatus.Ready,
        config.VOICE_READY_TIMEOUT_MS
      );
      this.connectingSince.delete(guild.id);
      if (signal.aborted || !this.currentOwner(signal)) {
        this.safeDestroyConnection(connection);
        return false;
      }

      log.info(
        {
          node: config.NODE_ID,
          guildId: guild.id,
          channelId: channel.id,
          channelName: channel.name,
          epoch: this.epoch
        },
        "Voice HA connection ready"
      );

      // Optional lifecycle logging must not postpone the next lease renewal.
      void sendVoiceSystemLog(
        client,
        guild.id,
        new EmbedBuilder()
          .setTitle("🎧 Nifibot voice owner online")
          .addFields(
            {
              name: "Voice owner",
              value: `**${config.NODE_ID}**\nHost: \`${os.hostname()}\``
            },
            {
              name: "Channel",
              value: `<#${channel.id}>`
            },
            {
              name: "Voice lease epoch",
              value: `\`${this.epoch ?? "?"}\``
            },
            {
              name: "HA mode",
              value: "Independent from the Discord command/logging leader."
            }
          )
          .setTimestamp(),
        signal
      ).catch(error => log.warn({ err: error }, "Voice lifecycle log failed"));

      return this.currentOwner(signal);
    } catch (error) {
      // Destroy the orphaned connection created by this call (even if signal
      // aborted and cleared ownershipSignal) without touching a replacement
      // owner's distinct VoiceConnection.
      if (connection) {
        this.safeDestroyConnection(connection);
      } else if (this.ownershipSignal === signal) {
        this.safeDestroyConnection(getVoiceConnection(guild.id));
      }
      log.warn(
        {
          err: error,
          node: config.NODE_ID,
          guildId: guild.id,
          channelId: channel.id
        },
        "Voice HA join failed"
      );
      return false;
    }
  }

  private async syncTargets(targets: VoiceTarget[], signal: AbortSignal): Promise<number> {
    if (!targets.length) return 0;
    const client = await this.ensureClient(signal);
    if (!this.currentOwner(signal)) return 0;
    const targetGuildIds = new Set(targets.map((target) => target.guild_id));

    for (const guild of client.guilds.cache.values()) {
      if (!targetGuildIds.has(guild.id)) {
        this.safeDestroyConnection(getVoiceConnection(guild.id));
        this.joinedGuildIds.delete(guild.id);
      }
    }

    const results = await Promise.allSettled(
      targets.map((target) => this.joinTarget(client, target, signal))
    );
    let ready = 0;
    for (const result of results) {
      if (result.status === "fulfilled" && result.value) ready += 1;
    }
    return ready;
  }

  private async stopVoiceWorkload(): Promise<void> {
    for (const guildId of this.joinedGuildIds) {
      this.safeDestroyConnection(getVoiceConnection(guildId));
    }
    this.joinedGuildIds.clear();
    this.connectingSince.clear();
    if (this.client) {
      for (const guild of this.client.guilds.cache.values()) {
        this.safeDestroyConnection(getVoiceConnection(guild.id));
      }
    }
  }

  private clearOwnership(): void {
    this.owner = false;
    this.epoch = null;
    this.ownershipSignal = null;
    this.pendingSync = null;
    this.consecutiveZeroReadySyncs = 0;
    this.connectingSince.clear();
  }

  private handleUnhealthyTargetSync(reason: string, signal: AbortSignal): void {
    if (!this.currentOwner(signal)) return;
    this.consecutiveZeroReadySyncs += 1;
    if (this.consecutiveZeroReadySyncs >= MAX_CONSECUTIVE_ZERO_READY_SYNCS) {
      const failures = this.consecutiveZeroReadySyncs;
      this.yieldCooldownUntil = monotonicClock.now() + Math.max(config.VOICE_STANDBY_POLL_MS * 2, 5_000);
      log.warn(
        { node: config.NODE_ID, consecutiveZeroReadySyncs: failures, reason },
        "Voice HA releasing zombie lease after repeated zero-ready target syncs so a healthy standby can take over"
      );
      this.elector?.yield(
        `Voice HA failed to reach ready state across ${failures} consecutive syncs (${reason})`
      );
    }
  }

  private scheduleTargetSync(targets: VoiceTarget[], signal: AbortSignal): void {
    if (!this.currentOwner(signal)) return;
    if (this.syncInFlight) {
      this.pendingSync = { targets, signal };
      return;
    }
    const syncTask = this.syncTargets(targets, signal)
      .then((ready) => {
        if (!this.currentOwner(signal)) return;
        if (ready > 0) {
          this.consecutiveZeroReadySyncs = 0;
          return;
        }
        log.warn(
          {
            node: config.NODE_ID,
            targetCount: targets.length,
            consecutiveZeroReadySyncs: this.consecutiveZeroReadySyncs + 1
          },
          "Voice HA background target sync found no ready voice connections"
        );
        this.handleUnhealthyTargetSync("no ready voice connections", signal);
      })
      .catch((error) => {
        if (this.currentOwner(signal)) {
          log.warn(
            {
              err: error,
              node: config.NODE_ID,
              consecutiveZeroReadySyncs: this.consecutiveZeroReadySyncs + 1
            },
            "Voice HA background target sync failed"
          );
          this.handleUnhealthyTargetSync("target sync error", signal);
        }
      })
      .finally(() => {
        if (this.syncInFlight === syncTask) {
          this.syncInFlight = null;
          const next = this.pendingSync;
          this.pendingSync = null;
          if (next && this.currentOwner(next.signal)) {
            this.scheduleTargetSync(next.targets, next.signal);
          }
        }
      });
    this.syncInFlight = syncTask;
  }

  private async run(): Promise<void> {
    try {
      if (config.VOICE_AGENT_START_DELAY_MS > 0)
        await bounded(new Promise<void>(() => {}), config.VOICE_AGENT_START_DELAY_MS, monotonicClock, this.shutdownSignal.signal).catch(() => {});
      if (this.stopping) return;
      this.elector = new LeaseElectorCore({
        acquire: () => this.tryAcquire(), renew: epoch => this.renew(epoch), release: epoch => this.release(epoch)
      }, {
        enabled: true, renewMs: config.VOICE_RENEW_MS, failSafeMs: config.VOICE_FAILSAFE_MS,
        standbyMs: config.VOICE_STANDBY_POLL_MS, operationMs: voiceOperationMs,
        prepareMs: config.VOICE_READY_TIMEOUT_MS + 5000,
        beforeAcquire: async signal => {
          if (monotonicClock.now() < this.yieldCooldownUntil) return false;
          const targets = await configuredTargets();
          if (signal.aborted || this.stopping) return false;
          this.targets = targets;
          if (!targets.length) { await this.stopVoiceWorkload(); await this.stopClient(); return false; }
          // Acquire the lease before connecting the voice Gateway so standby
          // nodes do not hold idle Discord Gateway connections.
          await this.stopClient();
          return !signal.aborted && !this.stopping;
        }
      }, monotonicClock, (message, error) => log.warn({ node: config.NODE_ID, err: error }, `Voice HA: ${message}`));
      await this.elector.run(async signal => {
        this.owner = true; this.epoch = this.elector!.getEpoch(); this.ownershipSignal = signal;
        signal.addEventListener("abort", () => {
          void this.teardownOwnership()
            .catch(error => log.warn({ err: error }, "Voice expiry cleanup failed"));
        }, { once: true });
        // Decouple initial Discord voice login and channel joins from the
        // fail-safe lease window so lease renewals continue while connections
        // establish in parallel.
        this.scheduleTargetSync(this.targets, signal);
      }, async () => {
        await this.teardownOwnership();
      }, async signal => {
        const targets = await configuredTargets();
        if (!this.currentOwner(signal)) throw new Error("Voice ownership expired during target refresh.");
        this.targets = targets;
        if (!targets.length) {
          throw new Error("No configured voice targets remain; yielding the lease.");
        }
        if (this.consecutiveZeroReadySyncs >= MAX_CONSECUTIVE_ZERO_READY_SYNCS) {
          throw new Error(
            `Voice HA has ${this.consecutiveZeroReadySyncs} consecutive zero-ready target syncs; yielding the lease.`
          );
        }
        this.scheduleTargetSync(targets, signal);
      });
    } finally {
      await this.teardownOwnership();
    }
  }
}
