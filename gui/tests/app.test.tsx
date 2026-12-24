// @vitest-environment jsdom
import { act, cleanup, fireEvent, render, screen } from '@testing-library/react'
import { afterEach, beforeAll, describe, expect, it, vi } from 'vitest'
import { App } from '../src/App'
import { GameController } from '../src/game/controller'
import type { Player } from '../src/players/types'
import { formatClock, formatScore } from '../src/ui/text'

beforeAll(() => {
  // As in current WebView2, where it returns a promise; jsdom does not have it
  Element.prototype.scrollIntoView = () => Promise.resolve() as never
  globalThis.ResizeObserver ??= class {
    observe() {}
    unobserve() {}
    disconnect() {}
  }
})
afterEach(cleanup)

/** Plays the given moves, then thinks forever. */
const scripted = (moves: string[] = []): Player => ({
  requestMove: () => {
    const move = moves.shift()
    return move ? Promise.resolve(move) : new Promise(() => {})
  },
  cancel: () => {},
  newGame: () => {},
})

function open(replies: string[] = [], savePgn = vi.fn(async () => true)) {
  const controller = new GameController({
    opponent: () => scripted(replies),
    assistant: scripted(),
    advisor: scripted(),
  })
  const view = render(<App controller={controller} savePgn={savePgn} />)
  fireEvent.click(screen.getByText('Mulai'))
  const click = async (square: string) => {
    await act(async () => {
      fireEvent.click(view.container.querySelector(`[data-square="${square}"]`)!)
    })
  }
  return { controller, click, savePgn }
}

const button = (name: string) => screen.getByRole<HTMLButtonElement>('button', { name })

describe('App', () => {
  it('plays a move by clicking two squares', async () => {
    const { controller, click } = open(['e7e5'])
    await click('e2')
    await click('e4')
    expect(controller.getSnapshot().sanMoves).toEqual(['e4', 'e5'])
    expect(screen.getByText('Giliran Anda')).toBeTruthy()
  })

  it('asks for the piece when a pawn promotes', async () => {
    const { controller, click } = open(['h7h5', 'h5h4', 'h4h3', 'h3g2'])
    for (const move of ['a2a4', 'a4a5', 'a5a6', 'a6b7']) {
      await act(async () => void controller.playMove(move))
    }
    await click('b7')
    await click('a8')
    expect(controller.getSnapshot().sanMoves).toHaveLength(8)
    fireEvent.click(button('Kuda'))
    expect(controller.getSnapshot().sanMoves.at(-1)).toBe('bxa8=N')
  })

  it('passes control to the AI and takes it back', () => {
    const { controller } = open()
    fireEvent.click(button('Pass the Controller to AI'))
    expect(controller.getSnapshot().aiInControl).toBe(true)
    expect(screen.getByText('Dikendalikan AI')).toBeTruthy()
    fireEvent.click(button('Take Back Control'))
    expect(controller.getSnapshot().humanToPlay).toBe(true)
  })

  it('resigns only after confirming', () => {
    const { controller } = open()
    fireEvent.click(button('Menyerah'))
    expect(controller.getSnapshot().result).toBeNull()
    fireEvent.click(button('Yakin menyerah?'))
    expect(screen.getByText('Chess-Verse menang: Anda menyerah')).toBeTruthy()
    expect(button('Pass the Controller to AI').disabled).toBe(true)
  })

  it('reports that saving the PGN failed', async () => {
    const { click } = open([], vi.fn().mockRejectedValue('disk penuh'))
    await click('e2')
    await click('e4')
    await act(async () => void fireEvent.click(button('Simpan PGN')))
    expect(screen.getByText('PGN gagal disimpan: disk penuh')).toBeTruthy()
  })
})

it('formats clocks and scores', () => {
  expect(formatClock(300_000)).toBe('05:00')
  expect(formatClock(9_940)).toBe('9.9')
  expect(formatScore({ kind: 'cp', value: 35 })).toBe('+0.35')
  expect(formatScore({ kind: 'mate', value: -2 })).toBe('kena mat dalam 2')
})
