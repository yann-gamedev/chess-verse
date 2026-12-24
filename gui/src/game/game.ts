import { Chess } from 'chess.js'

export type Color = 'w' | 'b'

export interface TimeControl {
  baseMs: number
  incrementMs: number
}

export type EndReason =
  | 'checkmate'
  | 'stalemate'
  | 'material'
  | 'repetition'
  | 'fifty-moves'
  | 'time'
  | 'time-material'
  | 'resignation'

export interface GameResult {
  winner: Color | null
  reason: EndReason
}

export const other = (color: Color): Color => (color === 'w' ? 'b' : 'w')

/** One game: rules, clocks, undo and the result. Knows nothing about who plays. */
export class Game {
  private readonly chess: Chess
  private clocks: Record<Color, number>
  /** Clocks at the start of each ply, so that undo can restore them. */
  private readonly clockHistory: Record<Color, number>[] = []
  /** When the side to move started thinking; null while the clock stands still. */
  private turnStartedAt: number | null
  private endResult: GameResult | null = null
  private readonly startedOn = new Date()

  constructor(
    readonly timeControl: TimeControl | null,
    private readonly now: () => number = () => performance.now(),
    fen?: string,
  ) {
    this.chess = new Chess(fen)
    const base = timeControl?.baseMs ?? 0
    this.clocks = { w: base, b: base }
    this.turnStartedAt = now()
  }

  get turn(): Color {
    return this.chess.turn()
  }

  get fen(): string {
    return this.chess.fen()
  }

  get result(): GameResult | null {
    return this.endResult
  }

  get inCheck(): boolean {
    return this.chess.isCheck()
  }

  /** Moves so far in UCI notation, as engines expect them. */
  get moves(): string[] {
    return this.chess.history({ verbose: true }).map((move) => move.lan)
  }

  get sanMoves(): string[] {
    return this.chess.history()
  }

  legalMoves(): { from: string; to: string; uci: string; san: string }[] {
    if (this.endResult) return []
    return this.chess
      .moves({ verbose: true })
      .map(({ from, to, lan, san }) => ({ from, to, uci: lan, san }))
  }

  clockMs(color: Color): number {
    const running = this.turnStartedAt !== null && color === this.turn
    const elapsed = running ? this.now() - this.turnStartedAt! : 0
    return Math.max(0, this.clocks[color] - elapsed)
  }

  /** Play a UCI move. Returns false, changing nothing, if it is not legal. */
  play(uci: string): boolean {
    if (this.checkFlag()) return false
    const move = this.legalMoves().find((candidate) => candidate.uci === uci)
    if (!move) return false

    const mover = this.turn
    const left = this.clockMs(mover)
    this.clockHistory.push({ ...this.clocks })
    this.clocks[mover] = left + (this.timeControl?.incrementMs ?? 0)
    this.chess.move(move.san)
    if (this.turnStartedAt !== null) this.turnStartedAt = this.now()

    const end = this.boardResult(mover)
    if (end) this.finish(end)
    return true
  }

  /** End the game if the side to move has run out of time. */
  checkFlag(): boolean {
    if (this.endResult || !this.timeControl || this.clockMs(this.turn) > 0) return false
    const opponent = other(this.turn)
    this.finish(
      this.hasOnlyKing(opponent)
        ? { winner: null, reason: 'time-material' }
        : { winner: opponent, reason: 'time' },
    )
    return true
  }

  resign(color: Color): void {
    if (!this.endResult) this.finish({ winner: other(color), reason: 'resignation' })
  }

  /** The ply where `human` was last to move before now, or null if there is none. */
  undoTarget(human: Color): number | null {
    const parity = human === 'w' ? 0 : 1
    for (let ply = this.clockHistory.length - 1; ply >= 0; --ply) {
      if (ply % 2 === parity) return ply
    }
    return null
  }

  undoTo(ply: number): void {
    if (ply >= this.clockHistory.length) return
    this.clocks = { ...this.clockHistory[ply] }
    while (this.clockHistory.length > ply) {
      this.chess.undo()
      this.clockHistory.pop()
    }
    this.endResult = null
    this.turnStartedAt = this.now()
  }

  pause(): void {
    if (this.turnStartedAt === null) return
    this.clocks[this.turn] = this.clockMs(this.turn)
    this.turnStartedAt = null
  }

  resume(): void {
    if (!this.endResult && this.turnStartedAt === null) this.turnStartedAt = this.now()
  }

  pgn(white: string, black: string): string {
    const day = this.startedOn
    const pad = (value: number) => String(value).padStart(2, '0')
    const score = !this.endResult
      ? '*'
      : this.endResult.winner === null
        ? '1/2-1/2'
        : this.endResult.winner === 'w'
          ? '1-0'
          : '0-1'
    const headers: Record<string, string> = {
      Event: 'Chess-Verse',
      Site: '?',
      Date: `${day.getFullYear()}.${pad(day.getMonth() + 1)}.${pad(day.getDate())}`,
      Round: '-',
      White: white,
      Black: black,
      Result: score,
      TimeControl: this.timeControl
        ? `${this.timeControl.baseMs / 1000}+${this.timeControl.incrementMs / 1000}`
        : '-',
    }
    for (const [key, value] of Object.entries(headers)) this.chess.setHeader(key, value)
    return this.chess.pgn() + '\n'
  }

  private finish(result: GameResult): void {
    this.pause()
    this.endResult = result
  }

  private boardResult(mover: Color): GameResult | null {
    if (this.chess.isCheckmate()) return { winner: mover, reason: 'checkmate' }
    if (this.chess.isStalemate()) return { winner: null, reason: 'stalemate' }
    if (this.chess.isInsufficientMaterial()) return { winner: null, reason: 'material' }
    if (this.chess.isThreefoldRepetition()) return { winner: null, reason: 'repetition' }
    if (this.chess.isDrawByFiftyMoves()) return { winner: null, reason: 'fifty-moves' }
    return null
  }

  private hasOnlyKing(color: Color): boolean {
    return this.chess
      .board()
      .flat()
      .every((piece) => !piece || piece.color !== color || piece.type === 'k')
  }
}
