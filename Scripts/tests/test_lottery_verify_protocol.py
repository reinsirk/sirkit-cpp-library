"""くじ引きの採点側と同じ順序で、入力を閉じずに応答を待つ。"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Verify/current/submissions/weighted_wavelet_matrix_joiopen2025_b.cpp"


@unittest.skipUnless(shutil.which("g++"), "requires g++")
class LotteryVerifyProtocolTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        directory = cls.enterClassContext(tempfile.TemporaryDirectory())
        cls.binary = Path(directory) / "lottery"
        subprocess.run(["g++", "-std=c++23", "-O2", str(SOURCE), "-o", str(cls.binary)],
                       check=True, timeout=30)

    def check_batch(self, count):
        payload = f"2 {count}\n1 1\n1 1\n".encode() + b"0 1\n" * count

        def exchange(process):
            process.stdin.write(payload)
            process.stdin.flush()
            # 採点側が入力を開いたまま、全クエリ送信後に初めて回答を読む。
            return process.stdout.read(2 * count)

        with subprocess.Popen([str(self.binary)], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as process:
            with ThreadPoolExecutor(max_workers=1) as pool:
                try:
                    future = pool.submit(exchange, process)
                    self.assertEqual(future.result(timeout=5), b"2\n" * count)
                    self.assertEqual(process.wait(timeout=5), 0)
                finally:
                    if process.poll() is None:
                        process.kill()

    def test_short_input_without_eof(self):
        self.check_batch(1)

    def test_large_batch_before_any_replies(self):
        self.check_batch(500_000)
