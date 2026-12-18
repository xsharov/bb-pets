import assert from 'node:assert/strict'
import { execFileSync, spawn } from 'node:child_process'
import { once } from 'node:events'
import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { test } from 'node:test'
import { setTimeout as delay } from 'node:timers/promises'
import { fixture, id } from './codexFixture.ts'
import { remoteFixture } from './codexRemoteFixture.ts'

test('the standalone ZIP follows local and remote Codex changes with no BB, stdin or system Node', { timeout: 30000 }, async t => {
  const { home, put, state } = fixture(t)
  const windows = process.platform === 'win32'
  const { version } = JSON.parse(readFileSync('package.json', 'utf8'))
  const target = windows ? 'win-x64' : 'macos-universal'
  const archive = resolve('release', 'codex-pets-' + version + '-' + target + '.zip')
  const folder = join(home, 'Приложение с пробелами')
  mkdirSync(folder)
  execFileSync('tar', ['-xf', archive], { cwd: folder })
  const executable = join(folder, windows ? 'Codex Pets.exe' : 'Codex Pets.app/Contents/MacOS/Codex Pets')
  const resources = join(folder, windows ? 'resources' : 'Codex Pets.app/Contents/Resources')
  const runtime = windows ? join(resources, 'node.exe') : join(folder, 'Codex Pets.app/Contents/Helpers/node')
  assert.ok(existsSync(join(resources, 'NODE-LICENSE')))
  assert.ok(existsSync(join(resources, 'service/node_modules/ws/LICENSE')))
  for (const name of ['ardelia-plus', 'fern-goth-plus', 'frieren-goth-plus', 'reflux-plus']) {
    const dir = join(resources, 'pets', name)
    assert.deepEqual(readdirSync(dir).sort(), ['pet.json', 'spritesheet.webp'])
    const manifest = JSON.parse(readFileSync(join(dir, 'pet.json'), 'utf8'))
    assert.equal(manifest.id, name)
    assert.equal(manifest.displayName, name)
    assert.equal(manifest.spriteVersion, 'v2-plus')
    assert.equal(manifest.spritesheetPath, 'spritesheet.webp')
  }
  assert.ok(!existsSync(join(resources, 'service/server.ts')))
  assert.ok(!existsSync(join(folder, 'package.json')))
  assert.match(execFileSync(runtime, ['--version'], { encoding: 'utf8' }), /^v24\./)
  if (!windows) {
    const bundle = join(folder, 'Codex Pets.app')
    execFileSync('codesign', ['--verify', '--strict', '--deep', '--all-architectures', bundle])
    for (const path of [runtime, executable]) execFileSync('lipo', [path, '-verify_arch', 'arm64', 'x86_64'])
  }

  put(1, 'inProgress')
  put(2, 'completed', true)
  put(3, 'inProgress')
  state.prepare("UPDATE threads SET originator='bb' WHERE id=?").run(id(3))
  const log = join(home, 'test.log')
  const settings = join(home, 'settings.json')
  writeFileSync(settings, JSON.stringify({
    language: 'ru', hotkey: '', greetedPets: ['builtin:pip'], theme: 'dark', showTitles: false,
  }))
  const env = {
    PATH: '', CODEX_HOME: home, BB_PETS_SETTINGS_DIR: home, BB_PETS_LOG: log, HOME: home,
    SystemRoot: process.env.SystemRoot, USERPROFILE: home, TMPDIR: home, TEMP: home, TMP: home,
  }
  const remote = remoteFixture(home)
  remote.put(id(6), 'Private remote title')
  remote.setUnread([id(6)])
  const pet = spawn(executable, [], { cwd: home, env, stdio: ['ignore', 'ignore', 'inherit'] })
  const exit = once(pet, 'close')
  let offset = 0
  async function expect(count) {
    let output = ''
    for (let attempt = 0; attempt < 160; ++attempt) {
      if (existsSync(log)) output = readFileSync(log, 'utf8')
      if (output.includes('codex notices=' + count + ' sprite=yes', offset)) {
        offset = output.length
        return
      }
      if (pet.exitCode !== null) break
      await delay(50)
    }
    assert.fail(JSON.stringify({ count, output, exitCode: pet.exitCode }))
  }
  try {
    await expect(3)
    remote.setUnread([])
    await expect(2)
    state.exec('UPDATE thread_read_receipts SET first_unread_turn=NULL')
    await expect(1)
    put(4, 'failed', true)
    put(5, 'completed', true)
    await expect(3)
    const saved = JSON.parse(readFileSync(settings, 'utf8'))
    assert.equal(saved.petsFolder, 'codex')
    assert.equal(saved.pet, 'builtin:pip')
    assert.equal(saved.v2Plus, false)
    assert.equal(saved.showTitles, false)
    assert.equal(saved.theme, 'dark')
    assert.ok(!existsSync(join(home, '.bb')))
    assert.doesNotMatch(readFileSync(log, 'utf8'), /Build desktop|Private remote title/)
  } finally {
    remote.close()
    if (pet.exitCode === null && windows) {
      const close = '(Get-Process -Id ' + pet.pid + ').CloseMainWindow()'
      const result = execFileSync('powershell.exe', ['-NoProfile', '-Command', close], { encoding: 'utf8', windowsHide: true })
      if (result.trim() !== 'True') pet.kill()
    } else if (pet.exitCode === null) {
      pet.kill()
    }
    const timeout = setTimeout(() => pet.kill(), 4000)
    const [code] = await exit
    clearTimeout(timeout)
    if (windows) assert.equal(code, 0)
  }
})
