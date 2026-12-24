import { describe, expect, it, vi } from 'vitest'
import { EnginePlayer, goCommand } from '../src/players/enginePlayer'
import { EngineStopped, SearchCancelled, UciEngine, parseInfo, type Connect } from '../src/players/uci'

/** An engine that answers only what the test tells it to. */
function fakeEngine() {
  const processes: { sent: string[]; say: (line: string) => void; die: () => void }[] = []
  const connect: Connect = async (onLine, onExit) => {
    const sent: string[] = []
    processes.push({ sent, say: onLine, die: onExit })
    return {
      send: (line) => {
        sent.push(line)
        if (line === 'uci') onLine('uciok')
      },
      close: () => {},
    }
  }
  return { connect, processes }
}

const settle = () => new Promise((resolve) => setTimeout(resolve, 0))

describe('goCommand', () => {
  const clock = { whiteMs: 1500.7, blackMs: 0, incrementMs: 3000 }
  it.each([
    ['easy', null, 'go depth 2'],
    ['medium', clock, 'go depth 5 wtime 1500 btime 1 winc 3000 binc 3000'],
    ['strong', clock, 'go wtime 1500 btime 1 winc 3000 binc 3000'],
    ['strong', null, 'go movetime 3000'],
    ['hint', clock, 'go movetime 2000'],
  ] as const)('%s', (strength, time, expected) => {
    expect(goCommand(strength, time)).toBe(expected)
  })
})

it('reads thoughts from info lines', () => {
  expect(parseInfo('info depth 8 score cp -36 nodes 19 time 12 nps 1 hashfull 4 pv e7e5 g1f3')).toEqual({
    depth: 8, score: { kind: 'cp', value: -36 }, move: 'e7e5',
  })
  expect(parseInfo('info depth 3 score mate 1 nodes 9 pv d1d8')?.score).toEqual({ kind: 'mate', value: 1 })
  expect(parseInfo('info string hello')).toBeNull()
})

describe('UciEngine', () => {
  it('sends the moves and returns the best move', async () => {
    const { connect, processes } = fakeEngine()
    const onThought = vi.fn()
    const answer = new EnginePlayer(new UciEngine(connect), 'easy').requestMove({
      moves: ['e2e4'], fen: '', turn: 'b', clock: null, onThought,
    })
    await settle()
    expect(processes[0].sent).toEqual(['uci', 'position startpos moves e2e4', 'go depth 2'])
    processes[0].say('info depth 1 score cp 5 nodes 1 pv e7e5')
    processes[0].say('bestmove e7e5')
    expect(await answer).toBe('e7e5')
    expect(onThought).toHaveBeenCalledOnce()
  })

  it('waits for the old bestmove before starting the next search', async () => {
    const { connect, processes } = fakeEngine()
    const engine = new UciEngine(connect)
    const first = engine.search('position A', 'go infinite')
    first.catch(() => {})
    await settle()
    const second = engine.search('position B', 'go depth 1')
    await settle()
    expect(processes[0].sent).toEqual(['uci', 'position A', 'go infinite', 'stop'])
    processes[0].say('bestmove a2a3')
    await expect(first).rejects.toBeInstanceOf(SearchCancelled)
    await settle()
    expect(processes[0].sent.slice(-2)).toEqual(['position B', 'go depth 1'])
    processes[0].say('bestmove b2b3')
    expect(await second).toBe('b2b3')
  })

  it('never starts a search that was cancelled first', async () => {
    const { connect, processes } = fakeEngine()
    const engine = new UciEngine(connect)
    const answer = engine.search('position A', 'go infinite')
    engine.cancel()
    await expect(answer).rejects.toBeInstanceOf(SearchCancelled)
    expect(processes).toHaveLength(0)
  })

  it('reports a dead engine and starts a new one for the next search', async () => {
    const { connect, processes } = fakeEngine()
    const engine = new UciEngine(connect)
    const answer = engine.search('position A', 'go depth 1')
    answer.catch(() => {})
    await settle()
    processes[0].die()
    await expect(answer).rejects.toBeInstanceOf(EngineStopped)
    const again = engine.search('position A', 'go depth 1')
    await settle()
    expect(processes).toHaveLength(2)
    processes[1].say('bestmove a2a3')
    expect(await again).toBe('a2a3')
  })

  it('reports an engine that cannot be started', async () => {
    const engine = new UciEngine(() => Promise.reject(new Error('missing')))
    await expect(engine.search('position A', 'go')).rejects.toBeInstanceOf(EngineStopped)
  })
})
