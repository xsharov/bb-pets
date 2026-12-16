import {
  definePluginApp, experimental_showErrorToast, experimental_useRpcMutation, experimental_useRpcQuery,
  useBbNavigate, useRealtime,
} from '@get-bb/plugin-sdk/app'
import { createElement as h } from 'react'
import { z } from 'zod'
import { harnessRpc, type Selection } from './harness.ts'

const russian = globalThis.navigator?.language?.startsWith('ru')

function FollowHarness() {
  const query = experimental_useRpcQuery({ contract: harnessRpc, method: 'getHarnesses', input: null })
  const write = experimental_useRpcMutation({
    contract: harnessRpc, method: 'setHarnesses',
    optimistic(input, cache) { cache.update('getHarnesses', null, () => input) },
  })
  const current = query.data
  if (!current) return query.error ? h('button', { onClick: query.refetch }, russian ? 'Повторить' : 'Retry') : null
  function option(key: keyof Selection, name: string, value: Selection) {
    const last = value[key] && !(value.bb && value.codex)
    return h('label', { style: { display: 'inline-flex', alignItems: 'center', gap: 6 } },
      h('input', {
        type: 'checkbox', checked: value[key], disabled: last || write.isPending,
        onChange: () => void write.mutate({ ...value, [key]: !value[key] }).catch(error => {
          experimental_showErrorToast({ error, fallbackMessage: russian ? 'Не удалось сохранить выбор' : 'Could not save your selection' })
        }),
      }), name)
  }
  return h('div', {
    role: 'group', 'aria-label': 'Follow Harness',
    style: { display: 'flex', alignItems: 'center', gap: 16, flexWrap: 'wrap' },
  }, h('span', { style: { marginRight: 'auto' } }, 'Follow Harness'),
  option('bb', 'BB', current), option('codex', 'Codex', current))
}

function NewThreadListener() {
  const navigate = useBbNavigate()
  useRealtime('new-thread', () => navigate.toCompose({ focusPrompt: true }))
  return null
}

export default definePluginApp(app => {
  app.slots.experimental_appOverlay({ id: 'new-thread', component: NewThreadListener })
  app.slots.settingsSection({ id: 'follow-harness', component: FollowHarness })
  app.experimental_sidebarFooter.register({
    id: 'toggle-pet',
    kind: 'action',
    icon: 'desktop-pets/paw',
    label: russian ? 'Показать или скрыть питомца BB' : 'Show or hide BB Pets',
    async onActivate({ sdk }) {
      try {
        await sdk.plugins.callRpc({ pluginId: 'desktop-pets', method: 'togglePet', input: null, outputSchema: z.null() })
      } catch (error) {
        experimental_showErrorToast({
          error,
          fallbackMessage: russian ? 'Не удалось переключить видимость питомца' : 'Could not toggle BB Pets',
        })
      }
    },
  })
})
