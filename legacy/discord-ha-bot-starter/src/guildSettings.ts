import { connectLongRunningClient, db } from "./db.js";
import { config } from "./config.js";
import { withDbRetry } from "./dbRetry.js";

export type LogChannelKind =
  | "everything"
  | "messages"
  | "members"
  | "voice"
  | "moderation"
  | "archive";

export type GuildSettings = {
  guild_id: string;
  logging_enabled: boolean;
  log_channel_id: string | null;
  member_log_channel_id: string | null;
  voice_log_channel_id: string | null;
  moderation_log_channel_id: string | null;
  archive_channel_id: string | null;
  startup_voice_channel_id: string | null;
  startup_log_enabled: boolean;
  log_message_edits: boolean;
  log_message_deletes: boolean;
  message_retention_days: number;
  ignored_message_user_ids: string[];
};

const GUILD_SETTINGS_CACHE_TTL_MS = 15_000;
const GUILD_SETTINGS_CACHE_MAX_ENTRIES = 500;
const guildSettingsCache = new Map<string, { value: GuildSettings; expiresAt: number }>();

function pruneGuildSettingsCache(now: number): void {
  for (const [key, entry] of guildSettingsCache) {
    if (entry.expiresAt <= now) {
      guildSettingsCache.delete(key);
    }
  }
  while (guildSettingsCache.size > GUILD_SETTINGS_CACHE_MAX_ENTRIES) {
    const oldestKey = guildSettingsCache.keys().next().value;
    if (oldestKey === undefined) {
      break;
    }
    guildSettingsCache.delete(oldestKey);
  }
}

function cloneSettings(settings: GuildSettings): GuildSettings {
  return {
    ...settings,
    ignored_message_user_ids: [...settings.ignored_message_user_ids]
  };
}

export function invalidateGuildSettingsCache(guildId: string): void {
  guildSettingsCache.delete(guildId);
}

const defaultSettings = (guildId: string): GuildSettings => ({
  guild_id: guildId,
  logging_enabled: false,
  log_channel_id: null,
  member_log_channel_id: null,
  voice_log_channel_id: null,
  moderation_log_channel_id: null,
  archive_channel_id: null,
  startup_voice_channel_id: null,
  startup_log_enabled: true,
  log_message_edits: true,
  log_message_deletes: true,
  message_retention_days: config.MESSAGE_CACHE_RETENTION_DAYS,
  ignored_message_user_ids: []
});

export async function getGuildSettings(guildId: string): Promise<GuildSettings> {
  const now = Date.now();
  const cached = guildSettingsCache.get(guildId);
  if (cached) {
    if (cached.expiresAt > now) {
      return cloneSettings(cached.value);
    }
    guildSettingsCache.delete(guildId);
  }

  const settings = await withDbRetry("getGuildSettings", async () => {
    const result = await db.query<GuildSettings>(
      `
      SELECT guild_id, logging_enabled, log_channel_id,
             member_log_channel_id, voice_log_channel_id,
             moderation_log_channel_id, archive_channel_id,
             startup_voice_channel_id,
             COALESCE(startup_log_enabled, true) AS startup_log_enabled,
             log_message_edits, log_message_deletes,
             message_retention_days,
             COALESCE(ignored_message_user_ids, ARRAY[]::text[]) AS ignored_message_user_ids
      FROM guild_settings
      WHERE guild_id = $1
      `,
      [guildId]
    );

    return result.rows[0] ?? defaultSettings(guildId);
  });

  const writeNow = Date.now();
  guildSettingsCache.delete(guildId);
  guildSettingsCache.set(guildId, {
    value: cloneSettings(settings),
    expiresAt: writeNow + GUILD_SETTINGS_CACHE_TTL_MS
  });
  pruneGuildSettingsCache(writeNow);
  return cloneSettings(settings);
}

const LOG_CHANNEL_COLUMNS: Record<LogChannelKind, string> = {
  everything: "log_channel_id",
  messages: "log_channel_id",
  members: "member_log_channel_id",
  voice: "voice_log_channel_id",
  moderation: "moderation_log_channel_id",
  archive: "archive_channel_id"
};

export async function setLoggingChannel(
  guildId: string,
  kind: LogChannelKind,
  channelId: string
): Promise<void> {
  if (!Object.hasOwn(LOG_CHANNEL_COLUMNS, kind)) {
    throw new Error(`Unsupported logging channel kind: ${String(kind)}`);
  }

  if (kind === "everything") {
    await setAllLoggingChannels(guildId, channelId);
    return;
  }

  const column = LOG_CHANNEL_COLUMNS[kind];

  await db.query(
    `
    INSERT INTO guild_settings (guild_id, ${column})
    VALUES ($1, $2)
    ON CONFLICT (guild_id) DO UPDATE
    SET ${column} = EXCLUDED.${column},
        updated_at = clock_timestamp()
    `,
    [guildId, channelId]
  );
  invalidateGuildSettingsCache(guildId);
}

export async function setAllLoggingChannels(
  guildId: string,
  channelId: string
): Promise<void> {
  // `log_channel_id` is the canonical default. Category-specific columns are
  // overrides only. Clearing them here means categories added in future builds
  // automatically inherit the Everything destination without a migration.
  await db.query(
    `
    INSERT INTO guild_settings (
      guild_id,
      log_channel_id,
      member_log_channel_id,
      voice_log_channel_id,
      moderation_log_channel_id,
      archive_channel_id
    )
    VALUES ($1, $2, NULL, NULL, NULL, NULL)
    ON CONFLICT (guild_id) DO UPDATE
    SET log_channel_id = EXCLUDED.log_channel_id,
        member_log_channel_id = NULL,
        voice_log_channel_id = NULL,
        moderation_log_channel_id = NULL,
        archive_channel_id = NULL,
        updated_at = clock_timestamp()
    `,
    [guildId, channelId]
  );
  invalidateGuildSettingsCache(guildId);
}

export async function setStartupVoiceChannel(
  guildId: string,
  channelId: string | null
): Promise<void> {
  await db.query(
    `
    INSERT INTO guild_settings (guild_id, startup_voice_channel_id)
    VALUES ($1, $2)
    ON CONFLICT (guild_id) DO UPDATE
    SET startup_voice_channel_id = EXCLUDED.startup_voice_channel_id,
        updated_at = clock_timestamp()
    `,
    [guildId, channelId]
  );
  invalidateGuildSettingsCache(guildId);
}

export async function setStartupLogEnabled(
  guildId: string,
  enabled: boolean
): Promise<void> {
  await db.query(
    `
    INSERT INTO guild_settings (guild_id, startup_log_enabled)
    VALUES ($1, $2)
    ON CONFLICT (guild_id) DO UPDATE
    SET startup_log_enabled = EXCLUDED.startup_log_enabled,
        updated_at = clock_timestamp()
    `,
    [guildId, enabled]
  );
  invalidateGuildSettingsCache(guildId);
}

export async function setLoggingEnabled(
  guildId: string,
  enabled: boolean
): Promise<void> {
  await db.query(
    `
    INSERT INTO guild_settings (guild_id, logging_enabled)
    VALUES ($1, $2)
    ON CONFLICT (guild_id) DO UPDATE
    SET logging_enabled = EXCLUDED.logging_enabled,
        updated_at = clock_timestamp()
    `,
    [guildId, enabled]
  );
  invalidateGuildSettingsCache(guildId);
}

export async function setMessageRetentionDays(
  guildId: string,
  days: number
): Promise<void> {
  await db.query(
    `
    INSERT INTO guild_settings (guild_id, message_retention_days)
    VALUES ($1, $2)
    ON CONFLICT (guild_id) DO UPDATE
    SET message_retention_days = EXCLUDED.message_retention_days,
        updated_at = clock_timestamp()
    `,
    [guildId, days]
  );
  invalidateGuildSettingsCache(guildId);

  const BATCH_SIZE = 5_000;
  const client = await connectLongRunningClient();
  try {
    if (days === 0) {
      while (true) {
        await client.query("BEGIN");
        await client.query("SET LOCAL statement_timeout = 0");
        const result = await client.query(
          `
          UPDATE message_cache
          SET expires_at = NULL
          WHERE ctid IN (
            SELECT ctid
            FROM message_cache
            WHERE guild_id = $1
              AND expires_at IS NOT NULL
            LIMIT $2
          )
          `,
          [guildId, BATCH_SIZE]
        );
        await client.query("COMMIT");
        if ((result.rowCount ?? 0) < BATCH_SIZE) break;
      }
    } else {
      while (true) {
        await client.query("BEGIN");
        await client.query("SET LOCAL statement_timeout = 0");
        const result = await client.query(
          `
          UPDATE message_cache
          SET expires_at = message_created_at + ($2::int * interval '1 day')
          WHERE ctid IN (
            SELECT ctid
            FROM message_cache
            WHERE guild_id = $1
              AND expires_at IS DISTINCT FROM (message_created_at + ($2::int * interval '1 day'))
            LIMIT $3
          )
          `,
          [guildId, days, BATCH_SIZE]
        );
        await client.query("COMMIT");
        if ((result.rowCount ?? 0) < BATCH_SIZE) break;
      }
    }
  } catch (err) {
    await client.query("ROLLBACK").catch(() => undefined);
    throw err;
  } finally {
    await client.end().catch(() => undefined);
  }
}


export async function addIgnoredMessageUser(
  guildId: string,
  userId: string
): Promise<void> {
  await db.query(
    `
    INSERT INTO guild_settings (guild_id, ignored_message_user_ids)
    VALUES ($1, ARRAY[$2]::text[])
    ON CONFLICT (guild_id) DO UPDATE
    SET ignored_message_user_ids = CASE
          WHEN $2 = ANY(COALESCE(guild_settings.ignored_message_user_ids, ARRAY[]::text[]))
            THEN COALESCE(guild_settings.ignored_message_user_ids, ARRAY[]::text[])
          ELSE array_append(
            COALESCE(guild_settings.ignored_message_user_ids, ARRAY[]::text[]),
            $2
          )
        END,
        updated_at = clock_timestamp()
    `,
    [guildId, userId]
  );
  invalidateGuildSettingsCache(guildId);
}

export async function removeIgnoredMessageUser(
  guildId: string,
  userId: string
): Promise<void> {
  await db.query(
    `
    INSERT INTO guild_settings (guild_id, ignored_message_user_ids)
    VALUES ($1, ARRAY[]::text[])
    ON CONFLICT (guild_id) DO UPDATE
    SET ignored_message_user_ids = array_remove(
          COALESCE(guild_settings.ignored_message_user_ids, ARRAY[]::text[]),
          $2
        ),
        updated_at = clock_timestamp()
    `,
    [guildId, userId]
  );
  invalidateGuildSettingsCache(guildId);
}

export function isIgnoredMessageUser(
  settings: GuildSettings,
  userId: string | null | undefined
): boolean {
  return Boolean(
    userId && settings.ignored_message_user_ids.includes(userId)
  );
}
