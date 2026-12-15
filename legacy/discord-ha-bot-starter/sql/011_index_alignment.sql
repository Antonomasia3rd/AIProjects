CREATE INDEX IF NOT EXISTS idx_message_cache_channel_cursor
  ON message_cache (channel_id, message_created_at DESC, LENGTH(message_id) DESC, message_id DESC);

CREATE INDEX IF NOT EXISTS computer_commands_action_status_idx
  ON computer_commands (action, status);
