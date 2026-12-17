import dotenv from "dotenv";

dotenv.config({ override: process.env.NIFIBOT_ISOLATED_ENV !== "1" });
import crypto from "node:crypto";
import { z } from "zod";

const boolString = z.string().transform((v, ctx) => {
  const normalized = v.trim().toLowerCase();
  if (normalized === "true" || normalized === "1" || normalized === "yes") return true;
  if (normalized === "false" || normalized === "0" || normalized === "no") return false;
  ctx.addIssue({ code: "custom", message: `Invalid boolean env value: "${v}"` });
  return z.NEVER;
});

const VALID_LOG_LEVELS = ["fatal", "error", "warn", "info", "debug", "trace", "silent"] as const;

const logLevelString = z.string().transform((v, ctx) => {
  const normalized = v.trim().toLowerCase();
  if ((VALID_LOG_LEVELS as readonly string[]).includes(normalized)) {
    return normalized as (typeof VALID_LOG_LEVELS)[number];
  }
  ctx.addIssue({
    code: "custom",
    message: `Invalid LOG_LEVEL "${v}". Expected one of: ${VALID_LOG_LEVELS.join(", ")}`
  });
  return z.NEVER;
});

const schema = z.object({
  DISCORD_TOKEN: z.string().min(20),
  DISCORD_CLIENT_ID: z.string().min(5),
  DISCORD_GUILD_ID: z
    .string()
    .optional()
    .transform((v) => {
      const trimmed = v?.trim();
      return trimmed ? trimmed : undefined;
    }),
  DATABASE_URL: z.string().min(10),
  DATABASE_SSL: boolString.default(true),
  DATABASE_SSL_REJECT_UNAUTHORIZED: boolString.default(
    process.env.NODE_TLS_REJECT_UNAUTHORIZED?.trim() !== "0"
  ),
  NODE_ID: z.string().min(1),
  CLUSTER_ENABLED: boolString.default(true),
  CLUSTER_LEASE_MS: z.coerce.number().int().min(10000).default(20000),
  CLUSTER_RENEW_MS: z.coerce.number().int().min(1000).default(5000),
  CLUSTER_STANDBY_POLL_MS: z.coerce.number().int().min(1000).default(4000),
  CLUSTER_FAILSAFE_MS: z.coerce.number().int().min(1000).default(10000),
  MESSAGE_CACHE_RETENTION_DAYS: z.coerce.number().int().min(0).max(3650).default(0),
  STARTUP_CATCHUP_ENABLED: boolString.default(true),
  STARTUP_BOOTSTRAP_MESSAGES: z.coerce.number().int().min(0).max(1000).default(100),
  COMPUTER_CONTROL_ENABLED: boolString.default(true),
  COMPUTER_CONTROL_USER_IDS: z.string().default(""),
  CLUSTER_UPDATE_PUBLIC_KEY_PEM: z.string().default(""),
  CLUSTER_UPDATE_ALLOW_UNSIGNED: boolString.default(false),
  COMPUTER_AGENT_POLL_MS: z.coerce.number().int().min(750).max(30000).default(2000),
  COMPUTER_AGENT_HEARTBEAT_MS: z.coerce.number().int().min(2000).max(60000).default(5000),
  VOICE_HA_ENABLED: boolString.default(true),
  VOICE_LEASE_MS: z.coerce.number().int().min(8000).max(60000).default(12000),
  VOICE_RENEW_MS: z.coerce.number().int().min(1000).max(15000).default(3000),
  VOICE_STANDBY_POLL_MS: z.coerce.number().int().min(1000).max(15000).default(2000),
  VOICE_FAILSAFE_MS: z.coerce.number().int().min(2000).max(30000).default(7000),
  VOICE_READY_TIMEOUT_MS: z.coerce.number().int().min(3000).max(30000).default(6000),
  VOICE_AGENT_START_DELAY_MS: z.coerce.number().int().min(0).max(30000).default(6000),
  LOG_LEVEL: logLevelString.default("info")
});

export const config = schema.parse(process.env);

const normalizedUpdatePublicKeyPem = config.CLUSTER_UPDATE_PUBLIC_KEY_PEM.replace(/\\n/g, "\n").trim();
if (config.COMPUTER_CONTROL_ENABLED && normalizedUpdatePublicKeyPem) {
  let publicKey: crypto.KeyObject;
  try {
    publicKey = crypto.createPublicKey(normalizedUpdatePublicKeyPem);
  } catch (error) {
    throw new Error(
      `CLUSTER_UPDATE_PUBLIC_KEY_PEM is not a valid public key PEM: ${
        error instanceof Error ? error.message : String(error)
      }`
    );
  }
  if (publicKey.asymmetricKeyType !== "ed25519") {
    throw new Error(
      `CLUSTER_UPDATE_PUBLIC_KEY_PEM must be an Ed25519 public key (received "${publicKey.asymmetricKeyType ?? "unknown"}").`
    );
  }
}

if (config.CLUSTER_FAILSAFE_MS >= config.CLUSTER_LEASE_MS) {
  throw new Error("CLUSTER_FAILSAFE_MS must be smaller than CLUSTER_LEASE_MS.");
}

if (config.CLUSTER_RENEW_MS >= config.CLUSTER_FAILSAFE_MS) {
  throw new Error("CLUSTER_RENEW_MS must be smaller than CLUSTER_FAILSAFE_MS.");
}

if (config.VOICE_FAILSAFE_MS >= config.VOICE_LEASE_MS) {
  throw new Error("VOICE_FAILSAFE_MS must be smaller than VOICE_LEASE_MS.");
}

if (config.VOICE_RENEW_MS >= config.VOICE_FAILSAFE_MS) {
  throw new Error("VOICE_RENEW_MS must be smaller than VOICE_FAILSAFE_MS.");
}

if (config.VOICE_READY_TIMEOUT_MS >= config.VOICE_FAILSAFE_MS) {
  throw new Error("VOICE_READY_TIMEOUT_MS must be smaller than VOICE_FAILSAFE_MS.");
}

export function getNodeOnlineWindowMs(): number {
  return Math.max(config.COMPUTER_AGENT_HEARTBEAT_MS * 3, 15_000);
}
