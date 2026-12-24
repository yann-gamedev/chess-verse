#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod engine;

use engine::{Engine, EngineEvent};
use std::collections::HashMap;
use std::sync::Mutex;
use tauri::ipc::Channel;
use tauri::{Manager, State};
use tauri_plugin_dialog::DialogExt;

#[derive(Default)]
struct Engines(Mutex<HashMap<String, Engine>>);

/// Start the engine called `id`, replacing the one that had this name.
#[tauri::command]
fn engine_start(
    engines: State<Engines>,
    id: String,
    on_event: Channel<EngineEvent>,
) -> Result<(), String> {
    // Tauri installs the sidecar next to the app
    let path = std::env::current_exe()
        .map_err(|error| error.to_string())?
        .with_file_name(format!("chess-verse{}", std::env::consts::EXE_SUFFIX));
    let engine = Engine::start(&path, move |event| {
        let _ = on_event.send(event);
    })
    .map_err(|error| format!("{}: {error}", path.display()))?;
    engines.0.lock().unwrap().insert(id, engine);
    Ok(())
}

#[tauri::command]
fn engine_send(engines: State<Engines>, id: String, line: String) -> Result<(), String> {
    match engines.0.lock().unwrap().get_mut(&id) {
        Some(engine) => engine.send(&line).map_err(|error| error.to_string()),
        None => Err(format!("engine {id} is not running")),
    }
}

#[tauri::command]
fn engine_stop(engines: State<Engines>, id: String) {
    engines.0.lock().unwrap().remove(&id);
}

/// Ask where to save the game. Returns false if the user cancelled.
#[tauri::command]
async fn save_pgn(app: tauri::AppHandle, pgn: String, name: String) -> Result<bool, String> {
    let Some(file) = app
        .dialog()
        .file()
        .set_file_name(name)
        .add_filter("PGN", &["pgn"])
        .blocking_save_file()
    else {
        return Ok(false);
    };
    let path = file.into_path().map_err(|error| error.to_string())?;
    std::fs::write(path, pgn).map_err(|error| error.to_string())?;
    Ok(true)
}

fn main() {
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .manage(Engines::default())
        .invoke_handler(tauri::generate_handler![
            engine_start,
            engine_send,
            engine_stop,
            save_pgn
        ])
        .build(tauri::generate_context!())
        .expect("failed to start Chess-Verse")
        .run(|app, event| {
            if let tauri::RunEvent::Exit = event {
                app.state::<Engines>().0.lock().unwrap().clear();
            }
        });
}
