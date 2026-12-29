import assert from 'node:assert/strict'
import { test, type TestContext } from 'node:test'
import { connectDesktop } from '../src/desktopClient.ts'

function fixture(t: TestContext) {
  t.mock.timers.enable({ apis: ['setTimeout'] })
  const previous = Object.getOwnPropertyDescriptor(globalThis, 'localStorage')
  const storage = new Map<string, string>()
  Object.defineProperty(globalThis, 'localStorage', {
    configurable: true,
    value: { getItem: storage.get.bind(storage), setItem: storage.set.bind(storage), removeItem: storage.delete.bind(storage) },
  })
  const links: string[] = []
  const sent: unknown[] = []
  let socket!: WebSocket
  function page(handled = true) {
    const client = connectDesktop({} as Parameters<typeof connectDesktop>[0], {
      toThread() {}, toCompose() {},
      openUrl(url) { links.push(url); return handled },
    }, false, () => {
      const current = {
        readyState: WebSocket.CONNECTING,
        send(data: string) { sent.push(JSON.parse(data)) },
        close() { current.onclose?.({} as CloseEvent) },
      } as unknown as WebSocket
      socket = current
      return current
    })
    t.after(() => client.close())
    return client
  }
  t.after(() => {
    if (previous) Object.defineProperty(globalThis, 'localStorage', previous)
    else Reflect.deleteProperty(globalThis, 'localStorage')
  })
  function open() {
    Object.assign(socket, { readyState: WebSocket.OPEN })
    socket.onopen?.({} as Event)
  }
  function receive(message: object) {
    socket.onmessage?.({ data: JSON.stringify(message) } as MessageEvent)
  }
  return { page, open, receive, links, sent, disconnect: () => socket.close() }
}

test('a remote cold start requests one local launch and leaves the newly visible pet alone', async t => {
  const f = fixture(t)
  const initial = f.page()
  f.open()
  f.receive({ localLaunch: true })
  initial.close()

  const remote = f.page()
  f.disconnect()
  t.mock.timers.tick(5000)
  assert.deepEqual(f.links, [])
  const click = remote.toggle()
  const repeat = remote.toggle()
  t.mock.timers.tick(600)
  await Promise.resolve()
  assert.deepEqual(f.links, ['bb-pets://start-local'])
  f.disconnect()
  t.mock.timers.tick(500)
  f.open()
  assert.equal(await click, true)
  assert.equal(await repeat, true)
  assert.deepEqual(f.sent, [])
  const next = remote.toggle()
  f.receive({ toggled: true })
  assert.equal(await next, true)
  assert.deepEqual(f.sent, [{ toggle: true }])
})

test('a brief reconnect uses the existing bridge without reopening the application', async t => {
  const f = fixture(t)
  const remote = f.page()
  f.open()
  f.receive({ localLaunch: true })
  f.disconnect()
  const click = remote.toggle()
  f.open()
  await Promise.resolve()
  f.receive({ toggled: false })
  assert.equal(await click, false)
  assert.deepEqual(f.sent, [{ toggle: true }])
  assert.deepEqual(f.links, [])
})

test('missing or revoked Mac link support never opens an unregistered URL', async t => {
  const f = fixture(t)
  const remote = f.page()
  const unavailable = remote.toggle()
  t.mock.timers.tick(600)
  assert.equal(await unavailable, false)
  f.open()
  f.receive({ localLaunch: true })
  f.receive({ localLaunch: false })
  f.disconnect()
  const revoked = remote.toggle()
  t.mock.timers.tick(600)
  assert.equal(await revoked, false)
  assert.deepEqual(f.links, [])
})

test('a rejected or unanswered launch does not toggle the server or leave a pending click', async t => {
  const f = fixture(t)
  const unsupported = f.page(false)
  f.open()
  f.receive({ localLaunch: true })
  f.disconnect()
  const rejected = unsupported.toggle()
  t.mock.timers.tick(600)
  assert.equal(await rejected, false)
  unsupported.close()
  const remote = f.page()
  const click = remote.toggle()
  t.mock.timers.tick(600)
  await Promise.resolve()
  t.mock.timers.tick(30_000)
  assert.equal(await click, false)
  const navigating = remote.toggle()
  remote.close()
  assert.equal(await navigating, true)
  assert.equal(f.links.length, 2)
  assert.deepEqual(f.sent, [])
})
