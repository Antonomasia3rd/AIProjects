'use strict'

const crypto = require('crypto')
const fs = require('fs')
const path = require('path')

const DEFAULT_STRINGS = {
  invalidPort: '⚠️ Invalid MC_PORT ({raw}); using default {fallback}',
  invalidTransport: "⚠️ Invalid MC_TRANSPORT ({raw}); using default '{fallback}'",
  readInstanceIdFailed: '⚠️ Failed to read instance ID {file}: {message}',
  saveInstanceIdFailed: '⚠️ Could not persist instance ID; using ephemeral ID {id}: {message}'
}

function parseSimpleIni (text) {
  const sections = {}
  let current = 'settings'
  for (const rawLine of String(text || '').replace(/^\uFEFF/, '').split(/\r?\n/)) {
    const line = rawLine.trim()
    if (!line || line.startsWith(';') || line.startsWith('#')) continue
    if (line.startsWith('[') && line.endsWith(']')) {
      current = (line.slice(1, -1).trim() || 'Settings').toLowerCase()
      continue
    }
    const eq = line.indexOf('=')
    if (eq <= 0) continue
    let key = line.slice(0, eq).trim()
    if ((key.startsWith('"') && key.endsWith('"')) || (key.startsWith("'") && key.endsWith("'"))) {
      key = key.slice(1, -1)
    }
    let value = line.slice(eq + 1).trim()
    if (value.startsWith('"') || value.startsWith("'")) {
      const q = value[0]
      let out = ''
      let closed = false
      for (let i = 1; i < value.length; i++) {
        const ch = value[i]
        if (ch === '\\' && q === '"' && i + 1 < value.length && (value[i + 1] === '\\' || value[i + 1] === '"')) {
          out += value[++i]
          continue
        }
        if (ch === q) { closed = true; break }
        out += ch
      }
      if (closed) value = out
    } else {
      const semi = value.search(/\s+[;#]/)
      if (semi >= 0) value = value.slice(0, semi).trim()
    }
    if (!sections[current]) sections[current] = {}
    sections[current][key.toLowerCase()] = value
  }
  return sections
}

function formatCliHelp () {
  return [
    'Minecraft-Bedrock-AFK configuration CLI',
    '',
    'Usage: node index.js [options] | node config.js [options]',
    '',
    'Options:',
    '  --help, -h         Show this help text and exit (0).',
    '  --version          Show protocol version (MC_PROTOCOL_VERSION) and exit (0).',
    '  --show-config      Print effective resolved configuration as JSON and exit (0).',
    '  --show-strings     Print effective [Strings] map as JSON and exit (0).',
    '  --ini <path>       Load optional INI overrides from <path>.',
    '  --ini=<path>       Same as --ini <path>.',
    '  --set K=V          Override Settings.K (or Strings.K if prefixed with Strings.).'
  ].join('\n')
}

function loadOptionalIniAndCliOverrides (argv) {
  let iniPath = process.env.BOT_INI || path.join(__dirname, 'Minecraft-Bedrock-AFK.ini')
  const cliSettings = {}
  const cliStrings = {}
  const cliFlags = {
    showHelp: false,
    showVersion: false,
    showConfig: false,
    showStrings: false
  }
  for (let i = 0; i < argv.length; i++) {
    const arg = argv[i]
    if (arg === '--help' || arg === '-h') {
      cliFlags.showHelp = true
    } else if (arg === '--version') {
      cliFlags.showVersion = true
    } else if (arg === '--show-config') {
      cliFlags.showConfig = true
    } else if (arg === '--show-strings') {
      cliFlags.showStrings = true
    } else if (arg === '--ini') {
      if (i + 1 >= argv.length) {
        console.error('[config] --ini requires a file path.')
        process.exit(2)
      }
      iniPath = argv[++i]
    } else if (arg.startsWith('--ini=')) {
      iniPath = arg.slice('--ini='.length)
    } else if (arg === '--set') {
      if (i + 1 >= argv.length) {
        console.error('[config] --set requires Key=Value or Strings.Key=Value.')
        process.exit(2)
      }
      const spec = argv[++i]
      const eq = spec.indexOf('=')
      if (eq <= 0) {
        console.error('[config] --set requires Key=Value or Strings.Key=Value.')
        process.exit(2)
      }
      const left = spec.slice(0, eq).trim()
      const value = spec.slice(eq + 1)
      const dot = left.indexOf('.')
      const section = dot >= 0 ? left.slice(0, dot).trim() : 'Settings'
      const key = dot >= 0 ? left.slice(dot + 1).trim() : left
      if (section.toLowerCase() === 'strings') cliStrings[key.toLowerCase()] = value
      else cliSettings[key.toLowerCase()] = value
    }
  }
  let fileSections = {}
  try {
    if (iniPath && fs.existsSync(iniPath)) {
      fileSections = parseSimpleIni(fs.readFileSync(iniPath, 'utf8'))
    }
  } catch (err) { console.warn("[config] Failed to read optional INI file:", err && err.message ? err.message : String(err)) }
  const iniSettings = Object.assign({}, fileSections.settings || {})
  const canonicalStringKeys = {}
  for (const key of Object.keys(DEFAULT_STRINGS)) {
    canonicalStringKeys[key.toLowerCase()] = key
  }
  const strings = Object.assign({}, DEFAULT_STRINGS)
  for (const source of [fileSections.strings || {}, cliStrings]) {
    for (const [k, v] of Object.entries(source)) {
      const targetKey = canonicalStringKeys[k.toLowerCase()] || k
      strings[targetKey] = v
    }
  }
  return { iniPath, iniSettings, cliSettings, strings, cliFlags }
}

const { iniPath: INI_PATH, iniSettings: INI_SETTINGS, cliSettings: CLI_SETTINGS, strings: UI_STRINGS, cliFlags: CLI_FLAGS } = loadOptionalIniAndCliOverrides(process.argv.slice(2))

if (CLI_FLAGS.showHelp) {
  console.log(formatCliHelp())
  process.exit(0)
}
if (CLI_FLAGS.showVersion) {
  const version = (Object.prototype.hasOwnProperty.call(CLI_SETTINGS, 'mc_protocol_version')
    ? CLI_SETTINGS.mc_protocol_version
    : (process.env.MC_PROTOCOL_VERSION !== undefined
      ? process.env.MC_PROTOCOL_VERSION
      : (Object.prototype.hasOwnProperty.call(INI_SETTINGS, 'mc_protocol_version')
        ? INI_SETTINGS.mc_protocol_version
        : '1.26.51'))) || '1.26.51'
  console.log(version)
  process.exit(0)
}

function settingEnv (name, fallback) {
  const lowerName = String(name).toLowerCase()
  if (Object.prototype.hasOwnProperty.call(CLI_SETTINGS, lowerName)) return CLI_SETTINGS[lowerName]
  if (process.env[name] !== undefined) return process.env[name]
  if (Object.prototype.hasOwnProperty.call(INI_SETTINGS, lowerName)) return INI_SETTINGS[lowerName]
  return fallback
}

function formatUiString (key, params) {
  const lowerKey = String(key).toLowerCase()
  let text = UI_STRINGS[key]
  if (text === undefined) {
    const matchedKey = Object.keys(UI_STRINGS).find(k => k.toLowerCase() === lowerKey)
    text = matchedKey !== undefined ? UI_STRINGS[matchedKey] : (DEFAULT_STRINGS[key] || key)
  }
  for (const [k, v] of Object.entries(params || {})) {
    const escapedKey = String(k).replace(/[.*+?^${}()|[\]\\]/g, '\\$&')
    text = text.replace(new RegExp('\\{' + escapedKey + '\\}', 'g'), () => String(v))
  }
  return text
}

const INSTANCE_ID_FILE = settingEnv('BOT_INSTANCE_FILE', path.join(__dirname, '.bot-instance-id'))

function finiteNumber (raw, fallback) {
  if (raw === undefined || raw === null || String(raw).trim() === '') return fallback
  const parsed = Number(raw)
  return Number.isFinite(parsed) ? parsed : fallback
}

function booleanEnv (raw, fallback) {
  if (raw === undefined || raw === null || String(raw).trim() === '') return fallback
  const normalized = String(raw).trim().toLowerCase()
  if (['1', 'true', 'yes', 'on'].includes(normalized)) return true
  if (['0', 'false', 'no', 'off'].includes(normalized)) return false
  return fallback
}

function portEnv (raw, fallback) {
  if (raw === undefined || raw === null || String(raw).trim() === '') return fallback
  const parsed = Number(raw)
  if (Number.isInteger(parsed) && parsed >= 1 && parsed <= 65535) return parsed
  console.warn(formatUiString('invalidPort', { raw, fallback }))
  return fallback
}

const VALID_TRANSPORTS = new Set(['auto', 'raknet', 'nethernet'])

function transportEnv (raw, fallback) {
  if (raw === undefined || raw === null || String(raw).trim() === '') return fallback
  const normalized = String(raw).trim().toLowerCase()
  if (VALID_TRANSPORTS.has(normalized)) return normalized
  console.warn(formatUiString('invalidTransport', { raw, fallback }))
  return fallback
}

function normalizeInstanceId (value) {
  if (value === undefined || value === null) return null
  const normalized = String(value)
    .trim()
    .toUpperCase()
    .replace(/[^A-Z0-9_-]/g, '')
    .slice(0, 16)
  return normalized || null
}

function generateInstanceId () {
  // 32-bit random ID: short enough for a Bedrock username, while making
  // accidental collisions between independent installations extremely unlikely.
  return crypto.randomBytes(4).toString('hex').toUpperCase()
}

function readPersistedInstanceId () {
  try {
    return normalizeInstanceId(fs.readFileSync(INSTANCE_ID_FILE, 'utf8'))
  } catch (error) {
    if (error && error.code !== 'ENOENT') {
      console.warn(formatUiString('readInstanceIdFailed', { file: INSTANCE_ID_FILE, message: error.message }))
    }
    return null
  }
}

function resolveInstanceIdentity () {
  const forced = normalizeInstanceId(settingEnv('BOT_INSTANCE_ID', undefined))
  if (forced) {
    return { id: forced, source: 'environment', persistent: true, file: INSTANCE_ID_FILE }
  }

  const persisted = readPersistedInstanceId()
  if (persisted) {
    return { id: persisted, source: 'file', persistent: true, file: INSTANCE_ID_FILE }
  }

  const generated = generateInstanceId()

  try {
    fs.mkdirSync(path.dirname(INSTANCE_ID_FILE), { recursive: true })
    // Atomic create: if another process created the file between our read/write,
    // use that persisted value instead of silently diverging.
    fs.writeFileSync(INSTANCE_ID_FILE, `${generated}\n`, { encoding: 'utf8', flag: 'wx' })
    return { id: generated, source: 'generated', persistent: true, file: INSTANCE_ID_FILE }
  } catch (error) {
    if (error && error.code === 'EEXIST') {
      const raced = readPersistedInstanceId()
      if (raced) return { id: raced, source: 'file-race', persistent: true, file: INSTANCE_ID_FILE }
    }

    console.warn(formatUiString('saveInstanceIdFailed', { id: generated, message: error.message }))
    return { id: generated, source: 'ephemeral', persistent: false, file: INSTANCE_ID_FILE }
  }
}

const resolvedInstance = resolveInstanceIdentity()
const baseUsername = String(settingEnv('MC_USERNAME', 'BedrockAFK') || 'BedrockAFK').trim() || 'BedrockAFK'
// Keep room for "-XXXXXXXX". Bedrock names accepted by offline servers can vary,
// so stay conservatively under 32 characters.
const usernameBaseMax = Math.max(1, 32 - 1 - resolvedInstance.id.length)
const username = `${baseUsername.slice(0, usernameBaseMax)}-${resolvedInstance.id}`

module.exports = {
  instance: {
    id: resolvedInstance.id,
    source: resolvedInstance.source,
    persistent: resolvedInstance.persistent,
    file: resolvedInstance.file,
    baseUsername,
    username
  },

  iniPath: INI_PATH,
  strings: UI_STRINGS,

  server: {
    host: settingEnv('MC_HOST', '127.0.0.1') || '127.0.0.1',
    port: portEnv(settingEnv('MC_PORT', undefined), 19132),
    version: settingEnv('MC_PROTOCOL_VERSION', '1.26.51') || '1.26.51',
    username,
    offline: booleanEnv(settingEnv('MC_OFFLINE', undefined), true),

    // 'auto' = let bedrock-protocol attempt RakNet + NetherNet discovery.
    // Can be forced to 'raknet' or 'nethernet' via MC_TRANSPORT / INI / --set.
    transport: transportEnv(settingEnv('MC_TRANSPORT', undefined), 'auto'),
    connectTimeout: 15000,
    pingTimeout: 7000,
    followPort: true
  },

  movement: {
    tickMs: 50,
    walkSpeed: 0.10,
    swimSpeed: 0.065,
    turnDegreesPerTick: 3.0,
    jumpVelocity: 0.42,
    gravity: 0.08,
    verticalDrag: 0.98
  },

  behavior: {
    walkMinMs: 5000,
    walkMaxMs: 12000,
    idleChance: 0.08,
    idleMinMs: 800,
    idleMaxMs: 2200,
    gentleTurnMinDeg: -25,
    gentleTurnMaxDeg: 25
  },

  perception: {
    entityRadius: 3.5,
    forwardEntityDistance: 1.9,
    obstacleDistance: 0.9,
    obstacleCheckIntervalMs: 150,
    entityFreshMs: 5000,
    entityStaleMs: 30000
  },

  pathfinding: {
    enabled: true,
    lookAhead: 4.0,
    sampleStep: 0.5,
    candidateAngles: [0, -15, 15, -30, 30, -45, 45, -60, 60, -90, 90],
    cliffCheck: true,
    waterPenalty: 0.35
  },

  survival: {
    enabled: true,
    hostileAvoidanceRadius: 9.0,
    panicRadius: 4.5,
    threatLockMs: 2600,
    respawnInitialDelayMs: 200,
    respawnActionDelayMs: 200,
    respawnFinalizeGraceMs: 1200,
    respawnRetryMs: 1400,
    respawnMaxRetries: 4,
    respawnTimeoutMs: 9000,
    postRespawnSyncMinMs: 2200,
    postRespawnSyncMaxMs: 4200,
    postRespawnSyncQuietMs: 350,
    postRespawnRearmMaxRetries: 6,
    postRespawnRearmDeadlineMs: 45000,
    postRespawnInputLockTimeoutMs: 15000
  },

  swimming: {
    normalRisePerTick: 0.035,
    emergencyRisePerTick: 0.08,
    surfaceBiasPerTick: 0.002,
    emergencyAfterMs: 1800,
    emergencyAirThreshold: 260,
    escapeHeadingHoldMs: 5500
  },

  recovery: {
    stuckCheckMs: 1500,
    authoritativeFreshMs: 3000,
    minProgress: 0.12,
    minServerHorizontalSpeed: 0.025,
    samplesBeforeHardRecovery: 4,

    authoritativeRebaseHoldMs: 1800,
    maxPredictionDrift: 0.35,
    serverRejectSamples: 2,
    serverRejectMinCorrectionError: 0.60,
    serverRejectMaxAuthoritativeStep: 0.08,
    serverRejectResetStep: 0.20,
    serverBlockedHeadingHoldMs: 5500,
    serverBlockedHeadingRadiusDeg: 40,
    serverBlockedHeadingPenalty: 2.6
  },

  reconnect: {
    enabled: true,
    delaysMs: [2000, 5000, 10000, 20000, 30000],
    maxRetries: finiteNumber(settingEnv('BOT_RECONNECT_MAX_RETRIES', undefined), 0)
  },

  safety: {
    // Default fail-safe: bot AFK ini tidak boleh merusak/mengubah world atau menyerang.
    // Untuk menonaktifkan guard harus eksplisit memakai token panjang ini; sengaja
    // tidak memakai BOT_ALLOW_DESTRUCTIVE=1 agar tidak mudah ter-disable tanpa sengaja.
    nonDestructive: settingEnv('BOT_ALLOW_DESTRUCTIVE', undefined) !== 'I_UNDERSTAND_AND_ACCEPT_WORLD_CHANGES',
    logBlockedPackets: true
  },

  world: {
    chunkKeepRadius: 10
  },

  debug: {
    logChunks: false,
    logAi: true,
    logMovement: false,
    logPackets: false,

    diagnostics: true,
    diagnosticsIntervalMs: 10000,
    diagnosticsOnStuck: true,
    diagnosticsNearbyRadius: 6,
    correctionLogEvery: 100,
    largeCorrectionDistance: 0.75,
    predictionHistorySize: 256,
    logHealthChanges: true,
    logRawDeathPackets: true,

    // Disconnect black-box: satu JSON line per disconnect, plus report ke console.
    // File disimpan di folder project supaya mudah ikut workflow overlay/backup.
    disconnectBlackBox: settingEnv('BOT_DISCONNECT_BLACKBOX', undefined) !== '0',
    disconnectBlackBoxFile: settingEnv('BOT_DISCONNECT_LOG', undefined) || path.join(__dirname, 'disconnect-blackbox.jsonl'),
    disconnectBlackBoxMaxBytes: finiteNumber(settingEnv('BOT_DISCONNECT_LOG_MAX_BYTES', undefined), 1024 * 1024),
    disconnectPacketHistory: finiteNumber(settingEnv('BOT_DISCONNECT_PACKET_HISTORY', undefined), 24)
  },

  testing: {
    forceJumpTest: false,
    forceJumpIntervalMs: 3000
  }
}

if (CLI_FLAGS.showStrings) {
  console.log(JSON.stringify(UI_STRINGS, null, 2))
  process.exit(0)
}
if (CLI_FLAGS.showConfig) {
  console.log(JSON.stringify(module.exports, null, 2))
  process.exit(0)
}
