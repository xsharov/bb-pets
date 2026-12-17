export type PetThread = {
  harness: 'bb' | 'codex'
  id: string
  hostId?: string
  title: string
  status: 'running' | 'waiting' | 'failed' | 'review'
  turnKey: string
  resumeKey: string
  updatedAtMs: number
  activity?: 'agent' | 'command' | 'planning' | 'starting' | 'stopping' | 'queued' | 'host' | 'workflow'
}

export function threadTitle(value: string) {
  return Array.from(value.trim().replace(/\s+/gu, ' ')).slice(0, 180).join('')
}
