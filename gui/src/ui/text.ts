import type { Color, GameResult } from '../game/game'
import type { Level } from '../players/enginePlayer'
import type { Thought } from '../players/types'

export const LEVELS: Record<Level, string> = { easy: 'Mudah', medium: 'Sedang', strong: 'Kuat' }

export function formatClock(ms: number): string {
  if (ms < 10_000) return (Math.floor(ms / 100) / 10).toFixed(1)
  const seconds = Math.ceil(ms / 1000)
  return `${String(Math.floor(seconds / 60)).padStart(2, '0')}:${String(seconds % 60).padStart(2, '0')}`
}

export function formatScore({ kind, value }: Thought['score']): string {
  if (kind === 'mate') return value > 0 ? `mat dalam ${value}` : `kena mat dalam ${-value}`
  return `${value > 0 ? '+' : ''}${(value / 100).toFixed(2)}`
}

const REASONS: Record<GameResult['reason'], string> = {
  checkmate: 'skakmat',
  stalemate: 'pat',
  material: 'materi tidak cukup',
  repetition: 'posisi terulang tiga kali',
  'fifty-moves': 'aturan 50 langkah',
  time: 'waktu habis',
  'time-material': 'waktu habis, materi lawan tidak cukup',
  resignation: 'Anda menyerah',
}

export function describeResult(result: GameResult, human: Color): string {
  const title = result.winner === null ? 'Remis' : result.winner === human ? 'Anda menang' : 'Chess-Verse menang'
  return `${title}: ${REASONS[result.reason]}`
}
