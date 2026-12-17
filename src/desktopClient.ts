import type { useBbNavigate, useSdk } from '@get-bb/plugin-sdk/app'
import { bridgeUrl } from './bridgeAddress.ts'
import { watchThreads } from './threads.ts'

type Navigation = Pick<ReturnType<typeof useBbNavigate>, 'toThread' | 'toCompose'>

export function loopbackPage() {
  return ['localhost', '127.0.0.1', '[::1]'].includes(globalThis.location?.hostname)
}

export function connectDesktop(sdk: ReturnType<typeof useSdk>, navigate: Navigation, showTitles: boolean,
  dial = () => new WebSocket(bridgeUrl)) {
  let socket: WebSocket | undefined
  let retry: ReturnType<typeof setTimeout> | undefined
  let subscription: AbortController | undefined
  let delay = 500
  let closed = false
  let known = new Set<string>()
  const toggles: ((ok: boolean) => void)[] = []

  function reset() {
    subscription?.abort()
    subscription = undefined
    known.clear()
  }

  function disconnected() {
    socket = undefined
    reset()
    for (const resolve of toggles.splice(0)) resolve(false)
    if (closed) return
    retry = setTimeout(connect, delay)
    delay = Math.min(delay * 2, 5000)
  }

  function connect() {
    let client: WebSocket
    try { client = dial() } catch { return disconnected() }
    socket = client
    client.onopen = () => { delay = 500 }
    client.onclose = disconnected
    client.onmessage = event => {
      if (closed || client !== socket) return
      let message
      try { message = JSON.parse(event.data) } catch { return }
      if (typeof message?.toggled === 'boolean') {
        toggles.shift()?.(message.toggled)
      } else if (Number.isSafeInteger(message?.watch)) {
        reset()
        if (message.enabled !== true) return
        subscription = new AbortController()
        const titles = showTitles && message.showTitles === true
        watchThreads({ sdk, log: console }, subscription.signal, rows => {
          if (client.readyState !== WebSocket.OPEN) return
          known = new Set(rows.map(row => row.id))
          const threads = titles ? rows : rows.map(row => ({ ...row, title: '' }))
          client.send(JSON.stringify({ watch: message.watch, threads }))
        })
      } else if (message?.newThread === true && subscription) {
        navigate.toCompose({ focusPrompt: true })
      } else if (known.has(message?.open)) {
        navigate.toThread(message.open)
      }
    }
  }

  connect()
  return {
    toggle() {
      if (socket?.readyState !== WebSocket.OPEN) return Promise.resolve(false)
      const client = socket
      return new Promise<boolean>(resolve => {
        const timer = setTimeout(() => {
          resolve(false)
          client.close()
        }, 2500)
        toggles.push(ok => {
          clearTimeout(timer)
          resolve(ok)
        })
        client.send(JSON.stringify({ toggle: true }))
      })
    },
    close() {
      closed = true
      clearTimeout(retry)
      reset()
      socket?.close()
    },
  }
}
