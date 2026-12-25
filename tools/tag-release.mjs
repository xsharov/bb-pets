import { execFileSync } from 'node:child_process'
import { mkdirSync, mkdtempSync, readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

process.chdir(fileURLToPath(new URL('../', import.meta.url)))
const { name, version } = JSON.parse(readFileSync('package.json', 'utf8'))
const tag = 'v' + version
const windows = 'release/bb-pets-' + version + '-win-x64.zip'
const mac = 'release/bb-pets-' + version + '-macos-universal.zip'
const exe = 'bin/bb-pets.exe'
const bundle = 'bin/BBPets.app/Contents/'
const launcher = bundle + 'MacOS/BBPets'

function packed(archive, path) {
  return execFileSync('tar', ['-xOf', archive, path], { maxBuffer: 16 << 20 })
}

function git(...args) {
  return execFileSync('git', args, { encoding: 'utf8' }).trim()
}

if (git('status', '--porcelain')) throw new Error('Commit release changes before tagging.')
if (git('tag', '--list', tag)) throw new Error(tag + ' already exists.')

for (const archive of [windows, mac]) {
  const manifest = JSON.parse(packed(archive, 'package.json'))
  if (manifest.name !== name || manifest.version !== version) throw new Error('Wrong plugin in ' + archive)
  for (const entry of ['server', 'app']) {
    const meta = JSON.parse(packed(archive, 'dist/' + entry + '.meta.json'))
    if ('bb-plugin-' + meta.pluginId !== name || meta.pluginVersion !== version) throw new Error('Stale ' + entry + ' in ' + archive)
  }
  for (const path of git('ls-files', 'src', 'PLUGIN_OVERVIEW.md').split('\n')) {
    const source = readFileSync(path, 'utf8').replaceAll('\r\n', '\n')
    if (packed(archive, path).toString().replaceAll('\r\n', '\n') !== source) throw new Error('Stale ' + path + ' in ' + archive)
  }
}
if (!packed(windows, exe).equals(readFileSync(exe))) {
  throw new Error('The Windows ZIP does not match the build. Run npm run package.')
}

const source = git('rev-parse', 'HEAD')
mkdirSync('build', { recursive: true })
const directory = mkdtempSync('build/release-')
process.env.GIT_INDEX_FILE = resolve(directory, 'index')
git('read-tree', source)
git('add', '--force', '--', exe)
for (const file of ['Info.plist', 'MacOS/BBPets', 'Resources/app.icns', '_CodeSignature/CodeResources']) {
  const path = bundle + file
  const input = packed(mac, path)
  if (!input.length) throw new Error('Empty ' + path + ' in ' + mac)
  const blob = execFileSync('git', ['hash-object', '-w', '--stdin'], { input, encoding: 'utf8' }).trim()
  git('update-index', '--add', '--cacheinfo', path === launcher ? '100755' : '100644', blob, path)
}
const tree = git('write-tree')
const release = git('commit-tree', tree, '-p', source,
  '-m', 'add: bundle Windows x64 and universal macOS companions for BB Pets ' + tag,
  '-m', 'Include both verified builds for managed BB Git installs. Preserve the signed app files byte for byte and mark the Mac launcher executable.')
git('tag', '-a', tag, release, '-m', 'BB Pets ' + tag)
console.log(tag + ' points to ' + release + ' with companions from ' + windows + ' and ' + mac)
