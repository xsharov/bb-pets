import { spawn, type ChildProcessWithoutNullStreams } from 'node:child_process'
import { createInterface } from 'node:readline'
import type { BbPluginApi } from '@get-bb/plugin-sdk'
import { watchThreads, type PetThread } from './threads.ts'

export type Options = { theme: string, showTitles: boolean }
export type Companion = {
  status(): string
  configure(options: Options): void
  show(visible: boolean): void
  toggle(): void
}

export function startOverlay(executable: string, builtins: string, settings: string) {
  const env: NodeJS.ProcessEnv = { BB_PETS_BUILTINS: builtins, BB_PETS_SETTINGS_DIR: settings }
  for (const key of ['SystemRoot', 'USERPROFILE', 'HOME', 'APPDATA', 'LOCALAPPDATA', 'TMP', 'TEMP', 'TMPDIR',
    'PATH', 'LANG', 'BB_DATA_DIR', 'CODEX_HOME', 'CLAUDE_CONFIG_DIR']) {
    if (process.env[key]) env[key] = process.env[key]
  }
  return spawn(executable, ['--plugin'], { env, stdio: 'pipe' })
}

export async function connectOverlay(
  bb: BbPluginApi,
  child: ChildProcessWithoutNullStreams,
  signal: AbortSignal,
  options: Options,
  attach: (pet: Companion) => void,
) {
  let threads: PetThread[] = []
  let status = 'Starting'
  let blocked = false
  let pending = false
  let visibility: boolean | 'toggle' | undefined
  let stopping = false
  let timeout: ReturnType<typeof setTimeout> | undefined
  let error: Error | undefined
  const lines = createInterface({ input: child.stdout })
  const closed = new Promise<number | null>(resolve => child.once('close', resolve))

  function stop() {
    if (stopping) return
    stopping = true
    child.stdin.end()
    timeout = setTimeout(() => child.kill(), 2000)
  }

  function flush() {
    if (stopping || !child.stdin.writable) return
    if (blocked) {
      pending = true
      return
    }
    const message = {
      theme: options.theme,
      visible: visibility,
      threads: options.showTitles ? threads : threads.map(row => ({ ...row, title: '' })),
    }
    visibility = undefined
    pending = false
    blocked = !child.stdin.write(JSON.stringify(message) + '\n')
  }

  child.on('error', err => { error = err })
  child.stdin.on('error', () => stop())
  child.stdin.on('drain', () => {
    blocked = false
    if (pending) flush()
  })
  child.stderr.resume()
  lines.on('line', line => {
    if (stopping || line.length > 1024) return
    let message
    try { message = JSON.parse(line) } catch { return }
    if (message?.newThread === true) {
      bb.realtime.publish('new-thread', null)
    } else if (typeof message?.open === 'string' && threads.some(row => row.id === message.open)) {
      void bb.sdk.threads.open({ threadId: message.open, file: null })
        .then(({ delivered }) => {
          if (!delivered && !stopping) bb.log.warn('No BB client is connected to open the thread.')
        })
        .catch(() => { if (!stopping) bb.log.warn('Could not open the selected thread in BB.') })
    } else if (typeof message?.visible === 'boolean' && Number.isSafeInteger(message.notices)) {
      status = [message.visible ? 'Visible' : 'Hidden', message.sprite ? 'sprite loaded' : 'no sprite',
        message.notices + (message.notices === 1 ? ' notification' : ' notifications')].join(' · ')
    }
  })

  let unsubscribe: (() => void) | undefined
  signal.addEventListener('abort', stop, { once: true })
  try {
    if (signal.aborted) {
      stop()
    } else {
      attach({
        status: () => status,
        configure(next) {
          options = next
          flush()
        },
        show(visible) {
          visibility = visible
          flush()
        },
        toggle() {
          if (typeof visibility === 'boolean') visibility = !visibility
          else visibility = visibility === 'toggle' ? undefined : 'toggle'
          flush()
        },
      })
      flush()
      unsubscribe = watchThreads(bb, signal, next => {
        threads = next
        flush()
      })
    }
    const code = await closed
    if (signal.aborted) return
    if (error) throw error
    if (code !== 0) throw new Error('BB Pets exited unexpectedly (' + code + ')')
  } finally {
    signal.removeEventListener('abort', stop)
    unsubscribe?.()
    lines.close()
    if (child.exitCode === null && child.signalCode === null && !error) {
      stop()
      await closed
    }
    clearTimeout(timeout)
  }
}
