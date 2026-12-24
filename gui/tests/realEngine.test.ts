import { spawn, type ChildProcess } from 'node:child_process'
import { existsSync, readdirSync } from 'node:fs'
import { join } from 'node:path'
import { createInterface } from 'node:readline'
import { afterAll, expect, it } from 'vitest'
import { GameController } from '../src/game/controller'
import { EnginePlayer } from '../src/players/enginePlayer'
import { UciEngine, type Connect } from '../src/players/uci'

const folder = join(import.meta.dirname, '../src-tauri/binaries')
const binary = existsSync(folder) && readdirSync(folder).find((name) => name.startsWith('chess-verse-'))
const processes: ChildProcess[] = []

const connect: Connect = async (onLine, onExit) => {
  const child = spawn(join(folder, binary as string))
  processes.push(child)
  child.on('exit', onExit)
  createInterface({ input: child.stdout }).on('line', onLine)
  return { send: (line) => child.stdin.write(line + '\n'), close: () => child.kill() }
}

afterAll(() => processes.forEach((child) => child.kill()))

// CI builds the engine first; locally run `npm run engine`
it.skipIf(!binary && !process.env.CI)('plays a whole game with the real engine', async () => {
  const helper = new UciEngine(connect)
  const opponent = new UciEngine(connect)
  const controller = new GameController({
    opponent: (level) => new EnginePlayer(opponent, level),
    assistant: new EnginePlayer(helper, 'medium'),
    advisor: new EnginePlayer(helper, 'hint'),
  })
  const over = new Promise<void>((resolve) => {
    controller.subscribe(() => {
      const { result, failure } = controller.getSnapshot()
      if (result || failure) resolve()
    })
  })
  controller.newGame({ human: 'w', level: 'easy', timeControl: { baseMs: 60_000, incrementMs: 0 } })
  controller.passController()
  await over
  const { result, failure, sanMoves } = controller.getSnapshot()
  expect(failure).toBeNull()
  expect(result).not.toBeNull()
  expect(sanMoves.length).toBeGreaterThan(5)
  expect(controller.pgn()).toMatch(/\[Result "(1-0|0-1|1\/2-1\/2)"\]/)
  console.log(`${sanMoves.length} plies, ${JSON.stringify(result)}`)
}, 130_000)
