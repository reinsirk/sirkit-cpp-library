#!/usr/bin/env python3
# SPDX-License-Identifier: CC0-1.0
"""生成時にガードや利用側の設定を壊さないことを確認する。"""
import importlib.util
import itertools
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

PATH = Path(__file__).resolve().parents[1] / "generate_variants.py"
SPEC = importlib.util.spec_from_file_location("variants", PATH)
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class VariantsTest(unittest.TestCase):
    def test_known_branch(self):
        source = "#if defined(__clang__)\nCLANG\n#else\nGCC\n#endif\n"
        self.assertEqual(MODULE.specialize(source, "GCC"), "GCC\n")
        self.assertEqual(MODULE.specialize(source, "Clang"), "CLANG\n")

    def test_promote_elif(self):
        source = "#if defined(__clang__)\nC\n#elif OPTION\nA\n#else\nB\n#endif\n"
        self.assertEqual(MODULE.specialize(source, "GCC"), "#if OPTION\nA\n#else\nB\n#endif\n")

    def test_definitions_and_guards_preserved(self):
        source = "#ifndef GUARD // comment\n#define GUARD\n#if defined(__GNUC__)\nVALUE\n#endif\n#endif\n"
        self.assertEqual(MODULE.specialize(source, "GCC"), "#ifndef GUARD // comment\n#define GUARD\nVALUE\n#endif\n")

    def test_multiline_and_tail(self):
        source = "#if defined(__GNUC__) && " + "\\\n" + " (defined(__clang__) || OPTION)\nA\n#else\nB\n#endif\nTAIL"
        result = MODULE.specialize(source, "GCC")
        self.assertEqual(result, "#if OPTION\nA\n#else\nB\n#endif\nTAIL")

    def test_fast_does_not_define_global_skip(self):
        source = "#ifndef SKIP_RUNTIME_CHECKS\nCHECK\n#else\nUNCHECKED\n#endif\nCODE\n"
        self.assertEqual(MODULE.specialize(source, "GCC", True), "UNCHECKED\nCODE\n")
        self.assertEqual(MODULE.specialize(source, "Clang", False), source)

    def test_compiler_and_cpu_conditions(self):
        source = ("#if defined(__clang__)\nCLANG\n"
                  "#elif defined(__GNUC__)\nGCC\n#elif defined(_MSC_VER)\nMSVC\n#endif\n"
                  "#ifdef __AVX2__\nSIMD\n#endif\n"
                  "#if defined(__POPCNT__) || (defined(__x86_64__) && defined(__SSE2__))\nGNU_X86\n#endif\n"
                  "#ifdef __SIZEOF_INT128__\nWIDE\n#else\nSTANDARD\n#endif\n")
        self.assertEqual(MODULE.specialize(source, "Portable"), source)
        self.assertEqual(MODULE.specialize(source, "MSVC"), "MSVC\n#ifdef __AVX2__\nSIMD\n#endif\nSTANDARD\n")
        self.assertTrue(MODULE.specialize(source, "Clang").startswith("CLANG\n"))
        self.assertTrue(MODULE.specialize(source, "GCC").startswith("GCC\n"))

    def test_cpu_specialization_preserves_selected_runtime_guards_and_fallback(self):
        source = ("#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && defined(__AVX2__)\nX86\n"
                  "#elif !defined(SIRKIT_DISABLE_SIMD) && defined(__aarch64__) && defined(__ARM_NEON)\nNEON\n"
                  "#elif !defined(SIRKIT_DISABLE_SIMD) && defined(__riscv_vector) && __riscv_xlen == 64\nRVV\n"
                  "#else\nSTANDARD\n#endif\n")
        for cpu, selected in (("x86-64", "X86"), ("arm64", "NEON"), ("other", "STANDARD")):
            with self.subTest(cpu=cpu):
                result = MODULE.architecture_source(source, cpu)
                self.assertIn("\n" + selected + "\n", "\n" + result)
                self.assertIn("STANDARD\n", result)
                self.assertTrue(all(s + "\n" not in result for s in ("X86", "NEON", "RVV") if s != selected))
                if selected != "STANDARD":
                    self.assertIn("!defined(SIRKIT_DISABLE_SIMD)", result)
        self.assertEqual(MODULE.architecture_source(source, "other"), "STANDARD\n")

    def test_cpu_specialization_removes_derived_guards_in_standalone_code(self):
        source = ("#if defined(__x86_64__) && !defined(SIRKIT_DISABLE_SIMD)\n"
                  "#define SIRKIT_HAFNIAN_AVX2 1\n#else\n#define SIRKIT_HAFNIAN_AVX2 0\n#endif\n"
                  "#if SIRKIT_HAFNIAN_AVX2\nX86\n#endif\n#undef SIRKIT_HAFNIAN_AVX2\n"
                  "#if defined(__riscv_vector)\nRVV\n#endif\nSTANDARD\n")
        self.assertEqual(MODULE.architecture_source(source, "arm64"), "STANDARD\n")
        self.assertEqual(MODULE.architecture_source(source, "other"), "STANDARD\n")
        self.assertIn("#if SIRKIT_HAFNIAN_AVX2\nX86\n", MODULE.architecture_source(source, "x86-64"))

    def test_riscv_scalar_compiler_conditions_are_preserved(self):
        source = ("#if defined(__riscv) && __riscv_xlen == 64\n"
                  "#if defined(__riscv_vector)\nRVV\n#else\nRISCV_SCALAR\n#endif\n#endif\n")
        self.assertEqual(MODULE.architecture_source(source, "other"),
                         "#if defined(__riscv) && __riscv_xlen == 64\nRISCV_SCALAR\n#endif\n")

    def test_manifest_has_eight_editions_and_safe_templates_do_not_set_skip(self):
        code = "#ifndef SKIP_RUNTIME_CHECKS\nCHECK\n#else\nUNCHECKED\n#endif\n"
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "Math").mkdir()
            (root / "Math/example.cpp").write_text(code)
            (root / "template.cpp").write_text("#define SKIP_RUNTIME_CHECKS\n" + code)
            manifest = MODULE.generate(root)
            self.assertEqual(manifest, json.loads((root / "Variants/manifest.json").read_bytes()))
            self.assertEqual(manifest, MODULE.generate(root, check=True))
            expected = set(itertools.product(("Math/example.cpp", "template.cpp"),
                                             MODULE.COMPILERS, (False, True)))
            actual = {(entry["source"], entry["compiler"], entry["fast"]) for entry in manifest["entries"]}
            self.assertEqual(actual, expected)
            self.assertEqual(len(manifest["entries"]), len(expected))
            for entry in manifest["entries"]:
                path = root / entry["path"]
                _, _, body = path.read_text().split("\n", 2)
                if entry["fast"]:
                    prefix = "#define SKIP_RUNTIME_CHECKS\n" if entry["source"] in MODULE.TEMPLATES else ""
                    self.assertEqual(body, prefix + "UNCHECKED\n")
                else:
                    self.assertEqual(body, code)

    def test_refuse_macro_mutation_and_bad_structure(self):
        for source in ["#undef __clang__\n", "#define __GNUC__ 12\n", "#endif\n", "#if A\n", "#if A\n#else\n#elif B\n#endif\n"]:
            with self.assertRaises(ValueError):
                MODULE.specialize(source, "GCC")

    def test_release_generation_rebuilds_fast_and_checks_tracked_safe_variants(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "template.cpp").write_text("// source\n")
            expected = MODULE.generate(root)
            fast = root / "Fast/GCC/template.cpp"
            fast.unlink()
            (root / "Variants/manifest.json").unlink()
            self.assertEqual(MODULE.generate(root, fast_only=True), expected)
            self.assertTrue(fast.is_file())
            safe = root / "Variants/GCC/template.cpp"
            safe.write_text("// stale\n")
            with self.assertRaisesRegex(ValueError, "Variants/GCC/template.cpp"):
                MODULE.generate(root, fast_only=True)
            self.assertEqual(safe.read_text(), "// stale\n")

    def test_truth_table_against_real_preprocessor(self):
        conditions = [
            "defined(__GNUC__)", "!defined(__clang__)",
            "defined(__GNUC__) && defined(A)",
            "defined(__clang__) || (defined(A) && !defined(B))",
            "!(defined(__clang__) && defined(A)) && (defined(B) || defined(__GNUC__))",
            "!defined(SKIP_RUNTIME_CHECKS) && (defined(__GNUC__) || defined(__clang__))",
            "defined(__clang__) && (A + B > 0)",
            "defined(__GNUC__) && __has_include(<cstdint>)",
            "!defined(__clang__) == 2",
            "!defined(__GNUC__) != 3",
            "defined(__GNUC__) ? 0 || defined(A) : 1",
            "defined(__clang__) ? (defined(A) && !defined(B)) : 1",
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "active.cpp"
            without_gnu = ["-U__GNUC__", "-U__GNUG__"]
            profiles = [
                ("GCC", []),
                ("Clang", ["-D__clang__=1", "-D__llvm__=1"]),
                ("Clang", [*without_gnu, "-D__clang__=1", "-D__llvm__=1", "-D_MSC_VER=1944"]),
                ("MSVC", [*without_gnu, "-U__SIZEOF_INT128__", "-D_MSC_VER=1944"]),
                ("Portable", []),
                ("Portable", [*without_gnu, "-U__SIZEOF_INT128__", "-D_MSC_VER=1944"]),
            ]
            conditions += ["defined(__llvm__) && !defined(__GNUC__)",
                           "defined(_MSC_VER) && !defined(__clang__)",
                           "defined(_MSC_VER) && defined(__SIZEOF_INT128__)"]
            for (compiler, profile), fast, a, b in itertools.product(profiles, (False, True), (False, True), (False, True)):
                source = "".join(f"#if {condition}\nYES_{i}\n#elif defined(A)\nALT_{i}\n#else\nNO_{i}\n#endif\n" for i, condition in enumerate(conditions))
                flags = ["-DA=1" if a else "-UA", "-DB=1" if b else "-UB"]
                # A/Bの裸の識別子も、未定義ならCプリプロセッサは0と解釈する。
                baseline_flags = profile + flags + (["-DSKIP_RUNTIME_CHECKS"] if fast else [])
                outputs = []
                for text, extra in [(source, baseline_flags), (MODULE.specialize(source, compiler, fast), profile + flags)]:
                    path.write_text(text)
                    result = subprocess.run(["g++", "-std=c++23", "-E", "-P", *extra, str(path)], capture_output=True, text=True)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    outputs.append(result.stdout)
                self.assertEqual(*outputs, (compiler, fast, a, b))


if __name__ == "__main__":
    unittest.main()
