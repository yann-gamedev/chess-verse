import { describe, expect, it } from 'vitest'
import { Game } from '../src/game/game'

const play = (game: Game, line: string) => {
  for (const move of line.split(' ')) expect(game.play(move), move).toBe(true)
}

function timed(baseMs: number, incrementMs = 0) {
  const time = { now: 0 }
  return { time, game: new Game({ baseMs, incrementMs }, () => time.now) }
}

describe('Game', () => {
  it('refuses illegal moves and changes nothing', () => {
    const game = new Game(null)
    expect(game.play('e2e5')).toBe(false)
    expect(game.play('rubbish')).toBe(false)
    expect(game.moves).toEqual([])
  })

  it('counts down only the side to move and adds the increment', () => {
    const { time, game } = timed(10_000, 1000)
    time.now = 3000
    expect(game.clockMs('w')).toBe(7000)
    expect(game.clockMs('b')).toBe(10_000)
    play(game, 'e2e4')
    time.now = 5000
    expect(game.clockMs('w')).toBe(8000)
    expect(game.clockMs('b')).toBe(8000)
  })

  it('ends when the flag falls, and refuses the late move', () => {
    const { time, game } = timed(1000)
    time.now = 1000
    expect(game.play('e2e4')).toBe(false)
    expect(game.result).toEqual({ winner: 'b', reason: 'time' })
    expect(game.moves).toEqual([])
  })

  it('is a draw when the flag falls against a bare king', () => {
    let now = 0
    const fen = '4k3/8/8/8/8/8/4P3/4K3 w - - 0 1'
    const game = new Game({ baseMs: 1000, incrementMs: 0 }, () => now, fen)
    now = 1000
    expect(game.checkFlag()).toBe(true)
    expect(game.result).toEqual({ winner: null, reason: 'time-material' })
  })

  it.each([
    ['stalemate', '7k/8/5QK1/8/8/8/8/8 w - - 0 1', 'f6f7'],
    ['material', '4k3/8/8/8/8/8/3p4/4K3 w - - 0 1', 'e1d2'],
    ['fifty-moves', '4k3/8/8/8/8/8/8/R3K3 w - - 99 80', 'a1a2'],
  ])('is a draw by %s', (reason, fen, move) => {
    const game = new Game(null, undefined, fen)
    play(game, move)
    expect(game.result).toEqual({ winner: null, reason })
  })

  it('recognizes checkmate', () => {
    const game = new Game(null)
    play(game, 'f2f3 e7e5 g2g4 d8h4')
    expect(game.result).toEqual({ winner: 'b', reason: 'checkmate' })
    expect(game.legalMoves()).toEqual([])
  })

  it('recognizes threefold repetition', () => {
    const game = new Game(null)
    play(game, 'g1f3 g8f6 f3g1 f6g8 g1f3 g8f6 f3g1 f6g8')
    expect(game.result).toEqual({ winner: null, reason: 'repetition' })
  })

  it('undoes to the previous turn of the human, clocks included', () => {
    const { time, game } = timed(10_000)
    time.now = 1000
    play(game, 'e2e4')
    time.now = 3000
    play(game, 'e7e5')
    time.now = 7000
    game.undoTo(game.undoTarget('w')!)
    expect(game.moves).toEqual([])
    expect([game.clockMs('w'), game.clockMs('b')]).toEqual([10_000, 10_000])
  })

  it('offers Black no undo before Black has moved', () => {
    const game = new Game(null)
    play(game, 'e2e4')
    expect(game.undoTarget('b')).toBeNull()
    expect(game.undoTarget('w')).toBe(0)
  })

  it('stops the clock while paused', () => {
    const { time, game } = timed(10_000)
    time.now = 1000
    game.pause()
    time.now = 60_000
    expect(game.clockMs('w')).toBe(9000)
    game.resume()
    time.now = 61_000
    expect(game.clockMs('w')).toBe(8000)
  })

  it('writes PGN with the players and the result', () => {
    const game = new Game({ baseMs: 300_000, incrementMs: 3000 })
    play(game, 'f2f3 e7e5 g2g4 d8h4')
    const pgn = game.pgn('Anda', 'Chess-Verse (Mudah)')
    expect(pgn).toContain('[White "Anda"]')
    expect(pgn).toContain('[Black "Chess-Verse (Mudah)"]')
    expect(pgn).toContain('[TimeControl "300+3"]')
    expect(pgn).toContain('[Result "0-1"]')
    expect(pgn.trim()).toMatch(/1\. f3 e5 2\. g4 Qh4# 0-1$/)
  })

  it('removes the result from the PGN after undoing a finished game', () => {
    const game = new Game(null)
    play(game, 'f2f3 e7e5 g2g4 d8h4')
    game.pgn('a', 'b')
    game.undoTo(game.undoTarget('w')!)
    expect(game.result).toBeNull()
    expect(game.pgn('a', 'b').trim()).toMatch(/1\. f3 e5 \*$/)
  })
})
