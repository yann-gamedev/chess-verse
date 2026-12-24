import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'
import { App } from './App'
import { GameController } from './game/controller'
import { EnginePlayer } from './players/enginePlayer'
import { connectEngine, savePgn } from './players/tauri'
import { UciEngine } from './players/uci'
import './styles.css'

// Two processes, so that hints never disturb the opponent
const opponent = new UciEngine(connectEngine('opponent'))
const helper = new UciEngine(connectEngine('helper'))

const controller = new GameController({
  opponent: (level) => new EnginePlayer(opponent, level),
  assistant: new EnginePlayer(helper, 'strong'),
  advisor: new EnginePlayer(helper, 'hint'),
})

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <App controller={controller} savePgn={savePgn} />
  </StrictMode>,
)
