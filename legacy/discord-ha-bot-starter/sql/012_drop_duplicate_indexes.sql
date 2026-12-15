DROP INDEX IF EXISTS idx_message_cache_channel_created;

CREATE INDEX IF NOT EXISTS idx_message_cache_guild_expires
  ON message_cache (guild_id, expires_at)
  WHERE expires_at IS NOT NULL;
