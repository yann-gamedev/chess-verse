import type { Color } from '../game/game'

export interface ClockState {
  whiteMs: number
  blackMs: number
  incrementMs: number
}

export interface Thought {
  /** Best move so far, in UCI notation. */
  move: string
  /** From the point of view of the side to move. */
  score: { kind: 'cp' | 'mate'; value: number }
  depth: number
}

export interface MoveRequest {
  /** All moves since the starting position, in UCI notation. */
  moves: string[]
  fen: string
  turn: Color
  clock: ClockState | null
  onThought?: (thought: Thought) => void
}

/**
 * Anything that can choose a move. Chess-Verse today; an LLM can be added by
 * implementing this. The returned move is checked by the caller, so a player
 * may be wrong, slow, or fail.
 */
export interface Player {
  requestMove(request: MoveRequest): Promise<string>
  /** Abandon the current request; its promise may reject or never matter. */
  cancel(): void
  newGame(): void
}
