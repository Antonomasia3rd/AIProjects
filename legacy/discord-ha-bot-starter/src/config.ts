import dotenv from "dotenv";

dotenv.config({
  override:
    process.env.NIFIBOT_ISOLATED_ENV !== "1" &&
    process.env.NIFIBOT_OVERRIDE_ENV === "1"
});
import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { z } from "zod";

function parseSimpleIni(text: string): Record<string, Record<string, string>> {
  const sections: Record<string, Record<string, string>> = {};
  let current = "settings";
  for (const rawLine of text.replace(/^\uFEFF/, "").split(/\r?\n/)) {
    const line = rawLine.trim();
    if (!line || line.startsWith(";") || line.startsWith("#")) continue;
    if (line.startsWith("[") && line.endsWith("]")) {
      current = (line.slice(1, -1).trim() || "Settings").toLowerCase();
      continue;
    }
    const eq = line.indexOf("=");
    if (eq <= 0) continue;
    let key = line.slice(0, eq).trim();
    if ((key.startsWith('"') && key.endsWith('"')) || (key.startsWith("'") && key.endsWith("'"))) {
      key = key.slice(1, -1);
    }
    let value = line.slice(eq + 1).trim();
    if (value.startsWith('"') || value.startsWith("'")) {
      const q = value[0];
      let out = "";
      let closed = false;
      for (let i = 1; i < value.length; i++) {
        const ch = value[i];
        if (ch === "\\" && q === '"' && i + 1 < value.length && (value[i + 1] === "\\" || value[i + 1] === '"')) {
          out += value[++i];
          continue;
        }
        if (ch === q) { closed = true; break; }
        out += ch;
      }
      if (closed) value = out;
    } else {
      const semi = value.search(/\s+[;#]/);
      if (semi >= 0) value = value.slice(0, semi).trim();
    }
    if (!sections[current]) sections[current] = {};
    sections[current][key.toLowerCase()] = value;
  }
  return sections;
}

function formatCliHelp(): string {
  return [
    "discord-ha-bot-starter configuration CLI",
    "",
    "Usage: node dist/index.js [options] | tsx src/config.ts [options]",
    "",
    "Options:",
    "  --help, -h       Show this help text and exit (0).",
    "  --version        Show package version and exit (0).",
    "  --show-config    Print effective resolved configuration as JSON and exit (0).",
    "  --show-strings   Print effective [Strings] map as JSON and exit (0).",
    "  --ini <path>     Load optional INI overrides from <path>.",
    "  --ini=<path>     Same as --ini <path>.",
    "  --set K=V        Override Settings.K (or Strings.K if prefixed with Strings.)."
  ].join("\n");
}

function readPackageVersion(): string {
  try {
    const pkgPath = path.resolve(process.cwd(), "package.json");
    if (fs.existsSync(pkgPath)) {
      const pkg = JSON.parse(fs.readFileSync(pkgPath, "utf8")) as { version?: string };
      if (pkg.version) return pkg.version;
    }
  } catch {
    // Fallback below if package.json is unreadable
  }
  return "0.5.3";
}

function loadOptionalIniAndCli(argv: string[]): {
  settings: Record<string, string>;
  cliSettings: Record<string, string>;
  strings: Record<string, string>;
  cliFlags: {
    showHelp: boolean;
    showVersion: boolean;
    showConfig: boolean;
    showStrings: boolean;
  };
} {
  let iniPath = process.env.NIFIBOT_INI || path.resolve(process.cwd(), "discord-ha-bot.ini");
  const cliSettings: Record<string, string> = {};
  const cliStrings: Record<string, string> = {};
  const cliFlags = {
    showHelp: false,
    showVersion: false,
    showConfig: false,
    showStrings: false
  };
  for (let i = 0; i < argv.length; i++) {
    const arg = argv[i];
    if (arg === "--help" || arg === "-h") {
      cliFlags.showHelp = true;
    } else if (arg === "--version") {
      cliFlags.showVersion = true;
    } else if (arg === "--show-config") {
      cliFlags.showConfig = true;
    } else if (arg === "--show-strings") {
      cliFlags.showStrings = true;
    } else if (arg === "--ini" && i + 1 < argv.length) {
      iniPath = argv[++i];
    } else if (arg.startsWith("--ini=")) {
      iniPath = arg.slice("--ini=".length);
    } else if (arg === "--set" && i + 1 < argv.length) {
      const spec = argv[++i];
      const eq = spec.indexOf("=");
      if (eq > 0) {
        const left = spec.slice(0, eq).trim();
        const value = spec.slice(eq + 1);
        const dot = left.indexOf(".");
        const section = dot >= 0 ? left.slice(0, dot).trim() : "Settings";
        const key = dot >= 0 ? left.slice(dot + 1).trim() : left;
        if (section.toLowerCase() === "strings") cliStrings[key.toLowerCase()] = value;
        else cliSettings[key.toUpperCase()] = value;
      }
    }
  }
  let sections: Record<string, Record<string, string>> = {};
  try {
    if (iniPath && fs.existsSync(iniPath)) {
      sections = parseSimpleIni(fs.readFileSync(iniPath, "utf8"));
    }
  } catch (err) {
    console.warn("[config] Failed to read optional INI file:", err instanceof Error ? err.message : String(err));
  }
  const settings: Record<string, string> = {};
  for (const [k, v] of Object.entries(sections.settings ?? {})) {
    settings[k.toUpperCase()] = v;
  }
  return {
    settings,
    cliSettings,
    strings: { ...(sections.strings ?? {}), ...cliStrings },
    cliFlags
  };
}

const optionalOverrides = loadOptionalIniAndCli(process.argv.slice(2));
export const configStrings: Record<string, string> = optionalOverrides.strings;

if (optionalOverrides.cliFlags.showHelp) {
  console.log(formatCliHelp());
  process.exit(0);
}
if (optionalOverrides.cliFlags.showVersion) {
  console.log(readPackageVersion());
  process.exit(0);
}
if (optionalOverrides.cliFlags.showStrings) {
  console.log(JSON.stringify(configStrings, null, 2));
  process.exit(0);
}

const mergedEnv: Record<string, string | undefined> = {
  ...optionalOverrides.settings,
  ...process.env,
  ...optionalOverrides.cliSettings
};

export function getUiString(key: string, fallback: string): string {
  const value = configStrings[key] ?? configStrings[key.toLowerCase()];
  return typeof value === "string" && value.length > 0 ? value : fallback;
}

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
  DATABASE_SSL_REJECT_UNAUTHORIZED: boolString.default(mergedEnv.NODE_TLS_REJECT_UNAUTHORIZED?.trim() !== "0"),
  NODE_ID: z.string().min(1),
  CLUSTER_ENABLED: boolString.default(true),
  CLUSTER_LEASE_MS: z.coerce.number().int().min(10000).default(20000),
  CLUSTER_RENEW_MS: z.coerce.number().int().min(1000).default(5000),
  CLUSTER_STANDBY_POLL_MS: z.coerce.number().int().min(1000).default(4000),
  CLUSTER_FAILSAFE_MS: z.coerce.number().int().min(1000).default(10000),
  MESSAGE_CACHE_RETENTION_DAYS: z.coerce.number().int().min(0).max(3650).default(0),
  STARTUP_CATCHUP_ENABLED: boolString.default(true),
  STARTUP_BOOTSTRAP_MESSAGES: z.coerce.number().int().min(0).max(1000).default(100),
  COMPUTER_CONTROL_ENABLED: boolString.default(false),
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

export const config = schema.parse(mergedEnv);

const SENSITIVE_CONFIG_KEY_PATTERN =
  /(token|secret|password|apikey|api_key|webhook|credential|database_url|cookie)/i;

function redactConfigForDisplay(raw: Record<string, unknown>): Record<string, unknown> {
  const redacted: Record<string, unknown> = {};
  for (const [key, value] of Object.entries(raw)) {
    if (SENSITIVE_CONFIG_KEY_PATTERN.test(key)) {
      redacted[key] =
        value === undefined || value === null || value === "" ? "" : "[REDACTED]";
    } else {
      redacted[key] = value;
    }
  }
  return redacted;
}

if (optionalOverrides.cliFlags.showConfig) {
  console.log(JSON.stringify(redactConfigForDisplay(config), null, 2));
  process.exit(0);
}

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
