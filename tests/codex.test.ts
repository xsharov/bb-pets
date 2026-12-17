import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import { once } from 'node:events'
import { mkdirSync, readdirSync, writeFileSync } from 'node:fs'
import { createConnection } from 'node:net'
import { join } from 'node:path'
import { createInterface } from 'node:readline'
import { test } from 'node:test'
import { setImmediate } from 'node:timers/promises'
import { WebSocketServer } from 'ws'
import { openCodex, watchCodex } from '../src/codex.ts'
import { observeCodex } from '../src/codexLive.ts'
import type { PetThread } from '../src/petThread.ts'
import { fixture, id, now, second, temporaryHome } from './codexFixture.ts'

test('reads only desktop activity and recent unread outcomes, excluding BB and attached threads', t => {
  const { home, put, state } = fixture(t)
  put(1, 'inProgress')
  put(2, 'completed', true)
  put(3, 'failed', true)
  put(4, 'completed')
  put(5, 'failed')
  put(6, 'interrupted', true)
  put(7, 'failed', true, 3601)
  put(8, 'completed', true, 7 * 86400 + 1)
  put(9, 'inProgress', false, 86401)
  state.prepare("UPDATE threads SET originator='codex_work_desktop', name=NULL WHERE id=?").run(id(2))
  const skip = ["originator='bb'", "originator='codex-tui'", "source='exec'", "thread_source='voice_chat'",
    "attached_thread_parent_id='parent'", 'archived=1', "id='../not-a-thread'"]
  for (const [i, field] of skip.entries()) {
    put(i + 10, 'inProgress')
    state.prepare('UPDATE threads SET ' + field + ' WHERE id=?').run(id(i + 10))
  }
  const index = openCodex(home, true)
  try {
    assert.deepEqual(index.read(now)?.map(r => [r.id, r.harness, r.status, r.title, r.updatedAtMs]), [
      [id(1), 'codex', 'running', 'Build desktop', now],
      [id(2), 'codex', 'review', 'Fallback', now],
      [id(3), 'codex', 'failed', 'Build desktop', now],
    ])
    assert.equal(index.read(now), undefined)
  } finally { index.close() }
})

test('follows the current rollout while keeping the desktop thread ID, rename and read receipt', t => {
  const { home, put, state, history } = fixture(t)
  put(1, 'interrupted', true, 300, 9)
  const path = `C:\\sessions\\rollout-2026-12-15T23-28-29-${id(1)}_${id(2)}.jsonl`
  state.prepare('UPDATE threads SET rollout_path=?').run(path)
  history.prepare('INSERT INTO thread_turns VALUES (?, ?, ?, ?, ?, NULL)').run(id(2), 'new', 1, 'inProgress', second)
  const index = openCodex(home, true)
  try {
    const active = index.read(now)![0]
    assert.deepEqual(active, {
      harness: 'codex', id: id(1), title: 'Build desktop', status: 'running',
      turnKey: 'new', resumeKey: 'new', updatedAtMs: now,
    })
    state.prepare('UPDATE threads SET name=?').run('Новое имя')
    const renamed = { ...active, title: 'Новое имя' }
    assert.deepEqual(index.read(now), [renamed])
    history.prepare("UPDATE thread_turns SET status='completed' WHERE thread_id=?").run(id(2))
    assert.deepEqual(index.read(now), [{ ...renamed, status: 'review' }])
    state.exec('UPDATE thread_read_receipts SET first_unread_turn=NULL')
    assert.deepEqual(index.read(now), [])
  } finally { index.close() }
})

test('ignores a stale running turn and unrelated rollout filenames with titles hidden', t => {
  const { home, put, state, history } = fixture(t)
  put(1, 'inProgress')
  put(2, 'inProgress')
  const path = `/sessions/rollout-2026-12-15T23-28-29-${id(1)}_${id(3)}.jsonl`
  state.prepare('UPDATE threads SET rollout_path=?').run(path)
  history.prepare('INSERT INTO thread_turns VALUES (?, ?, ?, ?, ?, ?)').run(id(3), 'new', 1, 'interrupted', second, second)
  const index = openCodex(home, false)
  try {
    assert.deepEqual(index.read(now)?.map(r => [r.id, r.title]), [[id(2), '']])
  } finally { index.close() }
})

test('observes changes in either WAL and carries the same key until another turn', t => {
  const { home, state, history, put } = fixture(t)
  put(1, 'inProgress', true)
  const index = openCodex(home, false)
  try {
    const first = index.read(now)![0]
    assert.equal(first.title, '')
    history.exec("UPDATE thread_turns SET status='completed'")
    const done = index.read(now)![0]
    assert.equal(done.status, 'review')
    assert.equal(done.resumeKey, first.turnKey)
    state.exec('UPDATE thread_read_receipts SET first_unread_turn = NULL')
    assert.deepEqual(index.read(now), [])
    put(1, 'inProgress', false, 0, 2)
    assert.notEqual(index.read(now)![0].turnKey, done.turnKey)
    state.exec('UPDATE threads SET archived=1')
    assert.deepEqual(index.read(now), [])
  } finally { index.close() }
})

test('retries missing Codex data without creating a database and stops polling when disabled', t => {
  t.mock.timers.enable({ apis: ['setTimeout', 'Date'], now })
  const snapshots: PetThread[][] = []
  const warnings: string[] = []
  let stop!: () => void
  const { put } = fixture(t, home => {
    stop = watchCodex(true, rows => snapshots.push(rows), m => warnings.push(m), home)
    assert.deepEqual(readdirSync(home), [])
  })
  try {
    assert.equal(warnings.length, 1)
    put(1, 'inProgress')
    t.mock.timers.tick(3100)
    assert.equal(snapshots.at(-1)?.[0].status, 'running')
  } finally { stop() }
  put(2, 'inProgress')
  t.mock.timers.tick(60_000)
  assert.equal(snapshots.length, 1)
})

test('reads live approval and input flags without resuming or controlling Codex threads', { timeout: 5000 }, async t => {
  const home = temporaryHome(t)
  mkdirSync(join(home, 'app-server-control'))
  writeFileSync(join(home, 'app-server-control', 'app-server-control.sock'), '')
  const server = new WebSocketServer({ port: 0, host: '127.0.0.1' })
  await once(server, 'listening')
  const address = server.address()
  assert.ok(address && typeof address === 'object')
  const calls: string[] = []
  let resolveChange!: () => void
  const live = observeCodex(home, () => resolveChange(), () => createConnection(address.port, '127.0.0.1'))
  t.after(() => {
    live.stop()
    for (const client of server.clients) client.terminate()
    server.close()
  })
  const changed = () => new Promise<void>(resolve => { resolveChange = resolve })
  const initial = changed()
  const status = (...activeFlags: string[]) => ({ type: 'active', activeFlags })
  const connected = once(server, 'connection')
  server.on('connection', client => {
    client.on('message', data => {
      const msg = JSON.parse(data.toString())
      calls.push(msg.method)
      if (msg.method === 'initialize') client.send(JSON.stringify({ id: msg.id, result: {} }))
      if (msg.method === 'thread/list') {
        assert.deepEqual(msg.params.includedThreadIds, [id(1)])
        client.send(JSON.stringify({ id: msg.id, result: { data: [
          { id: id(1), status: status('waitingOnApproval') }, { id: id(2), status: status('waitingOnUserInput') },
        ] } }))
      }
    })
  })
  live.track([id(1)])
  const [socket] = await connected
  await initial
  assert.deepEqual([...live.waiting], [id(1)])
  for (const flags of [[], ['waitingOnUserInput']]) {
    const tick = changed()
    socket.send(JSON.stringify({ method: 'thread/status/changed', params: { threadId: id(1), status: status(...flags) } }))
    await tick
    assert.equal(live.waiting.has(id(1)), !!flags.length)
  }
  const closed = changed()
  socket.close()
  await closed
  await setImmediate()
  assert.equal(live.waiting.size, 0)
  assert.deepEqual(calls, ['initialize', 'initialized', 'thread/list'])
})

test('standalone reads only Codex, honors title changes and exits when the pet closes', { timeout: 8000 }, async t => {
  const { home, put, state } = fixture(t)
  put(1, 'inProgress')
  put(2, 'completed', true)
  state.prepare("UPDATE threads SET originator='bb' WHERE id=?").run(id(2))
  const worker = spawn(process.execPath, ['--experimental-strip-types', 'src/standalone.ts'], {
    env: { ...process.env, CODEX_HOME: home, PATH: '' },
    stdio: ['pipe', 'pipe', 'inherit'],
  })
  const exit = once(worker, 'close')
  const lines = createInterface({ input: worker.stdout })
  try {
    worker.stdin.write('unknown\n{"showTitles":"yes"}\n')
    for (const title of ['', 'Build desktop', '']) {
      worker.stdin.write(JSON.stringify({ showTitles: Boolean(title) }) + '\n')
      const [line] = await once(lines, 'line', { signal: t.signal })
      const { threads } = JSON.parse(line) as { threads: PetThread[] }
      assert.deepEqual(threads.map(row => [row.harness, row.id, row.title]), [['codex', id(1), title]])
    }
    worker.stdin.end()
    assert.deepEqual(await exit, [0, null])
  } finally {
    lines.close()
    if (worker.exitCode === null) worker.kill()
    await exit
  }
})
