import { test } from 'node:test'
import assert from 'node:assert/strict'
import { EventEmitter, once } from 'node:events'
import type { ChildProcessWithoutNullStreams } from 'node:child_process'
import { PassThrough } from 'node:stream'
import { setImmediate, setTimeout as delay } from 'node:timers/promises'
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { createServer } from 'node:net'
import { WebSocket as Socket } from 'ws'
import { bridgePath } from '../src/bridgeAddress.ts'
import { startDesktopBridge, type DesktopBridge } from '../src/desktopBridge.ts'
import { connectDesktop } from '../src/desktopClient.ts'
import type { BbPluginApi } from '@get-bb/plugin-sdk'
import { connectOverlay, type Companion } from '../src/companion.ts'
import type { watchCodex } from '../src/codex.ts'
import type { Selection } from '../src/harness.ts'

function fixture(startCodex?: typeof watchCodex, desktop?: DesktopBridge) {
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
    }, { startCodex, desktop })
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

async function until(condition: () => boolean) {
  for (let i = 0; i < 200; i++) {
    if (condition()) return
    await delay(15)
  }
  assert.fail('Timed out waiting for ' + condition)
}

test('BB Desktop switches local → custom → Connect → local and keeps the pet and Codex here', async t => {
  const local = createServer().listen(0, '127.0.0.1')
  await once(local, 'listening')
  const address = local.address()
  assert.ok(address && typeof address !== 'string')
  local.close()
  await once(local, 'close')
  const dir = mkdtempSync(join(tmpdir(), 'bb-pets-desktop-'))
  const file = join(dir, 'server-target.json')
  const url = 'ws://127.0.0.1:' + address.port + bridgePath
  const warnings: string[] = []
  const desktop = startDesktopBridge(() => f.pet.toggle(), line => warnings.push(line), file, address.port)
  const f = fixture((titles, send) => {
    send([{ harness: 'codex', id: 'local-codex', title: '', status: 'running', turnKey: '1', resumeKey: '1', updatedAtMs: 1 }])
    return () => {}
  }, desktop)
  const connections: ReturnType<typeof connectDesktop>[] = []
  t.after(async () => {
    for (const client of connections) client.close()
    f.controller.abort()
    await f.done
    desktop.close()
    rmSync(dir, { recursive: true })
  })
  const last = () => JSON.parse(f.messages.at(-1)!)
  const bb = () => last().threads.find((row: { harness: string }) => row.harness === 'bb')
  const navigated: unknown[] = []
  let listeners = 0
  let change: (() => void) | undefined
  let waiting = false
  function remote(origin: string, title: string, titles = true) {
    const sdk = {
      threads: { list: async () => [{
        id: 'thread-1', title, status: 'active', activity: {}, runtime: {}, hasPendingInteraction: waiting,
        createdAt: 1, updatedAt: 2, statusChangedAt: 2, latestAttentionAt: 0,
      }] },
      subscribe({ event, callback }: { event: string, callback: (data: unknown) => void }) {
        listeners++
        if (event === 'thread:changed') change = () => callback({ id: 'thread-1', changes: ['status-changed'] })
        return () => listeners--
      },
    } as unknown as Parameters<typeof connectDesktop>[0]
    const client = connectDesktop(sdk, {
      toThread: id => navigated.push(id), toCompose: args => navigated.push(args),
    }, titles, () => {
      const socket = new Socket(url, { origin })
      socket.on('error', () => {})
      return socket as unknown as WebSocket
    })
    connections.push(client)
    return client
  }
  f.pet.follow({ bb: true, codex: true })
  await until(() => bb()?.id === 'thread-1')
  const first = 'https://one.example'
  writeFileSync(file, JSON.stringify({ target: 'custom', customServerUrl: first + '/' }))
  await until(() => f.listeners() === 0)
  assert.deepEqual(last().threads.map((row: { id: string }) => row.id), ['local-codex'])
  const wrong = new Socket(url, { origin: 'https://one.example.attacker.invalid' })
  const [rejected] = await once(wrong, 'error')
  assert.match(rejected.message, /401/)
  const client = remote(first, 'First remote')
  await until(() => bb()?.status === 'running')
  f.child.stdout.write('{"localLaunch":true}\n')
  const secondWindow = new Socket(url, { origin: first })
  t.after(() => secondWindow.terminate())
  const [capability] = await once(secondWindow, 'message')
  assert.deepEqual(JSON.parse(capability.toString()), { localLaunch: true })
  const revoked = once(secondWindow, 'message')
  f.child.stdout.write('{"localLaunch":false}\n')
  assert.deepEqual(JSON.parse((await revoked)[0].toString()), { localLaunch: false })
  secondWindow.close()
  const id = bb().id
  assert.match(id, /^remote:/)
  assert.equal(bb().title, '')
  assert.ok(!f.messages.join('').includes('First remote'))
  assert.equal(await client.toggle(), true)
  assert.equal(last().visible, 'toggle')
  f.child.stdout.write(JSON.stringify({ open: id }) + '\n{"newThread":true}\n')
  await until(() => navigated.length === 2)
  assert.deepEqual(navigated, ['thread-1', { focusPrompt: true }])
  assert.deepEqual(f.calls, [])
  assert.deepEqual(f.signals, [])
  waiting = true
  change!()
  await until(() => bb()?.status === 'waiting')
  f.pet.configure({ theme: 'auto', showTitles: true })
  await until(() => bb()?.title === 'First remote')
  f.pet.follow({ bb: false, codex: true })
  await until(() => listeners === 0)
  assert.equal(bb(), undefined)
  f.pet.follow({ bb: true, codex: true })
  await until(() => bb()?.id === id)
  const second = 'https://two.example'
  writeFileSync(file, JSON.stringify({ target: 'connect', connectServer: { url: second } }))
  await until(() => !bb() && !listeners)
  client.close()
  const next = remote(second, 'Second remote', false)
  await until(() => bb()?.status === 'waiting')
  assert.notEqual(bb().id, id)
  assert.equal(bb().title, '')
  f.child.stdout.write(JSON.stringify({ open: id }) + '\n')
  next.close()
  await until(() => !bb() && !listeners)
  assert.equal(f.listeners(), 0)
  assert.equal(last().threads.length, 1)
  assert.equal(navigated.length, 2)
  writeFileSync(file, JSON.stringify({ target: 'builtin', customServerUrl: first }))
  await until(() => bb()?.id === 'thread-1')
  assert.equal(last().threads.length, 2)
  assert.equal(f.listeners(), 2)
  assert.deepEqual(warnings, [])
})
