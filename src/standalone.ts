import { createInterface } from 'node:readline'
import { watchCodex } from './codex.ts'

const controls = createInterface({ input: process.stdin })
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
  stop?.()
  process.stdin.destroy()
})
controls.on('line', line => {
  let request
  try { request = JSON.parse(line) } catch { return }
  if (typeof request?.showTitles !== 'boolean' || request.showTitles === showTitles) return
  stop?.()
  pending = undefined
  showTitles = request.showTitles
  stop = watchCodex(request.showTitles, threads => publish(JSON.stringify({ threads }) + '\n'), console.warn)
})
