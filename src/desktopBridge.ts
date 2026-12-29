import { createHash } from 'node:crypto'
import { readFileSync, unwatchFile, watchFile } from 'node:fs'
import type { IncomingMessage } from 'node:http'
import { homedir } from 'node:os'
import { join } from 'node:path'
import { WebSocket, WebSocketServer } from 'ws'
import { z } from 'zod'
import { bridgePath, bridgePort } from './bridgeAddress.ts'
import { threadTitle, type PetThread } from './petThread.ts'

const snapshot = z.object({
  watch: z.number().int(),
  threads: z.array(z.object({
    id: z.string().min(1).max(200),
    title: z.string().max(360),
    status: z.enum(['running', 'waiting', 'failed', 'review']),
    activity: z.enum(['agent', 'command', 'planning', 'starting', 'stopping', 'queued', 'host', 'workflow']).optional(),
    turnKey: z.string().min(1).max(64),
    resumeKey: z.string().min(1).max(64),
    updatedAtMs: z.number().int().nonnegative(),
  })),
})

function targetFile() {
  const root = process.platform === 'darwin' ? join(homedir(), 'Library', 'Application Support')
    : process.env.APPDATA || join(homedir(), 'AppData', 'Roaming')
  return join(root, 'bb', 'server-target.json')
}

function readTarget(path: string) {
  try {
    const data = JSON.parse(readFileSync(path, 'utf8'))
    if (data.target === 'builtin') return null
    if (data.target !== 'connect' && data.target !== 'custom') return undefined
    const url = new URL(data.target === 'connect' ? data.connectServer.url : data.customServerUrl)
    if (url.protocol === 'https:' || url.protocol === 'http:') return url.origin
  } catch (error) {
    if ((error as NodeJS.ErrnoException).code === 'ENOENT') return null
  }
  return undefined
}

export type DesktopBridge = ReturnType<typeof startDesktopBridge>

export function startDesktopBridge(toggle: () => void, warn: (message: string) => void,
  path = targetFile(), port = bridgePort) {
  let origin = readTarget(path)
  let changed: ((remote: boolean) => void) | undefined
  let publish: ((threads: PetThread[]) => void) | undefined
  let showTitles = false
  let localLaunch: boolean | undefined
  let watch = 0
  let leader: WebSocket | undefined
  let prefix = ''
  const clients = new Set<WebSocket>()

  function refresh() {
    const next = readTarget(path)
    if (next === origin) return
    origin = next
    leader = undefined
    for (const client of clients) client.terminate()
    clients.clear()
    changed?.(origin !== null)
  }

  function requestSnapshot() {
    watch++
    leader?.send(JSON.stringify({ watch, enabled: !!publish, showTitles }))
  }

  const server = new WebSocketServer({
    host: '127.0.0.1', port, path: bridgePath, maxPayload: 4 << 20,
    verifyClient({ req }: { req: IncomingMessage }) {
      refresh()
      return !!origin && req.headers.origin === origin && req.headers.host === '127.0.0.1:' + req.socket.localPort
    },
  })
  server.on('error', () => warn('BB Pets could not listen for BB Desktop on localhost.'))
  server.on('connection', socket => {
    clients.add(socket)
    socket.on('error', () => socket.terminate())
    if (localLaunch !== undefined) socket.send(JSON.stringify({ localLaunch }))
    socket.on('close', () => {
      clients.delete(socket)
      if (leader !== socket) return
      publish?.([])
      leader = clients.values().next().value
      requestSnapshot()
    })
    socket.on('message', (data, binary) => {
      if (binary || !clients.has(socket)) return
      let message
      try { message = JSON.parse(data.toString()) } catch { return }
      if (message?.toggle === true) {
        refresh()
        if (!clients.has(socket)) return
        try {
          toggle()
          socket.send(JSON.stringify({ toggled: true }))
        } catch {
          socket.send(JSON.stringify({ toggled: false }))
        }
        return
      }
      if (!publish || leader !== socket || message?.watch !== watch) return
      const result = snapshot.safeParse(message)
      if (!result.success) return
      publish(result.data.threads.map(row => ({
        ...row, harness: 'bb', id: prefix + row.id, title: showTitles ? threadTitle(row.title) : '',
      })))
    })
    if (!leader) {
      leader = socket
      prefix = 'remote:' + createHash('sha256').update(origin!).digest('hex').slice(0, 24) + ':'
      requestSnapshot()
    }
  })
  watchFile(path, { interval: 400, persistent: false }, refresh)

  return {
    localLaunch(available: boolean) {
      localLaunch = available
      for (const client of clients) client.send(JSON.stringify({ localLaunch }))
    },
    listen(callback: (remote: boolean) => void) {
      changed = callback
      callback(origin !== null)
      return () => { changed = undefined }
    },
    watchRemote(titles: boolean, callback: (rows: PetThread[]) => void) {
      publish = callback
      showTitles = titles
      requestSnapshot()
      return () => {
        publish = undefined
        requestSnapshot()
      }
    },
    navigate(id?: string) {
      if (id && !id.startsWith(prefix)) return
      leader?.send(JSON.stringify(id ? { open: id.slice(prefix.length) } : { newThread: true }))
    },
    close() {
      unwatchFile(path, refresh)
      leader = undefined
      for (const client of clients) client.terminate()
      clients.clear()
      server.close()
    },
  }
}
