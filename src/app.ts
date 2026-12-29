import {
  definePluginApp, experimental_showErrorToast, experimental_useServers, experimental_useRpcMutation, experimental_useRpcQuery,
  useBbNavigate, useRealtime, useSdk, useSettings,
} from '@get-bb/plugin-sdk/app'
import { createElement as h, useEffect, useRef } from 'react'
import { z } from 'zod'
import { harnessRpc, type Selection } from './harness.ts'
import { connectDesktop, loopbackPage } from './desktopClient.ts'

const russian = globalThis.navigator?.language?.startsWith('ru')
const macDesktop = (globalThis as { bbDesktop?: { platform?: string } }).bbDesktop?.platform === 'macos'

function FollowHarness() {
  const servers = experimental_useServers()
  if (servers && !servers.servers.some(server => server.active && server.kind === 'local')) {
    return h('span', null, russian
      ? 'Нажмите правой кнопкой на местного питомца и выберите приложения в разделе «Настройки → Уведомления».'
      : 'Right-click your local pet and select apps in Settings → Notifications.')
  }
  return h(HarnessOptions)
}

function HarnessOptions() {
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

let localPet: ReturnType<typeof connectDesktop> | 'local' | undefined

function DesktopListener() {
  const navigate = useBbNavigate()
  const navigation = useRef(navigate)
  navigation.current = navigate
  const sdk = useSdk()
  const titles = useSettings().values?.showTitles === true
  const servers = experimental_useServers()
  const active = servers?.servers.find(server => server.active)
  const local = servers ? active?.kind === 'local' : loopbackPage()
  const remote = !local && !!active && active.origin === globalThis.location.origin
  useRealtime('new-thread', () => {
    if (local) navigate.toCompose({ focusPrompt: true })
  })
  useEffect(() => {
    const connection = remote ? connectDesktop(sdk, {
      toThread: id => navigation.current.toThread(id),
      toCompose: options => navigation.current.toCompose(options),
      openUrl: macDesktop ? url => navigation.current.openUrl(url) : undefined,
    }, titles) : undefined
    localPet = local ? 'local' : connection
    return () => {
      connection?.close()
      localPet = undefined
    }
  }, [sdk, titles, remote, local])
  return null
}

export default definePluginApp(app => {
  app.slots.experimental_appOverlay({ id: 'new-thread', component: DesktopListener })
  app.slots.settingsSection({ id: 'follow-harness', component: FollowHarness })
  app.experimental_sidebarFooter.register({
    id: 'toggle-pet',
    kind: 'action',
    icon: 'desktop-pets/paw',
    label: russian ? 'Показать или скрыть питомца BB' : 'Show or hide BB Pets',
    async onActivate({ sdk }) {
      try {
        const pet = localPet ?? (!('bbDesktop' in globalThis) && loopbackPage() ? 'local' : undefined)
        if (pet !== 'local') {
          if (await pet?.toggle()) return
          if (macDesktop) throw new Error(russian
            ? 'Нет связи с BB Pets на этом Mac. В Desktop Settings → Server выберите This Mac, обновите и запустите BB Pets, затем вернитесь на удалённый сервер.'
            : 'Could not reach BB Pets on this Mac. Select This Mac in Desktop Settings → Server, update and start BB Pets there, then switch back.')
          throw new Error(russian
            ? 'Нет связи с локальным питомцем. В BB Desktop выберите встроенный сервер, включите BB Pets и вернитесь на удалённый сервер.'
            : 'Local pet unavailable. In BB Desktop, select the built-in server, enable BB Pets, then switch back.')
        }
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
