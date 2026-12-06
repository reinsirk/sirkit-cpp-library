# SPDX-License-Identifier: CC0-1.0
from collections import Counter
from io import BytesIO, TextIOWrapper
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import verify_variants as variants


class VariantMatrixTests(unittest.TestCase):
    def test_common_variant_runs_under_every_requested_compiler(self):
        entries = [{"source": "Algorithm/a.cpp", "compiler": profile}
                   for profile in ("Portable", "GCC", "Clang", "MSVC")]
        selected = variants.selected_variants(entries, ("GCC", "Clang", "MSVC"), {"Algorithm/a.cpp"})
        self.assertEqual([(entry["compiler"], compiler) for compiler, entry in selected],
                         [("Portable", "GCC"), ("Portable", "Clang"), ("Portable", "MSVC"),
                          ("GCC", "GCC"), ("Clang", "Clang"), ("MSVC", "MSVC")])

    def test_shards_cover_every_configuration_once(self):
        manifest = json.loads((variants.ROOT / "Variants/manifest.json").read_bytes())
        for compiler, count in (("Clang", 4), ("Clang", 8), ("MSVC", 4)):
            with self.subTest(compiler=compiler, count=count):
                work_items = variants.selected_variants(manifest["entries"], (compiler,), None)
                assigned = Counter()
                sources_by_shard = []
                for index in range(count):
                    shard = variants.shard_variants(work_items, index, count)
                    self.assertEqual(shard, list(reversed(variants.shard_variants(work_items[::-1], index, count))))
                    assigned.update((name, entry["path"]) for name, entry in shard)
                    sources_by_shard.append({entry["source"] for _, entry in shard})
                self.assertEqual(assigned, Counter((name, entry["path"]) for name, entry in work_items))
                expected_sources = {entry["source"] for _, entry in work_items}
                self.assertEqual(set.union(*sources_by_shard), expected_sources)
                sizes = [len(sources) for sources in sources_by_shard]
                self.assertEqual(sum(sizes), len(expected_sources))
                self.assertLessEqual(max(sizes) - min(sizes), 1)

    def test_sharding_rejects_invalid_or_empty_partitions(self):
        work_items = [("Clang", {"source": "Algorithm/a.cpp"})]
        for index, count in ((0, 0), (-1, 1), (1, 1), (0, 2)):
            with self.subTest(index=index, count=count), self.assertRaises(ValueError):
                variants.shard_variants(work_items, index, count)

    def test_only_checked_distribution_needs_skip_configuration(self):
        for compiler, skip_flag in (("GCC", "-DSKIP_RUNTIME_CHECKS"), ("Clang", "-DSKIP_RUNTIME_CHECKS"),
                                    ("MSVC", "/DSKIP_RUNTIME_CHECKS")):
            with self.subTest(compiler=compiler):
                self.assertEqual(variants.build_settings(compiler, fast=False, syntax_only=True),
                                 [("default", []), ("skip", [skip_flag])])
                self.assertEqual(variants.build_settings(compiler, fast=True, syntax_only=True), [("default", [])])

    def test_msvc_paths_with_spaces_are_separate_arguments(self):
        executable = r"C:\Program Files\Microsoft Visual Studio\VC\Tools\cl.exe"
        include = Path(r"C:\Users\Compile User\atcoder")
        with patch.object(variants.shutil, "which", return_value=executable):
            command = variants.compiler_command("MSVC", [include], None)
        self.assertEqual(command[0], executable)
        self.assertIn("/std:c++23preview", command)
        self.assertEqual(command[-2:], ["/I", str(include)])
        with patch.object(variants.shutil, "which", return_value=None):
            with self.assertRaisesRegex(ValueError, "cl.exe"):
                variants.compiler_command("MSVC", [include], None)

    def test_linux_commands_use_explicit_compiler_paths(self):
        tools = {"gcc": "g++-15", "clang": "clang++-18"}
        self.assertEqual(variants.compiler_command("GCC", [], None, **tools),
                         ["g++-15", "-std=c++23", "-O2"])
        with patch.object(variants, "gcc_install_arguments", return_value=["--gcc-install-dir=/gcc/15"]) as resolve:
            command = variants.compiler_command("Clang", [], "/gcc/15", **tools)
        resolve.assert_called_once_with("clang++-18", "/gcc/15")
        self.assertEqual(command, ["clang++-18", "--gcc-install-dir=/gcc/15", "-std=c++23", "-O2"])

    def test_windows_clang_uses_the_selected_msvc_target(self):
        with patch.object(variants, "gcc_install_arguments") as gcc_install:
            command = variants.compiler_command("Clang", [], None, clang="clang++.exe",
                                                clang_target="aarch64-pc-windows-msvc")
        gcc_install.assert_not_called()
        self.assertEqual(command, ["clang++.exe", "--target=aarch64-pc-windows-msvc", "-std=c++23", "-O2"])

    def test_windows_amd64_clang_links_the_cpu_detection_runtime(self):
        root = Path("work dir")
        targets = (("x86_64-pc-windows-msvc", True), ("aarch64-pc-windows-msvc", False),
                   ("x86_64-linux-gnu", False))
        for target, requires_runtime in targets:
            with self.subTest(target=target), patch.object(variants.subprocess, "run") as run:
                run.return_value = subprocess.CompletedProcess([], 0, stdout=b"", stderr=b"")
                command = ["clang++", "--target=" + target]
                result = variants.run_runtime_test("Clang", command, root / "fixture.cpp", root / "probe.exe")
                self.assertTrue(result["passed"])
                self.assertEqual("--rtlib=compiler-rt" in run.call_args_list[0].args[0], requires_runtime)

    def test_fast_library_is_included_before_enabling_the_fixture_skip_guard(self):
        library = Path("temp root/library.hpp")
        fixture = Path("example.cpp")
        source = variants.runtime_source(library, fixture, "int main() {}\n", "HEADER", fast=True)
        self.assertIn('#define HEADER "temp root/library.hpp"', source)
        self.assertLess(source.index("#include HEADER"), source.index("#define SKIP_RUNTIME_CHECKS"))
        self.assertLess(source.index("#define SKIP_RUNTIME_CHECKS"), source.index("int main()"))
        safe = variants.runtime_source(library, fixture, "int main() {}\n", "HEADER", fast=False)
        self.assertNotIn("#define SKIP_RUNTIME_CHECKS", safe)

    def test_runtime_failure_is_reported_separately_from_the_build(self):
        root = Path("work dir")
        executable = root / "probe.exe"
        responses = [subprocess.CompletedProcess([], 0, stdout=b"", stderr=b""),
                     subprocess.CompletedProcess([], 2, stdout=b"", stderr=b"reference mismatch")]
        with patch.object(variants.subprocess, "run", side_effect=responses) as call:
            result = variants.run_runtime_test("MSVC", ["cl.exe"], root / "fixture.cpp", executable)
        self.assertEqual(result["compile_returncode"], 0)
        self.assertEqual(result["run_returncode"], 2)
        self.assertFalse(result["passed"])
        self.assertIn("/Fe" + str(executable), call.call_args_list[0].args[0])
        self.assertEqual(call.call_args_list[1].args[0], [str(executable)])
        summary = variants.summary_markdown({"results": [{
            "compiler": "MSVC", "path": "Fast/Portable/Example.cpp", "syntax_passed": True,
            "runtime_requested": True, "runtime": result,
        }]})
        self.assertIn("| MSVC | `Fast/Portable` | 1/1 | 0/1 |", summary)

    def test_cli_reports_status_with_windows_legacy_stdout(self):
        for passed, status in ((True, "PASS"), (False, "FAIL")):
            with self.subTest(status=status), TemporaryDirectory() as directory:
                summary = Path(directory) / "summary.md"
                args = ["verify_variants.py", "--compiler", "MSVC", "--output",
                        str(Path(directory) / "result.json"), "--summary", str(summary)]
                report = {"status": "passed" if passed else "failed", "results": [{
                    "compiler": "MSVC", "path": "Fast/Portable/Example.cpp", "passed": passed,
                    "syntax_passed": True, "runtime_requested": True, "runtime": {"passed": passed},
                }]}
                buffer = BytesIO()
                with TextIOWrapper(buffer, encoding="cp1252", errors="strict") as stdout:
                    with patch.object(sys, "stdout", stdout), patch.object(sys, "argv", args), \
                            patch.object(variants, "verify", return_value=report):
                        self.assertEqual(variants.main(), int(not passed))
                    stdout.flush()
                    self.assertIn(f"{int(passed)}/1 configurations: {status}", buffer.getvalue().decode("cp1252"))
                self.assertIn("配布版の検査", summary.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
