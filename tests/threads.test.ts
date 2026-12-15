import assert from 'node:assert/strict'
import { test, type TestContext } from 'node:test'
import { setImmediate } from 'node:timers/promises'
import type { BbPluginApi } from '@get-bb/plugin-sdk'
import { watchThreads, type PetThread } from '../src/threads.ts'

type List = BbPluginApi['sdk']['threads']['list']
type Options = Parameters<List>[0]
type Row = Awaited<ReturnType<List>>[number]
type Subscription = Parameters<BbPluginApi['sdk']['subscribe']>[0]

function row(id: string, status: Row['status'] = 'active', fields: Partial<Row> = {}): Row {
  return {
    id, status, runtime: { displayStatus: status, failure: null },
    queuedWork: 'none', visibility: 'visible', latestAttentionAt: 0, lastReadAt: null,
    statusChangedAt: 10, updatedAt: 10, createdAt: 1, title: ' Build\n test ',
    activity: { activePlanModeCount: 0, activeWorkflowCount: 0, activeBackgroundAgentCount: 0, activeBackgroundCommandCount: 0 },
    ...fields,
  } as Row
}

function fixture(t: TestContext, rows: Row[]) {
  t.mock.timers.enable({ apis: ['setTimeout'] })
  const control = new AbortController()
  const listeners = new Map<string, Subscription>()
  const snapshots: PetThread[][] = []
  const calls: Options[] = []
  const warnings: string[] = []
  const source = {
    rows,
    list: async (args: Options) => {
      const { threadIds, offset = 0, limit } = args
      return source.rows.filter(row => !threadIds || threadIds.includes(row.id)).slice(offset, offset + limit)
    },
  }
  const bb = {
    log: { warn: (s: string) => warnings.push(s) },
    sdk: {
      subscribe(sub: Subscription) {
        listeners.set(sub.event, sub)
        return () => listeners.delete(sub.event)
      },
      threads: { list: (args: Options) => {
        calls.push(args)
        return source.list(args)
      } },
    },
  } as unknown as BbPluginApi
  const stop = watchThreads(bb, control.signal, snapshot => snapshots.push(snapshot))
  t.after(stop)
  function change(id: string, changes = ['status-changed'], metadata = {}) {
    const sub = listeners.get('thread:changed')
    assert.ok(sub?.event === 'thread:changed')
    sub.callback({ type: 'changed', entity: 'thread', id, changes, metadata } as Parameters<typeof sub.callback>[0])
  }
  async function tick(ms = 80) {
    t.mock.timers.tick(ms)
    await setImmediate()
  }
  return { source, control, stop, snapshots, calls, warnings, listeners, change, tick, latest: () => snapshots.at(-1)! }
}

test('startup pages visible threads and reports only current work and unread outcomes', async t => {
  const f = fixture(t, [
    ...Array.from({ length: 205 }, (_, i) => row(String(i), 'idle')),
    row('gone', 'active', { deletedAt: 8 }), row('archived', 'active', { archivedAt: 9 }),
    row('hidden', 'active', { visibility: 'hidden' }), row('draft', 'pending'),
    row('read error', 'error', { lastReadAt: 4, latestAttentionAt: 4 }),
    row('failed', 'error', { latestAttentionAt: 9 }), row('review', 'idle', { latestAttentionAt: 9 }),
    row('queued', 'pending', { queuedWork: 'waiting' }), row('rejected', 'idle', { queuedWork: 'failed' }),
    row('host', 'starting', { runtime: { displayStatus: 'waiting-for-host', failure: null } }),
    row('waiting', 'active', { hasPendingInteraction: true, title: null, titleFallback: '  Help? ' }),
  ])
  await setImmediate()
  assert.deepEqual(f.calls.map(x => x.offset), [0, 100, 200])
  assert.ok(f.calls.every(x => x.archived === false && x.signal === f.control.signal))
  assert.deepEqual(f.latest().map(x => [x.id, x.status, x.activity]), [
    ['failed', 'failed', undefined], ['host', 'waiting', 'host'], ['queued', 'running', 'queued'],
    ['rejected', 'failed', undefined], ['review', 'review', undefined], ['waiting', 'waiting', undefined],
  ])
  assert.equal(f.latest()[0].title, 'Build test')
  assert.equal(f.latest().at(-1)?.title, 'Help?')
})

test('one dismissal key survives starting, interaction, resume and completion until the next turn', async t => {
  const f = fixture(t, [row('a', 'starting')])
  await setImmediate()
  const key = f.latest()[0].turnKey
  for (const pending of [true, false]) {
    f.source.rows = [row('a', 'active', { hasPendingInteraction: pending, statusChangedAt: 20 })]
    f.change('a', ['events-appended'], { hasPendingInteraction: pending })
    await f.tick()
    assert.equal(f.latest()[0].status, pending ? 'waiting' : 'running')
    assert.equal(f.latest()[0].turnKey, key)
  }
  f.source.rows = [row('a', 'idle', { latestAttentionAt: 30, statusChangedAt: 30 })]
  f.change('a', ['events-appended'], { eventTypes: ['turn/completed'] })
  await f.tick()
  assert.equal(f.latest()[0].status, 'review')
  assert.equal(f.latest()[0].turnKey, key)
  assert.equal(f.latest()[0].resumeKey, '30')
  f.source.rows = [row('a', 'active', { statusChangedAt: 40 })]
  f.change('a')
  await f.tick()
  assert.notEqual(f.latest()[0].turnKey, key)
})

test('a reconnect does not carry a dismissal into another running turn', async t => {
  const f = fixture(t, [row('a', 'active', { statusChangedAt: 40 })])
  await setImmediate()
  f.source.rows = [row('a', 'active', { latestAttentionAt: 70, statusChangedAt: 80 })]
  const connection = f.listeners.get('realtime:connection')
  assert.ok(connection?.event === 'realtime:connection')
  connection.callback({ state: 'connected', reconnected: true, reconnectDelayMs: null })
  await f.tick()
  assert.equal(f.latest()[0].turnKey, '80')
})

test('a queued turn starts with a new key even when completion and restart arrive in one burst', async t => {
  const f = fixture(t, [row('a')])
  await setImmediate()
  const key = f.latest()[0].turnKey
  f.source.rows = [row('a', 'active', { statusChangedAt: 50 })]
  f.change('a', ['events-appended'], { eventTypes: ['turn/completed'] })
  f.change('a')
  await f.tick()
  assert.notEqual(f.latest()[0].turnKey, key)
  assert.equal(f.calls.length, 2)
})

test('coalesces targeted lookups, ignores token deltas and removes read or missing threads', async t => {
  const f = fixture(t, [row('a', 'idle', { latestAttentionAt: 30 }), row('b'), row('c')])
  await setImmediate()
  f.source.rows = [row('a', 'idle', { lastReadAt: 30, latestAttentionAt: 30 }), row('c')]
  for (let i = 0; i < 50; i++) {
    f.change('a', ['read-state-changed'])
    f.change('b', ['thread-deleted'])
    f.change('c', ['events-appended'], { eventTypes: ['item/agentMessage/delta'] })
  }
  await f.tick()
  assert.equal(f.calls.length, 2)
  assert.deepEqual(f.calls[1].threadIds, ['a', 'b'])
  assert.deepEqual(f.latest().map(x => x.id), ['c'])
  f.change('c')
  await f.tick()
  await f.tick(60_000)
  assert.equal(f.snapshots.length, 2)
  assert.equal(f.calls.length, 3)
})

test('background work remains visible after a turn settles and clears at zero', async t => {
  const f = fixture(t, [row('a', 'idle')])
  await setImmediate()
  for (const [field, expected] of [['activeBackgroundCommandCount', 'command'], ['activeBackgroundAgentCount', 'agent'],
    ['activeWorkflowCount', 'workflow'], ['activePlanModeCount', 'planning']] as const) {
    const thread = row('a', 'idle')
    thread.activity[field] = 1
    f.source.rows = [thread]
    f.change('a', ['events-appended'], { backgroundActivityChanged: true })
    await f.tick()
    assert.equal(f.latest()[0].activity, expected)
  }
  f.source.rows = [row('a', 'idle')]
  f.change('a', ['events-appended'], { backgroundActivityChanged: true })
  await f.tick()
  assert.deepEqual(f.latest(), [])
})

test('retains the last good state during failures, retries and reconciles after reconnect', async t => {
  const f = fixture(t, [row('a')])
  await setImmediate()
  const list = f.source.list
  f.source.list = async () => { throw new Error('offline') }
  f.change('a')
  await f.tick()
  assert.equal(f.warnings.length, 1)
  assert.equal(f.latest()[0].status, 'running')
  f.source.list = list
  f.source.rows = [row('a', 'error', { latestAttentionAt: 50 })]
  await f.tick(1000)
  assert.equal(f.latest()[0].status, 'failed')
  f.source.rows = [row('b')]
  const connection = f.listeners.get('realtime:connection')
  assert.ok(connection?.event === 'realtime:connection')
  connection.callback({ state: 'connected', reconnected: true, reconnectDelayMs: null })
  await f.tick()
  assert.deepEqual(f.latest().map(x => x.id), ['b'])
})

test('events during a read invalidate that row, abort stops listeners and in-flight publication', async t => {
  const f = fixture(t, [row('a')])
  f.change('a')
  f.source.rows = [row('a', 'active', { hasPendingInteraction: true })]
  await setImmediate()
  await f.tick()
  assert.equal(f.latest()[0].status, 'waiting')
  assert.ok(!f.snapshots.flat().some(x => x.status === 'running'))
  const count = f.snapshots.length
  f.source.rows = []
  f.change('a')
  t.mock.timers.tick(100)
  f.control.abort()
  f.stop()
  await setImmediate()
  assert.equal(f.listeners.size, 0)
  assert.equal(f.snapshots.length, count)
})
