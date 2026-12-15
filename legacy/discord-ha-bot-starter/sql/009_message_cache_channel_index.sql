CREATE INDEX IF NOT EXISTS idx_message_cache_channel_created
  ON message_cache (channel_id, message_created_at DESC, LENGTH(message_id) DESC, message_id DESC);
