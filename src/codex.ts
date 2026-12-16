import { homedir } from 'node:os'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'
import { observeCodex } from './codexLive.ts'
import { threadTitle, type PetThread } from './petThread.ts'

const day = 86_400_000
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
             u.turn_id, u.status, coalesce(u.completed_at, u.started_at, t.updated_at) AS time
        FROM threads AS t
        JOIN history.thread_turns AS u ON u.rowid = (
          SELECT rowid FROM history.thread_turns
           WHERE thread_id = rollout_id(t.id, t.rollout_path) ORDER BY rollout_ordinal DESC LIMIT 1
        )
        LEFT JOIN thread_read_receipts AS r ON r.thread_id = t.id
       WHERE t.archived = 0 AND t.updated_at >= ?
         AND t.originator IN ('Codex Desktop', 'codex_work_desktop')
         AND t.source IN ('vscode', '{"custom":"chatgpt"}')
         AND (t.thread_source IS NULL OR t.thread_source = 'user')
         AND t.attached_thread_parent_id IS NULL
         AND ((u.status = 'inProgress' AND t.updated_at >= ?)
              OR (u.status IN ('completed', 'failed') AND r.first_unread_turn IS NOT NULL))
       ORDER BY t.id
    `)
    let previous = ''
    return {
      read(now: number): PetThread[] | undefined {
        const version = [stateVersion.get()?.data_version, historyVersion.get()?.data_version, Math.floor(now / 60_000)].join('/')
        if (previous === version) return
        const threads: PetThread[] = []
        for (const row of rows.all(Math.floor((now - 7 * day) / 1000), Math.floor((now - day) / 1000))) {
          if (typeof row.id !== 'string' || !uuid.test(row.id) || typeof row.turn_id !== 'string' || !row.turn_id) continue
          const updatedAtMs = Number(row.time) * 1000
          const status = row.status === 'inProgress' ? 'running' : row.status === 'failed' ? 'failed' : 'review'
          if (!Number.isSafeInteger(updatedAtMs) || updatedAtMs <= now - (status === 'failed' ? day / 24 : 7 * day)) continue
          threads.push({
            harness: 'codex', id: row.id, title: threadTitle(String(row.label ?? '')), status,
            turnKey: row.turn_id, resumeKey: row.turn_id, updatedAtMs,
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

export function watchCodex(
  showTitles: boolean, publish: (rows: PetThread[]) => void, warn: (message: string) => void,
  home = process.env.CODEX_HOME || join(homedir(), '.codex'),
) {
  let index: ReturnType<typeof openCodex> | undefined
  let rows: PetThread[] = []
  let previous = ''
  let failures = 0
  let timer: ReturnType<typeof setTimeout>
  const live = observeCodex(home, emit)

  function emit() {
    const next = rows.map(row => row.status === 'running' && live.waiting.has(row.id)
      ? { ...row, status: 'waiting' as const } : row)
    const snapshot = JSON.stringify(next)
    if (previous === snapshot) return
    previous = snapshot
    publish(next)
  }

  function poll() {
    try {
      index ??= openCodex(home, showTitles)
      const next = index.read(Date.now())
      if (next) rows = next
      live.track(rows.filter(row => row.status === 'running').map(row => row.id))
      if (next) emit()
      failures = 0
    } catch {
      index?.close()
      index = undefined
      if (!failures++) warn('Codex Desktop thread metadata is unavailable. Retrying locally.')
      if (failures >= 3 && rows.length) {
        rows = []
        live.track([])
        emit()
      }
    }
    timer = setTimeout(poll, failures ? Math.min(30_000, failures * 3000) : 1500)
  }

  poll()
  return () => {
    clearTimeout(timer)
    live.stop()
    index?.close()
  }
}
