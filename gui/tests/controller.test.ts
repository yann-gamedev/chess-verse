import { describe, expect, it, vi } from 'vitest'
import { GameController, type GameSettings } from '../src/game/controller'
import type { MoveRequest, Player } from '../src/players/types'

class FakePlayer implements Player {
  requests: { request: MoveRequest; answer: (move: string) => void; fail: (error: Error) => void }[] = []
  cancel = vi.fn()
  newGame = vi.fn()
  requestMove(request: MoveRequest) {
    return new Promise<string>((answer, fail) => this.requests.push({ request, answer, fail }))
  }
  get last() {
    return this.requests.at(-1)!
  }
}

const settle = () => new Promise((resolve) => setTimeout(resolve, 0))

function start(settings: Partial<GameSettings> = {}) {
  const [opponent, assistant, advisor] = [new FakePlayer(), new FakePlayer(), new FakePlayer()]
  const time = { now: 0 }
  const controller = new GameController(
    { opponent: () => opponent, assistant, advisor },
    () => time.now,
  )
  controller.newGame({ human: 'w', level: 'easy', timeControl: null, ...settings })
  return { controller, opponent, assistant, advisor, time, state: () => controller.getSnapshot() }
}

describe('GameController', () => {
  it('asks the opponent after a human move and plays its answer', async () => {
    const { controller, opponent, state } = start()
    expect(controller.playMove('e2e4')).toBe(true)
    expect(opponent.last.request.moves).toEqual(['e2e4'])
    expect(controller.playMove('d2d4')).toBe(false)
    opponent.last.answer('e7e5')
    await settle()
    expect(state().sanMoves).toEqual(['e4', 'e5'])
    expect(state().humanToPlay).toBe(true)
  })

  it('lets the opponent begin when the human is Black', () => {
    const { opponent, state } = start({ human: 'b' })
    expect(opponent.requests).toHaveLength(1)
    expect(state().humanToPlay).toBe(false)
    expect(state().canUndo).toBe(false)
  })

  it('shows hints only on the human turn, and can switch them off', async () => {
    const { controller, advisor, state } = start()
    const thought = { move: 'g1f3', score: { kind: 'cp', value: 35 }, depth: 4 } as const
    advisor.last.request.onThought!(thought)
    expect(state().hint?.san).toBe('Nf3')
    const stale = advisor.last
    controller.playMove('e2e4')
    expect(state().hint).toBeNull()
    stale.request.onThought!(thought)
    expect(state().hint).toBeNull()
    expect(advisor.requests).toHaveLength(1)
    controller.undo()
    expect(advisor.requests).toHaveLength(2)
    controller.setHints(false)
    controller.undo()
    expect(advisor.requests).toHaveLength(2)
  })

  it('keeps the game running when only the hint fails', async () => {
    const { controller, advisor, state } = start()
    advisor.last.fail(new Error('gone'))
    await settle()
    expect(state()).toMatchObject({ hintFailed: true, failure: null, humanToPlay: true })
    expect(controller.playMove('e2e4')).toBe(true)
  })

  describe('Pass the Controller to AI', () => {
    it('plays the human side, without hints', async () => {
      const { controller, assistant, opponent, state } = start()
      controller.passController()
      expect(state()).toMatchObject({ aiInControl: true, humanToPlay: false, hint: null })
      expect(controller.playMove('e2e4')).toBe(false)
      assistant.last.answer('d2d4')
      await settle()
      opponent.last.answer('d7d5')
      await settle()
      expect(state().sanMoves).toEqual(['d4', 'd5'])
      expect(assistant.requests).toHaveLength(2)
    })

    it('ignores the answer that arrives after control was taken back', async () => {
      const { controller, assistant, state } = start()
      controller.passController()
      controller.takeBackControl()
      expect(assistant.cancel).toHaveBeenCalled()
      expect(state().humanToPlay).toBe(true)
      assistant.last.answer('d2d4')
      await settle()
      expect(state().sanMoves).toEqual([])
    })

    it('does not disturb the opponent when passed during its turn', async () => {
      const { controller, opponent, assistant, state } = start()
      controller.playMove('e2e4')
      controller.passController()
      expect(opponent.requests).toHaveLength(1)
      expect(assistant.requests).toHaveLength(0)
      opponent.last.answer('e7e5')
      await settle()
      expect(state().sanMoves).toEqual(['e4', 'e5'])
      expect(assistant.requests).toHaveLength(1)
    })

    it('returns control to the human on undo', async () => {
      const { controller, opponent, state } = start()
      controller.playMove('e2e4')
      opponent.last.answer('e7e5')
      await settle()
      controller.passController()
      controller.undo()
      expect(state()).toMatchObject({ aiInControl: false, humanToPlay: true, sanMoves: [] })
    })
  })

  it.each([
    ['stopped', (p: FakePlayer) => p.last.fail(new Error('gone'))],
    ['illegal', (p: FakePlayer) => p.last.answer('e2e4')],
  ] as const)('pauses when the opponent is %s, and retries the same position', async (kind, breakIt) => {
    const { controller, opponent, time, state } = start({
      timeControl: { baseMs: 10_000, incrementMs: 0 },
    })
    controller.playMove('e2e4')
    time.now = 1000
    breakIt(opponent)
    await settle()
    expect(state().failure).toBe(kind)
    time.now = 60_000
    controller.tick()
    expect(controller.clockMs('b')).toBe(9000)
    controller.retry()
    expect(opponent.requests).toHaveLength(2)
    expect(opponent.last.request.moves).toEqual(['e2e4'])
    opponent.last.answer('e7e5')
    await settle()
    expect(state()).toMatchObject({ failure: null, sanMoves: ['e4', 'e5'] })
  })

  it('ends the game on time and drops the late answer', async () => {
    const { controller, opponent, time, state } = start({
      timeControl: { baseMs: 1000, incrementMs: 0 },
    })
    controller.playMove('e2e4')
    time.now = 1000
    controller.tick()
    expect(state().result).toEqual({ winner: 'w', reason: 'time' })
    opponent.last.answer('e7e5')
    await settle()
    expect(state().sanMoves).toEqual(['e4'])
  })

  it('drops the answer meant for the previous game', async () => {
    const { controller, opponent, state } = start()
    controller.playMove('e2e4')
    const old = opponent.last
    controller.newGame({ human: 'w', level: 'easy', timeControl: null })
    old.answer('e7e5')
    await settle()
    expect(state().sanMoves).toEqual([])
  })

  it('lets the human resign', () => {
    const { controller, state } = start({ human: 'b' })
    controller.resign()
    expect(state().result).toEqual({ winner: 'w', reason: 'resignation' })
  })
})
