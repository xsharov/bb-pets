import { test } from 'node:test'
import assert from 'node:assert/strict'
import { createUpdater } from '../src/updates.ts'

type Plugins = NonNullable<Parameters<typeof createUpdater>[0]>
const check = { action: 'check', version: '0.9.5' }
const install = { action: 'install', version: '0.9.6' }

function fixture(outcome = 'update-available', candidate = { version: install.version, label: install.version }) {
  const calls: unknown[] = []
  const replies: unknown[] = []
  const plugins = {
    async checkUpdates(args: { pluginId: string }) {
      assert.equal(args.pluginId, 'desktop-pets')
      calls.push('check')
      return [{ id: 'other', outcome: 'current' }, { id: 'desktop-pets', outcome, candidate }]
    },
    async experimental_startUpdate(args: unknown) {
      calls.push(args)
      return { state: 'completed', result: { outcome: 'updated' } }
    },
  } as unknown as Plugins
  const controller = new AbortController()
  const request = createUpdater(plugins, controller.signal, reply => replies.push(reply))
  return { calls, replies, plugins, controller, request }
}

test('Git updates show the release number and confirm the exact commit with BB', async () => {
  const version = 'c4af5cb7c55bb962e044f2880f4875691a9d17fc'
  const label = '0.10.0'
  const f = fixture('update-available', { version, label })
  await f.request(check)
  assert.deepEqual(f.replies, [{ status: 'available', version: label }])
  await f.request({ action: 'install', version: label })
  assert.deepEqual(f.calls, ['check', { pluginId: 'desktop-pets', expectedVersion: version }])
  assert.deepEqual(f.replies.at(-1), { status: 'updated' })
})

test('a failed recheck clears the previously offered Git commit', async () => {
  const candidate = { version: 'a'.repeat(40), label: install.version }
  const f = fixture('update-available', candidate)
  await f.request(check)
  candidate.label = '0.9.7-rc'
  await f.request(check)
  await f.request(install)
  assert.deepEqual(f.calls, ['check', 'check'])
  assert.deepEqual(f.replies, [
    { status: 'available', version: install.version }, { status: 'failed' }, { status: 'failed' },
  ])
})

test('BB updates require a checked candidate and a second click on that version', async () => {
  const f = fixture()
  await f.request(install)
  await Promise.all([f.request(check), f.request(check)])
  await f.request({ ...install, version: '0.9.7' })
  await f.request(install)
  await f.request(install)
  assert.deepEqual(f.calls, ['check', { pluginId: 'desktop-pets', expectedVersion: '0.9.6' }])
  assert.deepEqual(f.replies, [
    { status: 'failed' }, { status: 'available', version: '0.9.6' }, { status: 'failed' },
    { status: 'updated' }, { status: 'failed' },
  ])
})

test('current, incompatible, failed and cancelled checks never install anything', async () => {
  for (const outcome of ['current', 'incompatible', 'unavailable']) {
    const f = fixture(outcome)
    await f.request(check)
    assert.deepEqual(f.replies, [{ status: outcome === 'unavailable' ? 'failed' : outcome }])
  }
  const f = fixture()
  f.plugins.checkUpdates = async () => { throw Error('offline') }
  await f.request(check)
  f.controller.abort()
  await f.request(check)
  assert.deepEqual(f.replies, [{ status: 'failed' }])
})

test('ZIP updates require a newer stable release with the right edition and platform', async t => {
  const platform = process.platform === 'win32' ? 'win-x64' : 'macos-universal'
  const release = { tag_name: 'v0.10.0', assets: [{ name: 'codex-pets-0.10.0-' + platform + '.zip' }] }
  t.mock.method(globalThis, 'fetch', async (url: string) => {
    assert.equal(url, 'https://api.github.com/repos/xsharov/bb-pets/releases/latest')
    return Response.json(release)
  })
  const results: unknown[] = []
  const request = createUpdater(undefined, new AbortController().signal, reply => results.push(reply))
  await request(check)
  await request({ ...check, version: '0.10.0' })
  await request({ ...check, version: '1.0.0' })
  const pinned = fixture('pinned')
  await pinned.request(check)
  release.assets[0].name = 'bb-pets-0.10.0-' + platform + '.zip'
  await pinned.request(check)
  release.tag_name = 'v0.10.0-rc'
  await request(check)
  assert.deepEqual(results, [
    { status: 'download', version: '0.10.0' }, { status: 'current' }, { status: 'current' }, { status: 'failed' },
  ])
  assert.deepEqual(pinned.replies, [{ status: 'failed' }, { status: 'download', version: '0.10.0' }])
})
