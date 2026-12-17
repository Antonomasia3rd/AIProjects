'use strict'

// Only Node builtins + the two local side-effect-free modules below. No bot,
// relay, config, network/auth libraries, filesystem operations or timers run.
const assert = require('node:assert/strict')
const { EventEmitter } = require('node:events')
const World = require('./world')
const fs = require('node:fs')
const path = require('node:path')
const { inspectOutboundPacket, installNonDestructiveGuard } = require('./safety')
const { resolveRespawnActionCompat } = require('./protocol-compat')
const { createCaptureSink, openCaptureSink, sanitizeDiagnosticFields } = require('./relay-capture')
const { createShutdownCoordinator, installShutdownSignals } = require('./relay-shutdown')
let checks = 0
function check (value, label) { ++checks; assert.ok(value, label) }

async function testTransactionalChunk () {
  let constructions = 0, constructorFailure = false
  class FakeVec3 { constructor (x, y, z) { Object.assign(this, { x, y, z }) } }
  class FakeColumn {
    constructor (position) {
      ++constructions
      if (constructorFailure) throw new Error('synthetic constructor failure')
      this.position = position; this.value = 'empty'
    }
    async networkDecodeNoCache (payload) {
      this.value = 'partially decoded'
      await Promise.resolve()
      if (payload.fail) throw new Error('synthetic malformed chunk')
      this.value = payload.value
    }
    getBlock (position) { return { name: `minecraft:${this.value}`, position } }
  }
  const world = new World({ createRegistry: () => ({ version: { majorVersion: 'test' } }),
    createChunkColumn: () => FakeColumn, Vec3: FakeVec3 })
  const packet = (x, payload, sub_chunk_count = 1) => ({ x, z: 2, sub_chunk_count, payload })
  check(await world.loadLevelChunk(packet(1, { value: 'stone' })), 'valid initial chunk is published')
  const original = world.columns.get('1,2')
  world.setBlockOverride(16, 0, 32, 'minecraft:oak_planks')
  world.setBlockOverride(32, 0, 32, 'minecraft:cobblestone')
  const savedError = console.error; const errors = []
  console.error = (...args) => errors.push(args)
  try {
    check(!(await world.loadLevelChunk(packet(1, { fail: true }))) && world.columns.get('1,2') === original &&
      world.blockAt(16, 0, 32) === 'oak_planks' && world.loadedChunks === 1, 'failed replacement preserves readable old geometry, overrides, and successful decode count')
    check(!(await world.loadLevelChunk(packet(9, { fail: true }))) && !world.columns.has('9,2'), 'failed first decode cannot publish partially initialized terrain')
    const beforeSentinel = constructions
    check((await world.loadLevelChunk(packet(5, {}, -1))) && (await world.loadLevelChunk(packet(6, {}, -2))) &&
      constructions === beforeSentinel + 2 && world.columns.has('5,2') && world.columns.has('6,2'),
      'negative sub_chunk_count sentinels (-1/-2) initialize and store ChunkColumn for loadSubChunk()')
    world.columns.delete('5,2')
    world.columns.delete('6,2')
    constructorFailure = true
    check(!(await world.loadLevelChunk(packet(1, {}))) && world.columns.get('1,2') === original, 'constructor failures preserve the old column')
    constructorFailure = false
  } finally { console.error = savedError }
  check(errors.length === 3, 'decode/acquisition failures remain observable without leaking fake data')
  check(await world.loadLevelChunk(packet(1, { value: 'dirt' })) && world.columns.get('1,2') !== original &&
    world.blockAt(16, 0, 32) === 'dirt' && world.blockAt(32, 0, 32) === 'cobblestone' && world.loadedChunks === 1,
    'successful replacement commits atomically, prunes stale overrides for that chunk only, and does not inflate loadedChunks')
  check(await world.loadLevelChunk(packet(2, { value: 'torch' })) && !world.isSolid(32, 0, 32),
    'isSolid treats raw chunk non-solid block names as non-solid even without boundingBox metadata')
  check(await world.loadLevelChunk(packet(2, { value: 'sand' })) && world.loadedChunks === 2, 'distinct chunk key increments loadedChunks')
  world.clearFarChunks({ x: 16, y: 64, z: 32 }, 0)
  check(world.loadedChunks === 1 && !world.columns.has('2,2'), 'clearFarChunks removes distant columns and updates loadedChunks')
  check(!(await world.loadLevelChunk(null)) && !(await world.loadLevelChunk({ x: NaN, z: 0, sub_chunk_count: 1, payload: {} })) &&
    !(await world.loadLevelChunk({ x: 0, z: Infinity, sub_chunk_count: 1, payload: {} })), 'malformed chunk packets fail safely without throwing')
}

class FakeStream extends EventEmitter {
  constructor (options = {}) {
    super(); this.ready = true; this.lines = []; this.destroyed = false
    Object.assign(this, options)
  }
  write (line) {
    if (this.writeError) throw this.writeError
    this.lines.push(line)
    return this.ready
  }
  end (line) {
    if (line) this.lines.push(line)
    this.ended = true
    if (!this.holdClose) { this.emit('finish'); this.emit('close') }
  }
  destroy () { this.destroyed = true; if (!this.holdDestroy) this.emit('close') }
}

function testCaptureLifecycle () {
  const stream = new FakeStream({ ready: false, holdClose: true })
  const sink = createCaptureSink(stream, { now: () => 'fixture-clock' })
  check(sink.write('packet', { name: 'respawn', params: { state: 1 } }), 'backpressured write is counted as accepted exactly once')
  for (let record = 0; record < 10000; ++record) sink.write('packet', { name: 'player_auth_input', params: { tick: record } })
  check(stream.lines.length === 1 && sink.stats().droppedRecords === 10000, 'ten thousand blocked capture records create no userland or stream queue')
  stream.ready = true; stream.emit('drain')
  check(sink.write('packet', { name: 'respawn', params: { state: 2 } }) && stream.lines.length === 2, 'drain resumes diagnostics without replaying dropped packets')
  let completed = 0
  sink.close('capture-complete', {}, error => { assert.equal(error, null); ++completed })
  sink.close('capture-complete', {}, error => { assert.equal(error, null); ++completed })
  check(completed === 0 && stream.lines.length === 3, 'close has one bounded summary and does not claim release before stream close')
  stream.emit('finish')
  check(completed === 0, 'finish alone does not claim the underlying file has closed')
  stream.emit('close')
  check(completed === 2 && JSON.parse(stream.lines[2]).capture.droppedRecords === 10000 &&
    !sink.write('packet', {}), 'close completes each observer once and records capture loss honestly')
  const blocked = new FakeStream({ ready: false })
  const blockedSink = createCaptureSink(blocked)
  blockedSink.write('first', {})
  blockedSink.close()
  check(blocked.lines.length === 2 && blocked.ended, 'ending a blocked stream appends at most one bounded completion record')
  let errors = 0
  const failed = new FakeStream()
  const failedSink = createCaptureSink(failed, { onError: () => { ++errors } })
  check(failed.listenerCount('error') === 1, 'async stream error listener exists before the first record')
  failed.emit('error', new Error('synthetic open denied'))
  failed.emit('error', new Error('synthetic late failure'))
  check(errors === 1 && failed.destroyed && failedSink.stats().failed && !failedSink.write('packet', {}) && failed.lines.length === 0,
    'async open/write failures stop capture and late errors remain handled')
  const thrown = new FakeStream({ writeError: new Error('synthetic write failure') })
  const thrownSink = createCaptureSink(thrown)
  check(!thrownSink.write('packet', {}) && thrownSink.stats().failed && thrown.destroyed, 'synchronous write failure is contained in capture')
  const earlyClose = new FakeStream()
  const earlySink = createCaptureSink(earlyClose)
  earlyClose.emit('close')
  check(earlySink.stats().failed, 'premature stream close cannot be reported as successful capture')
  const bounded = new FakeStream()
  const boundedSink = createCaptureSink(bounded, { maxBytes: 1024, maxRecordBytes: 1024 })
  for (let index = 0; index < 100; ++index) boundedSink.write('packet', { value: 'x'.repeat(200) })
  check(boundedSink.stats().limited && bounded.ended && bounded.lines.reduce((sum, line) => sum + Buffer.byteLength(line), 0) <= 1024,
    'total capture bytes are bounded even when packets continue after the limit')
  const oversized = new FakeStream()
  const oversizedSink = createCaptureSink(oversized, { maxRecordBytes: 128 })
  check(!oversizedSink.write('x'.repeat(512), {}) && oversized.lines.length === 0 && oversizedSink.stats().droppedRecords === 1,
    'an oversized individual record is dropped before reaching the stream')
  oversizedSink.close()
}

function testRedaction () {
  let loginReads = 0
  const raw = { name: 'login', get params () { ++loginReads; return { jwt: 'SYNTHETIC_LOGIN_SECRET' } } }
  const redacted = sanitizeDiagnosticFields(raw)
  check(loginReads === 0 && redacted.params === '[Redacted]', 'login payload is omitted without inspecting authentication data')
  const preload = sanitizeDiagnosticFields({ name: 'login', get data () { ++loginReads; return 'SYNTHETIC_LOGIN_SECRET' } })
  check(loginReads === 0 && preload.data === '[Redacted]', 'preload data-shaped login payloads use the same redaction without reading them')
  const packet = { name: 'player_auth_input', params: { tick: 42n, input_data: ['up', 'sprint'],
    access_token: 'SYNTHETIC_ACCESS_SECRET', auth_data: 'SYNTHETIC_AUTH_SECRET',
    nested: { authorization: 'Bearer SYNTHETIC_BEARER_SECRET', identity_data: 'SYNTHETIC_ID_SECRET' },
    bytes: Buffer.from('SYNTHETIC_BUFFER_SECRET') } }
  const clean = sanitizeDiagnosticFields(packet)
  const encoded = JSON.stringify(clean)
  check(clean.params.tick === '42' && clean.params.input_data[1] === 'sprint' && !encoded.includes('SYNTHETIC'),
    'gameplay auth-input metadata survives while credential fields and binary contents are omitted')
  check(packet.params.access_token === 'SYNTHETIC_ACCESS_SECRET' && packet.params.input_data[1] === 'sprint',
    'redaction copies diagnostics without mutating forwarded protocol objects')
  const message = sanitizeDiagnosticFields({ error: 'Bearer secret-token and eyJhbGciOiJub25lIn0.eyJzdWIiOiJTRUNSRVQifQ.signature and access_token=secret-query' }).error
  check(!message.includes('secret-token') && !message.includes('eyJ') && !message.includes('secret-query'), 'common inline bearer/JWT/query secrets are redacted in diagnostic errors')
  const recursive = { entries: Array.from({ length: 1000 }, () => 'x'.repeat(10000)) }; recursive.self = recursive
  check(JSON.stringify(sanitizeDiagnosticFields(recursive)).length < 20000, 'recursive or large diagnostic data has a shared traversal/string budget')
  const stream = new FakeStream()
  const sink = createCaptureSink(stream)
  sink.write('serverbound', raw)
  check(loginReads === 0 && !stream.lines[0].includes('SYNTHETIC'), 'actual capture writer applies login redaction before serialization')
  sink.close()
}

async function flushMicrotasks () { for (let index = 0; index < 6; ++index) await Promise.resolve() }
function deferred () { let resolve, reject; const promise = new Promise((yes, no) => { resolve = yes; reject = no }); return { promise, resolve, reject } }
function fakeClock () {
  const timers = new Map(); let next = 0
  return { setTimer: callback => { timers.set(++next, callback); return next },
    clearTimer: id => timers.delete(id), timers,
    expire: () => { const callbacks = [...timers.values()]; timers.clear(); for (const callback of callbacks) callback() } }
}
async function testFileCreationAndPhysicalClose () {
  let errors = 0, created = 0
  const failedDirectory = openCaptureSink({ mkdirSync () { throw new Error('synthetic directory denial') },
    createWriteStream () { ++created } }, 'unused', { directory: 'fake-only', onError: () => { ++errors } })
  check((await failedDirectory.whenClosed()).failed && !failedDirectory.write('packet', {}) && errors === 1 && created === 0,
    'failed diagnostic directory creation disables only capture without attempting file open')
  const failedFile = openCaptureSink({ createWriteStream () { throw new Error('synthetic open failure') } },
    'unused', { onError: () => { ++errors } })
  check((await failedFile.whenClosed()).failed && errors === 2, 'synchronous file creation errors use the same contained failed sink')
  const malformedStream = new FakeStream()
  openCaptureSink({ createWriteStream: () => malformedStream }, 'unused', { maxRecordBytes: 0, onError: () => { ++errors } })
  check(malformedStream.destroyed && malformedStream.listenerCount('error') === 1 && errors === 3,
    'failed sink setup closes its already-created stream and handles late stream errors')
  const pending = new FakeStream({ holdDestroy: true })
  const sink = createCaptureSink(pending)
  let physicallyClosed = false
  const closed = sink.whenClosed().then(state => { physicallyClosed = true; return state })
  pending.emit('error', new Error('synthetic asynchronous disk failure'))
  await flushMicrotasks()
  check(!physicallyClosed && pending.destroyed, 'an I/O error requests destruction but does not claim descriptor closure before close event')
  pending.emit('close')
  check((await closed).failed && physicallyClosed, 'physical close settles observers with the preceding failure preserved')
}
async function testShutdown () {
  const clock = fakeClock(), relay = deferred()
  const stream = new FakeStream({ holdClose: true })
  const sink = createCaptureSink(stream)
  let relayCalls = 0, captureCalls = 0, resolved = false
  const coordinator = createShutdownCoordinator({ ...clock, stopRelay: () => { ++relayCalls; return relay.promise },
    closeCaptures: () => { ++captureCalls; sink.close(); return sink.whenClosed() } })
  const shutdown = coordinator.run()
  check(shutdown === coordinator.run() && coordinator.isClosing(), 'repeated signal requests share one shutdown operation')
  const signals = new EventEmitter(); let signalCalls = 0
  const unsubscribe = installShutdownSignals(signals, () => { ++signalCalls; coordinator.run() })
  signals.emit('SIGINT'); signals.emit('SIGINT'); signals.emit('SIGTERM')
  check(signalCalls === 3 && signals.listenerCount('SIGINT') === 1, 'repeated SIGINT and SIGTERM stay subscribed during the bounded flush')
  unsubscribe()
  check(signals.listenerCount('SIGINT') === 0 && signals.listenerCount('SIGTERM') === 0, 'injected shutdown signal subscriptions can be removed without touching the real process')
  shutdown.then(() => { resolved = true })
  await flushMicrotasks()
  check(relayCalls === 1 && captureCalls === 1 && stream.ended, 'relay stop and capture close each begin once')
  relay.resolve()
  stream.emit('finish')
  await flushMicrotasks()
  check(!resolved, 'a closed relay plus finished capture still waits for the actual capture close event')
  stream.emit('close')
  const result = await shutdown
  check(result.ok && result.relayClosed && result.capturesClosed && !result.timedOut && clock.timers.size === 0,
    'successful shutdown requires both closures and removes the deadline timer')

  const captureClock = fakeClock(), held = deferred()
  const captureTimeout = createShutdownCoordinator({ ...captureClock, timeoutMs: 5, stopRelay: () => {}, closeCaptures: () => held.promise })
  const timed = captureTimeout.run()
  await flushMicrotasks(); captureClock.expire()
  const timeoutResult = await timed
  check(!timeoutResult.ok && timeoutResult.timedOut && timeoutResult.relayClosed && !timeoutResult.capturesClosed,
    'hung capture flush reaches the shared deadline without a false success claim')
  held.reject(new Error('synthetic late capture failure'))
  await flushMicrotasks()
  check(timeoutResult.errors.length === 0 && timeoutResult.timedOut,
    'late completion/rejection is observed without mutating an already-reported timeout')

  const relayClock = fakeClock(), stuckRelay = deferred()
  const relayTimeout = createShutdownCoordinator({ ...relayClock, stopRelay: () => stuckRelay.promise, closeCaptures: () => {} })
  const relayPending = relayTimeout.run()
  await flushMicrotasks(); relayClock.expire()
  const relayResult = await relayPending
  check(relayResult.timedOut && !relayResult.relayClosed && relayResult.capturesClosed,
    'a hung relay cannot prevent the bounded capture/shutdown result')
  stuckRelay.resolve(); await flushMicrotasks()

  const failedClock = fakeClock(); let siblingClosed = false
  const failed = createShutdownCoordinator({ ...failedClock, stopRelay: () => { throw new Error('synthetic relay close failure') },
    closeCaptures: () => { siblingClosed = true } })
  const failedResult = await failed.run()
  check(!failedResult.ok && !failedResult.timedOut && siblingClosed && failedResult.capturesClosed &&
    failedResult.errors[0].operation === 'relay' && failedClock.timers.size === 0,
    'thrown relay errors do not skip sibling capture cleanup or masquerade as a clean exit')
}
async function testSubChunkIsolationAndOverrides () {
  class FakeVec3 { constructor (x, y, z) { Object.assign(this, { x, y, z }) } }
  const decoded = []
  class FakeColumn {
    constructor () { this.blocks = new Map() }
    networkDecodeNoCache () {}
    async networkDecodeSubChunkNoCache (cy, payload) {
      if (payload.corrupt) throw new Error('synthetic corrupt subchunk')
      decoded.push({ cy, id: payload.id })
    }
    getBlock () { return { name: 'minecraft:stone', boundingBox: 'block' } }
  }
  const world = new World({
    createRegistry: () => ({ version: { majorVersion: 'test' } }),
    createChunkColumn: () => FakeColumn,
    Vec3: FakeVec3
  })
  await world.loadLevelChunk({ x: 0, z: 0, sub_chunk_count: 1, payload: {} })
  world.setBlockOverride(1, 5, 1, 'minecraft:air')
  world.setBlockOverride(1, 20, 1, 'minecraft:air')
  world.setBlockOverride(1, 35, 1, 'minecraft:air')
  world.setBlockOverride(1, 52, 1, 'minecraft:air')
  const savedError = console.error
  const errors = []
  console.error = (...args) => errors.push(args)
  try {
    await world.loadSubChunk({
      origin: { x: 0, y: 0, z: 0 },
      entries: [
        { dx: 0, dy: 0, dz: 0, result: 'success', payload: { id: 'first' } },
        { dx: 0, dy: 1, dz: 0, result: 'success', payload: { corrupt: true } },
        { dx: 0, dy: 2, dz: 0, result: 'success', payload: { id: 'third' } }
      ]
    })
  } finally { console.error = savedError }
  check(decoded.length === 2 && decoded[0].id === 'first' && decoded[1].id === 'third' && errors.length === 1,
    'corrupt subchunk entry is isolated and remaining subchunks still decode')
  check(!world.blockOverrides.has('1,5,1') && !world.blockOverrides.has('1,35,1'),
    'loadSubChunk clears stale blockOverrides inside decoded subchunks')
  check(world.blockOverrides.has('1,20,1') && world.blockOverrides.has('1,52,1'),
    'loadSubChunk preserves blockOverrides in failed or untouched subchunks')

  for (const name of ['air', 'water', 'lava', 'torch', 'poppy', 'kelp', 'seagrass', 'oak_sign', 'grass', 'short_grass']) {
    world.setBlockOverride(1, 64, 1, `minecraft:${name}`)
    check(!world.isSolid(1, 64, 1), `non-solid block override ${name} must not be treated as solid`)
  }
  for (const name of ['stone', 'grass_block', 'dirt']) {
    world.setBlockOverride(2, 64, 2, `minecraft:${name}`)
    check(world.isSolid(2, 64, 2), `solid block override ${name} must remain solid`)
  }
  await world.loadSubChunk(null)
  await world.loadSubChunk({ origin: null, entries: [{ dx: 0, dy: 0, dz: 0 }] })
  await world.loadSubChunk({ origin: { x: NaN, y: 0, z: 0 }, entries: [{ dx: 0, dy: 0, dz: 0 }] })
  const cappedWorld = new World({
    createRegistry: () => ({ version: { majorVersion: 'test' } }),
    createChunkColumn: () => FakeColumn,
    Vec3: FakeVec3,
    maxBlockOverrides: 3
  })
  for (let i = 0; i < 6; ++i) cappedWorld.setBlockOverride(i, 64, 0, 'stone')
  check(cappedWorld.blockOverrides.size === 3 && !cappedWorld.blockOverrides.has('0,64,0') &&
    cappedWorld.blockOverrides.has('5,64,0'), 'blockOverrides evicts oldest entries at cap')
}

function testSafetyFailClosed () {
  check(inspectOutboundPacket('player_action', null).allowed === false, 'null params on player_action fails closed without throwing')
  check(inspectOutboundPacket('player_auth_input', null).allowed === true, 'null params on player_auth_input does not throw')
  check(inspectOutboundPacket('player_auth_input', { input_data: 0 }).allowed === true, 'zero numeric bitmask is allowed')
  check(inspectOutboundPacket('player_auth_input', { input_data: 0n }).allowed === true, 'zero BigInt bitmask is allowed')
  check(inspectOutboundPacket('player_auth_input', { input_data: 1 }).allowed === false, 'non-zero numeric bitmask fails closed')
  check(inspectOutboundPacket('player_auth_input', { input_data: 1n << 34n }).allowed === false, 'non-zero BigInt bitmask fails closed')
  check(inspectOutboundPacket('player_auth_input', { input_data: 'up' }).allowed === false, 'unexpected string input_data fails closed')
  check(inspectOutboundPacket('player_auth_input', { input_data: ['up', 'jumping'] }).allowed === true, 'safe array input_data remains allowed')
  check(inspectOutboundPacket('player_auth_input', {
    input_data: ['block_action'],
    block_action: [{ action: 'respawn', position: { x: 0, y: 0, z: 0 }, face: 0 }]
  }).allowed === true, 'strict numeric zero position and face 0 allowed for respawn block_action')
  for (const bad of [
    { position: { x: null, y: 0, z: 0 }, face: 0 },
    { position: { x: '', y: 0, z: 0 }, face: 0 },
    { position: { x: 0, y: false, z: 0 }, face: 0 },
    { position: { x: 0, y: 0, z: 0 }, face: null },
    { position: { x: 0, y: 0, z: 0 }, face: '0' }
  ]) {
    check(inspectOutboundPacket('player_auth_input', {
      input_data: ['block_action'],
      block_action: [{ action: 'respawn', ...bad }]
    }).allowed === false, 'non-numeric zero-coercing position/face values fail closed')
  }
}

function testProtocolCompat () {
  const makeVaruintPacket = ordinal => {
    const zigzag = (ordinal << 1) ^ (ordinal >> 31)
    return Buffer.from([0x24, 0x01, zigzag & 0x7f])
  }
  const shiftedSerializer = () => ({
    createPacketBuffer ({ params }) {
      if (params.action === 'respawn') return makeVaruintPacket(7)
      if (params.action === 'stop_sleeping') return makeVaruintPacket(6)
      throw new Error('unknown action')
    }
  })
  const compat2193 = resolveRespawnActionCompat({ version: '1.26.51', createSerializer: shiftedSerializer })
  check(compat2193.token === 'stop_sleeping' && compat2193.mapperShimActive === true && compat2193.expectedOrdinal === 6,
    'protocol 2193 / 1.26.51 activates ordinal-6 stop_sleeping shim when respawn maps to 7')
  const compatNewer = resolveRespawnActionCompat({ version: '1.26.60', createSerializer: shiftedSerializer })
  check(compatNewer.token === 'respawn' && compatNewer.mapperShimActive === false && compatNewer.expectedOrdinal === 7,
    'non-2193 versions do not activate the 1.26.51 ordinal-6 shim')
  let threwOnMissingSerializer = false
  try {
    resolveRespawnActionCompat({ version: '1.26.51' })
  } catch (error) {
    threwOnMissingSerializer = /protocol 2193/i.test(error.message) && /wire ordinal 7/i.test(error.message)
  }
  let hasBedrockSerializer = false
  try {
    require.resolve('bedrock-protocol/src/transforms/serializer')
    hasBedrockSerializer = true
  } catch {}
  check(hasBedrockSerializer || threwOnMissingSerializer,
    'protocol 2193 / 1.26.51 throws a clear error when bedrock-protocol serializer cannot be loaded')
}

function testSafetyDisabledReinstall () {
  const queued = []
  const fakeClient = {
    queue (name, params) { queued.push({ name, params }); return true },
    write (name, params) { queued.push({ name, params }); return true }
  }
  installNonDestructiveGuard(fakeClient, { enabled: false })
  check(fakeClient.__nonDestructiveGuardInstalled === undefined, 'disabled safety guard does not define __nonDestructiveGuardInstalled')
  check(fakeClient.queue('player_action', { action: 'start_break' }) === true && queued.length === 1, 'disabled safety guard leaves outbound methods unguarded')

  installNonDestructiveGuard(fakeClient, { enabled: true, logBlocked: false })
  check(fakeClient.__nonDestructiveGuardInstalled === true, 'subsequent enabled safety guard installs cleanly after disabled call')
  check(fakeClient.queue('player_action', { action: 'start_break' }) === false && queued.length === 1, 're-installed enabled safety guard blocks destructive packets')
  check(fakeClient.__nonDestructiveGuardStats.blocked === 1, 're-installed safety guard records blocked packet stats')
}

async function testWorldFalsyBlockOverrideDeletion () {
  class FakeVec3 { constructor (x, y, z) { Object.assign(this, { x, y, z }) } }
  class FakeColumn {
    async networkDecodeNoCache () {}
    getBlock () { return { name: 'minecraft:stone' } }
  }
  const world = new World({
    createRegistry: () => ({ version: { majorVersion: 'test' } }),
    createChunkColumn: () => FakeColumn,
    Vec3: FakeVec3
  })
  await world.loadLevelChunk({ x: 0, z: 0, sub_chunk_count: 1, payload: {} })
  world.setBlockOverride(1, 64, 2, 'minecraft:oak_planks')
  check(world.blockOverrides.has('1,64,2') && world.blockAt(1, 64, 2) === 'oak_planks', 'valid block override is stored and returned')
  for (const falsyName of [null, undefined, '', 'minecraft:']) {
    world.setBlockOverride(1, 64, 2, 'minecraft:oak_planks')
    world.setBlockOverride(1, 64, 2, falsyName)
    check(!world.blockOverrides.has('1,64,2') && world.blockAt(1, 64, 2) === 'stone',
      `falsy normalized override (${JSON.stringify(falsyName)}) deletes key and falls back to chunk block`)
  }
}

function testBotAuditRegressions () {
  const botSrc = fs.readFileSync(path.join(__dirname, 'bot.js'), 'utf8').replace(/\r\n/g, '\n')
  check(botSrc.includes('if (!lifecycle.dead) {\n      startRuntimeTimers()\n    }'),
    'spawn handler only starts runtime timers when !lifecycle.dead')
  check(botSrc.includes('clearRuntimeTimers({ preserveRespawnTimers: true })'),
    'startRuntimeTimers preserves respawnTimers')
  check(botSrc.includes('const disconnectFallbackTimers = new Set()') &&
    botSrc.includes('disconnectFallbackTimers.add(fallbackTimer)'),
    'forceDisconnectWithFallback tracks fallback timer independently of timers')
  check(botSrc.includes('if (runtimeId === null || id === undefined || String(id) !== String(runtimeId)) return'),
    'set_entity_motion guard fails closed when runtimeId or id is missing/mismatched')
  check(botSrc.includes('const thisWorld = world') &&
    botSrc.includes('await thisWorld.loadLevelChunk(packet)\n      if (client !== thisClient) return') &&
    botSrc.includes('await thisWorld.loadSubChunk(packet)\n      if (client !== thisClient) return'),
    'level_chunk and subchunk capture thisWorld and re-check client === thisClient after await')
  check(botSrc.includes('if (!postRespawnSync.active) {\n      if (!postRespawnRearm.active) return'),
    'sendMovement falls through to postRespawnRearm on the same tick when sync activates rearm')
  check(
    botSrc.includes("sendRespawnClientReady('pre-action-fallback', { allowWhenReady: true })\n    if (!lifecycle.respawnClientReadySent) return"),
    'sendRespawnPlayerAction returns early if pre-action fallback fails to send ClientReadyToSpawn'
  )
  check(
    botSrc.includes("if (typeof candidate === 'number' || (typeof candidate === 'string' && candidate.trim() !== ''))"),
    'decodeClientInputLocks guards Number(candidate) against null/boolean/empty-string coercion'
  )
  const lockFnMatch = botSrc.match(/function decodeClientInputLocks[\s\S]*?\n\}/)
  check(Boolean(lockFnMatch), 'decodeClientInputLocks definition found in bot.js')
  const decodeLocks = new Function(`${lockFnMatch[0]}; return decodeClientInputLocks`)()
  check(decodeLocks({ locks: null }).raw === null, 'decodeClientInputLocks does not coerce null to 0')
  check(decodeLocks({ locks: false }).raw === false, 'decodeClientInputLocks does not coerce false to 0')
  check(decodeLocks({ locks: '' }).raw === '', 'decodeClientInputLocks does not coerce empty string to 0')
  check(decodeLocks({ locks: '   ' }).raw === '   ', 'decodeClientInputLocks does not coerce whitespace string to 0')
  check(decodeLocks({ locks: 0x02 }).move === true && decodeLocks({ locks: '2' }).move === true,
    'decodeClientInputLocks decodes numeric and numeric-string bitmasks')

  // H4: finishRespawn starts runtime timers for dead-join respawn recovery
  const finishRespawnMatch = botSrc.match(/function finishRespawn[\s\S]*?\n\}/)
  check(Boolean(finishRespawnMatch) && finishRespawnMatch[0].includes('startRuntimeTimers()'),
    'finishRespawn calls startRuntimeTimers() so dead-join respawn starts movement intervals')

  // M5: same packet that calls finishRespawn skips notePostRespawnFeedback / notePostRespawnRearmFeedback
  check(
    botSrc.includes("if (!finalizedNow) {\n        notePostRespawnFeedback(pos, `MovePlayer/${packet.mode || 'normal'}`)") &&
    botSrc.includes("if (!finalizedNow) {\n        notePostRespawnFeedback(pos, 'CorrectPlayerMovePrediction')"),
    'MovePlayer and CorrectPlayerMovePrediction skip post-respawn feedback on the finalizing packet'
  )

  // M6: kick and error fallback timers use disconnectFallbackTimers instead of timers
  check(
    botSrc.includes('function setDisconnectFallbackTimeout') &&
    botSrc.includes("console.error('👢 Bot di-kick:', reason)\n    setDisconnectFallbackTimeout(() => {") &&
    botSrc.includes('errorFallbackTimer = setDisconnectFallbackTimeout(() => {'),
    'kick and error disconnect fallback timers are tracked in disconnectFallbackTimers'
  )

  // M7: update_attributes (minecraft:health) and move_entity_delta listeners exist
  check(
    botSrc.includes("thisClient.on('update_attributes'") &&
    botSrc.includes("attr.name === 'minecraft:health'") &&
    botSrc.includes("thisClient.on('move_entity_delta'"),
    'update_attributes (minecraft:health) and move_entity_delta listeners are wired'
  )

  // M8: World receives registryVersion, update_block is wired, and blockOverridesByChunk stays synced
  check(
    botSrc.includes("world = new World({ registryVersion: `bedrock_${server.version || '1.26.51'}` })") &&
    botSrc.includes("thisClient.on('update_block'"),
    'bot.js passes registryVersion into World and wires update_block overrides'
  )
  let seenRegistryVersion = null
  const indexedWorld = new World({
    registryVersion: 'bedrock_1.26.99',
    createRegistry: (ver) => { seenRegistryVersion = ver; return { version: { majorVersion: '1.26' }, blocksByName: {} } },
    createChunkColumn: () => class DummyCol { async networkDecodeNoCache () {} async networkDecodeSubChunkNoCache () {} getBlock () { return null } },
    Vec3: class DummyVec3 { constructor (x, y, z) { this.x = x; this.y = y; this.z = z } },
    maxBlockOverrides: 3
  })
  check(seenRegistryVersion === 'bedrock_1.26.99', 'World passes dependencies.registryVersion to createRegistry')
  indexedWorld.setBlockOverride(1, 64, 1, 'stone')
  indexedWorld.setBlockOverride(2, 64, 2, 'dirt')
  indexedWorld.setBlockOverride(32, 64, 32, 'sand')
  check(indexedWorld.blockOverridesByChunk.get('0,0')?.size === 2 && indexedWorld.blockOverridesByChunk.get('2,2')?.size === 1,
    'blockOverridesByChunk indexes overrides by chunk key')
  indexedWorld.setBlockOverride(48, 64, 48, 'gravel')
  check(indexedWorld.blockOverrides.size === 3 && !indexedWorld.blockOverridesByChunk.get('0,0')?.has('1,64,1') &&
    indexedWorld.blockOverridesByChunk.get('3,3')?.has('48,64,48'),
    'blockOverridesByChunk stays synchronized on LRU eviction')
  indexedWorld.clearFarChunks({ x: 0, y: 64, z: 0 }, 1)
  check(indexedWorld.blockOverrides.size === 1 && indexedWorld.blockOverridesByChunk.size === 1 &&
    indexedWorld.blockOverridesByChunk.has('0,0'),
    'clearFarChunks removes distant chunk overrides via blockOverridesByChunk index')

  // L20: rearmDeadline bounds oscillating input locks
  check(
    botSrc.includes('postRespawnRearm.rearmDeadline = now + Math.max(15000, Number(survival.postRespawnRearmDeadlineMs) || 45000)') &&
    botSrc.includes('if (postRespawnRearm.rearmDeadline && now >= postRespawnRearm.rearmDeadline)'),
    'postRespawnRearm enforces overall 45s rearmDeadline'
  )

  // L21: respawn-lifecycle-diag-preload.js does not redundantly sanitize before capture.write
  const preloadSrc = fs.readFileSync(path.join(__dirname, 'respawn-lifecycle-diag-preload.js'), 'utf8')
  check(!preloadSrc.includes('...sanitizeDiagnosticFields(data)'),
    'respawn-lifecycle-diag-preload.js avoids redundant sanitizeDiagnosticFields(data) before capture.write')
}

async function testSubChunkRequestModeAndEvictionRace () {
  class SlowColumn {
    constructor () { this.subchunks = new Map() }
    async networkDecodeNoCache (payload) {
      if (payload && payload.wait) await payload.wait
      this.decoded = true
    }
    async networkDecodeSubChunkNoCache (cy, payload) {
      this.subchunks.set(cy, payload)
    }
    getBlock () { return { name: 'minecraft:stone' } }
  }
  const world = new World({
    createRegistry: () => ({ version: { majorVersion: 'test' } }),
    createChunkColumn: () => SlowColumn,
    Vec3: class { constructor (x, y, z) { this.x = x; this.y = y; this.z = z } }
  })

  // Negative sub_chunk_count initializes column so loadSubChunk() populates it
  const loaded = await world.loadLevelChunk({ x: 0, z: 0, sub_chunk_count: -2, payload: Buffer.alloc(0) })
  check(loaded && world.columns.has('0,0'), 'negative sub_chunk_count (-2) stores column in world.columns')
  await world.loadSubChunk({
    origin: { x: 0, y: 0, z: 0 },
    entries: [{ dx: 0, dy: 4, dz: 0, result: 'success', payload: 'sub4' }]
  })
  check(world.columns.get('0,0').subchunks.get(4) === 'sub4', 'loadSubChunk populates column created by negative sub_chunk_count')

  // In-flight decode for a far chunk cannot re-insert after clearFarChunks()
  let releaseDecode
  const wait = new Promise(resolve => { releaseDecode = resolve })
  const pending = world.loadLevelChunk({ x: 20, z: 20, sub_chunk_count: 1, payload: { wait } })
  world.clearFarChunks({ x: 0, y: 64, z: 0 }, 8)
  releaseDecode()
  const ok = await pending
  check(!ok && !world.columns.has('20,20'), 'clearFarChunks eviction generation prevents in-flight decode from re-inserting evicted chunk')
}

async function main () {
  await testTransactionalChunk()
  await testSubChunkRequestModeAndEvictionRace()
  await testSubChunkIsolationAndOverrides()
  testSafetyFailClosed()
  testSafetyDisabledReinstall()
  await testWorldFalsyBlockOverrideDeletion()
  testBotAuditRegressions()
  testProtocolCompat()
  testCaptureLifecycle()
  testRedaction()
  await testFileCreationAndPhysicalClose()
  await testShutdown()
  console.log(`${checks} offline world/capture/shutdown checks passed; no bot, relay, auth, data files or network operations`)
}
main().catch(error => { console.error(error); process.exitCode = 1 })
