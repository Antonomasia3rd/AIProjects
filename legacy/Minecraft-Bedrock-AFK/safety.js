'use strict'

// Strict non-destructive outbound safety layer.
// This module is intentionally independent from the AI. Even if future code
// accidentally tries to mine/place/use-on-block/attack, the packet is rejected
// immediately before bedrock-protocol can serialize/send it.

const ALWAYS_BLOCKED_PACKETS = new Set([
  // Modern Bedrock uses InventoryTransaction for placing/using items on blocks
  // and attacking entities. Blocking the whole packet is deliberately strict.
  'inventory_transaction',
  'item_stack_request',

  // Explicit world editing / command surfaces that this AFK bot never needs.
  'command_request',
  'command_block_update',
  'structure_block_update',
  'block_entity_data',
  'lectern_update',
  'agent_action'
])

const ALLOWED_PLAYER_ACTIONS = new Set([
  // Strict allowlist for standalone PlayerAction packets: only non-destructive
  // respawn tokens used by this AFK bot are permitted; all other actions fail closed.
  // `stop_sleeping` is the protocol-2193 compatibility token used by the shifted
  // minecraft-data mapper to serialise wire action 6 (Respawn).
  'respawn',
  'stop_sleeping'
])

const DANGEROUS_AUTH_INPUT_FLAGS = new Set([
  'item_interact',
  'item_stack_request',
  'start_using_item',
  'start_spin_attack',
  'stop_spin_attack'
])

const SAFE_AUTH_BLOCK_ACTIONS = new Set([
  // Respawn is safe/non-destructive. `stop_sleeping` is the protocol-2193
  // compatibility token used by the current shifted minecraft-data mapper to
  // serialise wire action 6 (Respawn).
  'respawn',
  'stop_sleeping'
])

const SAFE_INTERACT_ACTIONS = new Set([
  'mouse_over_entity',
  'leave_vehicle',
  'npc_open',
  'open_inventory'
])

function normalizedAction (value) {
  if (value === undefined || value === null) return ''
  return String(value).trim().toLowerCase()
}

function hasMeaningfulPayload (value) {
  if (value === undefined || value === null || value === false) return false
  if (Array.isArray(value)) return value.length > 0
  if (typeof value === 'object') return Object.keys(value).length > 0
  return true
}

function inspectOutboundPacket (name, params = {}) {
  params = params && typeof params === 'object' ? params : {}
  const packetName = String(name || '').trim().toLowerCase()

  if (ALWAYS_BLOCKED_PACKETS.has(packetName)) {
    return { allowed: false, reason: `packet ${packetName} is disabled by non-destructive mode` }
  }

  if (packetName === 'player_action') {
    // Require symbolic action names. This bot uses symbolic names and failing
    // closed on raw numeric IDs prevents mapper/version ambiguity from turning
    // a supposedly safe numeric action into block destruction.
    if (typeof params.action !== 'string') {
      return { allowed: false, reason: 'numeric/unknown player_action is fail-closed in non-destructive mode' }
    }
    const action = normalizedAction(params.action)
    if (!action) {
      return { allowed: false, reason: 'player_action without a recognised action is fail-closed' }
    }
    if (!ALLOWED_PLAYER_ACTIONS.has(action)) {
      return { allowed: false, reason: `non-whitelisted player_action ${action}` }
    }
  }

  if (packetName === 'interact') {
    if (typeof params.action_id !== 'string') {
      return { allowed: false, reason: 'numeric/unknown interact action is fail-closed in non-destructive mode' }
    }
    const action = normalizedAction(params.action_id)
    // The current 1.26.x Interact packet is no longer the normal attack/block
    // interaction path, but unknown future action IDs are rejected fail-closed.
    if (!SAFE_INTERACT_ACTIONS.has(action)) {
      return { allowed: false, reason: `unknown/non-whitelisted interact action ${action || '<empty>'}` }
    }
  }

  if (packetName === 'player_auth_input') {
    let flags
    const rawInputData = params.input_data
    if (rawInputData === undefined || rawInputData === null) {
      flags = []
    } else if (Array.isArray(rawInputData)) {
      flags = rawInputData.map(normalizedAction)
    } else if (typeof rawInputData === 'object') {
      flags = Object.entries(rawInputData)
        .filter(([, enabled]) => Boolean(enabled))
        .map(([flag]) => normalizedAction(flag))
    } else if (rawInputData === 0 || rawInputData === 0n) {
      flags = []
    } else {
      return {
        allowed: false,
        reason: `uninspectable PlayerAuthInput input_data (${typeof rawInputData}) is fail-closed in non-destructive mode`
      }
    }
    const dangerousFlags = flags.filter(flag => DANGEROUS_AUTH_INPUT_FLAGS.has(flag))
    if (dangerousFlags.length > 0) {
      return { allowed: false, reason: `dangerous PlayerAuthInput flags: ${dangerousFlags.join(', ')}` }
    }

    // Server-authoritative movement carries selected player actions inside the
    // optional block_action array. Permit only the non-destructive Respawn
    // action; any block manipulation remains fail-closed.
    const blockActions = Array.isArray(params.block_action) ? params.block_action : []
    if (flags.includes('block_action') || blockActions.length > 0) {
      if (!flags.includes('block_action') || blockActions.length === 0) {
        return { allowed: false, reason: 'PlayerAuthInput block_action flag/payload mismatch' }
      }
      for (const entry of blockActions) {
        const action = normalizedAction(entry?.action)
        if (!SAFE_AUTH_BLOCK_ACTIONS.has(action)) {
          return { allowed: false, reason: `destructive/unknown PlayerAuthInput block_action ${action || '<empty>'}` }
        }
        const p = entry?.position
        const face = entry?.face
        const zeroPosition = Boolean(
          p &&
          typeof p.x === 'number' && p.x === 0 &&
          typeof p.y === 'number' && p.y === 0 &&
          typeof p.z === 'number' && p.z === 0
        )
        if (!zeroPosition || typeof face !== 'number' || face !== 0) {
          return { allowed: false, reason: 'respawn PlayerAuthInput block_action must use zero position and face 0' }
        }
      }
    }

    for (const field of ['item_interaction_data', 'item_stack_request']) {
      if (hasMeaningfulPayload(params[field])) {
        return { allowed: false, reason: `PlayerAuthInput carries ${field}` }
      }
    }
  }

  return { allowed: true, reason: null }
}

function installNonDestructiveGuard (client, options = {}) {
  if (!client || client.__nonDestructiveGuardInstalled) return client

  const enabled = options.enabled !== false
  if (!enabled) return client

  const logBlocked = options.logBlocked !== false
  const logger = typeof options.logger === 'function' ? options.logger : console.warn
  const stats = { blocked: 0, lastBlocked: null }

  Object.defineProperty(client, '__nonDestructiveGuardInstalled', {
    value: true,
    configurable: false,
    enumerable: false,
    writable: false
  })
  Object.defineProperty(client, '__nonDestructiveGuardStats', {
    value: stats,
    configurable: false,
    enumerable: false,
    writable: false
  })

  let guardedSendDepth = 0
  for (const methodName of ['queue', 'write']) {
    if (typeof client[methodName] !== 'function') continue
    const original = client[methodName].bind(client)

    client[methodName] = function guardedOutbound (name, params, ...rest) {
      const decision = inspectOutboundPacket(name, params)
      if (!decision.allowed) {
        stats.blocked++
        stats.lastBlocked = {
          at: Date.now(),
          method: methodName,
          packet: String(name),
          reason: decision.reason
        }
        if (logBlocked) {
          logger(`🛑 SAFETY: outbound ${methodName}('${name}') diblokir — ${decision.reason}`)
        }
        return false
      }
      guardedSendDepth++
      try {
        return original(name, params, ...rest)
      } finally {
        guardedSendDepth--
      }
    }
  }

  if (typeof client.writeRaw === 'function') {
    const originalWriteRaw = client.writeRaw.bind(client)
    client.writeRaw = function guardedWriteRaw (nameOrBuffer, params, ...rest) {
      if (guardedSendDepth > 0) {
        return originalWriteRaw(nameOrBuffer, params, ...rest)
      }
      const decision = typeof nameOrBuffer === 'string'
        ? inspectOutboundPacket(nameOrBuffer, params)
        : { allowed: false, reason: 'raw uninspected writeRaw buffer is fail-closed in non-destructive mode' }
      if (!decision.allowed) {
        stats.blocked++
        stats.lastBlocked = {
          at: Date.now(),
          method: 'writeRaw',
          packet: typeof nameOrBuffer === 'string' ? nameOrBuffer : '<raw>',
          reason: decision.reason
        }
        if (logBlocked) {
          logger(`🛑 SAFETY: outbound writeRaw('${stats.lastBlocked.packet}') diblokir — ${decision.reason}`)
        }
        return false
      }
      return originalWriteRaw(nameOrBuffer, params, ...rest)
    }
  }

  return client
}

module.exports = {
  inspectOutboundPacket,
  installNonDestructiveGuard,
  ALWAYS_BLOCKED_PACKETS,
  ALLOWED_PLAYER_ACTIONS,
  DANGEROUS_AUTH_INPUT_FLAGS,
  SAFE_AUTH_BLOCK_ACTIONS
}
