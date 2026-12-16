import { z } from 'zod'

export const selection = z.object({ bb: z.boolean(), codex: z.boolean() }).refine(value => value.bb || value.codex)
export type Selection = z.infer<typeof selection>
export const bbOnly: Selection = { bb: true, codex: false }

export const harnessRpc = {
  getHarnesses: { input: z.null(), output: selection, tags: () => ['harnesses'] },
  setHarnesses: { input: selection, output: selection },
}
