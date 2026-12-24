import { useState } from 'react'
import type { GameSettings } from '../game/controller'
import type { Color } from '../game/game'
import type { Level } from '../players/enginePlayer'
import { LEVELS } from './text'

interface Props {
  initial: GameSettings | null
  onStart: (settings: GameSettings) => void
  /** Absent when there is no game to go back to. */
  onCancel?: () => void
}

const clamp = (value: string, min: number, max: number) =>
  Math.min(max, Math.max(min, Number(value) || 0))

export function NewGameDialog({ initial, onStart, onCancel }: Props) {
  const [human, setHuman] = useState<Color>(initial?.human ?? 'w')
  const [level, setLevel] = useState<Level>(initial?.level ?? 'medium')
  const [timed, setTimed] = useState(initial ? initial.timeControl !== null : true)
  const [minutes, setMinutes] = useState(String((initial?.timeControl?.baseMs ?? 300_000) / 60_000))
  const [increment, setIncrement] = useState(
    String((initial?.timeControl?.incrementMs ?? 3000) / 1000),
  )

  const start = () =>
    onStart({
      human,
      level,
      timeControl: timed
        ? { baseMs: clamp(minutes, 1, 180) * 60_000, incrementMs: clamp(increment, 0, 60) * 1000 }
        : null,
    })

  return (
    <div className="backdrop" onKeyDown={(event) => event.key === 'Escape' && onCancel?.()}>
      <form
        className="dialog"
        role="dialog"
        aria-modal="true"
        aria-labelledby="new-game-title"
        noValidate
        onSubmit={(event) => {
          event.preventDefault()
          start()
        }}
      >
        <h2 id="new-game-title">Game baru</h2>
        <fieldset>
          <legend>Anda bermain sebagai</legend>
          {(['w', 'b'] as const).map((color) => (
            <label key={color}>
              <input type="radio" name="color" checked={human === color} onChange={() => setHuman(color)} />
              {color === 'w' ? 'Putih' : 'Hitam'}
            </label>
          ))}
        </fieldset>
        <fieldset>
          <legend>Tingkat lawan</legend>
          {(Object.keys(LEVELS) as Level[]).map((key) => (
            <label key={key}>
              <input type="radio" name="level" checked={level === key} onChange={() => setLevel(key)} />
              {LEVELS[key]}
            </label>
          ))}
        </fieldset>
        <fieldset>
          <legend>Waktu</legend>
          <label>
            <input type="checkbox" checked={timed} onChange={(event) => setTimed(event.target.checked)} />
            Pakai jam
          </label>
          <label>
            <input
              type="number" min="1" max="180" value={minutes} disabled={!timed}
              onChange={(event) => setMinutes(event.target.value)}
            />
            menit
          </label>
          <label>
            <input
              type="number" min="0" max="60" value={increment} disabled={!timed}
              onChange={(event) => setIncrement(event.target.value)}
            />
            detik per langkah
          </label>
        </fieldset>
        <div className="dialog-actions">
          {onCancel && (
            <button type="button" onClick={onCancel}>
              Batal
            </button>
          )}
          <button type="submit" className="primary" autoFocus>
            Mulai
          </button>
        </div>
      </form>
    </div>
  )
}
