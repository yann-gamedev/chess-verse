import { SearchCancelled } from '../players/uci'
import type { Level } from '../players/enginePlayer'
import type { Player, Thought } from '../players/types'
import { Game, other, type Color, type GameResult, type TimeControl } from './game'

export interface GameSettings {
  human: Color
  level: Level
  timeControl: TimeControl | null
}

export interface Players {
  opponent: (level: Level) => Player
  /** Plays the human side after "Pass the Controller to AI". */
  assistant: Player
  advisor: Player
}

export interface Snapshot {
  settings: GameSettings | null
  fen: string
  turn: Color
  inCheck: boolean
  sanMoves: string[]
  lastMove: { from: string; to: string } | null
  legalMoves: { from: string; to: string; uci: string; san: string }[]
  result: GameResult | null
  aiInControl: boolean
  /** The human may move a piece right now. */
  humanToPlay: boolean
  hintsOn: boolean
  hint: (Thought & { san: string }) | null
  hintFailed: boolean
  canUndo: boolean
  /** Set while the game is paused because a player failed. */
  failure: 'stopped' | 'illegal' | null
}

const START_FEN = 'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1'

/** Runs a game: decides who moves next, asks them, and validates the answer. */
export class GameController {
  private game: Game | null = null
  private settings: GameSettings | null = null
  private opponent: Player | null = null
  private aiInControl = false
  private hintsOn = true
  private hint: Snapshot['hint'] = null
  private hintFailed = false
  private failure: Snapshot['failure'] = null
  /** Answers to any request but the latest are ignored. */
  private requestId = 0
  private readonly listeners = new Set<() => void>()
  private snapshot: Snapshot

  constructor(
    private readonly players: Players,
    private readonly now?: () => number,
  ) {
    this.snapshot = this.takeSnapshot()
  }

  subscribe = (listener: () => void): (() => void) => {
    this.listeners.add(listener)
    return () => this.listeners.delete(listener)
  }

  getSnapshot = (): Snapshot => this.snapshot

  clockMs = (color: Color): number | null =>
    this.game?.timeControl ? this.game.clockMs(color) : null

  newGame(settings: GameSettings): void {
    this.cancelAll()
    this.settings = settings
    this.game = new Game(settings.timeControl, this.now)
    this.opponent = this.players.opponent(settings.level)
    this.aiInControl = false
    this.failure = null
    this.opponent.newGame()
    this.players.assistant.newGame()
    this.next()
  }

  playMove(uci: string): boolean {
    if (!this.game || !this.snapshot.humanToPlay) return false
    const played = this.game.play(uci)
    // A move after the flag fell is refused, but it does end the game
    if (played || this.game.result) this.next()
    return played
  }

  passController(): void {
    this.setController(true)
  }

  takeBackControl(): void {
    this.setController(false)
  }

  undo(): void {
    const target = this.settings && this.game?.undoTarget(this.settings.human)
    if (target === null || target === undefined) return
    this.cancelAll()
    this.game!.undoTo(target)
    this.aiInControl = false
    this.failure = null
    this.next()
  }

  resign(): void {
    if (!this.game || !this.settings || this.game.result) return
    this.game.resign(this.settings.human)
    this.failure = null
    this.next()
  }

  setHints(on: boolean): void {
    if (this.hintsOn === on) return
    this.hintsOn = on
    if (this.isHumanTurn() && !this.aiInControl) this.next()
    else this.publish()
  }

  /** Continue after a player failed, from the same position. */
  retry(): void {
    if (!this.failure) return
    this.failure = null
    this.game?.resume()
    this.next()
  }

  /** Call regularly, so that running out of time ends the game. */
  tick(): void {
    if (this.game?.checkFlag()) this.next()
  }

  pgn(): string {
    if (!this.game || !this.settings) return ''
    const names = { easy: 'Mudah', medium: 'Sedang', strong: 'Kuat' }
    const engine = `Chess-Verse (${names[this.settings.level]})`
    return this.settings.human === 'w'
      ? this.game.pgn('Anda', engine)
      : this.game.pgn(engine, 'Anda')
  }

  private isHumanTurn(): boolean {
    return !!this.game && this.game.turn === this.settings?.human
  }

  private setController(ai: boolean): void {
    if (!this.game || this.game.result || this.aiInControl === ai) return
    this.aiInControl = ai
    // While the opponent thinks only the owner changes; do not disturb its search
    if (!this.isHumanTurn()) {
      this.publish()
      return
    }
    if (this.failure) {
      this.failure = null
      this.game.resume()
    }
    this.next()
  }

  private cancelAll(): void {
    this.requestId++
    this.opponent?.cancel()
    this.players.assistant.cancel()
    this.players.advisor.cancel()
    this.hint = null
    this.hintFailed = false
  }

  /** Drop whatever was running and ask whoever is to move now. */
  private next(): void {
    this.cancelAll()
    if (this.game && !this.game.result && !this.failure) {
      const player = !this.isHumanTurn()
        ? this.opponent
        : this.aiInControl
          ? this.players.assistant
          : null
      if (player) void this.requestMove(player, this.requestId)
      else if (this.hintsOn) void this.requestHint(this.requestId)
    }
    this.publish()
  }

  private moveRequest(game: Game) {
    return {
      moves: game.moves,
      fen: game.fen,
      turn: game.turn,
      clock: game.timeControl && {
        whiteMs: game.clockMs('w'),
        blackMs: game.clockMs('b'),
        incrementMs: game.timeControl.incrementMs,
      },
    }
  }

  private async requestMove(player: Player, id: number): Promise<void> {
    const game = this.game!
    let failure: Snapshot['failure'] = null
    try {
      const move = await player.requestMove(this.moveRequest(game))
      if (id !== this.requestId) return
      if (!game.play(move) && !game.result) failure = 'illegal'
    } catch (error) {
      if (id !== this.requestId || error instanceof SearchCancelled) return
      failure = 'stopped'
    }
    if (failure) {
      game.pause()
      this.failure = failure
    }
    this.next()
  }

  private async requestHint(id: number): Promise<void> {
    const game = this.game!
    const legal = game.legalMoves()
    try {
      await this.players.advisor.requestMove({
        ...this.moveRequest(game),
        onThought: (thought) => {
          const move = legal.find(({ uci }) => uci === thought.move)
          if (id !== this.requestId || !move) return
          this.hint = { ...thought, san: move.san }
          this.publish()
        },
      })
    } catch (error) {
      if (id !== this.requestId || error instanceof SearchCancelled) return
      // A missing hint must not stop the game
      this.hintFailed = true
      this.publish()
    }
  }

  private publish(): void {
    this.snapshot = this.takeSnapshot()
    for (const listener of this.listeners) listener()
  }

  private takeSnapshot(): Snapshot {
    const { game, settings } = this
    const last = game?.moves.at(-1)
    return {
      settings,
      fen: game?.fen ?? START_FEN,
      turn: game?.turn ?? 'w',
      inCheck: game?.inCheck ?? false,
      sanMoves: game?.sanMoves ?? [],
      lastMove: last ? { from: last.slice(0, 2), to: last.slice(2, 4) } : null,
      legalMoves: game?.legalMoves() ?? [],
      result: game?.result ?? null,
      aiInControl: this.aiInControl,
      humanToPlay:
        !!game && !game.result && !this.failure && !this.aiInControl && this.isHumanTurn(),
      hintsOn: this.hintsOn,
      hint: this.hint,
      hintFailed: this.hintFailed,
      canUndo: !!game && !!settings && game.undoTarget(settings.human) !== null,
      failure: this.failure,
    }
  }
}

export const opponentOf = (settings: GameSettings): Color => other(settings.human)
