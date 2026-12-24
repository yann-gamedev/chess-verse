//! Runs UCI engine processes and passes lines between them and the window.

use serde::Serialize;
use std::io::{BufRead, BufReader, Write};
use std::path::Path;
use std::process::{Child, ChildStdin, Command, Stdio};

#[derive(Clone, Debug, PartialEq, Serialize)]
#[serde(tag = "type", content = "line", rename_all = "lowercase")]
pub enum EngineEvent {
    Line(String),
    Exit,
}

/// A running engine. Dropping it ends the process.
pub struct Engine {
    child: Child,
    stdin: ChildStdin,
}

impl Engine {
    pub fn start(
        path: &Path,
        on_event: impl Fn(EngineEvent) + Send + 'static,
    ) -> std::io::Result<Self> {
        let mut command = Command::new(path);
        command
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .stderr(Stdio::null());
        #[cfg(windows)]
        {
            use std::os::windows::process::CommandExt;
            const CREATE_NO_WINDOW: u32 = 0x0800_0000;
            command.creation_flags(CREATE_NO_WINDOW);
        }
        let mut child = command.spawn()?;
        let stdin = child.stdin.take().expect("stdin is piped");
        let stdout = child.stdout.take().expect("stdout is piped");
        std::thread::spawn(move || {
            for line in BufReader::new(stdout).lines().map_while(Result::ok) {
                on_event(EngineEvent::Line(line));
            }
            on_event(EngineEvent::Exit);
        });
        Ok(Self { child, stdin })
    }

    pub fn send(&mut self, line: &str) -> std::io::Result<()> {
        writeln!(self.stdin, "{line}")?;
        self.stdin.flush()
    }
}

impl Drop for Engine {
    fn drop(&mut self) {
        let _ = self.child.kill();
        let _ = self.child.wait();
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::mpsc::{channel, Receiver};
    use std::time::Duration;

    fn start() -> (Engine, Receiver<EngineEvent>) {
        let (sender, receiver) = channel();
        let path = Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("binaries")
            .join(format!(
                "chess-verse-{}{}",
                env!("TARGET_TRIPLE"),
                std::env::consts::EXE_SUFFIX
            ));
        let engine = Engine::start(&path, move |event| {
            let _ = sender.send(event);
        })
        .expect("run `npm run engine` first");
        (engine, receiver)
    }

    fn wait_for(events: &Receiver<EngineEvent>, wanted: EngineEvent) {
        while events
            .recv_timeout(Duration::from_secs(10))
            .expect("engine did not answer")
            != wanted
        {}
    }

    #[test]
    fn answers_uci() {
        let (mut engine, events) = start();
        engine.send("uci").unwrap();
        wait_for(&events, EngineEvent::Line("uciok".into()));
    }

    #[test]
    fn dropping_the_engine_reports_exit() {
        let (engine, events) = start();
        drop(engine);
        wait_for(&events, EngineEvent::Exit);
    }
}
