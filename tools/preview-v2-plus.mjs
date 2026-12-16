import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { basename, dirname, extname, join, resolve } from 'node:path'

const [folder, output] = process.argv.slice(2)
if (!folder) throw new Error('Usage: node tools/preview-v2-plus.mjs <pet-folder> [output.html]')
const root = resolve(folder)
const target = resolve(output || join('release', basename(root) + '-v2-plus.html'))
if (extname(target).toLowerCase() !== '.html') throw new Error('Use an .html file for the preview')

const pet = JSON.parse(readFileSync(join(root, 'pet.json'), 'utf8').replace(/^\uFEFF/, ''))
const sheet = pet.spritesheetPath || (existsSync(join(root, 'spritesheet.webp')) ? 'spritesheet.webp' : 'spritesheet.png')
if (typeof sheet !== 'string' || /[\\/:]/.test(sheet) || !/\.(png|webp)$/i.test(sheet)) {
  throw new Error('Use a PNG or WebP file next to pet.json')
}
const image = readFileSync(join(root, sheet))
const type = extname(sheet).slice(1).toLowerCase()
const manifest = JSON.stringify({ ...pet, spritesheetPath: sheet }).replaceAll('<', '\\u003c')
const template = readFileSync(new URL('./preview-v2-plus.html', import.meta.url), 'utf8')
const page = template
  .replace('PET_SHEET', () => 'data:image/' + type + ';base64,' + image.toString('base64'))
  .replace('PET_MANIFEST', () => manifest)
mkdirSync(dirname(target), { recursive: true })
writeFileSync(target, page)
console.log(target)
