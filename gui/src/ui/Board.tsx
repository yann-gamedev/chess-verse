import { useEffect, useState, type CSSProperties } from 'react'
import { Chessboard, defaultPieces } from 'react-chessboard'
import type { Snapshot } from '../game/controller'

interface Props {
  state: Snapshot
  orientation: 'white' | 'black'
  onMove: (uci: string) => void
}

const PROMOTIONS = [
  ['q', 'Menteri'],
  ['r', 'Benteng'],
  ['b', 'Gajah'],
  ['n', 'Kuda'],
] as const

export function Board({ state, orientation, onMove }: Props) {
  const [selected, setSelected] = useState<string | null>(null)
  const [promotion, setPromotion] = useState<string | null>(null)
  const { legalMoves, humanToPlay, lastMove, hint } = state

  useEffect(() => {
    setSelected(null)
    setPromotion(null)
  }, [state.fen, humanToPlay])

  const targets = humanToPlay ? legalMoves.filter((move) => move.from === selected) : []

  /** Play from-to if it is legal; a promotion asks for the piece first. */
  const tryMove = (from: string, to: string): boolean => {
    const moves = humanToPlay ? legalMoves.filter((move) => move.from === from && move.to === to) : []
    if (moves.length === 0) return false
    setSelected(null)
    if (moves.length > 1) {
      setPromotion(from + to)
      return false
    }
    onMove(moves[0].uci)
    return true
  }

  const clickSquare = (square: string) => {
    if (selected && tryMove(selected, square)) return
    const movable = humanToPlay && legalMoves.some((move) => move.from === square)
    setSelected(movable && square !== selected ? square : null)
  }

  const styles: Record<string, CSSProperties> = {}
  if (lastMove) {
    styles[lastMove.from] = { background: 'var(--last-move)' }
    styles[lastMove.to] = { background: 'var(--last-move)' }
  }
  if (selected) styles[selected] = { background: 'var(--selected)' }
  for (const { to } of targets) {
    styles[to] = { ...styles[to], boxShadow: 'inset 0 0 0 5px var(--target)' }
  }

  return (
    <div className="board">
      <Chessboard
        options={{
          id: 'board',
          position: state.fen,
          boardOrientation: orientation,
          squareStyles: styles,
          darkSquareStyle: { backgroundColor: 'var(--board-dark)' },
          lightSquareStyle: { backgroundColor: 'var(--board-light)' },
          darkSquareNotationStyle: { color: 'var(--board-light)' },
          lightSquareNotationStyle: { color: 'var(--board-dark)' },
          arrows: hint
            ? [{ startSquare: hint.move.slice(0, 2), endSquare: hint.move.slice(2, 4), color: '#d9822b' }]
            : [],
          allowDrawingArrows: false,
          animationDurationInMs: 150,
          canDragPiece: ({ square }) =>
            humanToPlay && legalMoves.some((move) => move.from === square),
          onPieceDrop: ({ sourceSquare, targetSquare }) =>
            !!targetSquare && tryMove(sourceSquare, targetSquare),
          onSquareClick: ({ square }) => clickSquare(square),
        }}
      />
      {promotion && (
        <div className="promotion" role="dialog" aria-label="Pilih bidak promosi">
          {PROMOTIONS.map(([piece, name]) => (
            <button key={piece} aria-label={name} title={name} onClick={() => onMove(promotion + piece)}>
              {defaultPieces[state.turn + piece.toUpperCase()]()}
            </button>
          ))}
          <button className="cancel" onClick={() => setPromotion(null)}>
            Batal
          </button>
        </div>
      )}
    </div>
  )
}
