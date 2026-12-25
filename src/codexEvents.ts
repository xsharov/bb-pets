import { closeSync, fstatSync, openSync, readdirSync, readSync, statSync } from 'node:fs'
import { homedir } from 'node:os'
import { join } from 'node:path'

const day = 86_400_000
const routed = ' info [AppServerConnection] response_routed '
const notice = ' info [electron-message-handler] [desktop-notifications] '

export function desktopLogs() {
  if (process.platform === 'darwin') return [join(homedir(), 'Library', 'Logs', 'com.openai.codex')]
  const local = process.env.LOCALAPPDATA || join(homedir(), 'AppData', 'Local')
  return [
    join(local, 'Packages', 'OpenAI.Codex_2p2nqsd0c76g0', 'LocalCache', 'Local', 'Codex', 'Logs'),
    join(local, 'Codex', 'Logs'),
  ]
}

function action(line: string) {
  if (line.startsWith(routed, 24) && line.includes(' errorCode=null ')) {
    switch (/ method=([^ ]+)/.exec(line)?.[1]) {
      case 'turn/start': return 'start'
      case 'turn/steer': return 'steer'
      case 'turn/interrupt': return 'interrupt'
      case 'thread/readState/update': return 'read'
    }
  }
  if (line.startsWith(notice, 24)) {
    const body = line.slice(24 + notice.length)
    if (body.startsWith('received turn-complete ')) return 'complete'
    if (body.startsWith('show notification ')) {
      switch (/ kind=([^ ]+)/.exec(body)?.[1]) {
        case 'permission': case 'question': return 'waiting'
        case 'turn-complete': return 'complete'
      }
    }
  }
}

export type DesktopEvent = { action: NonNullable<ReturnType<typeof action>>, at: number, start?: number }
export type DesktopActivity = { events: ReadonlyMap<string, DesktopEvent>, changed: boolean }

export function activeStatus(event: DesktopEvent) {
  if (event.action === 'waiting') return 'waiting'
  if (event.action === 'start' || event.action === 'steer') return 'running'
}

function recentFiles(roots: string[], now: number) {
  const files: { path: string, modified: number }[] = []
  for (const root of roots) {
    for (const time of [now, now - day]) {
      const directory = join(root, ...new Date(time).toISOString().slice(0, 10).split('-'))
      try {
        for (const entry of readdirSync(directory, { withFileTypes: true })) {
          if (!entry.isFile() || !/^codex-desktop-.*\.log$/.test(entry.name)) continue
          const path = join(directory, entry.name)
          const stat = statSync(path, { throwIfNoEntry: false })
          if (stat && stat.mtimeMs > now - day) files.push({ path, modified: stat.mtimeMs })
        }
      } catch {}
    }
  }
  return files.sort((a, b) => b.modified - a.modified).slice(0, 32).map(f => f.path)
}

function readTail(path: string, offset: number, accept: (line: string) => void) {
  const file = openSync(path, 'r')
  try {
    const { size } = fstatSync(file)
    if (size === offset) return offset
    const from = Math.max(size > offset ? offset : 0, size - (8 << 20))
    const data = Buffer.allocUnsafe(size - from)
    const length = readSync(file, data, 0, data.length, from)
    const end = data.subarray(0, length).lastIndexOf(10)
    if (end < 0) return size - from > 8192 ? size : from
    let start = 0
    while (start <= end) {
      const next = data.indexOf(10, start)
      if (next - start <= 8192) {
        const line = data.subarray(start, next)
        if (line.includes(' conversationId=')) accept(line.toString().trimEnd())
      }
      start = next + 1
    }
    return from + start
  } finally { closeSync(file) }
}

export function desktopEvents(roots = desktopLogs()) {
  const events = new Map<string, DesktopEvent>()
  const offsets = new Map<string, number>()
  let rescan = 0
  return {
    poll(now: number): DesktopActivity {
      if (now >= rescan) {
        const paths = recentFiles(roots, now)
        for (const path of offsets.keys()) if (!paths.includes(path)) offsets.delete(path)
        for (const path of paths) if (!offsets.has(path)) offsets.set(path, 0)
        rescan = now + 10_000
      }
      const pending: [string, DesktopEvent][] = []
      let budget = 16 << 20
      for (const [path, offset] of offsets) {
        if (budget <= 0) break
        try {
          const next = readTail(path, offset, line => {
            const kind = action(line)
            if (!kind) return
            const id = / conversationId=([0-9a-f-]{36})(?: |$)/i.exec(line)?.[1]
            const at = Date.parse(line.slice(0, 24))
            if (id && at > now - day && at <= now + 60_000) pending.push([id, { action: kind, at }])
          })
          budget -= Math.min(8 << 20, next >= offset ? next - offset : next)
          offsets.set(path, next)
        } catch { offsets.delete(path) }
      }
      let changed = false
      for (const [id, event] of pending.sort((a, b) => a[1].at - b[1].at)) {
        const prior = events.get(id)
        if (prior && prior.at >= event.at) continue
        event.start = event.action === 'start' ? event.at : prior?.start
        events.set(id, event)
        changed = true
      }
      for (const [id, event] of events) {
        if (event.at <= now - day) {
          events.delete(id)
          changed = true
        }
      }
      return { events, changed }
    },
  }
}
