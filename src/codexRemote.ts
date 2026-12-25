import { createHash } from 'node:crypto'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'
import { activeStatus, desktopEvents, type DesktopEvent } from './codexEvents.ts'
import { threadTitle, type PetThread } from './petThread.ts'

const day = 86_400_000
const uuid = /^[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}$/i

function hash(parts: string[]) {
  return createHash('sha256').update(JSON.stringify(parts)).digest('hex')
}

function receipts(setting: (key: string) => unknown, accounts: () => string[]) {
  const owner = setting('electron-renderer-content-owner')
  const state = setting('electron-thread-read-state-v1') as { unreadByIdentity?: Record<string, unknown> } | undefined
  const identities = state?.unreadByIdentity
  const unread = new Map<string, Set<string>>()
  let identity: string
  if (owner !== undefined) {
    if (typeof owner !== 'string' || !/^[a-f0-9]{64}$/.test(owner)) return unread
    const prefs = setting('electron-account-remote-preference:remote-connection-auto-connect-by-host-id:' + owner)
    if (prefs && typeof prefs === 'object') {
      for (const id of Object.keys(prefs)) unread.set(id, new Set())
    }
    const account = accounts().map(id => id.split(':')).find(([kind, account, user]) =>
      kind === 'chatgpt' && account && user && hash([user, account]) === owner)
    if (!account) return unread
    identity = hash(account)
  } else {
    const keys = Object.keys(identities ?? {})
    if (keys.length !== 1) return unread
    identity = keys[0]
  }
  const hosts = identities?.[identity]
  if (!hosts || typeof hosts !== 'object') return unread
  for (const [key, ids] of Object.entries(hosts)) {
    const hostId = key.replace(/:[a-f0-9]{64}$/i, '')
    if (hostId === key || hostId === 'local' || !Array.isArray(ids)) continue
    const set = unread.get(hostId) ?? new Set<string>()
    for (const id of ids) if (typeof id === 'string' && uuid.test(id)) set.add(id)
    unread.set(hostId, set)
  }
  return unread
}

export function openRemoteCodex(home: string, showTitles: boolean, logs?: string[]) {
  const { DatabaseSync } = process.getBuiltinModule('node:sqlite')
  const db = new DatabaseSync(join(home, 'sqlite', 'codex.db'), { readOnly: true })
  try {
    const global = pathToFileURL(join(home, '.codex-global-state.sqlite'))
    global.searchParams.set('mode', 'ro')
    db.prepare('ATTACH DATABASE ? AS desktop').run(global.href)
    db.exec('PRAGMA query_only=ON; PRAGMA trusted_schema=OFF')
    const catalogVersion = db.prepare('PRAGMA main.data_version')
    const globalVersion = db.prepare('PRAGMA desktop.data_version')
    const state = db.prepare("SELECT value FROM desktop.settings WHERE scope = 'global' AND key = ?")
    const accounts = db.prepare(`
      SELECT host_id FROM local_thread_catalog_hosts WHERE host_kind = 'chatgpt'
      UNION ALL
      SELECT 'chatgpt:' || json_extract(value, '$.accountId') || ':' || json_extract(value, '$.userId')
        FROM desktop.settings WHERE scope = 'global' AND key = 'environment-catalog-cache-v2'
    `)
    const hosts = db.prepare("SELECT host_id FROM local_thread_catalog_hosts WHERE host_kind IN ('remote-control', 'ssh', 'wsl')")
    function setting(key: string) {
      const value = state.get(key)?.value
      return typeof value === 'string' ? JSON.parse(value) : undefined
    }
    const rows = db.prepare(`
      SELECT c.host_id, c.thread_id, ${showTitles ? 'substr(c.display_title, 1, 512)' : "''"} AS label,
             c.source_updated_at, c.source_recency_at,
             (c.originator IN ('Codex Desktop', 'codex_work_desktop') OR c.originator IS NULL) AS desktop_origin,
             EXISTS (SELECT 1 FROM local_thread_catalog AS other
                      WHERE other.thread_id = c.thread_id AND other.host_id != c.host_id
                        AND other.missing_candidate = 0) AS ambiguous
        FROM local_thread_catalog AS c
       WHERE c.missing_candidate = 0
         AND (c.source_kind = 'vscode' OR (c.source_kind = 'custom' AND c.source_detail = 'chatgpt'))
         AND (c.thread_source IS NULL OR c.thread_source = 'user')
         AND c.host_id IN (SELECT value FROM json_each(?))
         AND c.thread_id IN (SELECT value FROM json_each(?))
       ORDER BY c.host_id, c.thread_id
    `)
    const desktop = desktopEvents(logs)
    const finished = new WeakSet<DesktopEvent>()
    let unread = new Map<string, Set<string>>()
    let lastVersions = ''
    let previous = ''
    return {
      read(now: number, activity = desktop.poll(now)): PetThread[] | undefined {
        const versions = [catalogVersion.get()?.data_version, globalVersion.get()?.data_version].join('/')
        if (versions !== lastVersions) {
          unread = receipts(setting, () => accounts.all().map(row => String(row.host_id)))
          const known = new Set(hosts.all().map(row => row.host_id))
          for (const host of unread.keys()) if (!known.has(host)) unread.delete(host)
          lastVersions = versions
        }
        const version = versions + '/' + Math.floor(now / 60_000)
        if ((!unread.size || !activity.changed) && previous === version) return
        const threads: PetThread[] = []
        if (!unread.size) {
          previous = version
          return threads
        }
        const ids = new Set(activity.events.keys())
        for (const set of unread.values()) for (const id of set) ids.add(id)
        for (const row of rows.all(JSON.stringify([...unread.keys()]), JSON.stringify([...ids]))) {
          const { host_id: hostId, thread_id: id } = row
          if (typeof id !== 'string' || !uuid.test(id) || typeof hostId !== 'string' || !hostId ||
              hostId === 'local' || Buffer.byteLength(hostId) > 512 || /[\x00-\x1f\x7f]/.test(hostId)) continue
          const host = unread.get(hostId)
          if (!host) continue
          const updated = Math.round(Number(row.source_updated_at) * 1000)
          const recency = Math.round(Number(row.source_recency_at) * 1000) || updated
          let event = row.ambiguous ? undefined : activity.events.get(id)
          if (event && recency > event.at + 5000) event = undefined
          if (!row.desktop_origin && !event?.start) continue
          if (!Number.isSafeInteger(updated) || !Number.isSafeInteger(recency)) continue
          let status: PetThread['status']
          let updatedAtMs = updated
          if (host.has(id)) {
            status = 'review'
            if (event) finished.add(event)
          } else {
            if (!event || finished.has(event)) continue
            const active = activeStatus(event)
            if (!active) continue
            status = active
            updatedAtMs = event.at
          }
          if (updatedAtMs <= now - 7 * day || updatedAtMs > now + 60_000) continue
          const turnKey = String(event?.start ?? recency)
          threads.push({ harness: 'codex', hostId, id, status, title: threadTitle(String(row.label ?? '')),
            turnKey, resumeKey: status === 'review' ? String(recency) : turnKey, updatedAtMs })
        }
        previous = version
        return threads
      },
      close: () => db.close(),
    }
  } catch (error) {
    db.close()
    throw error
  }
}
