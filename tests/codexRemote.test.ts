import assert from 'node:assert/strict'
import { createHash } from 'node:crypto'
import { appendFileSync, mkdirSync, readdirSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { test, type TestContext } from 'node:test'
import { watchCodex } from '../src/codex.ts'
import { openRemoteCodex } from '../src/codexRemote.ts'
import type { PetThread } from '../src/petThread.ts'
import { fixture, id, now, second, temporaryHome } from './codexFixture.ts'
import { remoteFixture } from './codexRemoteFixture.ts'

const day = 86_400_000
const digest = (...parts: string[]) => createHash('sha256').update(JSON.stringify(parts)).digest('hex')

function desktopLog(home: string) {
  const directory = join(home, ...new Date(now).toISOString().slice(0, 10).split('-'))
  mkdirSync(directory, { recursive: true })
  return join(directory, 'codex-desktop-test.log')
}

function setup(t: TestContext, showTitles = true) {
  const home = temporaryHome(t, () => {
    index.close()
    remote.close()
  })
  const remote = remoteFixture(home)
  const index = openRemoteCodex(home, showTitles, [home])
  const log = desktopLog(home)
  const write = (key: string, value: unknown) =>
    remote.settings.prepare("INSERT OR REPLACE INTO settings VALUES ('global', ?, ?)").run(key, JSON.stringify(value))
  return { ...remote, home, log, index, write }
}

function rpc(time: number, method: string, thread = 1) {
  return new Date(time).toISOString() + ' info [AppServerConnection] response_routed broadcastFallback=false' +
    ' conversationId=' + id(thread) + ' durationMs=50 errorCode=null hadPending=true method=' + method + ' requestId=test\n'
}

function notice(time: number, kind: string) {
  return new Date(time).toISOString() + ' info [electron-message-handler] [desktop-notifications] show notification' +
    ' conversationId=' + id(1) + ' kind=' + kind + ' rendererWindowFocused=false\r\n'
}

test('shows local starts before history catches up and keeps one card when the turn arrives', t => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now })
  const { home, put, history } = fixture(t)
  const log = desktopLog(home)
  for (let n = 1; n <= 4; n++) put(n, 'completed')
  history.exec(`UPDATE thread_turns SET started_at=${second - 60}, completed_at=${second - 30}`)
  history.prepare('DELETE FROM thread_turns WHERE thread_id=?').run(id(1))
  writeFileSync(log, [1, 2, 3].map(n => rpc(now - 950, 'turn/start', n)).join('') +
    rpc(now - 400, 'turn/interrupt', 3) + rpc(now - 800, 'turn/start', 4) + rpc(now - 100, 'thread/readState/update', 4))
  const snapshots: PetThread[][] = []
  const stop = watchCodex(true, rows => snapshots.push(rows), assert.fail, home, [home])
  try {
    const first = snapshots[0]
    assert.deepEqual(first.map(row => [row.id, row.status, row.title]), [
      [id(1), 'running', 'Build desktop'], [id(2), 'running', 'Build desktop'],
    ])
    put(1, 'inProgress', false, 1, 2)
    appendFileSync(log, rpc(now + 1000, 'turn/interrupt', 2))
    t.mock.timers.tick(1500)
    assert.deepEqual(snapshots.at(-1), [{ ...first[0], resumeKey: 'turn-2', updatedAtMs: now - 1000 }])
    put(1, 'completed', false, 1, 2)
    t.mock.timers.tick(1500)
    assert.deepEqual(snapshots.at(-1), [])
  } finally { stop() }
})

test('one Desktop log updates both sources and an unconfirmed local start expires', t => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now })
  const { home, put, history } = fixture(t)
  const remote = remoteFixture(home)
  const log = desktopLog(home)
  put(1, 'inProgress')
  history.exec('DELETE FROM thread_turns')
  remote.put(id(2), 'Remote')
  remote.setUnread([])
  writeFileSync(log, rpc(now - 119_000, 'turn/start') + notice(now - 100, 'permission') + rpc(now, 'turn/start', 2))
  const snapshots: PetThread[][] = []
  const stop = watchCodex(false, rows => snapshots.push(rows), assert.fail, home, [home])
  try {
    assert.deepEqual(snapshots[0].map(row => [row.id, row.hostId, row.status]), [
      [id(1), undefined, 'waiting'], [id(2), remote.hostId, 'running'],
    ])
    t.mock.timers.tick(1500)
    assert.deepEqual(snapshots.at(-1), [snapshots[0][1]])
    appendFileSync(log, rpc(now + 2100, 'turn/interrupt', 2))
    t.mock.timers.tick(1500)
    assert.deepEqual(snapshots.at(-1), [])
  } finally { stop(); remote.close() }
})

test('follows a turn started in Desktop on a local BB thread even without a remote catalog', t => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now })
  const { home, put, state, history } = fixture(t)
  const log = desktopLog(home)
  for (let n = 1; n <= 6; n++) put(n, 'inProgress')
  state.exec("UPDATE threads SET originator='bb', thread_source=NULL")
  state.prepare('UPDATE threads SET rollout_path=? WHERE id=?').run(`/sessions/rollout-${id(1)}_${id(7)}.jsonl`, id(1))
  history.prepare('UPDATE thread_turns SET thread_id=? WHERE thread_id=?').run(id(7), id(1))
  state.prepare('UPDATE threads SET archived=1 WHERE id=?').run(id(4))
  state.prepare("UPDATE threads SET attached_thread_parent_id='parent' WHERE id=?").run(id(5))
  state.prepare("UPDATE threads SET thread_source='voice_chat' WHERE id=?").run(id(6))
  writeFileSync(log, rpc(now - 60_000, 'turn/start', 2) + rpc(now, 'thread/readState/update', 3) +
    [4, 5, 6].map(n => rpc(now, 'turn/start', n)).join(''))
  const snapshots: PetThread[][] = []
  const stop = watchCodex(false, rows => snapshots.push(rows), assert.fail, home, [home])
  try {
    assert.deepEqual(snapshots, [[]])
    appendFileSync(log, rpc(now + 1015, 'turn/start') + rpc(now + 1100, 'turn/steer'))
    t.mock.timers.tick(1500)
    const running = { harness: 'codex', id: id(1), title: '', status: 'running',
      turnKey: String(now + 1015), resumeKey: 'turn-1', updatedAtMs: now }
    assert.deepEqual(snapshots.at(-1), [running])
    history.prepare("UPDATE thread_turns SET status='completed' WHERE thread_id=?").run(id(7))
    state.prepare("UPDATE thread_read_receipts SET first_unread_turn='unread' WHERE thread_id=?").run(id(1))
    appendFileSync(log, notice(now + 2000, 'turn-complete'))
    t.mock.timers.tick(1500)
    assert.deepEqual(snapshots.at(-1), [{ ...running, status: 'review' }])
    history.prepare('INSERT INTO thread_turns VALUES (?, ?, ?, ?, ?, NULL)').run(id(7), 'bb-turn', 2, 'inProgress', second + 3)
    t.mock.timers.tick(1500)
    assert.deepEqual(snapshots.at(-1), [])
  } finally { stop() }
})

test('attributes a remote BB thread to Codex only for an unambiguous Desktop start', t => {
  const { log, put, index, catalog, setUnread } = setup(t)
  for (let n = 1; n <= 4; n++) put(id(n), 'Remote ' + n)
  catalog.exec("UPDATE local_thread_catalog SET originator='bb'")
  catalog.prepare("INSERT INTO local_thread_catalog (host_id, thread_id) VALUES ('local',?)").run(id(3))
  setUnread([id(2)])
  writeFileSync(log, rpc(now, 'turn/start') + rpc(now, 'turn/start', 3) + rpc(now, 'turn/steer', 4))
  assert.deepEqual(index.read(now)?.map(r => [r.id, r.status]), [[id(1), 'running']])
  catalog.prepare('UPDATE local_thread_catalog SET source_recency_at=? WHERE thread_id=?').run(second + 30, id(1))
  assert.deepEqual(index.read(now + 30_000), [])
})

test('joins unread positions to remote Desktop hosts only and tracks rename, removal and expiry', t => {
  const { put, catalog, hostId, identity, index, write } = setup(t)
  const hosts = ['remote-ssh-discovered:a%20b', 'wsl:Ubuntu', 'local', 'chatgpt:other:user']
  const receipts: Record<string, string[]> = {}
  hosts.forEach((host, i) => {
    catalog.prepare('INSERT INTO local_thread_catalog_hosts VALUES (?, ?)').run(host, ['ssh', 'wsl', 'local', 'chatgpt'][i])
    put(id(i + 2), 'Host ' + i)
    catalog.prepare('UPDATE local_thread_catalog SET host_id = ?, originator = NULL WHERE thread_id = ?').run(host, id(i + 2))
    receipts[host + ':' + digest(host)] = [id(i + 2)]
  })
  put(id(1), '  Review\n change ')
  put(id(6), 'Already read')
  const skip = ["originator='bb'", "originator='codex-tui'", "source_kind='cli'", "thread_source='voice_chat'",
    'missing_candidate=1', 'source_updated_at=' + (second - 7 * 86400), "source_kind='custom', source_detail='other'"]
  for (const [i, field] of skip.entries()) {
    put(id(i + 10), 'Hidden')
    catalog.prepare('UPDATE local_thread_catalog SET ' + field + ' WHERE thread_id=?').run(id(i + 10))
  }
  receipts[hostId + ':' + digest(hostId)] = [id(1), id(2), id(99), '../unsafe', ...skip.map((_, i) => id(i + 10))]
  write('electron-thread-read-state-v1', { version: 1, unreadByIdentity: { [identity]: receipts } })
  assert.deepEqual(index.read(now)?.map(r => [r.id, r.hostId, r.title, r.status]), [
    [id(1), hostId, 'Review change', 'review'],
    [id(2), hosts[0], 'Host 0', 'review'],
    [id(3), hosts[1], 'Host 1', 'review'],
  ])
  assert.equal(index.read(now), undefined)
  catalog.prepare("UPDATE local_thread_catalog SET display_title='Renamed' WHERE thread_id=?").run(id(1))
  assert.equal(index.read(now)?.[0].title, 'Renamed')
  catalog.prepare('DELETE FROM local_thread_catalog WHERE thread_id=?').run(id(1))
  assert.deepEqual(index.read(now)?.map(row => row.id), [id(2), id(3)])
  assert.deepEqual(index.read(now + 7 * day), [])
})

test('follows incremental Desktop events, deduplicates reads and keeps a stable dismissal through completion', t => {
  const { log, put, index, home, setUnread } = setup(t, false)
  put(id(1), 'Private')
  setUnread([])
  const start = rpc(now + 115, 'turn/start')
  writeFileSync(log, rpc(now - day, 'turn/start') + start.replace('errorCode=null', 'errorCode=1') +
    'irrelevant ' + start + start.slice(0, -5))
  assert.deepEqual(index.read(now), [])
  appendFileSync(log, start.slice(-5))
  const running = index.read(now + 200)![0]
  assert.equal(running.status, 'running')
  assert.equal(running.title, '')
  assert.equal(index.read(now + 200), undefined)
  for (const [i, kind] of ['question', 'permission'].entries()) {
    appendFileSync(log, notice(now + 300 + 200 * i, kind))
    assert.equal(index.read(now + 1000)?.[0].status, 'waiting')
    appendFileSync(log, rpc(now + 400 + 200 * i, 'turn/steer'))
    assert.equal(index.read(now + 1000)?.[0].turnKey, running.turnKey)
  }
  appendFileSync(log, notice(now + 1200, 'turn-complete'))
  setUnread([id(1)])
  const done = index.read(now + 1500)![0]
  assert.equal(done.status, 'review')
  assert.equal(done.turnKey, running.turnKey)
  const reopened = openRemoteCodex(home, false, [])
  try { assert.equal(reopened.read(now + day)?.[0].resumeKey, done.resumeKey) } finally { reopened.close() }
  setUnread([])
  assert.deepEqual(index.read(now + 1600), [])
  appendFileSync(log, rpc(now + 2000, 'turn/start'))
  assert.notEqual(index.read(now + 2100)?.[0].turnKey, running.turnKey)
  appendFileSync(log, rpc(now + 2200, 'turn/interrupt'))
  assert.deepEqual(index.read(now + 2300), [])
})

test('a remote receipt retires the running event even without a completion log on this device', t => {
  const { log, put, index, setUnread } = setup(t)
  put(id(1), 'Remote')
  setUnread([])
  writeFileSync(log, rpc(now, 'turn/start'))
  assert.equal(index.read(now)?.[0].status, 'running')
  setUnread([id(1)])
  assert.equal(index.read(now + 3000)?.[0].status, 'review')
  setUnread([])
  assert.deepEqual(index.read(now + 4500), [])
  writeFileSync(log, rpc(now + 9000, 'turn/start').replace('durationMs=50 ', ''))
  assert.equal(index.read(now + 9500)?.[0].status, 'running')
  assert.deepEqual(index.read(now + day + 9000), [])
})

test('isolates live and unread threads by account and ignores ambiguous log IDs across hosts', t => {
  const { log, put, index, catalog, hostId, write } = setup(t)
  put(id(1), 'Only A')
  put(id(2), 'Only A unread')
  put(id(3), 'Ambiguous')
  for (const account of ['A', 'B']) {
    catalog.prepare("INSERT INTO local_thread_catalog_hosts VALUES (?, 'chatgpt')").run('chatgpt:' + account + ':user')
  }
  catalog.exec("INSERT INTO local_thread_catalog_hosts VALUES ('local','local')")
  catalog.prepare("INSERT INTO local_thread_catalog (host_id, thread_id) VALUES ('local',?)").run(id(3))
  write('electron-thread-read-state-v1', { version: 1, unreadByIdentity: {
    [digest('chatgpt', 'A', 'user')]: { [hostId + ':' + digest('host')]: [id(2)] },
    [digest('chatgpt', 'B', 'user')]: { ['local:' + digest('host')]: [] },
  } })
  writeFileSync(log, rpc(now, 'turn/start') + rpc(now, 'turn/start', 3))
  assert.deepEqual(index.read(now), [])
  write('electron-renderer-content-owner', digest('user', 'A'))
  assert.deepEqual(index.read(now)?.map(r => r.id), [id(1), id(2)])
  write('electron-renderer-content-owner', digest('user', 'B'))
  assert.deepEqual(index.read(now), [])
  write('electron-renderer-content-owner', 'signed-out')
  assert.deepEqual(index.read(now), [])
})

test('picks up a new Desktop log and follows an account host before its first read receipt', t => {
  const { log, put, index, hostId, write } = setup(t)
  put(id(1), 'First')
  const owner = digest('user', 'account')
  write('electron-renderer-content-owner', owner)
  write('electron-account-remote-preference:remote-connection-auto-connect-by-host-id:' + owner, { [hostId]: true })
  assert.deepEqual(index.read(now), [])
  writeFileSync(log, rpc(now + 1000, 'turn/start'))
  assert.equal(index.read(now + 10_000)?.[0].status, 'running')
  appendFileSync(log, rpc(now + 11_000, 'thread/readState/update'))
  assert.deepEqual(index.read(now + 12_000), [])
  write('environment-catalog-cache-v2', { userId: 'user', accountId: 'account' })
  write('electron-thread-read-state-v1', { version: 1, unreadByIdentity: {
    [digest('chatgpt', 'account', 'user')]: { [hostId + ':' + digest('host')]: [id(1)] },
  } })
  assert.equal(index.read(now + 13_000)?.[0].status, 'review')
})

test('publishes one combined snapshot and keeps local cards during remote index failures', t => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now })
  const { home, put } = fixture(t)
  const remote = remoteFixture(home)
  const snapshots: PetThread[][] = []
  const warnings: string[] = []
  put(1, 'inProgress')
  remote.put(id(2), 'Hidden')
  remote.setUnread([id(2)])
  const stop = watchCodex(false, rows => snapshots.push(rows), m => warnings.push(m), home)
  try {
    assert.deepEqual(snapshots.map(rows => rows.map(r => [r.hostId, r.title])), [[[undefined, ''], [remote.hostId, '']]])
    remote.settings.exec("UPDATE settings SET value='{'")
    t.mock.timers.tick(1500)
    assert.equal(snapshots.length, 1)
    put(1, 'completed', true)
    t.mock.timers.tick(3000)
    t.mock.timers.tick(6000)
    assert.deepEqual(snapshots.at(-1)?.map(r => r.status), ['review'])
    assert.equal(warnings.length, 1)
    remote.setUnread([id(2)])
    t.mock.timers.tick(9000)
    assert.equal(snapshots.at(-1)?.length, 2)
    stop()
    const count = snapshots.length
    remote.setUnread([])
    t.mock.timers.tick(60_000)
    assert.equal(snapshots.length, count)
  } finally { remote.close() }
})

test('remote cards work without a local rollout database and do not create one', t => {
  const home = temporaryHome(t)
  const remote = remoteFixture(home)
  remote.put(id(1), 'Work')
  remote.setUnread([id(1)])
  const snapshots: PetThread[][] = []
  const stop = watchCodex(true, rows => snapshots.push(rows), () => {}, home)
  try {
    assert.equal(snapshots[0][0].title, 'Work')
    assert.equal(readdirSync(home).includes('state_5.sqlite'), false)
  } finally { stop(); remote.close() }
})
