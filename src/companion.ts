import { spawn, type ChildProcessWithoutNullStreams } from 'node:child_process'
import { createInterface } from 'node:readline'
import type { BbPluginApi } from '@get-bb/plugin-sdk'
import { createUpdater } from './updates.ts'
import { watchCodex } from './codex.ts'
import type { DesktopBridge } from './desktopBridge.ts'
import { bbOnly, selection, type Selection } from './harness.ts'
import { watchThreads, type PetThread } from './threads.ts'

export type Options = { theme: string, showTitles: boolean }
export type Companion = {
  status(): string
  configure(options: Options): void
  follow(value: Selection): void
  show(visible: boolean): void
  toggle(): void
}

export function startOverlay(executable: string, builtins: string, settings: string) {
  const env: NodeJS.ProcessEnv = { BB_PETS_BUILTINS: builtins, BB_PETS_SETTINGS_DIR: settings }
  if (process.platform === 'win32') env.BB_PETS_DESKTOP_EXE = process.execPath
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
  harnesses: Selection = bbOnly,
  saveSelection?: (value: Selection) => Promise<Selection>,
  { startCodex = watchCodex, desktop }: { startCodex?: typeof watchCodex, desktop?: DesktopBridge } = {},
) {
  let remote = false
  let unlisten: (() => void) | undefined
  let bbThreads: PetThread[] = []
  let codexThreads: PetThread[] = []
  let stopBB: (() => void) | undefined
  let stopCodex: (() => void) | undefined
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
    const threads = [...bbThreads, ...codexThreads]
    const message = {
      theme: options.theme,
      harnesses,
      visible: visibility,
      threads: options.showTitles ? threads : threads.map(row => ({ ...row, title: '' })),
    }
    visibility = undefined
    pending = false
    blocked = !child.stdin.write(JSON.stringify(message) + '\n')
  }

  function follow(value: Selection, reloadTitles = false) {
    if (stopping) return
    harnesses = value
    if (!value.bb || (reloadTitles && remote)) {
      stopBB?.()
      stopBB = undefined
      bbThreads = []
    }
    if (value.bb && !stopBB) {
      const publish = (next: PetThread[]) => {
        bbThreads = next
        flush()
      }
      stopBB = remote && desktop ? desktop.watchRemote(options.showTitles, publish) : watchThreads(bb, signal, publish)
    }
    if (!value.codex || reloadTitles) {
      stopCodex?.()
      stopCodex = undefined
      codexThreads = []
    }
    if (value.codex) {
      stopCodex ??= startCodex(options.showTitles, next => {
        codexThreads = next
        flush()
      }, message => bb.log.warn(message))
    }
    flush()
  }

  const update = createUpdater(bb.sdk.plugins, signal, petUpdate => {
    if (!stopping && child.stdin.writable) child.stdin.write(JSON.stringify({ petUpdate }) + '\n')
  })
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
    if (typeof message?.localLaunch === 'boolean') {
      desktop?.localLaunch(message.localLaunch)
    } else if (message?.petUpdate) {
      void update(message.petUpdate)
    } else if (message?.follow && saveSelection) {
      const request = selection.safeParse(message.follow)
      if (request.success) void saveSelection(request.data).catch(() => bb.log.warn('Could not save Follow Harness.'))
    } else if (message?.newThread === true && harnesses.bb) {
      if (remote) desktop?.navigate()
      else bb.realtime.publish('new-thread', null)
    } else if (typeof message?.open === 'string' && bbThreads.some(row => row.id === message.open)) {
      if (remote) return desktop?.navigate(message.open)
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

  signal.addEventListener('abort', stop, { once: true })
  try {
    if (signal.aborted) {
      stop()
    } else {
      attach({
        status: () => status,
        follow,
        configure(next) {
          const reloadTitles = options.showTitles !== next.showTitles
          options = next
          follow(harnesses, reloadTitles)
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
      if (desktop) {
        unlisten = desktop.listen(active => {
          stopBB?.()
          stopBB = undefined
          bbThreads = []
          remote = active
          follow(harnesses)
        })
      } else follow(harnesses)
    }
    const code = await closed
    if (signal.aborted) return
    if (error) throw error
    if (code !== 0) throw new Error('BB Pets exited unexpectedly (' + code + ')')
  } finally {
    signal.removeEventListener('abort', stop)
    unlisten?.()
    stopBB?.()
    stopCodex?.()
    lines.close()
    if (child.exitCode === null && child.signalCode === null && !error) {
      stop()
      await closed
    }
    clearTimeout(timeout)
  }
}
