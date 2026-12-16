import { mkdtempSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { DatabaseSync } from 'node:sqlite'
import type { TestContext } from 'node:test'

export const id = (n: number) => '01980932-c845-7123-abcd-' + String(n).padStart(12, '0')
export const second = Math.floor(Date.now() / 1000)
export const now = second * 1000

export function temporaryHome(t: TestContext, beforeCleanup?: () => void) {
  const home = mkdtempSync(join(tmpdir(), 'bb pets #'))
  t.after(() => {
    beforeCleanup?.()
    rmSync(home, { recursive: true, force: true, maxRetries: 8, retryDelay: 100 })
  })
  return home
}

export function fixture(t: TestContext, beforeCreate?: (home: string) => void) {
  const home = temporaryHome(t, () => {
    state.close()
    history.close()
  })
  beforeCreate?.(home)
  const state = new DatabaseSync(join(home, 'state_5.sqlite'))
  const history = new DatabaseSync(join(home, 'thread_history_1.sqlite'))
  state.exec(`
    PRAGMA journal_mode=WAL;
    CREATE TABLE threads (id TEXT PRIMARY KEY, title TEXT, name TEXT, rollout_path TEXT, source TEXT DEFAULT 'vscode',
      thread_source TEXT DEFAULT 'user', originator TEXT DEFAULT 'Codex Desktop', updated_at INTEGER,
      archived INTEGER DEFAULT 0, attached_thread_parent_id TEXT);
    CREATE TABLE thread_read_receipts(thread_id TEXT PRIMARY KEY, first_unread_turn TEXT)`)
  history.exec(`
    PRAGMA journal_mode=WAL;
    CREATE TABLE thread_turns (thread_id TEXT, turn_id TEXT, rollout_ordinal INTEGER, status TEXT,
      started_at INTEGER, completed_at INTEGER, UNIQUE(thread_id, rollout_ordinal))`)
  function put(n: number, status: string, unread = false, age = 0, turn = 1) {
    state.prepare('INSERT OR IGNORE INTO threads(id, name, title, updated_at) VALUES (?, ?, ?, ?)')
      .run(id(n), ' Build\n  desktop ', 'Fallback', second - age)
    state.prepare('INSERT OR REPLACE INTO thread_read_receipts VALUES (?, ?)').run(id(n), unread ? 'unread' : null)
    history.prepare('INSERT OR REPLACE INTO thread_turns VALUES (?, ?, ?, ?, ?, ?)')
      .run(id(n), 'turn-' + turn, turn, status, second - age, status === 'inProgress' ? null : second - age)
  }
  return { home, put, state, history }
}
