import { definePluginApp, useBbNavigate, useRealtime } from '@get-bb/plugin-sdk/app'

function NewThreadListener() {
  const navigate = useBbNavigate()
  useRealtime('new-thread', () => navigate.toCompose({ focusPrompt: true }))
  return null
}

export default definePluginApp(app => {
  app.slots.experimental_appOverlay({ id: 'new-thread', component: NewThreadListener })
})
