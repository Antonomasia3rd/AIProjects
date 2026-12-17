const REGISTRY_VERSION = 'bedrock_1.26.51'

function normalizeBlockName (name) {
  if (!name) return name
  return String(name).replace(/^minecraft:/, '')
}

const NON_SOLID_BLOCK_NAMES = new Set([
  'air', 'cave_air', 'void_air',
  'water', 'flowing_water', 'lava', 'flowing_lava',
  'torch', 'soul_torch', 'redstone_torch', 'unlit_redstone_torch', 'underwater_torch',
  'dandelion', 'poppy', 'blue_orchid', 'allium', 'azure_bluet', 'oxeye_daisy',
  'cornflower', 'lily_of_the_valley', 'wither_rose', 'torchflower', 'pitcher_plant',
  'pink_petals', 'wildflowers', 'leaf_litter', 'yellow_flower', 'red_flower',
  'double_plant', 'sunflower', 'lilac', 'rose_bush', 'peony',
  'grass', 'short_grass', 'tall_grass', 'tallgrass', 'fern', 'large_fern',
  'deadbush', 'dead_bush', 'bush', 'firefly_bush', 'sweet_berry_bush',
  'hanging_roots', 'spore_blossom', 'crimson_roots', 'warped_roots', 'nether_sprouts',
  'crimson_fungus', 'warped_fungus', 'brown_mushroom', 'red_mushroom',
  'sugar_cane', 'reeds', 'wheat', 'carrots', 'potatoes', 'beetroot',
  'melon_stem', 'pumpkin_stem', 'nether_wart',
  'vine', 'glow_lichen', 'weeping_vines', 'twisting_vines',
  'cave_vines', 'cave_vines_body_with_berries', 'cave_vines_head_with_berries',
  'kelp', 'seagrass', 'sea_pickle',
  'fire', 'soul_fire', 'lever', 'redstone_wire', 'trip_wire', 'tripwire', 'tripwire_hook',
  'cobweb', 'web', 'string', 'rail', 'golden_rail', 'detector_rail', 'activator_rail',
  'ladder', 'scaffolding', 'structure_void', 'light_block',
  'standing_sign', 'wall_sign'
])

const NON_SOLID_BLOCK_SUFFIXES = [
  '_torch', '_tulip', '_sapling', '_sign', '_hanging_sign', '_wall_sign',
  '_button', '_pressure_plate', '_banner', '_coral', '_coral_fan', '_rail'
]

class World {
  constructor (dependencies = {}) {
    // Defaults remain the installed engine. Injection allows cache/decode
    // fixtures to avoid loading the bot, protocol, registry or auth runtime.
    const createRegistry = dependencies.createRegistry || require('prismarine-registry')
    const createChunkColumn = dependencies.createChunkColumn || require('prismarine-chunk')
    this.Vec3 = dependencies.Vec3 || require('vec3')
    const registryVersion = dependencies.registryVersion || REGISTRY_VERSION
    const registry = createRegistry(registryVersion)
    this.registry = registry

    // prismarine-chunk 1.41 belum punya decoder khusus 1.26.
    // Decoder 1.21 masih dipakai sebagai compatibility layer untuk chunk modern.
    const chunkRegistry = Object.create(registry)
    if (chunkRegistry.version) {
      chunkRegistry.version = { ...chunkRegistry.version, majorVersion: '1.21' }
    }

    this.ChunkColumn = createChunkColumn(chunkRegistry)
    this.columns = new Map()
    this.blockOverrides = new Map()
    this.blockOverridesByChunk = new Map()
    this.chunkQueues = new Map()
    this.evictionGeneration = 0
    this.lastClearBounds = null
    this.maxBlockOverrides =
      Number.isInteger(dependencies.maxBlockOverrides) && dependencies.maxBlockOverrides > 0
        ? dependencies.maxBlockOverrides
        : 10000
  }

  get loadedChunks () {
    return this.columns.size
  }

  chunkKey (x, z) { return `${x},${z}` }
  blockKey (x, y, z) { return `${x},${y},${z}` }

  _chunkKeyForBlockKey (blockKey) {
    const parts = blockKey.split(',')
    return this.chunkKey(Math.floor(Number(parts[0]) / 16), Math.floor(Number(parts[2]) / 16))
  }

  _indexBlockOverride (chunkKey, blockKey) {
    let bucket = this.blockOverridesByChunk.get(chunkKey)
    if (!bucket) {
      bucket = new Set()
      this.blockOverridesByChunk.set(chunkKey, bucket)
    }
    bucket.add(blockKey)
  }

  _unindexBlockOverride (blockKey) {
    const chunkKey = this._chunkKeyForBlockKey(blockKey)
    const bucket = this.blockOverridesByChunk.get(chunkKey)
    if (!bucket) return
    bucket.delete(blockKey)
    if (bucket.size === 0) {
      this.blockOverridesByChunk.delete(chunkKey)
    }
  }

  _enqueueChunkTask (key, task) {
    const prev = this.chunkQueues.get(key) || Promise.resolve()
    const next = prev.then(() => task(), () => task())
    const cleanup = next.finally(() => {
      if (this.chunkQueues.get(key) === cleanup) {
        this.chunkQueues.delete(key)
      }
    })
    this.chunkQueues.set(key, cleanup)
    return next
  }

  _wasEvictedSince (cx, cz, startGen) {
    if (this.evictionGeneration === startGen || !this.lastClearBounds) return false
    const { bx, bz, radius } = this.lastClearBounds
    return Math.max(Math.abs(cx - bx), Math.abs(cz - bz)) > radius
  }

  loadLevelChunk (packet) {
    if (!packet || typeof packet !== 'object') return Promise.resolve(false)
    const cx = packet.x
    const cz = packet.z
    if (!Number.isFinite(cx) || !Number.isFinite(cz)) return Promise.resolve(false)
    if (!Number.isFinite(packet.sub_chunk_count)) return Promise.resolve(false)
    const key = this.chunkKey(cx, cz)
    const startGen = this.evictionGeneration
    return this._enqueueChunkTask(key, async () => {
      try {
        const column = new this.ChunkColumn({ x: cx, z: cz })
        if (packet.sub_chunk_count >= 0) {
          await column.networkDecodeNoCache(packet.payload, packet.sub_chunk_count)
        } else if (
          Buffer.isBuffer(packet.payload) &&
          packet.payload.length > 0 &&
          typeof column.networkDecodeNoCache === 'function'
        ) {
          try {
            await column.networkDecodeNoCache(packet.payload, 0)
          } catch {
            // Subchunk-request mode (sub_chunk_count < 0): keep initialized column
            // so subsequent loadSubChunk() packets populate it cleanly.
          }
        }
        if (this._wasEvictedSince(cx, cz, startGen)) {
          return false
        }
        // A failed replacement must not discard an already decoded column.
        this.columns.set(key, column)
        const chunkOverrides = this.blockOverridesByChunk.get(key)
        if (chunkOverrides) {
          for (const overrideKey of chunkOverrides) {
            this.blockOverrides.delete(overrideKey)
          }
          this.blockOverridesByChunk.delete(key)
        }
        return true
      } catch (err) {
        console.error(`❌ Gagal decode chunk ${packet?.x},${packet?.z}:`, err?.message || err)
        return false
      }
    })
  }

  loadSubChunk (packet) {
    if (!packet || typeof packet !== 'object' || !packet.origin) return Promise.resolve()
    if (!Number.isFinite(packet.origin.x) || !Number.isFinite(packet.origin.y) || !Number.isFinite(packet.origin.z)) return Promise.resolve()
    const tasks = []
    for (const entry of Array.isArray(packet.entries) ? packet.entries : []) {
      if (!entry || typeof entry !== 'object') continue
      if (entry.result && entry.result !== 'success') continue
      if (!Number.isFinite(entry.dx) || !Number.isFinite(entry.dy) || !Number.isFinite(entry.dz)) continue

      const cx = packet.origin.x + entry.dx
      const cz = packet.origin.z + entry.dz
      const cy = packet.origin.y + entry.dy
      const key = this.chunkKey(cx, cz)
      tasks.push(this._enqueueChunkTask(key, async () => {
        try {
          const column = this.columns.get(key)
          if (!column) return

          await column.networkDecodeSubChunkNoCache(cy, entry.payload)
          const chunkOverrides = this.blockOverridesByChunk.get(key)
          if (chunkOverrides) {
            for (const overrideKey of [...chunkOverrides]) {
              const y = Number(overrideKey.split(',')[1])
              if (Math.floor(y / 16) === cy) {
                this.blockOverrides.delete(overrideKey)
                chunkOverrides.delete(overrideKey)
              }
            }
            if (chunkOverrides.size === 0) {
              this.blockOverridesByChunk.delete(key)
            }
          }
        } catch (err) {
          console.error('❌ Gagal decode subchunk:', err?.message || err)
        }
      }))
    }
    return Promise.all(tasks).then(() => undefined)
  }

  _rawBlockAt (x, y, z) {
    x = Math.floor(x)
    y = Math.floor(y)
    z = Math.floor(z)

    const cx = Math.floor(x / 16)
    const cz = Math.floor(z / 16)
    const column = this.columns.get(this.chunkKey(cx, cz))
    if (!column) return null

    try {
      const localX = ((x % 16) + 16) % 16
      const localZ = ((z % 16) + 16) % 16
      return column.getBlock(new this.Vec3(localX, y, localZ)) || null
    } catch {
      return null
    }
  }

  blockAt (x, y, z) {
    x = Math.floor(x)
    y = Math.floor(y)
    z = Math.floor(z)

    const overrideName = normalizeBlockName(this.blockOverrides.get(this.blockKey(x, y, z)))
    if (overrideName) return overrideName

    const block = this._rawBlockAt(x, y, z)
    return normalizeBlockName(block?.name || null)
  }

  blockInfoAt (x, y, z) {
    x = Math.floor(x)
    y = Math.floor(y)
    z = Math.floor(z)

    const name = normalizeBlockName(this.blockOverrides.get(this.blockKey(x, y, z)))
    if (name) {
      const regBlock = this.registry?.blocksByName?.[name]
      const boundingBox = this.isNonSolidName(name)
        ? 'empty'
        : (regBlock?.boundingBox ?? null)
      return { name, superimposed: null, waterlogged: this.isWaterName(name), boundingBox }
    }

    const block = this._rawBlockAt(x, y, z)
    if (!block) return null

    return {
      name: normalizeBlockName(block.name),
      superimposed: normalizeBlockName(block.superimposed?.name || null),
      waterlogged: Boolean(block.computedStates?.waterlogged),
      boundingBox: block.boundingBox,
      shapes: Array.isArray(block.shapes) ? block.shapes.length : null
    }
  }

  isUnknown (x, y, z) { return this.blockAt(x, y, z) === null }

  isAirName (name) {
    name = normalizeBlockName(name)
    return name === 'air' || name === 'cave_air' || name === 'void_air'
  }

  isLiquidName (name) {
    name = normalizeBlockName(name)
    return name === 'water' || name === 'flowing_water' || name === 'lava' || name === 'flowing_lava'
  }

  isWaterName (name) {
    name = normalizeBlockName(name)
    return name === 'water' || name === 'flowing_water'
  }

  isNonSolidName (name) {
    name = normalizeBlockName(name)
    if (!name) return false
    if (NON_SOLID_BLOCK_NAMES.has(name)) return true
    return NON_SOLID_BLOCK_SUFFIXES.some(suffix => name.endsWith(suffix))
  }

  isAir (x, y, z) {
    const block = this.blockAt(x, y, z)
    return block !== null && this.isAirName(block)
  }

  isWater (x, y, z) {
    const info = this.blockInfoAt(x, y, z)
    if (!info) return false
    return this.isWaterName(info.name) || this.isWaterName(info.superimposed) || info.waterlogged
  }

  isSolid (x, y, z) {
    const info = this.blockInfoAt(x, y, z)
    if (!info) return false
    if (this.isAirName(info.name) || this.isLiquidName(info.name)) return false
    if (this.isNonSolidName(info.name)) return false

    // Bedrock chunks can have a solid/plant primary layer plus water in a
    // superimposed layer. Use the actual collision description instead of
    // assuming every non-air block is a full cube (kelp/seagrass are not).
    if (info.boundingBox === 'empty') return false
    if (info.shapes === 0) return false
    return true
  }

  setBlockOverride (x, y, z, name) {
    if (!Number.isFinite(x) || !Number.isFinite(y) || !Number.isFinite(z)) return
    const fx = Math.floor(x)
    const fy = Math.floor(y)
    const fz = Math.floor(z)
    const key = this.blockKey(fx, fy, fz)
    const chunkKey = this.chunkKey(Math.floor(fx / 16), Math.floor(fz / 16))
    if (this.blockOverrides.has(key)) {
      this.blockOverrides.delete(key)
      this._unindexBlockOverride(key)
    }
    const normalized = normalizeBlockName(name)
    if (!normalized) return
    this.blockOverrides.set(key, normalized)
    this._indexBlockOverride(chunkKey, key)
    while (this.blockOverrides.size > this.maxBlockOverrides) {
      const oldestKey = this.blockOverrides.keys().next().value
      this.blockOverrides.delete(oldestKey)
      this._unindexBlockOverride(oldestKey)
    }
  }

  clearFarChunks (botPos, radius = 8) {
    if (!botPos) return
    const bx = Math.floor(botPos.x / 16)
    const bz = Math.floor(botPos.z / 16)
    this.evictionGeneration += 1
    this.lastClearBounds = { bx, bz, radius }

    for (const key of this.columns.keys()) {
      const [cx, cz] = key.split(',').map(Number)
      if (Math.max(Math.abs(cx - bx), Math.abs(cz - bz)) > radius) {
        this.columns.delete(key)
      }
    }
    for (const [chunkKey, chunkOverrides] of this.blockOverridesByChunk.entries()) {
      const [cx, cz] = chunkKey.split(',').map(Number)
      if (Math.max(Math.abs(cx - bx), Math.abs(cz - bz)) > radius) {
        for (const overrideKey of chunkOverrides) {
          this.blockOverrides.delete(overrideKey)
        }
        this.blockOverridesByChunk.delete(chunkKey)
      }
    }
    for (const key of this.chunkQueues.keys()) {
      const [cx, cz] = key.split(',').map(Number)
      if (Math.max(Math.abs(cx - bx), Math.abs(cz - bz)) > radius) {
        this.chunkQueues.delete(key)
      }
    }
  }

  stats () {
    return { chunks: this.columns.size, blocks: this.blockOverrides.size }
  }
}

module.exports = World
module.exports.normalizeBlockName = normalizeBlockName
