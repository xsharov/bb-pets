import { spawn } from 'node:child_process'
import { existsSync, readdirSync, statSync } from 'node:fs'
import { createConnection, type Socket } from 'node:net'
import { homedir } from 'node:os'
import { join } from 'node:path'
import { Duplex } from 'node:stream'
import WebSocket from 'ws'

function connect(path: string) {
  if (process.platform !== 'win32') return createConnection(path)
  const cli = join(homedir(), '.codex', 'packages', 'standalone', 'current', 'bin', 'codex.exe')
  if (!existsSync(cli)) throw new Error('Codex proxy unavailable')
  const proxy = spawn(cli, ['app-server', 'proxy', '--sock', path], {
    stdio: ['pipe', 'pipe', 'ignore'], windowsHide: true,
  })
  const stream = Duplex.from({ readable: proxy.stdout, writable: proxy.stdin })
  proxy.on('error', error => stream.destroy(error))
  stream.on('close', () => proxy.kill())
  return stream as Socket
}

export function observeCodex(home: string, changed: () => void, dial = connect) {
  const directory = join(home, 'app-server-control')
  const path = join(directory, 'app-server-control.sock')
  const waiting = new Set<string>()
  let socket: WebSocket | undefined
  let nextAttempt = 0
  let lastSocket: number | undefined
  let ready = false
  let request = 0
  let requestedAt = 0
  let active: string[] = []
  let stopped = false

  function status(id: string, value: { type?: string, activeFlags?: unknown } | undefined) {
    if (!active.includes(id)) return
    const flags = value?.activeFlags
    const needsInput = value?.type === 'active' && Array.isArray(flags) &&
      (flags.includes('waitingOnApproval') || flags.includes('waitingOnUserInput'))
    if (needsInput === waiting.has(id)) return
    if (needsInput) waiting.add(id)
    else waiting.delete(id)
    changed()
  }

  function refresh() {
    if (!ready || socket?.readyState !== WebSocket.OPEN || !active.length) return
    requestedAt = Date.now()
    socket.send(JSON.stringify({
      id: ++request, method: 'thread/list',
      params: { useStateDbOnly: true, currentAccountOnly: true, includedThreadIds: active, limit: active.length },
    }))
  }

  function start() {
    const now = Date.now()
    if (socket || now < nextAttempt || stopped) return
    nextAttempt = now + 15_000
    const info = statSync(directory, { throwIfNoEntry: false })
    if (!info || (info.mtimeMs === lastSocket && now - requestedAt < 120_000)) return
    if (!readdirSync(directory).includes('app-server-control.sock')) return
    lastSocket = info.mtimeMs
    requestedAt = now
    const client = new WebSocket('ws://localhost/', {
      createConnection: () => dial(path), handshakeTimeout: 3000, maxPayload: 4 << 20,
    })
    socket = client
    const timeout = setTimeout(() => client.terminate(), 5000)
    client.on('open', () => client.send(JSON.stringify({
      id: 0, method: 'initialize', params: { clientInfo: { name: 'bb_pets', title: 'BB Pets', version: '1' } },
    })))
    client.on('message', data => {
      if (stopped) return
      let message
      try { message = JSON.parse(data.toString()) } catch { return }
      if (message?.id === 0 && message.result) {
        clearTimeout(timeout)
        client.send(JSON.stringify({ method: 'initialized', params: {} }))
        ready = true
        refresh()
      } else if (message?.method === 'thread/status/changed') {
        status(message.params?.threadId, message.params?.status)
      } else if (message?.id === request && Array.isArray(message.result?.data)) {
        for (const row of message.result.data) status(row?.id, row?.status)
      }
    })
    client.on('error', () => client.terminate())
    client.on('close', () => {
      clearTimeout(timeout)
      socket = undefined
      ready = false
      if (waiting.size && !stopped) {
        waiting.clear()
        changed()
      }
    })
  }

  return {
    waiting,
    track(ids: string[]) {
      const next = ids.slice(0, 100)
      const different = active.length !== next.length || next.some((id, i) => id !== active[i])
      active = next
      for (const id of waiting) if (!active.includes(id)) waiting.delete(id)
      if (!active.length) return
      try {
        start()
        if (different || Date.now() - requestedAt >= 10_000) refresh()
      } catch {
        nextAttempt = Date.now() + 120_000
      }
    },
    stop() {
      stopped = true
      socket?.terminate()
    },
  }
}
