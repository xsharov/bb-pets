import type { BbPluginApi } from '@get-bb/plugin-sdk'
import { setTimeout as delay } from 'node:timers/promises'

const pluginId = 'desktop-pets'
const stable = /^(0|[1-9]\d{0,6})\.(0|[1-9]\d{0,6})\.(0|[1-9]\d{0,6})$/
type Plugins = Pick<BbPluginApi['sdk']['plugins'], 'checkUpdates' | 'experimental_startUpdate' | 'experimental_updateJobs'>
type Result = { status: 'current' | 'failed' | 'incompatible' | 'updated' }
  | { status: 'available' | 'download', version: string }

async function checkZip(current: string, standalone: boolean, signal: AbortSignal): Promise<Result> {
  const response = await fetch('https://api.github.com/repos/xsharov/bb-pets/releases/latest', {
    headers: { 'User-Agent': 'BB-Pets' }, signal,
  })
  if (!response.ok) return { status: 'failed' }
  const release = await response.json() as { tag_name: string, assets: { name: string }[], draft: boolean, prerelease: boolean }
  const version = release.tag_name.slice(1)
  if (release.draft || release.prerelease || release.tag_name[0] !== 'v' || !stable.test(version)) return { status: 'failed' }
  const installed = current.split('.').map(Number)
  const difference = version.split('.').map((part, i) => Number(part) - installed[i]).find(delta => delta !== 0)
  if (!difference || difference < 0) return { status: 'current' }
  const name = standalone ? 'codex-pets' : 'bb-pets'
  const platform = process.platform === 'win32' ? 'win-x64' : 'macos-universal'
  const asset = name + '-' + version + '-' + platform + '.zip'
  return release.assets.some(file => file.name === asset) ? { status: 'download', version } : { status: 'failed' }
}

export function createUpdater(plugins: Plugins | undefined, signal: AbortSignal, send: (result: Result) => void) {
  let candidate: { label: string, expectedVersion: string } | undefined
  let busy = false

  async function check(version: string): Promise<Result> {
    candidate = undefined
    const timeout = AbortSignal.any([signal, AbortSignal.timeout(30000)])
    if (!plugins) return checkZip(version, true, timeout)
    const entries = await plugins.checkUpdates({ pluginId, signal: timeout })
    const entry = entries.find(item => item.id === pluginId)
    if (!entry || entry.devMode || entry.outcome === 'pinned') return checkZip(version, false, timeout)
    if (entry.outcome === 'current' || entry.outcome === 'incompatible') return { status: entry.outcome }
    if (entry.outcome !== 'update-available' || !entry.candidate?.version || !stable.test(entry.candidate.label)) {
      return { status: 'failed' }
    }
    candidate = { label: entry.candidate.label, expectedVersion: entry.candidate.version }
    return { status: 'available', version: candidate.label }
  }

  async function install(version: string): Promise<Result> {
    if (!plugins || !candidate || version !== candidate.label) return { status: 'failed' }
    const { expectedVersion } = candidate
    candidate = undefined
    let job = await plugins.experimental_startUpdate({ pluginId, expectedVersion })
    const timeout = AbortSignal.any([signal, AbortSignal.timeout(180000)])
    while (job.state === 'queued' || job.state === 'running') {
      await delay(1000, undefined, { signal: timeout })
      job = await plugins.experimental_updateJobs.get({ jobId: job.id })
    }
    if (job.state !== 'completed' || job.result.outcome === 'rolled-back') return { status: 'failed' }
    return { status: job.result.outcome }
  }

  return async (request: unknown) => {
    if (busy || signal.aborted || typeof request !== 'object' || request === null) return
    const { action, version } = request as Record<string, unknown>
    if ((action !== 'check' && action !== 'install') || typeof version !== 'string' || !stable.test(version)) return
    busy = true
    let result: Result
    try {
      result = await (action === 'check' ? check(version) : install(version))
    } catch {
      result = { status: 'failed' }
    } finally {
      busy = false
    }
    if (!signal.aborted) send(result)
  }
}
