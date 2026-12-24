import type { Thought } from './types'

export interface Connection {
  send(line: string): void
  close(): void
}

/** Starts an engine process. `onExit` is called once if it ends by itself. */
export type Connect = (
  onLine: (line: string) => void,
  onExit: () => void,
) => Promise<Connection>

export class SearchCancelled extends Error {}
export class EngineStopped extends Error {}

interface Waiter {
  prefix: string
  resolve: (line: string) => void
  reject: (error: Error) => void
}

const STARTUP_TIMEOUT_MS = 10_000

/**
 * Speaks UCI with one engine process. Runs one search at a time: a new search
 * cancels the previous one and waits for its "bestmove" before starting. The
 * process is started when first needed, and again after it has died.
 */
export class UciEngine {
  private connection: Promise<Connection> | null = null
  private live: Connection | null = null
  private waiters: Waiter[] = []
  private onInfo: ((line: string) => void) | null = null
  private current: { cancelled: boolean; running: boolean } | null = null
  private queue: Promise<unknown> = Promise.resolve()
  private newGamePending = false

  constructor(private readonly connect: Connect) {}

  search(position: string, go: string, onThought?: (thought: Thought) => void): Promise<string> {
    this.cancel()
    const job = { cancelled: false, running: false }
    this.current = job
    const result = this.queue.then(() => this.run(job, position, go, onThought))
    this.queue = result.catch(() => {})
    return result
  }

  cancel(): void {
    const job = this.current
    if (!job || job.cancelled) return
    job.cancelled = true
    if (job.running) this.live?.send('stop')
  }

  newGame(): void {
    this.newGamePending = true
  }

  private async run(
    job: { cancelled: boolean; running: boolean },
    position: string,
    go: string,
    onThought?: (thought: Thought) => void,
  ): Promise<string> {
    const check = () => {
      if (job.cancelled) throw new SearchCancelled()
    }
    check()
    const engine = await this.ready()
    check()
    if (this.newGamePending) {
      engine.send('ucinewgame')
      this.newGamePending = false
    }
    this.onInfo = (line) => {
      const thought = job.cancelled ? null : parseInfo(line)
      if (thought) onThought?.(thought)
    }
    try {
      const answer = this.waitFor('bestmove')
      job.running = true
      engine.send(position)
      engine.send(go)
      const line = await answer
      check()
      return line.split(/\s+/)[1] ?? ''
    } finally {
      job.running = false
      this.onInfo = null
    }
  }

  private ready(): Promise<Connection> {
    if (!this.connection) {
      const starting = this.start()
      this.connection = starting
      starting.catch(() => {
        if (this.connection === starting) this.connection = null
      })
    }
    return this.connection
  }

  private async start(): Promise<Connection> {
    const connection = await this.connect(
      (line) => this.receive(line),
      () => this.handleExit(),
    ).catch((error) => {
      throw new EngineStopped(String(error))
    })
    this.live = connection
    let timer: ReturnType<typeof setTimeout> | undefined
    const timeout = new Promise<never>((_, reject) => {
      timer = setTimeout(() => reject(new EngineStopped('Engine did not answer')), STARTUP_TIMEOUT_MS)
    })
    try {
      const answer = this.waitFor('uciok')
      connection.send('uci')
      await Promise.race([answer, timeout])
      return connection
    } catch (error) {
      connection.close()
      this.waiters = []
      this.live = null
      throw error
    } finally {
      clearTimeout(timer)
    }
  }

  private waitFor(prefix: string): Promise<string> {
    return new Promise((resolve, reject) => this.waiters.push({ prefix, resolve, reject }))
  }

  private receive(line: string): void {
    if (line.startsWith('info ')) {
      this.onInfo?.(line)
      return
    }
    const index = this.waiters.findIndex((waiter) => line.startsWith(waiter.prefix))
    if (index >= 0) this.waiters.splice(index, 1)[0].resolve(line)
  }

  private handleExit(): void {
    this.connection = null
    this.live = null
    const waiters = this.waiters
    this.waiters = []
    for (const waiter of waiters) waiter.reject(new EngineStopped('Engine stopped'))
  }
}

export function parseInfo(line: string): Thought | null {
  const match = /\bdepth (\d+)\b.*\bscore (cp|mate) (-?\d+)\b.*\bpv (\S+)/.exec(line)
  if (!match) return null
  return {
    depth: Number(match[1]),
    score: { kind: match[2] as 'cp' | 'mate', value: Number(match[3]) },
    move: match[4],
  }
}
