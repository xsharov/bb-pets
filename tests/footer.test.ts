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

test('the sidebar paw calls the pet service without sending any thread data', async () => {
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
