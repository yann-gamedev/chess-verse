import { Channel, invoke } from '@tauri-apps/api/core'
import type { Connect } from './uci'

type EngineEvent = { type: 'line'; line: string } | { type: 'exit' }

/** Connects to an engine process that the Rust side runs under the name `id`. */
export const connectEngine =
  (id: string): Connect =>
  async (onLine, onExit) => {
    let open = true
    const exit = () => {
      if (open) onExit()
      open = false
    }
    const channel = new Channel<EngineEvent>()
    channel.onmessage = (event) => {
      if (!open) return
      if (event.type === 'line') onLine(event.line)
      else exit()
    }
    await invoke('engine_start', { id, onEvent: channel })
    return {
      // A failed write means that the process is gone
      send: (line) => void invoke('engine_send', { id, line }).catch(exit),
      close: () => {
        open = false
        void invoke('engine_stop', { id })
      },
    }
  }

export const savePgn = (pgn: string, name: string): Promise<boolean> =>
  invoke('save_pgn', { pgn, name })
