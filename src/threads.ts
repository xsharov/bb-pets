import type { BbPluginApi } from '@get-bb/plugin-sdk'

export type PetThread = {
  harness: 'bb' | 'codex'
  id: string
  title: string
  status: 'running' | 'waiting' | 'failed' | 'review'
  turnKey: string
  resumeKey: string
  updatedAtMs: number
  activity?: 'agent' | 'command' | 'planning' | 'starting' | 'stopping' | 'queued' | 'host' | 'workflow'
}

type Thread = Awaited<ReturnType<BbPluginApi['sdk']['threads']['list']>>[number]
type State = Pick<PetThread, 'status' | 'activity'>

function state(row: Thread): State | undefined {
  if (row.archivedAt != null || row.deletedAt != null || row.visibility === 'hidden') return
  const unread = row.latestAttentionAt > (row.lastReadAt ?? 0)
  const { activity, status, runtime } = row
  if (row.hasPendingInteraction) return { status: 'waiting' }
  if (status === 'error' && unread) return { status: 'failed' }
  if (runtime.displayStatus === 'waiting-for-host') return { status: 'waiting', activity: 'host' }
  if (status === 'starting' || runtime.displayStatus === 'provisioning') return { status: 'running', activity: 'starting' }
  if (status === 'stopping') return { status: 'running', activity: 'stopping' }
  if (activity.activePlanModeCount) return { status: 'running', activity: 'planning' }
  if (activity.activeWorkflowCount) return { status: 'running', activity: 'workflow' }
  if (status !== 'active') {
    if (row.queuedWork === 'failed') return { status: 'failed' }
    if (status === 'idle' && unread) return { status: 'review' }
  }
  if (activity.activeBackgroundAgentCount) return { status: 'running', activity: 'agent' }
  if (activity.activeBackgroundCommandCount) return { status: 'running', activity: 'command' }
  if (status === 'active') return { status: 'running' }
  if (row.queuedWork === 'waiting') return { status: 'running', activity: 'queued' }
}

function inProgress(view: State) {
  return view.status === 'running' || view.status === 'waiting'
}

export function threadTitle(value: string) {
  return Array.from(value.trim().replace(/\s+/gu, ' ')).slice(0, 180).join('')
}

function project(row: Thread, previous?: PetThread): PetThread | undefined {
  const view = state(row)
  if (!view) return
  const changedAt = row.statusChangedAt || row.createdAt
  const updatedAtMs = inProgress(view) || row.queuedWork === 'failed'
    ? Math.max(row.updatedAt, changedAt)
    : row.latestAttentionAt || changedAt
  const sameTurn = previous && (inProgress(previous) || (!inProgress(view) && previous.updatedAtMs === updatedAtMs))
  const resumeKey = String(inProgress(view) ? changedAt : updatedAtMs)
  const turnKey = sameTurn ? previous.turnKey : resumeKey
  const label = row.title?.trim() || row.titleFallback?.trim() || ''
  return { harness: 'bb', id: row.id, title: threadTitle(label), ...view, turnKey, resumeKey, updatedAtMs }
}

const relevantChanges = new Set([
  'thread-created', 'thread-deleted', 'status-changed', 'archived-changed', 'read-state-changed',
  'interactions-changed', 'queue-changed', 'title-changed', 'environment-changed', 'history-rewritten',
])
const relevantEvents = new Set(['client/turn/requested', 'turn/started', 'turn/completed', 'system/thread/interrupted', 'client/turn/rejected'])
const limit = 100

export function watchThreads(bb: BbPluginApi, signal: AbortSignal, publish: (threads: PetThread[]) => void): () => void {
  if (signal.aborted) return () => {}
  let current = new Map<string, PetThread>()
  let lastSnapshot: string | undefined
  const dirty = new Set<string>()
  const ended = new Set<string>()
  let reconcile = true
  let busy = true
  let stopped = false
  let timer: ReturnType<typeof setTimeout> | undefined
  let retryMs = 0

  function schedule() {
    if (stopped || busy || timer || (!reconcile && !dirty.size)) return
    timer = setTimeout(refresh, retryMs || 60)
  }

  async function refresh() {
    timer = undefined
    busy = true
    const full = reconcile
    const ids = [...dirty]
    dirty.clear()
    reconcile = false
    try {
      const next = full ? new Map<string, PetThread>() : new Map(current)
      for (let offset = 0; !stopped; offset += limit) {
        const batch = full ? undefined : ids.slice(offset, offset + limit)
        if (batch) for (const id of batch) next.delete(id)
        const page = await bb.sdk.threads.list({
          archived: false, limit, signal, ...(batch ? { threadIds: batch } : { offset }),
        })
        for (const row of page) {
          const previous = current.get(row.id)
          const lastUpdate = previous?.updatedAtMs ?? 0
          const missedCompletion = row.latestAttentionAt > lastUpdate && row.latestAttentionAt < row.statusChangedAt
          const restarted = (ended.has(row.id) || missedCompletion) && row.statusChangedAt > lastUpdate &&
            (row.status === 'starting' || row.status === 'active')
          const item = project(row, restarted ? undefined : previous)
          if (item) next.set(row.id, item)
        }
        if (full ? page.length < limit : offset + limit >= ids.length) break
      }
      if (stopped || reconcile) return
      retryMs = 0
      for (const id of ended) if (!dirty.has(id)) ended.delete(id)
      for (const id of dirty) {
        const old = current.get(id)
        if (old) next.set(id, old)
        else next.delete(id)
      }
      current = next
      const snapshot = [...next.values()].sort((a, b) => a.id.localeCompare(b.id))
      const key = JSON.stringify(snapshot)
      if (key !== lastSnapshot) {
        publish(snapshot)
        lastSnapshot = key
      }
    } catch {
      if (stopped) return
      if (full) reconcile = true
      else for (const id of ids) dirty.add(id)
      if (!retryMs) bb.log.warn('Unable to refresh BB thread statuses. Retrying.')
      retryMs = Math.min(30_000, retryMs * 2 || 1000)
    } finally {
      busy = false
      schedule()
    }
  }

  const unsubscribe = bb.sdk.subscribe({
    event: 'thread:changed',
    callback({ id, changes, metadata }) {
      if (!changes.some(change => relevantChanges.has(change)) && !metadata?.backgroundActivityChanged &&
          metadata?.hasPendingInteraction === undefined && !metadata?.statusChange &&
          !metadata?.eventTypes?.some(event => relevantEvents.has(event))) return
      if (id) {
        dirty.add(id)
        const status = metadata?.statusChange?.status
        if (status === 'idle' || status === 'error' || metadata?.eventTypes?.includes('turn/completed')) ended.add(id)
      } else reconcile = true
      schedule()
    },
  })
  const disconnect = bb.sdk.subscribe({
    event: 'realtime:connection',
    callback(event) {
      if (event.state !== 'connected') return
      clearTimeout(timer)
      timer = undefined
      retryMs = 0
      reconcile = true
      schedule()
    },
  })
  function stop() {
    if (stopped) return
    stopped = true
    signal.removeEventListener('abort', stop)
    clearTimeout(timer)
    unsubscribe()
    disconnect()
  }
  signal.addEventListener('abort', stop, { once: true })
  void refresh()
  return stop
}
