import type { ClockState, MoveRequest, Player } from './types'
import type { UciEngine } from './uci'

export type Level = 'easy' | 'medium' | 'strong'
export type Strength = Level | 'hint'

const DEPTH: Partial<Record<Strength, number>> = { easy: 2, medium: 5 }
const STRONG_MOVE_MS = 3000
const HINT_MS = 2000

export function goCommand(strength: Strength, clock: ClockState | null): string {
  if (strength === 'hint') return `go movetime ${HINT_MS}`
  const parts = ['go']
  const depth = DEPTH[strength]
  if (depth) parts.push(`depth ${depth}`)
  if (clock) {
    const ms = (value: number) => Math.max(1, Math.floor(value))
    parts.push(
      `wtime ${ms(clock.whiteMs)} btime ${ms(clock.blackMs)}`,
      `winc ${clock.incrementMs} binc ${clock.incrementMs}`,
    )
  } else if (!depth) {
    parts.push(`movetime ${STRONG_MOVE_MS}`)
  }
  return parts.join(' ')
}

export class EnginePlayer implements Player {
  constructor(
    private readonly engine: UciEngine,
    private readonly strength: Strength,
  ) {}

  requestMove({ moves, clock, onThought }: MoveRequest): Promise<string> {
    const position = ['position startpos', ...(moves.length ? ['moves', ...moves] : [])].join(' ')
    return this.engine.search(position, goCommand(this.strength, clock), onThought)
  }

  cancel(): void {
    this.engine.cancel()
  }

  newGame(): void {
    this.engine.newGame()
  }
}
