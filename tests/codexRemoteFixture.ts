import { mkdirSync } from 'node:fs'
import { join } from 'node:path'
import { DatabaseSync } from 'node:sqlite'
import { second } from './codexFixture.ts'

export function remoteFixture(home: string) {
  const identity = 'a'.repeat(64)
  const hostId = 'remote-control:demo'
  mkdirSync(join(home, 'sqlite'), { recursive: true })
  const catalog = new DatabaseSync(join(home, 'sqlite', 'codex.db'))
  const settings = new DatabaseSync(join(home, '.codex-global-state.sqlite'))
  catalog.exec(`
    PRAGMA journal_mode=WAL;
    CREATE TABLE local_thread_catalog_hosts(host_id TEXT PRIMARY KEY, host_kind TEXT);
    CREATE TABLE local_thread_catalog(host_id TEXT, thread_id TEXT, display_title TEXT,
      source_created_at INTEGER, source_recency_at INTEGER, source_updated_at INTEGER,
      source_kind TEXT DEFAULT 'vscode', source_detail TEXT, thread_source TEXT DEFAULT 'user', originator TEXT DEFAULT 'Codex Desktop',
      missing_candidate INTEGER DEFAULT 0, PRIMARY KEY(host_id, thread_id))`)
  catalog.prepare("INSERT INTO local_thread_catalog_hosts VALUES (?, 'remote-control')").run(hostId)
  settings.exec('CREATE TABLE settings(scope TEXT, key TEXT, value TEXT, PRIMARY KEY(scope, key))')
  function setUnread(threadIds: string[]) {
    const state = { version: 1, unreadByIdentity: { [identity]: { [hostId + ':' + 'b'.repeat(64)]: threadIds } } }
    settings.prepare("INSERT OR REPLACE INTO settings VALUES ('global', 'electron-thread-read-state-v1', ?)").run(JSON.stringify(state))
  }
  function put(threadId: string, title: string) {
    catalog.prepare(`INSERT OR REPLACE INTO local_thread_catalog
      (host_id, thread_id, display_title, source_created_at, source_recency_at, source_updated_at)
      VALUES (?, ?, ?, ?, ?, ?)`).run(hostId, threadId, title, second, second, second)
  }
  function close() {
    settings.close()
    catalog.close()
  }
  return { catalog, settings, hostId, identity, setUnread, put, close }
}
