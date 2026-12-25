import { existsSync } from 'node:fs'
import { homedir } from 'node:os'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'
import { activeStatus, desktopEvents, type DesktopActivity } from './codexEvents.ts'
import { observeCodex } from './codexLive.ts'
import { openRemoteCodex } from './codexRemote.ts'
import { threadTitle, type PetThread } from './petThread.ts'

const day = 86_400_000
const historyGraceMs = 120_000
const startWindowMs = 2000
const uuid = /^[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}$/i
const splitRollout = /-([0-9a-f-]{36})_([0-9a-f-]{36})\.jsonl$/i

export function openCodex(home: string, showTitles: boolean) {
  const { DatabaseSync } = process.getBuiltinModule('node:sqlite')
  const db = new DatabaseSync(join(home, 'state_5.sqlite'), { readOnly: true })
  try {
    const history = pathToFileURL(join(home, 'thread_history_1.sqlite'))
    history.searchParams.set('mode', 'ro')
    db.prepare('ATTACH DATABASE ? AS history').run(history.href)
    db.exec('PRAGMA query_only=ON; PRAGMA trusted_schema=OFF')
    db.function('rollout_id', { deterministic: true }, (id, path) => {
      const match = typeof path === 'string' && splitRollout.exec(path)
      return match && match[1] === id && uuid.test(match[2]) ? match[2] : id
    })
    const stateVersion = db.prepare('PRAGMA main.data_version')
    const historyVersion = db.prepare('PRAGMA history.data_version')
    const rows = db.prepare(`
      SELECT t.id, ${showTitles ? "substr(coalesce(nullif(t.name, ''), t.title), 1, 512)" : "''"} AS label,
             t.originator IN ('Codex Desktop', 'codex_work_desktop') AS desktop_origin,
             t.updated_at, u.turn_id, u.started_at, u.completed_at,
             CASE WHEN u.status = 'inProgress' AND t.updated_at >= ? THEN 'running'
                  WHEN u.status = 'completed' AND r.first_unread_turn IS NOT NULL THEN 'review'
                  WHEN u.status = 'failed' AND r.first_unread_turn IS NOT NULL THEN 'failed'
             END AS card_status
        FROM threads AS t
        LEFT JOIN history.thread_turns AS u ON u.rowid = (
          SELECT rowid FROM history.thread_turns
           WHERE thread_id = rollout_id(t.id, t.rollout_path) ORDER BY rollout_ordinal DESC LIMIT 1
        )
        LEFT JOIN thread_read_receipts AS r ON r.thread_id = t.id
       WHERE t.archived = 0 AND t.updated_at >= ?
         AND ((desktop_origin AND card_status IS NOT NULL) OR t.id IN (SELECT value FROM json_each(?)))
         AND t.source IN ('vscode', '{"custom":"chatgpt"}')
         AND (t.thread_source IS NULL OR t.thread_source = 'user')
         AND t.attached_thread_parent_id IS NULL
       ORDER BY t.id
    `)
    let previous = ''
    let pendingExpiry = Infinity
    return {
      read(now: number, activity?: DesktopActivity): PetThread[] | undefined {
        const version = [stateVersion.get()?.data_version, historyVersion.get()?.data_version, Math.floor(now / 60_000)].join('/')
        if (previous === version && !activity?.changed && now < pendingExpiry) return
        pendingExpiry = Infinity
        const starts: string[] = []
        for (const [id, event] of activity?.events ?? []) {
          if (event.start) starts.push(id)
        }
        const threads: PetThread[] = []
        const recent = Math.floor((now - day) / 1000)
        const oldest = Math.floor((now - 7 * day) / 1000)
        for (const row of rows.all(recent, oldest, JSON.stringify(starts))) {
          if (typeof row.id !== 'string' || !uuid.test(row.id)) continue
          const event = activity?.events.get(row.id)
          const start = event?.start
          const startedAtMs = Number(row.started_at) * 1000
          const sameTurn = start !== undefined && start >= startedAtMs && start < startedAtMs + startWindowMs
          const pending = event && activeStatus(event)
          if (pending && start && start + historyGraceMs > now && start >= startedAtMs + startWindowMs &&
              Math.floor(start / 1000) > Number(row.completed_at) && start <= Number(row.updated_at) * 1000 + 5000) {
            pendingExpiry = Math.min(pendingExpiry, start + historyGraceMs)
            threads.push({ harness: 'codex', id: row.id, title: threadTitle(String(row.label ?? '')),
              status: pending, turnKey: String(start), resumeKey: String(start), updatedAtMs: start })
            continue
          }
          if (!row.desktop_origin && !sameTurn) continue
          if (typeof row.turn_id !== 'string' || !row.turn_id) continue
          const status = row.card_status
          if (status !== 'running' && status !== 'review' && status !== 'failed') continue
          const updatedAtMs = Number(row.completed_at ?? row.started_at ?? row.updated_at) * 1000
          if (!Number.isSafeInteger(updatedAtMs) || updatedAtMs <= now - (status === 'failed' ? day / 24 : 7 * day)) continue
          threads.push({
            harness: 'codex', id: row.id, title: threadTitle(String(row.label ?? '')), status,
            turnKey: sameTurn ? String(start) : row.turn_id, resumeKey: row.turn_id, updatedAtMs,
          })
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

function source(open: () => ReturnType<typeof openCodex> | undefined, warn: () => void) {
  let index: ReturnType<typeof openCodex> | undefined
  let failures = 0
  let retry = 0
  return {
    rows: [] as PetThread[],
    poll(now: number, activity: DesktopActivity) {
      if (now < retry) return false
      try {
        index ??= open()
        if (!index) {
          retry = now + 30_000
          const changed = this.rows.length > 0
          this.rows = []
          return changed
        }
        const next = index.read(now, activity)
        if (next) this.rows = next
        failures = 0
        return !!next
      } catch {
        index?.close()
        index = undefined
        if (!failures++) warn()
        retry = now + Math.min(30_000, failures * 3000)
        if (failures < 3 || !this.rows.length) return false
        this.rows = []
        return true
      }
    },
    close: () => index?.close(),
  }
}

export function watchCodex(
  showTitles: boolean, publish: (rows: PetThread[]) => void, warn: (message: string) => void,
  home = process.env.CODEX_HOME || join(homedir(), '.codex'), logs?: string[],
) {
  const desktop = desktopEvents(logs)
  const local = source(() => openCodex(home, showTitles),
    () => warn('Codex Desktop thread metadata is unavailable. Retrying locally.'))
  const remote = source(() => existsSync(join(home, 'sqlite', 'codex.db')) ? openRemoteCodex(home, showTitles) : undefined,
    () => warn('Remote Codex thread metadata is unavailable. Retrying locally.'))
  let previous = ''
  let timer: ReturnType<typeof setTimeout>
  const live = observeCodex(home, emit)

  function emit() {
    const next = local.rows.map(row => row.status === 'running' && live.waiting.has(row.id)
      ? { ...row, status: 'waiting' as const } : row)
    next.push(...remote.rows)
    const snapshot = JSON.stringify(next)
    if (previous === snapshot) return
    previous = snapshot
    publish(next)
  }

  function poll() {
    const now = Date.now()
    const activity = desktop.poll(now)
    const localChange = local.poll(now, activity)
    const remoteChange = remote.poll(now, activity)
    live.track(local.rows.filter(row => row.status === 'running').map(row => row.id))
    if (localChange || remoteChange) emit()
    timer = setTimeout(poll, 1500)
  }

  poll()
  return () => {
    clearTimeout(timer)
    live.stop()
    local.close()
    remote.close()
  }
}
