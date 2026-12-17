import { test } from 'node:test'
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import type { ExperimentalSidebarFooterActionRegistration, PluginAppBuilder } from '@get-bb/plugin-sdk/app'
import app from '../src/app.ts'
import { bbOnly, harnessRpc, selection } from '../src/harness.ts'

test('Follow Harness is a settings row that accepts only the three supported selections', () => {
  const sections: string[] = []
  app.setup({
    slots: {
      experimental_appOverlay() {},
      settingsSection({ id }: { id: string }) { sections.push(id) },
    },
    experimental_sidebarFooter: { register() {} },
  } as unknown as PluginAppBuilder)
  assert.deepEqual(sections, ['follow-harness'])
  assert.deepEqual(harnessRpc.getHarnesses.tags(), ['harnesses'])
  for (const value of [bbOnly, { bb: true, codex: true }, { bb: false, codex: true }]) {
    assert.deepEqual(selection.parse(value), value)
  }
  for (const value of [{ bb: false, codex: false }, { bb: 'true', codex: false }, null, {}]) {
    assert.equal(selection.safeParse(value).success, false)
  }
})

type FooterContext = Parameters<ExperimentalSidebarFooterActionRegistration['onActivate']>[0]

test('the sidebar paw calls the built-in service without sending any thread data', async t => {
  Object.assign(globalThis, { location: new URL('http://127.0.0.1:38886') })
  t.after(() => { Reflect.deleteProperty(globalThis, 'location') })
  const buttons: ExperimentalSidebarFooterActionRegistration[] = []
  app.setup({
    slots: { experimental_appOverlay() {}, settingsSection() {} },
    experimental_sidebarFooter: { register: (item: ExperimentalSidebarFooterActionRegistration) => buttons.push(item) },
  } as unknown as PluginAppBuilder)
  assert.equal(buttons.length, 1)
  const [paw] = buttons
  assert.equal(paw.kind, 'action')
  assert.match(paw.label, /BB/)
  const pkg = JSON.parse(readFileSync('package.json', 'utf8'))
  const [id, glyph] = paw.icon.split('/')
  assert.equal(pkg.name, 'bb-plugin-' + id)
  assert.match(readFileSync(pkg.bb.branding.experimental_icons[glyph], 'utf8'), /<svg/)
  const calls: unknown[] = []
  const callRpc: FooterContext['sdk']['plugins']['callRpc'] = async ({ pluginId, method, input, outputSchema }) => {
    calls.push({ pluginId, method, input })
    return outputSchema.parse(null)
  }
  await paw.onActivate({ sdk: { plugins: { callRpc } } } as FooterContext)
  assert.deepEqual(calls, [{ pluginId: id, method: 'togglePet', input: null }])
})

test('a remote paw never falls back to toggling the server computer when the local pet is offline', async t => {
  const errors: unknown[] = []
  Object.assign(globalThis, {
    location: new URL('https://remote.example'),
    bbDesktop: {},
    __bbPluginRuntime: { pluginSdkApp: { experimental_showErrorToast: (toast: unknown) => errors.push(toast) } },
  })
  t.after(() => {
    for (const key of ['location', 'bbDesktop', '__bbPluginRuntime']) Reflect.deleteProperty(globalThis, key)
  })
  let paw!: ExperimentalSidebarFooterActionRegistration
  app.setup({
    slots: { experimental_appOverlay() {}, settingsSection() {} },
    experimental_sidebarFooter: { register(item: ExperimentalSidebarFooterActionRegistration) { paw = item } },
  } as unknown as PluginAppBuilder)
  let calls = 0
  await paw.onActivate({ sdk: { plugins: { callRpc: () => { calls++ } } } } as unknown as FooterContext)
  assert.equal(calls, 0)
  assert.equal(errors.length, 1)
})
