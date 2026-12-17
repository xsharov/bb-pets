import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs'
import { dirname, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

process.chdir(fileURLToPath(new URL('../', import.meta.url)))
const { version } = JSON.parse(readFileSync('package.json', 'utf8'))
const windows = process.platform === 'win32'
const target = windows ? 'win-x64' : 'macos-universal'
const executable = windows ? 'Codex Pets.exe' : 'Codex Pets.app'
const nodeVersion = '24.24.0'
const hashes = {
  'win-x64': '97cde0e6f2bfc44422cdb37ea507ca06f257b8bd70852ee532d44684e46561fc',
  'darwin-arm64': 'a729e07b7a04780eaf657544ab0a6d6c25a64a06f835cbc4caf50d9fe4126e14',
  'darwin-x64': '584e8ea7a28ae61bd74d550c23883026b6febf7c0def35588a0ff62128875272',
}

function run(program, args) {
  execFileSync(program, args, { stdio: 'inherit' })
}

async function unpackRuntime(platform, destination, license) {
  const name = 'node-v' + nodeVersion + '-' + platform
  const filename = name + (windows ? '.zip' : '.tar.gz')
  const archive = join('build/runtimes', filename)
  const cached = existsSync(archive)
  let data
  if (cached) {
    data = readFileSync(archive)
  } else {
    const response = await fetch('https://nodejs.org/dist/v' + nodeVersion + '/' + filename)
    if (!response.ok) throw new Error('Node.js download failed: ' + response.status)
    data = Buffer.from(await response.arrayBuffer())
  }
  if (createHash('sha256').update(data).digest('hex') !== hashes[platform]) {
    throw new Error('Incorrect Node.js checksum for ' + archive)
  }
  if (!cached) writeFileSync(archive, data)
  function extract(path) {
    return execFileSync('tar', ['-xOf', archive, name + '/' + path], { maxBuffer: 150 << 20 })
  }
  writeFileSync(destination, extract(windows ? 'node.exe' : 'bin/node'), { mode: 0o755 })
  if (license) writeFileSync(license, extract('LICENSE'))
}

if (windows) {
  run('powershell.exe', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'native/build.ps1', '-Version', version, '-Standalone'])
} else if (process.platform === 'darwin') {
  run('bash', ['native/build.sh', '--version', version, '--universal', '--standalone'])
  process.env.COPYFILE_DISABLE = '1'
} else {
  throw new Error('Codex Pets supports Windows and macOS')
}

mkdirSync('build/runtimes', { recursive: true })
const stage = mkdtempSync('build/codex-pets-')
const app = join(stage, executable)
const resources = windows ? join(stage, 'resources') : join(app, 'Contents/Resources')
const service = join(resources, 'service')
const license = join(resources, 'NODE-LICENSE')
const built = join('native/build', windows ? 'win-x64' : '', 'release/codex', executable)
cpSync(built, app, { recursive: true })
cpSync('assets/pets', join(resources, 'pets'), { recursive: true })
cpSync('LICENSE', join(stage, 'LICENSE'))
mkdirSync(service, { recursive: true })
writeFileSync(join(service, 'package.json'), '{"type":"module"}\n')
for (const file of ['standalone.ts', 'updates.ts', 'codex.ts', 'codexLive.ts', 'codexRemote.ts', 'codexEvents.ts', 'petThread.ts']) {
  cpSync(join('src', file), join(service, file))
}
for (const file of ['lib', 'index.js', 'wrapper.mjs', 'package.json', 'LICENSE']) {
  cpSync(join('node_modules/ws', file), join(service, 'node_modules/ws', file), { recursive: true })
}

if (windows) {
  await unpackRuntime(target, join(resources, 'node.exe'), license)
} else {
  const node = join(app, 'Contents/Helpers/node')
  mkdirSync(dirname(node), { recursive: true })
  const arm = join(stage, 'node-arm64')
  const intel = join(stage, 'node-x64')
  await unpackRuntime('darwin-arm64', arm, license)
  await unpackRuntime('darwin-x64', intel)
  run('lipo', ['-create', arm, intel, '-output', node])
  for (const binary of [node, join(app, 'Contents/MacOS/Codex Pets')]) {
    run('lipo', [binary, '-verify_arch', 'arm64', 'x86_64'])
  }
  run('codesign', ['--force', '--sign', '-', node])
  run('codesign', ['--force', '--sign', '-', app])
  run('codesign', ['--verify', '--strict', '--deep', '--all-architectures', app])
}

const archive = resolve('release', 'codex-pets-' + version + '-' + target + '.zip')
mkdirSync('release', { recursive: true })
run('tar', ['-a', '-cf', archive, '-C', stage, executable, ...(windows ? ['resources'] : []), 'LICENSE'])
console.log(archive)
