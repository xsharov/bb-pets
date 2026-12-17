import { existsSync } from 'node:fs'
import { fileURLToPath } from 'node:url'
import type { BbPluginApi } from '@get-bb/plugin-sdk'
import { z } from 'zod'
import { connectOverlay, startOverlay, type Companion } from './companion.ts'
import { startDesktopBridge } from './desktopBridge.ts'
import { bbOnly, harnessRpc, selection, type Selection } from './harness.ts'

export default function plugin(bb: BbPluginApi) {
  const binary = process.platform === 'win32' ? '../bin/bb-pets.exe'
    : process.platform === 'darwin' ? '../bin/BBPets.app/Contents/MacOS/BBPets' : undefined
  const settings = bb.settings.define({
    showTitles: { type: 'boolean', label: 'Show thread titles on the desktop', default: true },
    theme: {
      type: 'select', label: 'Notification theme', options: ['auto', 'light', 'dark'], default: 'auto',
      experimental_optionLabels: { auto: 'System', light: 'Light', dark: 'Dark' },
    },
  })
  let pet: Companion | undefined
  let restart: (() => void) | undefined
  settings.onChange(next => pet?.configure(next))

  async function getHarnesses() {
    const saved = selection.safeParse(await bb.storage.kv.get('harnesses'))
    return saved.success ? saved.data : bbOnly
  }

  async function setHarnesses(value: Selection) {
    await bb.storage.kv.set('harnesses', value)
    pet?.follow(value)
    bb.rpc.experimental_invalidate(['harnesses'])
    return value
  }

  function togglePet() {
    if (pet) pet.toggle()
    else if (restart) restart()
    else throw new Error('BB Pets is starting. Try again shortly.')
    return null
  }

  bb.rpc.register({ ...harnessRpc, togglePet: { input: z.null(), output: z.null() } }, {
    getHarnesses, setHarnesses, togglePet,
  })

  if (!binary) return
  const executable = fileURLToPath(new URL(binary, import.meta.url))
  const builtins = fileURLToPath(new URL('../assets/pets', import.meta.url))
  if (!existsSync(executable)) {
    bb.status.needsConfiguration('Native companion missing. Run npm run build or install the archive for your platform.')
    return
  }

  bb.background.service('companion', {
    async start(signal) {
      const directory = bb.storage.experimental_directory()
      const desktop = startDesktopBridge(togglePet, message => bb.log.warn(message))
      try {
        while (!signal.aborted) {
          const [options, harnesses] = await Promise.all([settings.get(), getHarnesses()])
          if (signal.aborted) return
          const child = startOverlay(executable, builtins, directory)
          try {
            await connectOverlay(bb, child, signal, options, current => { pet = current },
              harnesses, setHarnesses, { desktop })
          } finally {
            pet = undefined
          }
          if (signal.aborted) return
          await new Promise<void>(resolve => {
            const resume = () => {
              signal.removeEventListener('abort', resume)
              restart = undefined
              resolve()
            }
            restart = resume
            signal.addEventListener('abort', resume, { once: true })
          })
        }
      } finally {
        desktop.close()
      }
    },
  })

  bb.cli.register({
    name: 'desktop-pets',
    summary: 'Control the BB desktop pet',
    commands: [
      { name: 'show', summary: 'Show the pet', usage: 'bb desktop-pets show' },
      { name: 'hide', summary: 'Hide the desktop pet', usage: 'bb desktop-pets hide' },
      { name: 'status', summary: 'Check the pet without exposing thread titles', usage: 'bb desktop-pets status' },
    ],
    async run(argv) {
      const [action = 'status'] = argv
      if (argv.length > 1 || !['show', 'hide', 'status'].includes(action)) {
        const help = 'Usage: bb desktop-pets [show|hide|status]\n'
        return action === '--help' ? { exitCode: 0, stdout: help } : { exitCode: 1, stderr: help }
      }
      if (action === 'status') return { exitCode: 0, stdout: (pet?.status() ?? (restart ? 'Closed' : 'Starting')) + '\n' }
      if (pet) pet.show(action === 'show')
      else if (action === 'show' && restart) restart()
      else if (!restart) return { exitCode: 1, stderr: 'BB Pets is starting. Try again shortly.\n' }
      return { exitCode: 0 }
    },
  })
}
