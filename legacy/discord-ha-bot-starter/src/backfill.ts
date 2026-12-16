import {
  ChannelType,
  type Client,
  type Guild,
  type Message
} from "discord.js";
import fs from "node:fs";
import fsp from "node:fs/promises";
import path from "node:path";
import readline from "node:readline";
import { createGzip, createGunzip } from "node:zlib";
import { finished } from "node:stream/promises";
import { config } from "./config.js";
import { getGuildSettings, type GuildSettings } from "./guildSettings.js";
import {
  getMessageCacheStorageBytes,
  getNewestCachedMessageCursor,
  serializeMessageRecord,
  upsertSerializedMessages,
  type SerializedMessageRecord
} from "./messageCache.js";
import { log } from "./logger.js";
import { botCanReadMessageHistory, compactDiscordError } from "./visibility.js";

type FetchableMessageChannel = {
  id: string;
  name?: string;
  type?: ChannelType;
  messages: {
    fetch(options: {
      limit?: number;
      before?: string;
      after?: string;
      cache?: boolean;
    }): Promise<{
      size: number;
      values(): IterableIterator<Message>;
    }>;
  };
};

export type HistoryScope = "channel" | "server";
export type HistoryJobKind = "scan" | "import";

export type HistoryScanOptions = {
  scope: HistoryScope;
  channelId?: string | null;
  days: number;
  maxPerChannel: number;
};

export type HistoryJobSnapshot = {
  guildId: string;
  kind: HistoryJobKind;
  scope: HistoryScope;
  channelId: string | null;
  days: number;
  maxPerChannel: number;
  status: "running" | "done" | "failed" | "cancelled";
  startedAt: Date;
  finishedAt: Date | null;
  channelsDone: number;
  channelsTotal: number;
  messagesProcessed: number;
  currentChannelId: string | null;
  rawBytes: number;
  compressedBytes: number;
  stagePath: string | null;
  dbBytesBefore: number | null;
  dbBytesAfter: number | null;
  dbBytesDelta: number | null;
  error: string | null;
};

type HistoryJobInternal = HistoryJobSnapshot & { cancelled: boolean };

type HistoryStageManifest = {
  version: 1;
  guildId: string;
  scope: HistoryScope;
  channelId: string | null;
  days: number;
  maxPerChannel: number;
  createdAt: string;
  messages: number;
  channels: number;
  rawBytes: number;
  compressedBytes: number;
  stagePath: string;
};

const MAX_RETAINED_JOBS = 100;
const FINISHED_JOB_TTL_MS = 24 * 60 * 60 * 1000;
const jobs = new Map<string, HistoryJobInternal>();

function pruneJobs(nowMs = Date.now()): void {
  for (const [guildId, job] of jobs.entries()) {
    if (job.status !== "running" && job.finishedAt && nowMs - job.finishedAt.getTime() > FINISHED_JOB_TTL_MS) {
      jobs.delete(guildId);
    }
  }
  if (jobs.size <= MAX_RETAINED_JOBS) return;
  const finished = [...jobs.entries()]
    .filter(([, job]) => job.status !== "running")
    .sort((a, b) => {
      const aTime = a[1].finishedAt?.getTime() ?? a[1].startedAt.getTime();
      const bTime = b[1].finishedAt?.getTime() ?? b[1].startedAt.getTime();
      return aTime - bTime;
    });
  for (const [guildId] of finished) {
    if (jobs.size <= MAX_RETAINED_JOBS) break;
    jobs.delete(guildId);
  }
}

function isConfiguredOutputChannel(
  settings: GuildSettings,
  channelId: string
): boolean {
  return [
    settings.log_channel_id,
    settings.member_log_channel_id,
    settings.voice_log_channel_id,
    settings.moderation_log_channel_id,
    settings.archive_channel_id
  ].some((id) => id === channelId);
}

function isFetchableMessageChannel(value: unknown): value is FetchableMessageChannel {
  if (!value || typeof value !== "object") return false;
  const record = value as Record<string, unknown>;
  const messages = record.messages;
  return Boolean(
    typeof record.id === "string" &&
      messages &&
      typeof messages === "object" &&
      typeof (messages as { fetch?: unknown }).fetch === "function"
  );
}

async function collectServerMessageChannels(
  guild: Guild
): Promise<FetchableMessageChannel[]> {
  await guild.channels.fetch().catch(() => undefined);
  const activeThreads = await guild.channels.fetchActiveThreads().catch(() => null);

  const deduped = new Map<string, FetchableMessageChannel>();

  for (const channel of guild.channels.cache.values()) {
    if (isFetchableMessageChannel(channel)) {
      deduped.set(channel.id, channel);
    }
  }

  if (activeThreads) {
    for (const thread of activeThreads.threads.values()) {
      if (isFetchableMessageChannel(thread)) {
        deduped.set(thread.id, thread);
      }
    }
  }

  return [...deduped.values()];
}

async function fetchChannelHistory(args: {
  channel: FetchableMessageChannel;
  clientUserId: string | null;
  cutoffTimestampMs: number | null;
  cutoffMessageId?: string | null;
  maxMessages: number;
  stopIfCancelled?: () => boolean;
  onMessage: (message: Message) => Promise<void>;
}): Promise<number> {
  const {
    channel,
    clientUserId,
    cutoffTimestampMs,
    cutoffMessageId = null,
    maxMessages,
    stopIfCancelled,
    onMessage
  } = args;

  const cutoffMessageIdBigInt = cutoffMessageId ? BigInt(cutoffMessageId) : null;
  let count = 0;

  // When a cursor (cutoffMessageId) is provided for startup catch-up, walk
  // forward (oldest -> newest) using `after` so an interruption/failover can
  // never advance getNewestCachedMessageCursor() past un-fetched older messages.
  if (cutoffMessageId && cutoffMessageIdBigInt !== null) {
    let after: string = cutoffMessageId;

    while (!stopIfCancelled?.()) {
      const page = await channel.messages.fetch({
        limit: 100,
        after,
        cache: false
      });

      if (page.size === 0) break;

      const messages = [...page.values()].sort((a, b) => {
        const aId = BigInt(a.id);
        const bId = BigInt(b.id);
        return aId < bId ? -1 : aId > bId ? 1 : 0;
      });

      for (const message of messages) {
        if (stopIfCancelled?.()) break;

        if (BigInt(message.id) <= cutoffMessageIdBigInt) {
          continue;
        }
        if (
          cutoffTimestampMs !== null &&
          message.createdTimestamp <= cutoffTimestampMs
        ) {
          continue;
        }

        if (clientUserId && message.author.id === clientUserId) {
          continue;
        }

        await onMessage(message);
        count += 1;

        if (maxMessages > 0 && count >= maxMessages) {
          return count;
        }
      }

      if (messages.length < 100) break;

      const newest = messages[messages.length - 1];
      if (!newest || newest.id === after) break;
      after = newest.id;
    }

    return count;
  }

  let before: string | undefined;

  while (!stopIfCancelled?.()) {
    const page = await channel.messages.fetch({
      limit: 100,
      before,
      cache: false
    });

    if (page.size === 0) break;

    const messages = [...page.values()].sort((a, b) => {
      const aId = BigInt(a.id);
      const bId = BigInt(b.id);
      return bId > aId ? 1 : bId < aId ? -1 : 0;
    });

    let reachedCutoff = false;

    for (const message of messages) {
      if (stopIfCancelled?.()) break;

      if (
        cutoffTimestampMs !== null &&
        message.createdTimestamp <= cutoffTimestampMs
      ) {
        reachedCutoff = true;
        break;
      }

      if (clientUserId && message.author.id === clientUserId) {
        continue;
      }

      await onMessage(message);
      count += 1;

      if (maxMessages > 0 && count >= maxMessages) {
        return count;
      }
    }

    if (reachedCutoff || messages.length < 100) break;

    const oldest = messages[messages.length - 1];
    if (!oldest) break;
    before = oldest.id;
  }

  return count;
}

function stageDirectory(guildId: string): string {
  return path.join(process.cwd(), "history-staging", guildId);
}

function latestManifestPath(guildId: string): string {
  return path.join(stageDirectory(guildId), "latest.json");
}

async function waitForDrain(
  stream: ReturnType<typeof createGzip>,
  shouldAbort: () => boolean,
  getError: () => Error | null
): Promise<void> {
  const existingError = getError();
  if (existingError) throw existingError;
  if (shouldAbort() || stream.destroyed || stream.closed || stream.writableEnded) {
    return;
  }

  await new Promise<void>((resolve, reject) => {
    const cleanup = () => {
      stream.off("drain", onDrain);
      stream.off("close", onClose);
      stream.off("finish", onClose);
      stream.off("error", onError);
      clearInterval(abortTimer);
    };
    const onDrain = () => {
      cleanup();
      resolve();
    };
    const onClose = () => {
      cleanup();
      const err = getError();
      if (err) reject(err);
      else resolve();
    };
    const onError = (error: Error) => {
      cleanup();
      reject(error);
    };
    const abortTimer = setInterval(() => {
      const err = getError();
      if (err) {
        cleanup();
        reject(err);
      } else if (shouldAbort() || stream.destroyed || stream.closed || stream.writableEnded) {
        cleanup();
        resolve();
      }
    }, 100);
    abortTimer.unref();

    stream.once("drain", onDrain);
    stream.once("close", onClose);
    stream.once("finish", onClose);
    stream.once("error", onError);
  });
}

export async function getLatestHistoryStage(
  guildId: string
): Promise<HistoryStageManifest | null> {
  try {
    const text = await fsp.readFile(latestManifestPath(guildId), "utf8");
    const manifest = JSON.parse(text) as HistoryStageManifest;
    if (typeof manifest?.stagePath !== "string" || !manifest.stagePath.trim()) {
      return null;
    }
    const allowedDir = path.resolve(stageDirectory(guildId));
    const resolvedStage = path.resolve(manifest.stagePath);
    const rel = path.relative(allowedDir, resolvedStage);
    if (!rel || rel.startsWith("..") || path.isAbsolute(rel)) {
      log.warn(
        { guildId, stagePath: manifest.stagePath, allowedDir },
        "Rejected history stage manifest with stagePath outside guild staging directory"
      );
      return null;
    }
    return manifest;
  } catch {
    return null;
  }
}

async function resolveChannelsForScan(
  guild: Guild,
  settings: GuildSettings,
  scope: HistoryScope,
  channelId: string | null
): Promise<FetchableMessageChannel[]> {
  if (scope === "channel") {
    if (!channelId) throw new Error("No channel was supplied for channel scan.");
    const channel = await guild.channels.fetch(channelId);
    if (!isFetchableMessageChannel(channel)) {
      throw new Error("That channel does not expose message history.");
    }
    if (isConfiguredOutputChannel(settings, channel.id)) {
      throw new Error("Nifibot log/output channels are excluded from history scans.");
    }
    if (!botCanReadMessageHistory(guild, channel)) {
      throw new Error(
        "Nifibot cannot read that channel. Grant View Channel + Read Message History if it should be included."
      );
    }
    return [channel];
  }

  const channels = await collectServerMessageChannels(guild);
  return channels.filter(
    (channel) =>
      !isConfiguredOutputChannel(settings, channel.id) &&
      botCanReadMessageHistory(guild, channel)
  );
}

async function runHistoryScan(
  client: Client,
  guild: Guild,
  job: HistoryJobInternal
): Promise<void> {
  let output: fs.WriteStream | null = null;
  let gzip: ReturnType<typeof createGzip> | null = null;
  let stagePath: string | null = null;

  try {
    const settings = await getGuildSettings(guild.id);
    const channels = await resolveChannelsForScan(
      guild,
      settings,
      job.scope,
      job.channelId
    );

    job.channelsTotal = channels.length;

    const dir = stageDirectory(guild.id);
    await fsp.mkdir(dir, { recursive: true });

    const stamp = new Date().toISOString().replace(/[:.]/g, "-");
    stagePath = path.join(dir, `history-${stamp}.jsonl.gz`);
    job.stagePath = stagePath;

    output = fs.createWriteStream(stagePath, { flags: "wx" });
    gzip = createGzip({ level: 9 });
    const streamState: { error: Error | null } = { error: null };
    const onStreamError = (err: Error) => {
      if (!streamState.error) streamState.error = err;
      gzip?.destroy(err);
      output?.destroy(err);
    };
    output.on("error", onStreamError);
    gzip.on("error", onStreamError);
    gzip.pipe(output);

    const cutoffTimestampMs =
      job.days === 0 ? null : Date.now() - job.days * 24 * 60 * 60 * 1000;

    for (const channel of channels) {
      if (job.cancelled || streamState.error) break;
      job.currentChannelId = channel.id;

      try {
        await fetchChannelHistory({
          channel,
          clientUserId: client.user?.id ?? null,
          cutoffTimestampMs,
          maxMessages: job.maxPerChannel,
          stopIfCancelled: () => job.cancelled || streamState.error !== null,
          onMessage: async (message) => {
            if (streamState.error) throw streamState.error;
            const record = serializeMessageRecord(message);
            const line = `${JSON.stringify(record)}\n`;
            job.rawBytes += Buffer.byteLength(line, "utf8");
            job.messagesProcessed += 1;

            if (!gzip!.write(line, "utf8")) {
              await waitForDrain(gzip!, () => job.cancelled, () => streamState.error);
            }
            if (streamState.error) throw streamState.error;
          }
        });
      } catch (error) {
        if (streamState.error) throw streamState.error;
        if (job.scope === "channel") throw error;
        log.warn(
          {
            guildId: guild.id,
            channelId: channel.id,
            error: compactDiscordError(error)
          },
          "History scan skipped a channel that could not be read"
        );
      } finally {
        job.channelsDone += 1;
      }
    }

    if (streamState.error) throw streamState.error;
    gzip.end();
    await finished(output);
    if (streamState.error) throw streamState.error;

    const stat = await fsp.stat(stagePath);
    job.compressedBytes = stat.size;

    if (!job.cancelled) {
      const manifest: HistoryStageManifest = {
        version: 1,
        guildId: guild.id,
        scope: job.scope,
        channelId: job.channelId,
        days: job.days,
        maxPerChannel: job.maxPerChannel,
        createdAt: new Date().toISOString(),
        messages: job.messagesProcessed,
        channels: job.channelsDone,
        rawBytes: job.rawBytes,
        compressedBytes: job.compressedBytes,
        stagePath
      };

      const manifestPath = latestManifestPath(guild.id);
      const tempManifestPath = `${manifestPath}.${process.pid}.${Date.now()}.tmp`;
      await fsp.writeFile(
        tempManifestPath,
        JSON.stringify(manifest, null, 2),
        "utf8"
      );
      try {
        await fsp.rename(tempManifestPath, manifestPath);
      } catch (renameError) {
        await fsp.unlink(tempManifestPath).catch(() => undefined);
        throw renameError;
      }
    } else if (stagePath) {
      await fsp.unlink(stagePath).catch(() => undefined);
      job.stagePath = null;
    }

    job.currentChannelId = null;
    job.finishedAt = new Date();
    job.status = job.cancelled ? "cancelled" : "done";
  } catch (error) {
    gzip?.destroy();
    output?.destroy();
    if (stagePath) {
      await fsp.unlink(stagePath).catch(() => undefined);
      job.stagePath = null;
    }
    job.currentChannelId = null;
    job.finishedAt = new Date();
    job.status = "failed";
    job.error = error instanceof Error ? error.message : String(error);
    log.error({ err: error, guildId: guild.id }, "Local history scan failed");
  }
}

export function startHistoryScan(
  client: Client,
  guild: Guild,
  options: HistoryScanOptions
): HistoryJobSnapshot {
  const existing = jobs.get(guild.id);
  if (existing?.status === "running") {
    throw new Error("A history scan/import is already running for this server.");
  }

  const job: HistoryJobInternal = {
    guildId: guild.id,
    kind: "scan",
    scope: options.scope,
    channelId: options.channelId ?? null,
    days: options.days,
    maxPerChannel: options.maxPerChannel,
    status: "running",
    startedAt: new Date(),
    finishedAt: null,
    channelsDone: 0,
    channelsTotal: 0,
    messagesProcessed: 0,
    currentChannelId: null,
    rawBytes: 0,
    compressedBytes: 0,
    stagePath: null,
    dbBytesBefore: null,
    dbBytesAfter: null,
    dbBytesDelta: null,
    error: null,
    cancelled: false
  };

  pruneJobs();
  jobs.set(guild.id, job);
  void runHistoryScan(client, guild, job).finally(() => pruneJobs());
  return { ...job };
}

async function runHistoryImport(
  guild: Guild,
  job: HistoryJobInternal,
  manifest: HistoryStageManifest
): Promise<void> {
  try {
    const settings = await getGuildSettings(guild.id);
    job.dbBytesBefore = await getMessageCacheStorageBytes();
    job.stagePath = manifest.stagePath;
    job.rawBytes = manifest.rawBytes;
    job.compressedBytes = manifest.compressedBytes;

    const source = fs.createReadStream(manifest.stagePath);
    const gunzip = createGunzip();
    const streamState: { error: Error | null } = { error: null };
    const onStreamError = (err: Error) => {
      if (!streamState.error) streamState.error = err;
      source.destroy();
      gunzip.destroy();
    };
    source.on("error", onStreamError);
    gunzip.on("error", onStreamError);
    const rl = readline.createInterface({
      input: source.pipe(gunzip),
      crlfDelay: Infinity
    });

    let batch: SerializedMessageRecord[] = [];

    const flush = async () => {
      if (batch.length === 0) return;
      const deduped = new Map<string, SerializedMessageRecord>();
      for (const record of batch) {
        deduped.set(record.message_id, record);
      }
      const uniqueBatch = [...deduped.values()];
      await upsertSerializedMessages(uniqueBatch, settings.message_retention_days);
      job.messagesProcessed += uniqueBatch.length;
      batch = [];
    };

    try {
      for await (const line of rl) {
        if (job.cancelled || streamState.error) break;
        if (!line.trim()) continue;
        batch.push(JSON.parse(line) as SerializedMessageRecord);
        if (batch.length >= 250) {
          await flush();
        }
      }

      if (streamState.error) throw streamState.error;

      if (!job.cancelled) {
        await flush();
      }
    } finally {
      rl.close();
      source.destroy();
      gunzip.destroy();
    }

    job.dbBytesAfter = await getMessageCacheStorageBytes();
    job.dbBytesDelta = Math.max(0, job.dbBytesAfter - job.dbBytesBefore);
    job.finishedAt = new Date();
    job.status = job.cancelled ? "cancelled" : "done";
  } catch (error) {
    job.finishedAt = new Date();
    job.status = "failed";
    job.error = error instanceof Error ? error.message : String(error);
    log.error({ err: error, guildId: guild.id }, "History import failed");
  }
}

export async function startHistoryImport(guild: Guild): Promise<HistoryJobSnapshot> {
  const existing = jobs.get(guild.id);
  if (existing?.status === "running") {
    throw new Error("A history scan/import is already running for this server.");
  }

  const job: HistoryJobInternal = {
    guildId: guild.id,
    kind: "import",
    scope: "server",
    channelId: null,
    days: 0,
    maxPerChannel: 0,
    status: "running",
    startedAt: new Date(),
    finishedAt: null,
    channelsDone: 0,
    channelsTotal: 0,
    messagesProcessed: 0,
    currentChannelId: null,
    rawBytes: 0,
    compressedBytes: 0,
    stagePath: null,
    dbBytesBefore: null,
    dbBytesAfter: null,
    dbBytesDelta: null,
    error: null,
    cancelled: false
  };

  pruneJobs();
  jobs.set(guild.id, job);

  let manifest: HistoryStageManifest | null;
  try {
    manifest = await getLatestHistoryStage(guild.id);
    if (!manifest) {
      throw new Error("No completed local history scan exists yet.");
    }

    await fsp.access(manifest.stagePath);
  } catch (error) {
    if (jobs.get(guild.id) === job) {
      if (existing) {
        jobs.set(guild.id, existing);
      } else {
        jobs.delete(guild.id);
      }
    }
    throw error;
  }

  job.scope = manifest.scope;
  job.channelId = manifest.channelId;
  job.days = manifest.days;
  job.maxPerChannel = manifest.maxPerChannel;
  job.channelsDone = manifest.channels;
  job.channelsTotal = manifest.channels;
  job.rawBytes = manifest.rawBytes;
  job.compressedBytes = manifest.compressedBytes;
  job.stagePath = manifest.stagePath;

  void runHistoryImport(guild, job, manifest).finally(() => pruneJobs());
  return { ...job };
}

export function getHistoryJobStatus(guildId: string): HistoryJobSnapshot | null {
  const job = jobs.get(guildId);
  return job ? { ...job } : null;
}

export function cancelHistoryJob(guildId: string): boolean {
  const job = jobs.get(guildId);
  if (!job || job.status !== "running") return false;
  job.cancelled = true;
  return true;
}

async function cacheChannelHistory(args: {
  channel: FetchableMessageChannel;
  clientUserId: string | null;
  retentionDays: number;
  cutoffTimestampMs: number | null;
  cutoffMessageId?: string | null;
  maxMessages: number;
  signal?: AbortSignal;
}): Promise<number> {
  const BATCH_SIZE = 100;
  let batch: SerializedMessageRecord[] = [];
  const flushBatch = async () => {
    if (batch.length === 0) return;
    const toWrite = batch;
    batch = [];
    await upsertSerializedMessages(toWrite, args.retentionDays);
  };

  const count = await fetchChannelHistory({
    channel: args.channel,
    clientUserId: args.clientUserId,
    cutoffTimestampMs: args.cutoffTimestampMs,
    cutoffMessageId: args.cutoffMessageId ?? null,
    maxMessages: args.maxMessages,
    stopIfCancelled: () => Boolean(args.signal?.aborted),
    onMessage: async (message) => {
      if (args.signal?.aborted || !message.guildId) return;
      batch.push(serializeMessageRecord(message));
      if (batch.length >= BATCH_SIZE) {
        await flushBatch();
      }
    }
  });

  if (!args.signal?.aborted) {
    await flushBatch();
  }
  return count;
}

async function startupCatchupGuild(
  client: Client,
  guild: Guild,
  signal?: AbortSignal
): Promise<void> {
  const isStopped = () => Boolean(signal?.aborted || !client.token);
  if (isStopped()) return;
  const settings = await getGuildSettings(guild.id);
  if (isStopped() || !settings.logging_enabled) return;

  const discovered = (await collectServerMessageChannels(guild)).filter(
    (channel) => !isConfiguredOutputChannel(settings, channel.id)
  );
  if (isStopped()) return;
  const channels = discovered.filter((channel) =>
    botCanReadMessageHistory(guild, channel)
  );
  const skippedByPermissions = discovered.length - channels.length;

  let total = 0;
  let failedChannels = 0;

  for (const channel of channels) {
    if (isStopped()) return;
    try {
      const cursor = await getNewestCachedMessageCursor(channel.id);
      if (isStopped()) return;

      if (cursor) {
        total += await cacheChannelHistory({
          channel,
          clientUserId: client.user?.id ?? null,
          retentionDays: settings.message_retention_days,
          cutoffTimestampMs: null,
          cutoffMessageId: cursor.messageId,
          maxMessages: 0,
          signal
        });
      } else if (config.STARTUP_BOOTSTRAP_MESSAGES > 0) {
        total += await cacheChannelHistory({
          channel,
          clientUserId: client.user?.id ?? null,
          retentionDays: settings.message_retention_days,
          cutoffTimestampMs: null,
          maxMessages: config.STARTUP_BOOTSTRAP_MESSAGES,
          signal
        });
      }
    } catch (error) {
      if (isStopped()) return;
      failedChannels += 1;
      log.warn(
        {
          guildId: guild.id,
          channelId: channel.id,
          error: compactDiscordError(error)
        },
        "Startup message catch-up skipped an unreadable/failed channel"
      );
    }
  }

  if (isStopped()) return;

  log.info(
    {
      guildId: guild.id,
      channelsDiscovered: discovered.length,
      channelsReadable: channels.length,
      skippedByPermissions,
      failedChannels,
      messagesCached: total
    },
    "Startup message-history catch-up complete"
  );
}

export async function runStartupCatchup(
  client: Client,
  signal?: AbortSignal
): Promise<void> {
  if (!config.STARTUP_CATCHUP_ENABLED || signal?.aborted || !client.token) return;

  for (const guild of client.guilds.cache.values()) {
    if (signal?.aborted || !client.token) return;
    await startupCatchupGuild(client, guild, signal).catch((error) => {
      if (signal?.aborted || !client.token) return;
      log.warn(
        { err: error, guildId: guild.id },
        "Startup message-history catch-up failed for guild"
      );
    });
  }
}
