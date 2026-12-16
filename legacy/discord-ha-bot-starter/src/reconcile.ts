import {
  Client,
  EmbedBuilder,
  type Guild,
  type GuildAuditLogsEntry,
  type Presence
} from "discord.js";
import { getGuildSettings } from "./guildSettings.js";
import { log } from "./logger.js";
import {
  advanceAuditCursor,
  claimAuditEntry,
  enqueueGuildAuditTask,
  getAuditCursor,
  initializeAuditCursor,
  logGenericAuditEntry,
  saveReconcileSnapshot,
  unclaimAuditEntry
} from "./auditTrail.js";
import { recordEvent } from "./eventLog.js";
import {
  botCanViewChannel,
  compactDiscordError,
  hasAuditLogPermission
} from "./visibility.js";

const MAX_AUDIT_REPLAY = 1000;
const MAX_RECONCILE_RETRIES = 5;
const RECONCILE_RETRY_BASE_MS = 30_000;
const RECONCILE_RETRY_MAX_MS = 5 * 60_000;

const reconciledGuilds = new Set<string>();
const bufferedLiveAuditCursors = new Map<string, string>();
const reconcileRetryTimers = new Map<string, ReturnType<typeof setTimeout>>();

export function resetAuditReconciliationState(): void {
  for (const timer of reconcileRetryTimers.values()) {
    clearTimeout(timer);
  }
  reconcileRetryTimers.clear();
  reconciledGuilds.clear();
  bufferedLiveAuditCursors.clear();
}

function clearReconcileRetry(guildId: string): void {
  const existing = reconcileRetryTimers.get(guildId);
  if (existing) {
    clearTimeout(existing);
    reconcileRetryTimers.delete(guildId);
  }
}

function scheduleGuildReconcileRetry(
  client: Client,
  guild: Guild,
  signal: AbortSignal | undefined,
  nextAttempt: number
): void {
  if (signal?.aborted) return;
  clearReconcileRetry(guild.id);
  const delayMs = Math.min(
    RECONCILE_RETRY_MAX_MS,
    RECONCILE_RETRY_BASE_MS * Math.pow(2, Math.max(0, nextAttempt - 1))
  );
  const onAbort = () => clearReconcileRetry(guild.id);
  signal?.addEventListener("abort", onAbort, { once: true });
  const timer = setTimeout(() => {
    reconcileRetryTimers.delete(guild.id);
    signal?.removeEventListener("abort", onAbort);
    if (signal?.aborted) return;
    void enqueueGuildAuditTask(guild.id, () =>
      reconcileGuild(client, guild, signal, nextAttempt)
    ).catch((error) => {
      if (signal?.aborted) return;
      log.warn(
        { error: compactDiscordError(error), guildId: guild.id, attempt: nextAttempt },
        "Scheduled audit reconciliation retry failed"
      );
    });
  }, delayMs);
  timer.unref();
  reconcileRetryTimers.set(guild.id, timer);
  log.info(
    { guildId: guild.id, attempt: nextAttempt, delayMs },
    "Scheduled audit log reconciliation retry after fetch failure"
  );
}

export async function advanceLiveAuditCursor(
  guildId: string,
  auditEntryId: string
): Promise<void> {
  if (reconciledGuilds.has(guildId)) {
    await advanceAuditCursor(guildId, auditEntryId);
    return;
  }

  const existing = bufferedLiveAuditCursors.get(guildId);
  if (!existing || BigInt(auditEntryId) > BigInt(existing)) {
    bufferedLiveAuditCursors.set(guildId, auditEntryId);
  }
}

async function completeGuildAuditReconciliation(
  guildId: string,
  signal?: AbortSignal
): Promise<void> {
  if (signal?.aborted) return;
  reconciledGuilds.add(guildId);
  const buffered = bufferedLiveAuditCursors.get(guildId);
  if (buffered) {
    bufferedLiveAuditCursors.delete(guildId);
    await advanceAuditCursor(guildId, buffered);
  }
}

type AuditCatchupStatus =
  | "ok"
  | "baseline-initialized"
  | "unavailable-permission"
  | "fetch-failed";

function isEmbeddedPresence(presence: Presence): boolean {
  return presence.activities.some((activity) => {
    try {
      return activity.flags.has("Embedded");
    } catch {
      return (Number(activity.flags.bitfield) & 256) === 256;
    }
  });
}

function auditCatchupText(args: {
  status: AuditCatchupStatus;
  recovered: number;
  truncated: boolean;
}): string {
  if (args.status === "unavailable-permission") {
    return [
      "⚠️ **Unavailable:** Nifibot does not have **View Audit Log**.",
      "No audit cursor was advanced. Message/history recovery and the current-state snapshot still ran."
    ].join("\n");
  }

  if (args.status === "fetch-failed") {
    return [
      "⚠️ **Partial:** Discord Audit Log could not be fetched.",
      `${args.recovered} administrative action(s) were recovered before the failure.`,
      "The cursor only advances for entries that were actually fetched/claimed; a later startup can retry the remainder."
    ].join("\n");
  }

  if (args.status === "baseline-initialized") {
    return "Baseline initialized at Discord's newest audit entry. Older audit entries were not replayed automatically.";
  }

  return `${args.recovered} missed administrative action(s) recovered.${
    args.truncated
      ? "\n⚠️ Replay hit the safety cap; older entries may remain."
      : ""
  }`;
}

async function sendReconcileSummary(
  client: Client,
  guild: Guild,
  recovered: number,
  auditStatus: AuditCatchupStatus,
  truncated: boolean,
  snapshot: Record<string, unknown>
): Promise<void> {
  const settings = await getGuildSettings(guild.id);
  if (!settings.logging_enabled || !settings.startup_log_enabled) return;
  if (!settings.log_channel_id) return;

  const channel = await client.channels
    .fetch(settings.log_channel_id)
    .catch(() => null);
  if (!channel?.isSendable()) return;

  const partial =
    auditStatus === "unavailable-permission" || auditStatus === "fetch-failed";

  const embed = new EmbedBuilder()
    .setTitle(
      partial
        ? "🔄 Startup reconciliation complete (partial)"
        : "🔄 Startup reconciliation complete"
    )
    .addFields(
      {
        name: "Audit Log catch-up",
        value: auditCatchupText({
          status: auditStatus,
          recovered,
          truncated
        })
      },
      {
        name: "Current visible state",
        value: [
          `Members: **${snapshot.memberCount}**`,
          `Visible channels/threads cached: **${snapshot.channelCount}**`,
          `Roles: **${snapshot.roleCount}**`,
          `Visible VC occupants now: **${snapshot.voiceOccupants}**`,
          `Embedded Activities visible now: **${snapshot.embeddedActivities}**`,
          `Active timeouts visible in cache: **${snapshot.activeTimeouts}**`
        ].join("\n")
      },
      {
        name: "Privacy / recovery limits",
        value:
          "Channel/message reconciliation only includes channels Nifibot can currently view. Transient events that start **and** end while every Nifibot node is offline (for example VC join→leave, camera on→off, or Activity start→end) cannot be reconstructed."
      }
    )
    .setTimestamp();

  await channel.send({ embeds: [embed], allowedMentions: { parse: [] } });
}

function buildSnapshot(guild: Guild): Record<string, unknown> {
  const now = Date.now();
  const visibleChannels = [...guild.channels.cache.values()].filter((channel) =>
    botCanViewChannel(guild, channel)
  );
  const visibleChannelIds = new Set(visibleChannels.map((channel) => channel.id));

  const voiceStates = [...guild.voiceStates.cache.values()].filter(
    (state) => Boolean(state.channelId && visibleChannelIds.has(state.channelId))
  );
  const visiblePresences = [...guild.presences.cache.values()];
  const activeTimeouts = [...guild.members.cache.values()].filter(
    (member) => (member.communicationDisabledUntilTimestamp ?? 0) > now
  );

  return {
    capturedAt: new Date().toISOString(),
    memberCount: guild.memberCount,
    cachedMemberCount: guild.members.cache.size,
    channelCount: visibleChannels.length,
    roleCount: guild.roles.cache.size,
    voiceOccupants: voiceStates.length,
    voice: voiceStates.slice(0, 100).map((state) => ({
      userId: state.id,
      channelId: state.channelId,
      serverMute: state.serverMute,
      serverDeaf: state.serverDeaf,
      selfMute: state.selfMute,
      selfDeaf: state.selfDeaf,
      streaming: state.streaming,
      selfVideo: state.selfVideo
    })),
    embeddedActivities: visiblePresences.filter(isEmbeddedPresence).length,
    activityUsers: visiblePresences
      .filter(isEmbeddedPresence)
      .slice(0, 100)
      .map((presence) => presence.userId),
    activeTimeouts: activeTimeouts.length,
    timeoutUsers: activeTimeouts.slice(0, 100).map((member) => ({
      userId: member.id,
      until: member.communicationDisabledUntil?.toISOString() ?? null
    }))
  };
}

async function fetchAuditPageAfter(
  guild: Guild,
  after: string
): Promise<GuildAuditLogsEntry[]> {
  const logs = await guild.fetchAuditLogs({ limit: 100, after });
  return [...logs.entries.values()].sort((a, b) =>
    BigInt(a.id) < BigInt(b.id) ? -1 : BigInt(a.id) > BigInt(b.id) ? 1 : 0
  );
}

async function reconcileGuild(
  client: Client,
  guild: Guild,
  signal?: AbortSignal,
  attempt = 0
): Promise<void> {
  clearReconcileRetry(guild.id);
  if (signal?.aborted) return;
  const settings = await getGuildSettings(guild.id);
  if (signal?.aborted) return;
  if (!settings.logging_enabled) {
    await completeGuildAuditReconciliation(guild.id, signal);
    return;
  }

  let cursor = await getAuditCursor(guild.id);
  if (signal?.aborted) return;
  let recovered = 0;
  let truncated = false;
  let auditStatus: AuditCatchupStatus = "ok";

  if (!hasAuditLogPermission(guild)) {
    auditStatus = "unavailable-permission";
  } else if (!cursor) {
    try {
      const latest = await guild.fetchAuditLogs({ limit: 1 });
      if (signal?.aborted) return;
      const newest = latest.entries.first() ?? null;
      cursor = newest?.id ?? null;
      await initializeAuditCursor(guild.id, cursor);
      auditStatus = "baseline-initialized";
    } catch (error) {
      if (signal?.aborted) return;
      auditStatus = "fetch-failed";
      log.warn(
        {
          guildId: guild.id,
          error: compactDiscordError(error)
        },
        "Audit Log baseline fetch failed; cursor was not advanced"
      );
    }
  } else {
    let replayCursor: string = cursor;

    while (recovered < MAX_AUDIT_REPLAY) {
      if (signal?.aborted) return;
      let page: GuildAuditLogsEntry[];
      try {
        page = await fetchAuditPageAfter(guild, replayCursor);
      } catch (error) {
        if (signal?.aborted) return;
        auditStatus = "fetch-failed";
        log.warn(
          {
            guildId: guild.id,
            cursor: replayCursor,
            error: compactDiscordError(error)
          },
          "Audit Log replay fetch failed; leaving remaining entries for a later startup"
        );
        break;
      }

      if (signal?.aborted) return;
      if (!page.length) break;

      let emitFailed = false;
      for (const entry of page) {
        if (signal?.aborted) return;
        const claimed = await claimAuditEntry(
          guild.id,
          entry,
          "startup-replay",
          { advanceCursor: false }
        );
        if (!claimed) {
          if (signal?.aborted) return;
          await advanceAuditCursor(guild.id, entry.id);
          replayCursor = entry.id;
          continue;
        }

        if (signal?.aborted) {
          await unclaimAuditEntry(guild.id, entry.id).catch(() => undefined);
          return;
        }

        try {
          await logGenericAuditEntry(
            client,
            guild,
            entry,
            "startup-replay"
          );
          await advanceAuditCursor(guild.id, entry.id);
          replayCursor = entry.id;
          recovered += 1;
        } catch (error) {
          await unclaimAuditEntry(guild.id, entry.id).catch(() => undefined);
          if (signal?.aborted) return;
          auditStatus = "fetch-failed";
          emitFailed = true;
          log.warn(
            {
              error: compactDiscordError(error),
              guildId: guild.id,
              auditEntryId: entry.id
            },
            "Failed to emit recovered audit log entry; leaving cursor before failed entry for retry"
          );
          break;
        }
        if (recovered >= MAX_AUDIT_REPLAY) break;
      }

      if (emitFailed || page.length < 100) break;
    }

    if (recovered >= MAX_AUDIT_REPLAY) truncated = true;
  }

  if (signal?.aborted) return;

  if (auditStatus === "ok" || auditStatus === "baseline-initialized") {
    await completeGuildAuditReconciliation(guild.id, signal);
    if (signal?.aborted) return;
  } else if (auditStatus === "fetch-failed") {
    if (attempt < MAX_RECONCILE_RETRIES) {
      scheduleGuildReconcileRetry(client, guild, signal, attempt + 1);
    } else {
      log.warn(
        { guildId: guild.id, attempts: attempt + 1 },
        "Audit reconciliation retries exhausted; flushing buffered live audit cursor to avoid permanent buffering"
      );
      await completeGuildAuditReconciliation(guild.id, signal);
      if (signal?.aborted) return;
    }
  }

  const shouldReport = attempt === 0 || auditStatus === "ok" || auditStatus === "baseline-initialized";
  if (shouldReport) {
    const snapshot = buildSnapshot(guild);
    await saveReconcileSnapshot(guild.id, snapshot);
    if (signal?.aborted) return;

    await recordEvent({
      guildId: guild.id,
      eventType: "system.reconcile",
      actorId: client.user?.id ?? null,
      data: {
        recovered,
        auditStatus,
        truncated,
        snapshot
      }
    }).catch(() => undefined);

    if (signal?.aborted || !client.token) return;

    await sendReconcileSummary(
      client,
      guild,
      recovered,
      auditStatus,
      truncated,
      snapshot
    ).catch((error) => {
      if (signal?.aborted || !client.token) return;
      log.warn(
        { error: compactDiscordError(error), guildId: guild.id },
        "Failed to send reconciliation summary"
      );
    });
  }

  const logPayload = {
    guildId: guild.id,
    recoveredAuditEntries: recovered,
    auditStatus,
    truncated
  };

  if (
    auditStatus === "unavailable-permission" ||
    auditStatus === "fetch-failed"
  ) {
    log.warn(logPayload, "Startup state reconciliation complete with partial Audit Log coverage");
  } else {
    log.info(logPayload, "Startup audit/state reconciliation complete");
  }
}

export async function runStartupReconciliation(
  client: Client,
  signal?: AbortSignal
): Promise<void> {
  if (signal?.aborted || !client.token) return;
  for (const guild of client.guilds.cache.values()) {
    if (signal?.aborted || !client.token) return;
    await enqueueGuildAuditTask(guild.id, () =>
      reconcileGuild(client, guild, signal)
    ).catch((error) => {
      if (signal?.aborted || !client.token) return;
      log.warn(
        { error: compactDiscordError(error), guildId: guild.id },
        "Startup audit/state reconciliation failed for guild"
      );
    });
  }
}
