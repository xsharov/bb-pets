import { definePluginApp, experimental_showErrorToast, useBbNavigate, useRealtime } from '@get-bb/plugin-sdk/app'
import { z } from 'zod'

function NewThreadListener() {
  const navigate = useBbNavigate()
  useRealtime('new-thread', () => navigate.toCompose({ focusPrompt: true }))
  return null
}

export default definePluginApp(app => {
  app.slots.experimental_appOverlay({ id: 'new-thread', component: NewThreadListener })
  const russian = globalThis.navigator?.language?.startsWith('ru')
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
