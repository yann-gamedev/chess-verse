"""End-to-end UCI tests: drives the real executable through stdin/stdout.

Usage: python uci_test.py <path-to-chess-verse>
"""

import queue
import subprocess
import sys
import threading
import time
import unittest

ENGINE = ""
TIMEOUT = 20  # generous, so that slow CI machines do not cause false failures


class Engine:
    def __init__(self):
        self.process = subprocess.Popen(
            [ENGINE], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self.lines = queue.Queue()
        self.seen = []
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        with self.process.stdout as stdout:
            for line in stdout:
                self.lines.put(line.rstrip())

    def send(self, *commands):
        for command in commands:
            self.process.stdin.write(command + "\n")
        self.process.stdin.flush()

    def wait_for(self, prefix, timeout=TIMEOUT):
        """Return the next line starting with prefix, or None on timeout."""
        deadline = time.monotonic() + timeout
        while (left := deadline - time.monotonic()) > 0:
            try:
                line = self.lines.get(timeout=left)
            except queue.Empty:
                break
            self.seen.append(line)
            if line.startswith(prefix):
                return line
        return None

    def close(self):
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait()
        try:
            self.process.stdin.close()
        except OSError:
            pass


class UciTest(unittest.TestCase):
    def setUp(self):
        self.engine = Engine()
        self.addCleanup(self.engine.close)

    def assert_ready(self):
        self.engine.send("isready")
        self.assertEqual(self.engine.wait_for("readyok"), "readyok")

    def assert_moves(self):
        move = self.engine.wait_for("bestmove")
        self.assertIsNotNone(move)
        self.assertNotIn("0000", move)

    def test_handshake(self):
        self.engine.send("uci")
        self.assertIsNotNone(self.engine.wait_for("id name"))
        self.assertIsNotNone(self.engine.wait_for("uciok"))

    def test_answers_while_searching_and_stops(self):
        self.engine.send("go infinite")
        self.assertIsNotNone(self.engine.wait_for("info depth 3"))
        self.assert_ready()
        self.engine.send("stop")
        self.assert_moves()

    def test_infinite_holds_bestmove_until_stop(self):
        # Mate in 1: the search itself finishes at once
        self.engine.send("position fen 7k/5Q2/6K1/8/8/8/8/8 w - - 0 1", "go infinite")
        self.assertIsNone(self.engine.wait_for("bestmove", timeout=0.5))
        self.engine.send("stop")
        self.assert_moves()

    def test_rapid_go_stop(self):
        for _ in range(50):
            self.engine.send("go infinite", "stop")
        for _ in range(50):
            self.assert_moves()

    def test_invalid_fen_keeps_engine_usable(self):
        for fen in ("8/8/8/8/8/8/8/8 w - - 0 1", "4k3/8/8/8/8/8/8/4K3 w - - x 1", "junk", ""):
            with self.subTest(fen=fen):
                self.engine.send("position fen " + fen)
                self.assert_ready()
                self.engine.send("go depth 2")
                self.assert_moves()

    def test_invalid_hash_values(self):
        for value in ("-1", "0", "abc", "", "16"):
            with self.subTest(value=value):
                self.engine.send("setoption name Hash value " + value)
                self.assert_ready()

    def test_exhausted_clock_still_moves(self):
        for clock in ("10", "0", "-5"):
            with self.subTest(clock=clock):
                self.engine.send(f"go wtime {clock} btime {clock}")
                self.assert_moves()

    def test_mate_score(self):
        self.engine.send("position fen 6k1/5ppp/8/8/8/8/8/3RK3 w - - 0 1", "go depth 3")
        self.assert_moves()
        self.assertTrue(any("score mate 1 " in line for line in self.engine.seen))

    def test_play_mode_undo(self):
        self.engine.send("play", "e2e4", "undo", "undo")
        self.assertIsNotNone(self.engine.wait_for("Engine plays"))
        self.assertIsNotNone(self.engine.wait_for("FEN:"))  # after the engine's move
        self.assertEqual(self.engine.wait_for("FEN:"),
                         "FEN: rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1")

    def test_quit_during_search(self):
        self.engine.send("go infinite", "quit")
        self.assertEqual(self.engine.process.wait(TIMEOUT), 0)

    def test_end_of_input_during_search(self):
        self.engine.send("go infinite")
        self.engine.process.stdin.close()
        self.assertEqual(self.engine.process.wait(TIMEOUT), 0)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    ENGINE = sys.argv.pop(1)
    unittest.main()
