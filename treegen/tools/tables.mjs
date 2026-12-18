// Turns tables of the JavaScript version into C++ data, so that nobody has to type them.
//
//   npm install            once, in this folder
//   node tools/tables.mjs
//
// A table becomes src/data/<table>.cpp and is read with
// tables::<table>("Common Poppy"), see src/table.hpp. Objects inside of a row are flattened: habit.root.
import { writeFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'
import { TREEGEN } from './treegen.mjs'

const OUT = fileURLToPath(new URL('../src/data/', import.meta.url))

// Objects of rows in the JavaScript version, and which of their columns are used. Without columns: all.
const TABLES = {
  nature: ['nature/catalog.js', 'nature'],
  shrubs: ['plants/catalog.js', 'shrubs'],
  cover: ['plants/catalog.js', 'cover'],
  plant_kind: ['plants/catalog.js', 'plantKind'],
  woody_shrubs: ['plants/woody.js', 'woodyShrubs'],
  country_flowers: ['plants/countries/index.js', 'countryFlowers', 'form'],
  country_trees: ['plants/countries/index.js', 'countryTrees', 'shape'],
  leaf_profiles: ['foliage.js', 'foliageProfiles'],
  broadleaves: ['plants/broadleaves.js', 'broadleaves', 'crown,blade'],
  evergreens: ['plants/evergreens.js', 'evergreenPresets', 'barkType'],
  crowns: ['plants/woodlands.js', 'woodlandCrowns'],
  scaffolds: ['plants/australian-trees.js', 'australianCrowns'],
  fronds: ['plants/fronds.js', 'fronds'],
}

const quote = (text) => JSON.stringify(text).replace(/[^\x20-\x7e]/g, (c) => [...Buffer.from(c)].map((b) => '\\' + b.toString(8).padStart(3, '0')).join(''))

function cellsOf(row, prefix = '') {
  return Object.entries(row).flatMap(([key, value]) => {
    if (value === undefined || value === null || typeof value === 'function') return []
    if (Array.isArray(value)) return cellsOf(Object.fromEntries(value.entries()), `${prefix}${key}.`).concat(`${prefix}${key}.length=${value.length}`)
    if (typeof value === 'object') return cellsOf(value, `${prefix}${key}.`)
    if (typeof value === 'string') return `${prefix}${key}='${value}`
    return `${prefix}${key}=${Number(value)}`
  })
}

function write(table, rows, comment, more = '') {
  const lines = Object.entries(rows).map(([name, row]) => '    ' + quote([name, ...cellsOf(typeof row === 'object' ? row : { value: row })].join('\t')) + ',')
  writeFileSync(
    `${OUT}${table}.cpp`,
    `// ${comment} Written by tools/tables.mjs.\n#include "table.hpp"\n\nnamespace treegen::tables {\n\nstatic const char* const rows[] = {\n${lines.join('\n')}\n};\n\nstatic const Table& whole() {\n  static const Table table(rows);\n  return table;\n}\n\nconst Row& ${table}(std::string_view name) { return whole()[name]; }\n${more}\n}  // namespace treegen::tables\n`,
  )
  console.log(`${table}: ${lines.length} rows`)
}

const { presets, rules } = await import(TREEGEN + 'rules.js')
const { rockPresets } = await import(TREEGEN + 'rocks/catalog.js')
const { props } = await import(TREEGEN + 'nature/catalog.js')
const { limits, plantLimits } = await import(TREEGEN + 'rules.js')
const rows = {}
for (const species of [...Object.keys(presets), ...Object.keys(props), ...Object.keys(rockPresets)]) rows[species] ??= rules({ species })
// Woody plants have many settings, most of which are the same for all. Only the others are written down.
const usual = {}
const woody = Object.values(rows).filter((row) => !row.asset && !row.planes)
for (const key of Object.keys(woody[0])) {
  const counts = new Map()
  for (const row of woody) counts.set(row[key], (counts.get(row[key]) ?? 0) + 1)
  usual[key] = [...counts].sort((a, b) => b[1] - a[1])[0][0]
}
for (const row of woody) {
  for (const key of Object.keys(usual)) if (row[key] === usual[key]) delete row[key]
  row.woody = 1
}
write('recipes', { woody: usual, ...rows }, 'The usual recipe of every species. Those marked `woody` build on the one of that name.', 'const std::vector<std::string_view>& species() { return whole().names(); }\n')
const bounds = {}
const kinds = { tree: 'English Oak', shrub: 'Common Hazel', flower: 'Oxeye Daisy', fern: 'Bracken', crop: 'Cabbage', grass: 'Common Reed', nature: 'Cotton Grass', rock: 'Granite Boulder' }
for (const [kind, species] of Object.entries(kinds)) {
  bounds[kind] = {}
  for (const key of new Set([...Object.keys(limits), ...Object.keys(rows[species])])) {
    const range = plantLimits(species, key)
    if (range) Object.assign(bounds[kind], { [key + '.low']: range[0], [key + '.high']: range[1] })
  }
}
write('limits', bounds, 'How far a recipe may be changed, for every kind of plant.')
for (const [table, [module, name, columns]] of Object.entries(TABLES)) {
  const rows = (await import(TREEGEN + module))[name]
  const plain = rows instanceof Map ? Object.fromEntries(rows) : { ...rows }
  if (columns) for (const [key, row] of Object.entries(plain)) plain[key] = Object.fromEntries(columns.split(',').map((column) => [column, row[column]]))
  write(table, plain, `From \`${name}\` in ${module}.`)
}
