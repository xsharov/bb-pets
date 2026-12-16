import assert from 'node:assert/strict'
import { execFileSync, spawn } from 'node:child_process'
import { once } from 'node:events'
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join, resolve } from 'node:path'
import { createInterface } from 'node:readline'
import { setTimeout as delay } from 'node:timers/promises'
import { png } from '../tools/png.mjs'

const exe = process.platform === 'win32' ? 'bb-pets.exe' : 'BBPets.app/Contents/MacOS/BBPets'
const home = mkdtempSync(join(tmpdir(), 'bb-pets-test-'))
const settingsPath = join(home, 'settings.json')
writeFileSync(settingsPath, JSON.stringify({
  pet: 'builtin:pip', petsFolder: 'bb', greetedPets: ['builtin:pip'], hotkey: '',
  muted: ['muted'], dismissed: [{id: 'dismissed', turn: '1'}], language: 'ru',
}))
const pet = spawn(resolve('bin', exe), ['--plugin'], {
  env: { ...process.env, BB_PETS_BUILTINS: resolve('assets/pets'), BB_PETS_SETTINGS_DIR: home, BB_DATA_DIR: home },
  stdio: ['pipe', 'pipe', 'inherit'],
})
const exit = once(pet, 'close')
const lines = createInterface({ input: pet.stdout })
const reports = []
lines.on('line', line => reports.push(JSON.parse(line)))
const send = message => pet.stdin.write(JSON.stringify(message) + '\n')
async function expect(visible, notices) {
  for (let i = 0; i < 200; i++) {
    const found = reports.find(row => row.visible === visible && row.notices === notices)
    if (found) {
      assert.equal(found.sprite, true)
      reports.length = 0
      return
    }
    if (pet.exitCode !== null) break
    await delay(25)
  }
  assert.fail(JSON.stringify({ visible, notices, reports, exitCode: pet.exitCode }))
}

const killTimer = setTimeout(() => pet.kill(), 20000)
try {
  await expect(true, 0)
  const threads = ['running', 'waiting', 'failed', 'review', 'muted', 'dismissed'].map((id, i) => ({
    id, status: i < 4 ? id : 'running', turnKey: '1', updatedAtMs: Date.now(),
    title: ['Обновить документацию', 'Выбрать цвет иконки', 'Собрать приложение', 'Проверить переводы'][i] ?? id,
  }))
  send({ theme: 'dark', threads })
  await expect(true, 4)
  send({ visible: 'toggle' })
  await expect(false, 4)
  send({ visible: 'toggle' })
  await expect(true, 4)
  send({ visible: false })
  await expect(false, 4)
  threads.at(-1).resumeKey = 'completed-1'
  threads.at(-1).status = 'review'
  send({ visible: true, threads })
  await expect(true, 4)
  threads.at(-1).turnKey = '2'
  threads.at(-1).resumeKey = '2'
  send({ visible: true, theme: 'light', threads })
  await expect(true, 5)
  send({ threads: [threads[0]] })
  await expect(true, 1)
  send({ threads: [] })
  await expect(true, 0)
  const id = '01980932-c845-7123-abcd-000000000001'
  const both = { bb: true, codex: true }
  const bb = { ...threads[0], id, harness: 'bb' }
  const codex = { ...threads[1], id, harness: 'codex' }
  const combined = [bb, codex, { ...codex, id: 'invalid' }, { ...bb, harness: 'unknown' }]
  send({ harnesses: both, theme: 'dark', threads: combined })
  await expect(true, 2)
  send({ harnesses: { bb: false, codex: true }, theme: 'light', threads: combined })
  await expect(true, 1)
  send({ harnesses: { bb: true, codex: false }, threads: [codex] })
  await expect(true, 0)
  send({ harnesses: both, threads: [codex, { ...bb, id: 'muted' }] })
  await expect(true, 1)
  pet.stdin.end()
  assert.deepEqual(await exit, [0, null])
  const saved = JSON.parse(readFileSync(settingsPath, 'utf8'))
  assert.equal(saved.pet, 'builtin:pip')
  assert.equal(saved.theme, 'light')
  assert.equal(saved.dismissed[0].turn, 'completed-1')
  console.log('Native overlay passed: both harnesses, sprite, four statuses, mute, dismiss, new turn, toggle, hide/show, settings, EOF.')
} finally {
  clearTimeout(killTimer)
  if (pet.exitCode === null) pet.kill()
}

const plus = join(home, 'pets', 'plus')
mkdirSync(plus, { recursive: true })
writeFileSync(settingsPath, JSON.stringify({ pet: 'bb:plus', petsFolder: 'bb', greetedPets: ['bb:plus'], hotkey: '' }))
writeFileSync(join(plus, 'pet.json'), JSON.stringify({ spriteVersion: 'v2-plus', spritesheetPath: 'legacy.png' }))
copyFileSync('assets/pets/pip/spritesheet.png', join(plus, 'legacy.png'))
writeFileSync(join(plus, 'spritesheet.png'), png(4608, 2288, (x, y) => {
  const u = x % 192, v = y % 208
  return u >= 48 && u < 144 && v >= 52 && v < 156 ? '2e94ef' : null
}))
const log = join(home, 'overlay.log')
const output = execFileSync(resolve('bin', exe), ['--plugin'], {
  env: { ...process.env, BB_PETS_BUILTINS: resolve('assets/pets'), BB_PETS_SETTINGS_DIR: home, BB_DATA_DIR: home, BB_PETS_LOG: log },
  input: '', encoding: 'utf8', timeout: 10000,
})
const states = output.trim().split('\n').map(line => JSON.parse(line))
assert.ok(states.some(state => state.visible && state.sprite))
assert.ok(readFileSync(log, 'utf8').includes('pet bb:plus rows=11 columns=24 bounds=0.250000,0.250000,0.750000,0.750000'))
console.log('Native overlay passed: v2-plus rejects a mislabeled v2 sheet and loads the 4608 × 2288 PNG fallback.')

const first = join(home, 'first-run')
const codex = join(first, 'codex')
const other = join(codex, 'pets', 'other')
mkdirSync(other, { recursive: true })
writeFileSync(join(codex, 'config.toml'), 'selected-avatar-id = "custom:other"\n')
copyFileSync('assets/pets/pip/spritesheet.png', join(other, 'spritesheet.png'))
writeFileSync(join(plus, 'pet.json'), JSON.stringify({ spriteVersion: 'v2-plus', defaultOnFirstLaunch: true }))
const firstSettings = join(first, 'settings.json')
const launch = () => {
  execFileSync(resolve('bin', exe), ['--plugin'], {
    env: { ...process.env, BB_PETS_BUILTINS: join(home, 'pets'), BB_PETS_SETTINGS_DIR: first, BB_DATA_DIR: first, CODEX_HOME: codex },
    input: '', timeout: 10000,
  })
  return JSON.parse(readFileSync(firstSettings, 'utf8')).pet
}
assert.equal(launch(), 'builtin:plus')
writeFileSync(firstSettings, JSON.stringify({ pet: 'codex:other', petsFolder: 'codex', hotkey: '' }))
assert.equal(launch(), 'codex:other')
console.log('Native overlay passed: a bundled default applies on first launch and preserves a saved selection.')
