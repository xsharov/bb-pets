import { test } from 'node:test'
import assert from 'node:assert/strict'
import { EventEmitter } from 'node:events'
import type { ChildProcessWithoutNullStreams } from 'node:child_process'
import { PassThrough } from 'node:stream'
import { setImmediate } from 'node:timers/promises'
import type { BbPluginApi } from '@get-bb/plugin-sdk'
import { connectOverlay, type Companion } from '../src/companion.ts'
import type { watchCodex } from '../src/codex.ts'
import type { Selection } from '../src/harness.ts'

function fixture(startCodex?: typeof watchCodex) {
  const calls: unknown[] = []
  const signals: unknown[] = []
  const warnings: string[] = []
  const saved: Selection[] = []
  let listeners = 0
  const bb = {
    log: { warn: (line: string) => warnings.push(line) },
    realtime: { publish: (channel: string, payload: unknown) => signals.push({ channel, payload }) },
    sdk: {
      subscribe() {
        listeners++
        return () => listeners--
      },
      threads: {
        list: async () => [{
          id: 'thread-1', title: 'Private thread', status: 'active', activity: {}, runtime: {},
          createdAt: 1, updatedAt: 2, statusChangedAt: 2, latestAttentionAt: 0,
        }],
        async open(input: unknown) {
          calls.push(input)
          return { delivered: 1 }
        },
      },
    },
  } as unknown as BbPluginApi
  const child = Object.assign(new EventEmitter(), {
    stdin: new PassThrough(), stdout: new PassThrough(), stderr: new PassThrough(),
    exitCode: null as number | null, signalCode: null,
  })
  const controller = new AbortController()
  let pet!: Companion
  const messages: string[] = []
  child.stdin.on('data', data => messages.push(data.toString()))
  child.stdin.once('finish', () => {
    child.exitCode = 0
    child.emit('close', 0)
  })
  const done = connectOverlay(bb, child as unknown as ChildProcessWithoutNullStreams, controller.signal,
    { theme: 'auto', showTitles: false }, current => { pet = current }, undefined, async value => {
      saved.push(value)
      pet.follow(value)
      return value
    }, startCodex)
  return { calls, signals, warnings, child, controller, done, messages, pet, saved, listeners: () => listeners }
}

test('switches subscriptions and buttons together, preserving title privacy and BB routing', async () => {
  const subscriptions: boolean[] = []
  let stopped = 0
  const f = fixture((titles, publish) => {
    subscriptions.push(titles)
    publish([{ harness: 'codex', id: 'thread-1', title: 'Private Codex', status: 'running',
      turnKey: 'a', resumeKey: 'a', updatedAtMs: 1 }])
    return () => { stopped++ }
  })
  await setImmediate()
  const last = () => JSON.parse(f.messages.at(-1)!)
  assert.deepEqual(last().harnesses, { bb: true, codex: false })
  assert.deepEqual(subscriptions, [])
  f.pet.follow({ bb: true, codex: true })
  assert.deepEqual(last().threads.map((r: { harness: string }) => r.harness), ['bb', 'codex'])
  assert.ok(!f.messages.join('').includes('Private'))
  f.child.stdout.write('{"follow":{"bb":false,"codex":false}}\n{"follow":{"bb":false,"codex":true}}\n')
  assert.deepEqual(f.saved, [{ bb: false, codex: true }])
  assert.equal(f.listeners(), 0)
  assert.equal(last().threads.length, 1)
  f.child.stdout.write('{"open":"thread-1"}\n{"newThread":true}\n')
  assert.deepEqual(f.calls, [])
  assert.deepEqual(f.signals, [])
  f.pet.configure({ theme: 'light', showTitles: true })
  assert.equal(last().threads[0].title, 'Private Codex')
  assert.deepEqual(subscriptions, [false, true])
  f.pet.follow({ bb: true, codex: false })
  assert.equal(stopped, 2)
  assert.equal(last().threads.length, 0)
  await setImmediate()
  assert.equal(last().threads[0].harness, 'bb')
  f.controller.abort()
  await f.done
  assert.equal(f.listeners(), 0)
})

test('new thread works before the thread list loads and sends no thread data', async () => {
  const f = fixture()
  f.child.stdout.write('{"newThread":false}\n{"newThread":"true"}\n{"newThread":true}\n')
  assert.deepEqual(f.signals, [{ channel: 'new-thread', payload: null }])
  assert.deepEqual(f.calls, [])
  f.controller.abort()
  await f.done
})

test('live settings redact titles before sending and opening only accepts known threads', async () => {
  const f = fixture()
  await setImmediate()
  assert.equal(f.listeners(), 2)
  assert.ok(!f.messages.join('').includes('Private thread'))
  assert.equal(JSON.parse(f.messages.at(-1)!).threads[0].title, '')
  f.child.stdout.write('invalid JSON\nnull\n{"open":"other"}\n{"open":"thread-')
  f.child.stdout.write('1"}\n{"visible":true,"notices":1,"sprite":true}\n')
  assert.deepEqual(f.calls, [{ threadId: 'thread-1', file: null }])
  assert.equal(f.pet.status(), 'Visible · sprite loaded · 1 notification')
  f.pet.configure({ theme: 'dark', showTitles: true })
  f.pet.show(false)
  const last = JSON.parse(f.messages.at(-1)!)
  assert.equal(last.threads[0].title, 'Private thread')
  assert.equal(last.theme, 'dark')
  assert.equal(last.visible, false)
  f.controller.abort()
  await f.done
  assert.equal(f.listeners(), 0)
  assert.equal(f.child.stdin.writableEnded, true)
  assert.deepEqual(f.warnings, [])
})

test('unexpected companion exit fails the service and releases both subscriptions', async () => {
  const f = fixture()
  f.child.exitCode = 1
  f.child.emit('close', 1)
  await assert.rejects(f.done, /exited unexpectedly/)
  assert.equal(f.listeners(), 0)
})

test('the footer delegates toggling to the native window and preserves queued clicks', async () => {
  const f = fixture()
  await setImmediate()
  const last = () => JSON.parse(f.messages.at(-1)!).visible
  f.pet.toggle()
  assert.equal(last(), 'toggle')
  const write = f.child.stdin.write.bind(f.child.stdin)
  f.child.stdin.write = chunk => {
    write(chunk)
    return false
  }
  f.pet.show(false)
  f.pet.toggle()
  f.pet.toggle()
  f.child.stdin.emit('drain')
  assert.equal(last(), undefined)
  f.pet.show(true)
  f.pet.toggle()
  f.child.stdin.emit('drain')
  assert.equal(last(), false)
  f.pet.toggle()
  f.pet.show(true)
  f.child.stdin.emit('drain')
  assert.equal(last(), true)
  f.controller.abort()
  await f.done
})
