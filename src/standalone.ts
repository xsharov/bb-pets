import { createInterface } from 'node:readline'
import { createUpdater } from './updates.ts'
import { watchCodex } from './codex.ts'

const controls = createInterface({ input: process.stdin })
const lifetime = new AbortController()
const update = createUpdater(undefined, lifetime.signal, petUpdate => {
  process.stdout.write(JSON.stringify({ petUpdate }) + '\n')
})
let showTitles: boolean | undefined
let stop: (() => void) | undefined
let blocked = false
let pending: string | undefined

function publish(line: string) {
  if (blocked) {
    pending = line
    return
  }
  blocked = !process.stdout.write(line)
}

process.stdout.on('drain', () => {
  blocked = false
  const line = pending
  pending = undefined
  if (line) publish(line)
})
process.stdout.on('error', () => controls.close())
controls.on('close', () => {
  lifetime.abort()
  stop?.()
  process.stdin.destroy()
})
controls.on('line', line => {
  let request
  try { request = JSON.parse(line) } catch { return }
  if (request?.petUpdate) return void update(request.petUpdate)
  if (typeof request?.showTitles !== 'boolean' || request.showTitles === showTitles) return
  stop?.()
  pending = undefined
  showTitles = request.showTitles
  stop = watchCodex(request.showTitles, threads => publish(JSON.stringify({ threads }) + '\n'), console.warn)
})
