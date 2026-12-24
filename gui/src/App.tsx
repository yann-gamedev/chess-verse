import { useEffect, useReducer, useRef, useState, useSyncExternalStore } from 'react'
import { opponentOf, type GameController, type GameSettings } from './game/controller'
import type { Color } from './game/game'
import { Board } from './ui/Board'
import { NewGameDialog } from './ui/NewGameDialog'
import { LEVELS, describeResult, formatClock, formatScore } from './ui/text'

interface Props {
  controller: GameController
  savePgn: (pgn: string, name: string) => Promise<boolean>
}

export function App({ controller, savePgn }: Props) {
  const state = useSyncExternalStore(controller.subscribe, controller.getSnapshot)
  const [choosingGame, setChoosingGame] = useState(true)
  const [flipped, setFlipped] = useState(false)
  const [confirmResign, setConfirmResign] = useState(false)
  const [notice, setNotice] = useState<string | null>(null)
  const [, redrawClocks] = useReducer((count: number) => count + 1, 0)

  useEffect(() => {
    const timer = setInterval(() => {
      controller.tick()
      redrawClocks()
    }, 100)
    return () => clearInterval(timer)
  }, [controller])

  useEffect(() => setConfirmResign(false), [state.fen, state.result])

  const { settings, result, failure } = state
  const human: Color = settings?.human ?? 'w'
  const playing = !!settings && !result

  const start = (chosen: GameSettings) => {
    controller.newGame(chosen)
    setChoosingGame(false)
    setFlipped(false)
    setNotice(null)
  }

  const save = async () => {
    const day = new Date()
    const date = [day.getFullYear(), day.getMonth() + 1, day.getDate()]
      .map((part) => String(part).padStart(2, '0'))
      .join('-')
    try {
      const saved = await savePgn(controller.pgn(), `chess-verse-${date}.pgn`)
      setNotice(saved ? 'PGN tersimpan.' : null)
    } catch (error) {
      setNotice(`PGN gagal disimpan: ${String(error)}`)
    }
  }

  const status = failure
    ? null
    : result
      ? describeResult(result, human)
      : !settings
        ? ''
        : state.turn !== human
          ? 'Chess-Verse berpikir…'
          : state.aiInControl
            ? 'AI bermain untuk Anda…'
            : state.inCheck
              ? 'Anda diskak!'
              : 'Giliran Anda'

  const orientation = (human === 'w') !== flipped ? 'white' : 'black'

  return (
    <main className="app">
      <Board state={state} orientation={orientation} onMove={(uci) => controller.playMove(uci)} />

      <aside className="panel">
        <PlayerRow
          name="Chess-Verse"
          detail={settings ? LEVELS[settings.level] : ''}
          clock={settings && controller.clockMs(opponentOf(settings))}
          active={playing && state.turn !== human}
        />

        <div className="hint">
          <label>
            <input
              type="checkbox"
              checked={state.hintsOn}
              onChange={(event) => controller.setHints(event.target.checked)}
            />
            Saran AI
          </label>
          <output>
            {state.hintFailed
              ? 'Saran tidak tersedia'
              : state.hint && (
                  <>
                    <strong>{state.hint.san}</strong> {formatScore(state.hint.score)}
                  </>
                )}
          </output>
        </div>

        <MoveList moves={state.sanMoves} />

        <div className="status" role="status">
          {failure ? (
            <>
              <span>
                {failure === 'stopped'
                  ? 'Engine berhenti. Permainan dijeda.'
                  : 'Engine memberi langkah tidak sah. Permainan dijeda.'}
              </span>
              <button onClick={() => controller.retry()}>Coba lagi</button>
            </>
          ) : (
            status
          )}
        </div>
        {notice && <p className="notice">{notice}</p>}

        <PlayerRow
          name="Anda"
          detail={state.aiInControl ? 'Dikendalikan AI' : ''}
          clock={settings && controller.clockMs(human)}
          active={playing && state.turn === human}
        />

        <button
          className={state.aiInControl ? 'control taken' : 'control'}
          disabled={!playing}
          onClick={() =>
            state.aiInControl ? controller.takeBackControl() : controller.passController()
          }
        >
          {state.aiInControl ? 'Take Back Control' : 'Pass the Controller to AI'}
        </button>

        <div className="actions">
          <button onClick={() => setChoosingGame(true)}>Game baru</button>
          <button disabled={!state.canUndo} onClick={() => controller.undo()}>
            Undo
          </button>
          <button onClick={() => setFlipped(!flipped)}>Putar papan</button>
          <button disabled={state.sanMoves.length === 0} onClick={() => void save()}>
            Simpan PGN
          </button>
          <button
            className="danger"
            disabled={!playing}
            onClick={() => (confirmResign ? controller.resign() : setConfirmResign(true))}
          >
            {confirmResign ? 'Yakin menyerah?' : 'Menyerah'}
          </button>
        </div>
      </aside>

      {choosingGame && (
        <NewGameDialog
          initial={settings}
          onStart={start}
          onCancel={settings ? () => setChoosingGame(false) : undefined}
        />
      )}
    </main>
  )
}

function PlayerRow(props: { name: string; detail: string; clock: number | null; active: boolean }) {
  return (
    <div className={props.active ? 'player active' : 'player'}>
      <span>
        <strong>{props.name}</strong> <small>{props.detail}</small>
      </span>
      {props.clock !== null && (
        <time className={props.clock < 10_000 ? 'low' : ''}>{formatClock(props.clock)}</time>
      )}
    </div>
  )
}

function MoveList({ moves }: { moves: string[] }) {
  const end = useRef<HTMLLIElement>(null)
  useEffect(() => {
    // Braces matter: this returns a promise in newer browsers, not a cleanup function
    end.current?.scrollIntoView({ block: 'nearest' })
  }, [moves.length])
  const rows = Array.from({ length: Math.ceil(moves.length / 2) }, (_, row) =>
    moves.slice(row * 2, row * 2 + 2),
  )
  return (
    <ol className="moves" aria-label="Daftar langkah">
      {rows.map(([white, black], row) => (
        <li key={row} ref={row === rows.length - 1 ? end : undefined}>
          <span>{row + 1}.</span>
          <span>{white}</span>
          <span>{black}</span>
        </li>
      ))}
    </ol>
  )
}
