import { execFileSync } from 'node:child_process'
import { mkdtempSync, readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

process.chdir(fileURLToPath(new URL('../', import.meta.url)))
const { version } = JSON.parse(readFileSync('package.json', 'utf8'))
const tag = 'v' + version
const archive = 'release/bb-pets-' + version + '-win-x64.zip'
const executable = 'bin/bb-pets.exe'

function packed(path) {
  return execFileSync('tar', ['-xOf', archive, path], { maxBuffer: 16 << 20 })
}

function git(...args) {
  return execFileSync('git', args, { encoding: 'utf8' }).trim()
}

if (git('status', '--porcelain')) throw new Error('Commit release changes before tagging.')
if (git('tag', '--list', tag)) throw new Error(tag + ' already exists.')
if (JSON.parse(packed('package.json')).version !== version || !packed(executable).equals(readFileSync(executable))) {
  throw new Error('The Windows ZIP does not match the build. Run npm run package.')
}

const source = git('rev-parse', 'HEAD')
const directory = mkdtempSync('build/release-')
process.env.GIT_INDEX_FILE = resolve(directory, 'index')
git('read-tree', source)
git('add', '--force', '--', executable)
const tree = git('write-tree')
const release = git('commit-tree', tree, '-p', source,
  '-m', 'Bundle the Windows x64 companion for BB Pets ' + tag,
  '-m', 'Include the executable from the verified ZIP so managed BB Git installs can run the pet without a native compiler.')
git('tag', '-a', tag, release, '-m', 'BB Pets ' + tag)
console.log(tag + ' points to ' + release + ' with ' + executable + ' from ' + archive)
