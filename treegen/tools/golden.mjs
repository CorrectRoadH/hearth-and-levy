// Writes what the JavaScript version grows, for tests/test_treegen.cpp to compare with.
//
//   npm install                                      once, in this folder
//   node tools/golden.mjs "Common Poppy" "Sea Holly"     some species, seen from close by
//   node tools/golden.mjs kind:fern:20                   the first 20 species of a kind: tree, shrub, flower, fern, crop,
//                                                        grass, nature or rock
//   node tools/golden.mjs kind:fern:20:balanced          the same seen from afar, as card-<name>
//   node tools/golden.mjs maps:tree:40 maps:tree:40:balanced     only the pictures of trees or shrubs, 128 texels wide, as
//                                                        maps-<name> or far-<name>
//   node tools/golden.mjs shape:tree:40 shape:tree:40:balanced   only their shape, as shape-<name> or farshape-<name>.
//                                                        Of large ones not all corners
//   node tools/golden.mjs mixed:tree:200                 the shapes of trees or shrubs with settings at random
//   node tools/golden.mjs list:plants.json               recipes of somebody else: [["oak", "plant", { "species":
//                                                        "English Oak", "height": 13 }], ["lawn", "turf", { "preset":
//                                                        "lawn" }], ["mud", "soil", { "preset": "dirt", "soil": "mud" }]]
//
// The files land in tests/golden, or in the folder that GOLDEN names. Those that exist already are kept. Pictures are
// 256 texels wide.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'
import { TREEGEN } from './treegen.mjs'

const { createGrassTile, createTree, generateGroundMaps, generateMaps, groundSettings, presets, rules } = await import(TREEGEN + 'index.js')
const { plantKind, plantVariants } = await import(TREEGEN + 'plants/catalog.js')
const { props } = await import(TREEGEN + 'nature/catalog.js')
const { rockPresets } = await import(TREEGEN + 'rocks/catalog.js')
const { grow } = await import(TREEGEN + 'grow.js')
const { integers } = await import(TREEGEN + 'designer.js')
const { limits, options, plantLimits, random } = await import(TREEGEN + 'rules.js')
const OUT = process.env.GOLDEN ? `${process.env.GOLDEN}/` : fileURLToPath(new URL('../tests/golden/', import.meta.url))
mkdirSync(OUT, { recursive: true })

class Output {
  chunks = []
  bytes(data) {
    this.chunks.push(Buffer.from(data.buffer, data.byteOffset, data.byteLength))
  }
  words(...values) {
    this.bytes(Uint32Array.from(values))
  }
  text(value) {
    const letters = Buffer.from(value)
    this.words(letters.length)
    this.chunks.push(letters, Buffer.alloc((4 - (letters.length % 4)) % 4))
  }
  save(name) {
    writeFileSync(`${OUT}${name}.bin`, Buffer.concat(this.chunks))
  }
}

function image(file, texture) {
  if (!texture) return file.words(0, 0)
  const levels = [texture.image.data, ...texture.mipmaps.slice(1).map((mip) => mip.data)]
  file.words(texture.image.width, levels.length)
  for (const level of levels) file.bytes(level)
}

function mesh(file, geometry) {
  const { position, normal, uv, color } = geometry.attributes
  file.words(position.count, geometry.index.count)
  for (const { array } of [position, normal, color, uv]) file.bytes(Float32Array.from(array))
  file.bytes(Uint32Array.from(geometry.index.array))
}

const settingsOf = (recipe) => Object.entries(recipe).map(([key, value]) => `${key}=${typeof value === 'number' ? value : "'" + value}`).join('\n')

function plant(name, recipe) {
  const whole = { detail: 'closeup', resolution: 256, barkResolution: 256, ...recipe }
  const file = new Output()
  file.text('plant')
  file.text(settingsOf(whole))
  const tree = createTree(whole)
  const meshes = tree.children.filter((child) => child.geometry.index.count)
  file.words(meshes.length)
  for (const child of meshes) {
    file.words(child.name === 'leaf' && tree.parameters.asset !== 'nature' ? 1 : 0)
    mesh(file, child.geometry)
    const { albedo, normal, orm } = tree.maps[child.name]
    for (const map of [albedo, normal, orm]) image(file, map)
  }
  file.save(name)
  tree.dispose()
}

// Every so manieth corner and triangle, so that the shapes of all trees fit on a disk.
function shape(name, recipe) {
  const { wood, foliage } = grow(recipe)
  const file = new Output()
  file.text('shape')
  file.text(settingsOf({ ...recipe, resolution: 0 }))
  for (const geometry of [wood, foliage]) {
    const { position, normal, uv, color } = geometry.attributes
    const index = geometry.index?.array ?? []
    const step = index.length ? 2 * Math.floor(position.count / 8000) + 1 : 1
    const corners = index.length ? position.count : 0
    const count = Math.ceil(corners / step), faces = Math.ceil(index.length / 3 / step)
    file.words(corners, index.length, step)
    for (const { array, itemSize } of [position, normal, color, uv])
      file.bytes(Float32Array.from({ length: count * itemSize }, (_, i) => array[Math.floor(i / itemSize) * step * itemSize + (i % itemSize)]))
    file.bytes(Uint32Array.from({ length: faces * 3 }, (_, i) => index[Math.floor(i / 3) * step * 3 + (i % 3)]))
  }
  file.save(name)
}

// A recipe that nobody would think of. The same number always gives the same one.
function mixture(names, number) {
  const rand = random(number * 7919 + 17)
  const pick = (list) => list[Math.floor(rand() * list.length)]
  const species = pick(names)
  const usual = rules({ species })
  const recipe = { species, seed: Math.floor(rand() * 9999), detail: rand() < 0.5 ? 'closeup' : 'balanced' }
  const words = ['habit', 'barkType', 'leafForm', 'margin', 'venation', 'arrangement', 'terminalLeaf', 'organ', 'leafSource', 'barkSource', 'shape']
  if (usual.variant) recipe.variant = pick(plantVariants.shrub)
  if (rand() < 0.5) recipe.habit = pick(options.habit)
  for (let i = 0; i < 2; i++) if (rand() < 0.4) (([key]) => (recipe[key] = pick(options[key])))([pick(words)])
  const numbers = Object.keys(limits).filter((key) => key in usual && !/resolution|seed|curveRes|ringRes/i.test(key))
  for (let i = 0; i < 6; i++) {
    const key = pick(numbers)
    const [low, high] = plantLimits(species, key)
    // Mostly not far from what is usual, or a tree gets millions of leaves.
    const value = typeof usual[key] === 'number' && rand() < 0.8 ? usual[key] * (0.6 + 0.8 * rand()) : low + (high - low) * rand() ** 3
    recipe[key] = Math.min(high, Math.max(low, integers.has(key) ? Math.round(value) : value))
  }
  if (rand() < 0.2) recipe.curveRes = 0.5 + rand()
  if (rand() < 0.2) recipe.ringRes = 0.5 + rand()
  // Whoever borrows leaves or bark does so before changing them.
  const { leafSource, barkSource, ...others } = recipe
  return { species, ...(barkSource && { barkSource }), ...(leafSource && { leafSource }), ...others }
}

function pictures(name, recipe) {
  const whole = { resolution: 128, ...recipe }
  const file = new Output()
  file.text('maps')
  file.text(settingsOf(whole))
  for (const kind of ['bark', 'leaf']) {
    const { albedo, normal, orm } = generateMaps(whole, kind)
    for (const map of [albedo, normal, orm]) image(file, map)
  }
  file.save(name)
}

function grass(name, recipe) {
  const whole = { quality: 'high', size: 3, ...recipe }
  const file = new Output()
  file.text('grass')
  file.text(settingsOf(whole))
  mesh(file, createGrassTile(whole, 64).children.find((child) => child.name === 'Grass').geometry)
  file.save(name)
}

function soil(name, recipe) {
  const file = new Output()
  file.text('ground')
  file.text(settingsOf(recipe))
  const maps = generateGroundMaps(groundSettings(recipe), 256)
  for (const map of [maps.albedo, maps.normal, maps.orm]) image(file, map)
  file.save(name)
}

const jobs = []
for (const word of process.argv.slice(2)) {
  if (word.startsWith('list:')) {
    const writers = { plant, turf: grass, soil }
    for (const [name, kind, recipe] of JSON.parse(readFileSync(word.slice(5), 'utf8'))) jobs.push([name, () => writers[kind](name, recipe)])
  } else if (/^(kind|maps|shape|mixed):/.test(word)) {
    const [what, kind, count = 10, detail = 'closeup'] = word.split(':')
    const kindOf = (name) => (rockPresets[name] ? 'rock' : props[name] || presets[name]?.asset ? 'nature' : (plantKind[name] ?? 'tree'))
    const names = [...Object.keys(presets), ...Object.keys(props), ...Object.keys(rockPresets)].filter((name) => kindOf(name) === kind)
    const prefix = what === 'kind' ? (detail === 'closeup' ? '' : 'card-') : (detail === 'closeup' ? '' : 'far') + (what === 'shape' ? 'shape-' : detail === 'closeup' ? 'maps-' : '-')
    const run = { kind: plant, maps: pictures, shape }[what]
    if (what === 'mixed') for (let i = 0; i < count; i++) jobs.push([`mixed-${kind}-${i}`, () => shape(`mixed-${kind}-${i}`, mixture(names, i))])
    else for (const species of names.slice(0, count)) jobs.push([prefix + species, () => run(prefix + species, { species, detail })])
  } else jobs.push([word, () => plant(word, { species: word })])
}
for (const [name, run] of jobs) {
  if (existsSync(`${OUT}${name}.bin`)) continue
  try {
    run()
  } catch (error) {
    console.log(`${name}: ${error.message}`)
  }
}
console.log(`${jobs.length} files are there`)
