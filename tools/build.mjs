import { execFileSync } from 'node:child_process'
import { cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs'
import { homedir } from 'node:os'
import { join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

process.chdir(fileURLToPath(new URL('../', import.meta.url)))
const { name, version, license, type, engines, bb } = JSON.parse(readFileSync('package.json', 'utf8'))
const windows = process.platform === 'win32'
const target = windows ? 'win-x64' : 'macos-universal'
const executable = windows ? 'bb-pets.exe' : 'BBPets.app'
const gaze = process.argv.includes('--v2-plus')
const gazeSheet = resolve('release/pets/sheet-gaze/spritesheet.webp')
if (gaze && !existsSync(gazeSheet)) throw new Error('Missing local v2-plus WebP: ' + gazeSheet)

function run(program, args) {
  execFileSync(program, args, { stdio: 'inherit' })
}

if (windows) {
  run('powershell.exe', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'native/build.ps1', '-Version', version])
} else if (process.platform === 'darwin') {
  run('bash', ['native/build.sh', '--version', version, '--universal'])
} else {
  throw new Error('BB Pets supports Windows and macOS')
}

mkdirSync('bin', { recursive: true })
const built = join('native/build', windows ? 'win-x64' : '', 'release', executable)
const installed = join('bin', executable)
if (!windows || !existsSync(installed) || !readFileSync(built).equals(readFileSync(installed))) {
  cpSync(built, installed, { recursive: true })
}

if (!windows) {
  for (const arch of ['arm64', 'x86_64']) {
    run('lipo', [join(installed, 'Contents/MacOS/BBPets'), '-verify_arch', arch])
  }
  run('codesign', ['--verify', '--strict', '--all-architectures', installed])
}

const cli = join(process.env.BB_DATA_DIR || join(homedir(), '.bb'), 'bin', windows ? 'bb.cmd' : 'bb')
if (windows) {
  process.env.BB_PETS_CLI = existsSync(cli) ? cli : 'bb.cmd'
  run('powershell.exe', ['-NoProfile', '-Command', '& $env:BB_PETS_CLI plugin build .; exit $LASTEXITCODE'])
} else {
  run(existsSync(cli) ? cli : 'bb', ['plugin', 'build', '.'])
}

if (process.argv.includes('--package')) {
  mkdirSync('build', { recursive: true })
  const stage = mkdtempSync('build/bb-pets-')
  const archive = resolve('release', 'bb-pets-' + (gaze ? 'v2-plus-gaze' : version) + '-' + target + '.zip')
  mkdirSync('release', { recursive: true })
  const manifest = { name, version, license, type, engines, bb }
  writeFileSync(join(stage, 'package.json'), JSON.stringify(manifest, null, 2) + '\n')
  for (const entry of ['src', 'dist', installed, 'assets/pets', 'assets/paw.svg', 'PLUGIN_OVERVIEW.md', 'LICENSE']) {
    cpSync(entry, join(stage, entry), { recursive: true })
  }
  if (gaze) {
    const folder = join(stage, 'assets/pets/sheet-gaze')
    mkdirSync(folder, { recursive: true })
    cpSync(gazeSheet, join(folder, 'spritesheet.webp'))
    const pet = {
      id: 'sheet-gaze', displayName: 'Gaze', spriteVersion: 'v2-plus',
      spritesheetPath: 'spritesheet.webp', animationDurationMs: 3000, defaultOnFirstLaunch: true,
    }
    writeFileSync(join(folder, 'pet.json'), JSON.stringify(pet, null, 2) + '\n')
  }
  if (!windows) process.env.COPYFILE_DISABLE = '1'
  run('tar', ['-a', '-cf', archive, '-C', stage, 'package.json', 'src', 'dist', 'bin', 'assets', 'PLUGIN_OVERVIEW.md', 'LICENSE'])
  console.log(archive)
}
