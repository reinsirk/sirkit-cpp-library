#!/usr/bin/env python3
# SPDX-License-Identifier: CC0-1.0
"""現在のライブラリを埋め込んだ提出コードを生成し、入力例をローカルで照合する。"""
from __future__ import annotations

import argparse
from collections.abc import Collection
from concurrent.futures import ThreadPoolExecutor
import functools
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from urllib.parse import urlsplit

try:
    from .public_namespace import compact_submission
    from .ci_compile_profiles import compile_flags
except ImportError:
    from public_namespace import compact_submission
    from ci_compile_profiles import compile_flags

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "Verify/current"
FAST_IO = "Verify/current/common/fast_io.hpp"
FAST_IO_INCLUDE = '#include "' + FAST_IO + '"'
ONLINE_JUDGE_NAMES = {
    "judge.yosupo.jp": "Library Checker",
    "onlinejudge.u-aizu.ac.jp": "AOJ",
    "judge.u-aizu.ac.jp": "AOJ",
    "yukicoder.me": "Yukicoder",
    "atcoder.jp": "AtCoder",
}
COMMON_INCLUDE = re.compile(r'^#include "(Verify/current/common/[A-Za-z0-9_]+\.hpp)"[ \t]*$', re.M)
INLINE_STAMPED_HEADER = re.compile(r"#define SKIP_RUNTIME_CHECKS // Verify-SHA256: [0-9a-f]{64}")
STAMPED_COMMENT = re.compile(r"// Verify-SHA256: [0-9a-f]{64}")
CXX_NON_CODE = re.compile(
    r'''//[^\r\n]*|/\*.*?\*/|(?:u8|u|U|L)?R"(?P<delimiter>[^\s()\\]{0,16})\(.*?\)(?P=delimiter)"'''
    r'''|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b\d[\w'.]*''', re.S)


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def judgement_records() -> dict[str, dict]:
    path = BASE / "judgements.json"
    return {row["id"]: row for row in json.loads(path.read_text())["entries"]} if path.exists() else {}


def known_submission_ids(judged_ids: Collection[str]) -> set[str]:
    # 判定を取り込んでいない過去の提出は、再提出方針にだけ載っている場合もある。
    path = BASE / "submission_policy.json"
    policy = json.loads(path.read_text()) if path.exists() else {}
    rules = policy.get("entries") if isinstance(policy, dict) else None
    ids = set(judged_ids)
    if isinstance(rules, list):
        ids.update(rule["id"] for rule in rules if isinstance(rule, dict) and isinstance(rule.get("id"), str))
    return ids


def submission_stamp_layout(text: str) -> str | None:
    first, _, rest = text.partition("\n")
    if INLINE_STAMPED_HEADER.fullmatch(first):
        return "inline"
    if (first.rstrip(" \t") == "#define SKIP_RUNTIME_CHECKS"
            and STAMPED_COMMENT.fullmatch(rest.partition("\n")[0])):
        return "line"
    return None


def preserve_submission_annotations(judged_ids: Collection[str]) -> None:
    """提出コードへ追記されたURLを生成元へ保存する。判定結果は変更しない。"""
    submitted_ids = known_submission_ids(judged_ids)
    for path in sorted((BASE / "groups").glob("*.json")):
        group = json.loads(path.read_text())
        changed = False
        for entry in group["entries"]:
            source = BASE / "submissions" / (entry["id"] + ".cpp")
            if not source.is_file():
                continue
            text = source.read_text()
            urls = re.findall(r"^// Submission: (https?://\S+)\s*$", text, re.M)
            for url in urls:
                if url not in entry.get("submission_urls", []):
                    entry.setdefault("submission_urls", []).append(url)
                    changed = True
            if (not entry.get("stamp_submission")
                    and entry.get("problem_url")
                    and (entry.get("submission_urls") or entry["id"] in submitted_ids)
                    and (layout := submission_stamp_layout(text))):
                # URLや判定を記録した後も、既に提出に使ったハッシュを生成版に残す。
                entry["stamp_submission"] = layout
                changed = True
        if changed:
            path.write_text(json.dumps(group, ensure_ascii=False, indent=2) + "\n")


def expand_acl(source: str, seen: set[str] | None = None) -> str:
    """ACLの必要なヘッダーだけを展開する。提出環境のインストールに依存しない。"""
    if seen is None:
        seen = set()
    def replace(match: re.Match[str]) -> str:
        name = match[1].removesuffix(".hpp")
        if name in seen:
            return ""
        seen.add(name)
        path = BASE / "vendor" / (name + ".hpp")
        return "// ACL: " + name + "\n" + expand_acl(path.read_text(), seen)
    return re.sub(r'^#include [<"](atcoder/[a-z_]+)(?:\.hpp)?[>"]\s*$', replace, source, flags=re.M)


def expand_common(source: str, hashes: dict[str, str] | None = None) -> str:
    """提出用の共通補助ヘッダーを一度ずつ展開し、依存のハッシュを記録する。"""
    if hashes is None:
        hashes = {}
    def replace(match: re.Match[str]) -> str:
        name = match[1]
        if name in hashes:
            return ""
        data = (ROOT / name).read_bytes()
        hashes[name] = digest(data)
        label = "Verify I/O: " if name == FAST_IO else "Verify support: "
        return "// " + label + name + "\n" + expand_common(data.decode(), hashes)
    return COMMON_INCLUDE.sub(replace, source)


def common_source_hashes(driver: str) -> dict[str, str]:
    hashes: dict[str, str] = {}
    expand_common(driver, hashes)
    return hashes


def custom_io_enabled(entry: dict) -> bool:
    """独自入出力はLibrary Checkerと明示された対話問題で許可する。"""
    url = entry.get("problem_url")
    host = urlsplit(url).hostname if url else None
    if url and host not in ONLINE_JUDGE_NAMES:
        raise ValueError("Verify先はLibrary Checker・AOJ・Yukicoder・AtCoderを指定してください: " + entry["id"])
    if "interactive_transcript" in entry:
        if entry["interactive_transcript"] is not True or host not in {"yukicoder.me", "atcoder.jp"}:
            raise ValueError("interactive_transcriptはYukicoder・AtCoderの対話問題にtrueを指定してください: " + entry["id"])
        if "allow_custom_io" in entry:
            raise ValueError("対話問題にallow_custom_ioを指定する必要はありません: " + entry["id"])
        return True
    if "allow_custom_io" not in entry:
        return False
    flag = entry["allow_custom_io"]
    if type(flag) is not bool:
        raise ValueError("allow_custom_ioはboolで指定してください: " + entry["id"])
    if host != "judge.yosupo.jp":
        raise ValueError("allow_custom_ioはLibrary Checker専用です: " + entry["id"])
    return flag


def gcc_optimization(entry: dict) -> str | None:
    """オンライン提出だけに、測定済みのGCC設定を許可する。"""
    if "gcc_optimization" not in entry:
        return None
    value = entry["gcc_optimization"]
    if type(value) is not str or value not in {"O2", "O3", "O3,unroll-loops"}:
        raise ValueError("gcc_optimizationはO2/O3/O3,unroll-loopsを指定してください: " + entry["id"])
    url = entry.get("problem_url")
    if not url or urlsplit(url).hostname not in ONLINE_JUDGE_NAMES:
        raise ValueError("gcc_optimizationはオンラインVerify専用です: " + entry["id"])
    return value


def has_runtime_assert(source: str) -> bool:
    """コメント・文字列・static_assertを除き、assert呼出しを探す。"""
    source = re.sub(r"\\\r?\n", "", source)
    code = CXX_NON_CODE.sub(" ", source)
    return re.search(r"\bassert\s*\(", code) is not None


def compile_settings(entry: dict, source: str, skip_runtime_checks: bool) -> dict:
    settings = {}
    optimization = gcc_optimization(entry)
    if optimization is not None:
        settings["gcc_optimization"] = optimization
    if entry.get("problem_url") and skip_runtime_checks and has_runtime_assert(source):
        settings["ndebug"] = True
    return settings


def collect(judged_ids: Collection[str] | None = None) -> list[dict]:
    if judged_ids is None:
        judged_ids = judgement_records().keys()
    submitted_ids = known_submission_ids(judged_ids)
    entries = []
    for path in sorted((BASE / "groups").glob("*.json")):
        for item in json.loads(path.read_text())["entries"]:
            entry = dict(item)
            entry["group"] = path.stem
            entries.append(entry)
    ids = [e["id"] for e in entries]
    if len(set(ids)) != len(ids):
        raise ValueError("Verify IDが重複しています")
    for entry in entries:
        custom_io_enabled(entry)
        gcc_optimization(entry)
        if entry.get("problem_url") and "stamp_submission" not in entry:
            if not entry.get("submission_urls") and entry["id"] not in submitted_ids:
                entry["stamp_submission"] = "line"
            else:
                # 判定を追記してからグループ設定を同期するまで、提出コードの書式を引き継ぐ。
                source = BASE / "submissions" / (entry["id"] + ".cpp")
                if source.is_file():
                    with source.open(encoding="utf-8") as stream:
                        layout = submission_stamp_layout(stream.readline() + stream.readline())
                    if layout:
                        entry["stamp_submission"] = layout
    directories = json.loads((ROOT / "Scripts/library_layout.json").read_text())
    libraries = {path.relative_to(ROOT).as_posix() for name in directories
                 for path in (ROOT / name).rglob("*.cpp")}
    covered = {name for entry in entries for name in entry["libraries"]}
    if libraries != covered:
        raise ValueError(f"本体と検証対象が一致しません: 未割当={libraries-covered}, 不明={covered-libraries}")
    return entries


def exceeds_aoj_budget(entry: dict, data: bytes) -> bool:
    # 提出フォームでの改行変換も見込み、AOJ向けには3万バイト以内を目安にする。
    return (urlsplit(entry.get("problem_url") or "").hostname in {"onlinejudge.u-aizu.ac.jp", "judge.u-aizu.ac.jp"}
            and len(data) + data.count(b"\n") > 30_000)


def exceeds_yukicoder_limit(entry: dict, data: bytes) -> bool:
    return (urlsplit(entry.get("problem_url") or "").hostname == "yukicoder.me"
            and len(data) + data.count(b"\n") > 128 * 1024)


def check_submission_size(entry: dict, data: bytes, *, online: bool = True) -> None:
    if online and exceeds_aoj_budget(entry, data):
        raise ValueError("AOJ提出コードがCRLF換算で30,000バイトを超えています: " + entry["id"])
    if online and exceeds_yukicoder_limit(entry, data):
        raise ValueError("yukicoder提出コードがCRLF換算で128 KiBを超えています: " + entry["id"])
    if len(data) > 512 * 1024:
        raise ValueError("提出コードが512 KiBを超えています: " + entry["id"])


def render(entry: dict, *, skip_runtime_checks: bool | None = None,
           source_overrides: dict[str, bytes] | None = None,
           driver_override: str | None = None) -> tuple[bytes, dict[str, str]]:
    custom_io = custom_io_enabled(entry)
    gcc_optimization(entry)
    if skip_runtime_checks is None:
        skip_runtime_checks = bool(entry.get("problem_url"))
    prefix = "#define SKIP_RUNTIME_CHECKS\n" if skip_runtime_checks else ""
    local_label = ("ローカル入力例回帰" if entry.get("verification_kind") == "local_regression"
                   else "ローカル独立検査")
    header = prefix + "// Verify: " + (entry.get("problem_url") or local_label) + "\n"
    annotation = "".join("// Submission: " + url + "\n" for url in entry.get("submission_urls", [])[-1:])
    header += annotation
    pieces = [header]
    hashes = {}
    for name in entry["libraries"]:
        data = source_overrides[name] if source_overrides and name in source_overrides else (ROOT / name).read_bytes()
        hashes[name] = digest(data)
        pieces.append("// Library: " + name + "\n" + data.decode() + "\n")
    # main側だけで短い呼び出しを許可する。旧版・最小fixtureのグローバル定義とも併用可能。
    pieces.append("namespace sirkit {}\nusing namespace sirkit;\n")
    driver = (ROOT / entry["driver"]).read_text() if driver_override is None else driver_override
    uses_fast_io = FAST_IO_INCLUDE in driver.splitlines()
    if entry.get("interactive_transcript") and uses_fast_io:
        raise ValueError("対話問題では共通高速入出力を使用できません: " + entry["id"])
    if entry.get("problem_url") and not uses_fast_io and not custom_io:
        raise ValueError("オンライン提出には共通高速入出力を指定してください: " + entry["id"])
    if uses_fast_io:
        if driver.splitlines().count(FAST_IO_INCLUDE) != 1:
            raise ValueError("共通高速入出力のincludeが重複しています: " + entry["id"])
    driver = expand_common(driver)
    pieces.append(driver)
    text = expand_acl("\n".join(pieces))
    if re.search(r'^#\s*include\s*"', text, re.M) or re.search(r'^#\s*include\s*<atcoder/', text, re.M):
        raise ValueError("展開されていない依存があります: " + entry["id"])
    settings = compile_settings(entry, text, skip_runtime_checks)
    additions = "#define NDEBUG\n" if settings.get("ndebug") else ""
    if "gcc_optimization" in settings:
        options = ", ".join(json.dumps(option) for option in settings["gcc_optimization"].split(","))
        additions += ("#if defined(__GNUC__) && !defined(__clang__)\n"
                      "#pragma GCC optimize(" + options + ")\n#endif\n")
    if additions:
        text = prefix + additions + text[len(prefix):]

    def encode(body: str) -> bytes:
        data = body.encode()
        if skip_runtime_checks and (layout := entry.get("stamp_submission")):
            return add_submission_stamp(data, annotation.encode(), layout)
        return data

    data = encode(text)
    if skip_runtime_checks and (exceeds_yukicoder_limit(entry, data) or exceeds_aoj_budget(entry, data)):
        data = encode(compact_submission(text))
    check_submission_size(entry, data, online=skip_runtime_checks)
    return data, hashes


def add_submission_stamp(data: bytes, annotation: bytes = b"", layout: str | bool = "line") -> bytes:
    body = data.replace(annotation, b"", 1) if annotation else data
    first, rest = data.split(b"\n", 1)
    separator = b" " if layout in (True, "inline") else b"\n"
    return first + separator + b"// Verify-SHA256: " + digest(body).encode() + b"\n" + rest


def stamped_source(entry: dict) -> bytes:
    if not entry.get("problem_url"):
        raise ValueError("ハッシュ付きソースはオンライン提出用のVerifyを指定してください")
    source, _ = render({**entry, "submission_urls": [], "stamp_submission": "line"})
    return source


def stamped_profile_source(entry: dict, profile: str) -> bytes:
    target = f"{profile}/Verify/current/submissions/{entry['id']}.cpp"
    manifest = json.loads((ROOT / "Variants/verify_manifest.json").read_text())
    record = next((item for item in manifest["entries"] if item["path"] == target), None)
    if not entry.get("problem_url") or record is None:
        raise ValueError("ハッシュ付きソースはオンライン提出用の生成版を指定してください")
    data = (ROOT / target).read_bytes()
    if digest(data) != record["sha256"] or not data.startswith(b"#define SKIP_RUNTIME_CHECKS\n"):
        raise ValueError("先にコンパイラ別・速度優先Verifyを同期してください: " + target)
    annotation = "".join("// Submission: " + url + "\n" for url in record["submission_urls"][-1:]).encode()
    stamped = add_submission_stamp(data, annotation)
    check_submission_size(entry, stamped)
    return stamped


def manifest_judge_status(entry: dict, source: bytes, record: dict) -> str:
    # update_verify_status からも render を呼ぶため、判定欄を作るときだけ読み込む。
    if __package__:
        from . import update_verify_status as status
    else:
        import update_verify_status as status

    # 履歴の旧形式を展開して照合し、manifest の judge_record には原文を残す。
    result, matched, _ = status.judge_source(entry, source, status.records_from([record])[0])
    if result == "tests_changed":
        return status.LABELS[result]
    if matched:
        return matched["status"]
    if record.get("submission_sha256") is None:
        return ("要再提出（ソース変更、旧提出は" + record["status"] + "・未照合）"
                if record.get("needs_resubmission")
                else record["status"] + "（提出ソース未照合）")
    return "要再提出（ソース変更）"


def prepare(check: bool) -> list[dict]:
    journal = judgement_records()
    if not check:
        preserve_submission_annotations(journal.keys())
    entries = collect(journal.keys())
    (BASE / "submissions").mkdir(exist_ok=True)
    for entry in entries:
        data, hashes = render(entry)
        output = BASE / "submissions" / (entry["id"] + ".cpp")
        if check:
            if not output.is_file() or output.read_bytes() != data:
                raise ValueError("提出コードが本体と同期していません: " + str(output))
        else:
            output.write_bytes(data)
        record = journal.get(entry["id"])
        status = "未提出"
        if record:
            status = manifest_judge_status(entry, data, record)
            entry["judge_record"] = record
        entry.update(source_hashes=hashes, submission_sha256=digest(data),
                     submission=str(output.relative_to(ROOT)), bytes=len(data),
                     judge_status=status, acl_external_dependency=False,
                     skip_runtime_checks=bool(entry.get("problem_url")))
        driver_data = (ROOT / entry["driver"]).read_bytes()
        uses_fast_io = FAST_IO_INCLUDE in driver_data.decode().splitlines()
        support_hashes = common_source_hashes(driver_data.decode())
        entry.update(driver_sha256=digest(driver_data),
                     support_source_hashes=support_hashes,
                     io_mode=("shared_fast_io" if uses_fast_io else
                              "interactive_streams" if entry.get("interactive_transcript") else
                              "custom_online_io" if custom_io_enabled(entry) else "local_driver"),
                     io_source_hashes={FAST_IO: support_hashes[FAST_IO]}
                     if FAST_IO in support_hashes else {})
        settings = compile_settings(entry, data.decode(), bool(entry.get("problem_url")))
        if settings:
            entry["compile_settings"] = settings
        else:
            entry.pop("compile_settings", None)
    manifest = {"format": 1, "language": "C++23", "entries": entries}
    encoded = (json.dumps(manifest, ensure_ascii=False, indent=2) + "\n").encode()
    path = BASE / "manifest.json"
    if check:
        if path.read_bytes() != encoded:
            raise ValueError("manifestが本体と同期していません")
    else:
        path.write_bytes(encoded)
    return entries


@functools.cache
def graph_sample_checkers():
    path = Path(__file__).with_name("verify_graph_samples.py")
    spec = importlib.util.spec_from_file_location("sirkit_graph_samples", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return {name: getattr(module, "check_" + name) for name in (
        "scc", "two_sat", "max_flow_grid", "component_sets", "even_outdegree_orientation",
        "reachability_size_orientation", "reachability_chain_cover", "tree_vertex_at_distance", "distinct_topological_orders", "unit_step_tree_labels", "incident_label_spanning_tree", "forest_edge_coloring", "tree_walk_orientation", "subcubic_tree_biconnectivity",
        "eulerian_trail_directed", "eulerian_trail_undirected", "min_cost_flow_grid", "pruefer_completion", "bipartite_matching", "linear_recurrence", "matrix_linear_system", "longest_common_substring", "binary_linear_system", "general_matching", "modular_square_root", "topological_order", "maximum_independent_set", "static_range_mode", "manhattan_mst", "minimum_spanning_tree", "tree_diameter")}


def matches(entry: dict, sample: dict, output: str) -> bool:
    mode = entry.get("sample_checker", "tokens")
    if mode == "topological":
        mode = "topological_order"
    if mode in {"scc", "two_sat", "max_flow_grid", "component_sets", "even_outdegree_orientation",
                "reachability_size_orientation", "reachability_chain_cover", "tree_vertex_at_distance", "distinct_topological_orders", "unit_step_tree_labels", "incident_label_spanning_tree", "forest_edge_coloring", "tree_walk_orientation", "subcubic_tree_biconnectivity",
                "eulerian_trail_directed", "eulerian_trail_undirected", "min_cost_flow_grid", "pruefer_completion", "bipartite_matching", "linear_recurrence", "matrix_linear_system", "longest_common_substring", "binary_linear_system", "general_matching", "modular_square_root", "topological_order", "maximum_independent_set", "static_range_mode", "manhattan_mst", "minimum_spanning_tree", "tree_diameter"}:
        return graph_sample_checkers()[mode](entry, sample, output)
    actual, expected = output.split(), sample["output"].split()
    if mode == "float":
        relative = entry.get("relative_tolerance", 1e-7)
        absolute = entry.get("absolute_tolerance", 1e-7)
        return len(actual) == len(expected) and all(
            math.isclose(float(a), float(b), rel_tol=relative, abs_tol=absolute)
            for a, b in zip(actual, expected))
    if mode == "shortest_path":
        it = iter(map(int, sample["input"].split()))
        n, m, start, goal = next(it), next(it), next(it), next(it)
        edges = {(u, v): w for u, v, w in zip(it, it, it)}
        if actual == ["-1"]:
            return expected == ["-1"]
        a = list(map(int, actual))
        if len(a) < 2 or len(a) != 2 + 2 * a[1] or a[0] != int(expected[0]):
            return False
        seen, at, weight = {start}, start, 0
        for u, v in zip(a[2::2], a[3::2]):
            if u != at or (u, v) not in edges or v in seen:
                return False
            seen.add(v); at = v; weight += edges[u, v]
        return at == goal and weight == a[0]
    if mode == "lis":
        inp = list(map(int, sample["input"].split()))
        values = inp[1:]
        out = list(map(int, actual))
        if not out or out[0] != len(out)-1 or out[0] != int(expected[0]):
            return False
        indices = out[1:]
        return all(0 <= i < inp[0] for i in indices) and all(
            i < j and values[i] < values[j] for i,j in zip(indices,indices[1:]))
    if mode == "closest_pair":
        inp = list(map(int, sample["input"].split()))
        count, pos = inp[0], 1
        if len(actual) != 2 * count:
            return False
        for test in range(count):
            n = inp[pos]; pos += 1
            points = list(zip(inp[pos:pos + 2*n:2], inp[pos + 1:pos + 2*n:2])); pos += 2*n
            i, j = map(int, actual[2*test:2*test+2])
            if not (0 <= i < n and 0 <= j < n and i != j):
                return False
            dist = lambda p, q: (p[0]-q[0])**2 + (p[1]-q[1])**2
            if dist(points[i], points[j]) != min(dist(points[u], points[v]) for u in range(n) for v in range(u)):
                return False
        return True
    if mode == "angle_sort":
        from collections import Counter
        from functools import cmp_to_key
        inp = list(map(int, sample["input"].split()))
        points = list(zip(inp[1::2], inp[2::2]))
        values = list(map(int, actual))
        if len(values) != 2 * inp[0]:
            return False
        result = list(zip(values[::2], values[1::2]))
        if Counter(points) != Counter(result):
            return False
        def half(p):
            return -1 if p[1] < 0 else (0 if p[1] == 0 and p[0] >= 0 else 1)
        def compare(p, q):
            if half(p) != half(q):
                return half(p) - half(q)
            cross = p[0]*q[1]-p[1]*q[0]
            return -1 if cross > 0 else (1 if cross < 0 else 0)
        ordered = sorted(points, key=cmp_to_key(compare))
        return all(compare(a,b) == 0 for a,b in zip(result,ordered))
    return actual == expected


def relative_report_text(value: str, temporary: Path | None = None) -> str:
    """記録だけを相対表記にし、実行するコマンドは変更しない。"""
    bases = (ROOT, Path.home()) if temporary is None else (temporary, ROOT, Path.home())
    for base in bases:
        value = value.replace(str(base) + os.sep, "")
        if os.sep != "/":
            value = value.replace(base.as_posix() + "/", "")
    return value


def run_tests(entries: list[dict], compiler: str, fallback: bool, output: Path,
              *, compile_profile: str = "standard", jobs: int = 1, qemu: str | None = None,
              compiler_args: tuple[str, ...] = ()) -> None:
    results = []
    compiler_name = Path(compiler).name
    flags = compile_flags(compile_profile, ["-std=c++23", "-O2", "-Wall", "-Wextra", *compiler_args])
    if (compile_profile != "atcoder-clang" and "clang" in Path(compiler).name
            and not any(arg.startswith(("--target", "--gcc-install-dir")) for arg in compiler_args)
            and Path("/usr/lib/gcc/x86_64-linux-gnu/15").is_dir()):
        flags += ["--gcc-install-dir=/usr/lib/gcc/x86_64-linux-gnu/15"]
    if fallback:
        flags += ["-U__SIZEOF_INT128__", "-DSIRKIT_FORCE_STANDARD_ARITHMETIC",
                  "-DSIRKIT_LINE_CONTAINER_FORCE_PORTABLE", "-DSIRKIT_DISABLE_SIMD"]
    if qemu:
        flags.append("-static")
    with tempfile.TemporaryDirectory(prefix="atcoder_verify_") as tmp:
        temporary = Path(tmp)

        def test(case: tuple[dict, bool]) -> dict:
            entry, skip = case
            binary = temporary / (entry["id"] + ("_skip" if skip else "_checked"))
            tested_source, _ = render(entry, skip_runtime_checks=skip)
            source_path = ROOT / entry["submission"]
            if digest(tested_source) != entry["submission_sha256"]:
                source_path = binary.with_suffix(".cpp")
                source_path.write_bytes(tested_source)
            command = [compiler, str(source_path), *flags, "-o", str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=180)
            reported_arguments = [relative_report_text(arg, temporary) for arg in command[1:-2]]
            reported_command = [compiler_name, *reported_arguments]
            result = dict(id=entry["id"], compiler=compiler_name, skip_runtime_checks=skip,
                          standard_fallback=fallback, compile_profile=compile_profile,
                          submission_sha256=entry["submission_sha256"],
                          tested_source_sha256=digest(tested_source),
                          command=reported_command, compile_ok=built.returncode == 0,
                          diagnostics=relative_report_text(built.stderr, temporary), samples=[])
            if built.returncode == 0:
                run_command = [qemu, str(binary)] if qemu else [str(binary)]
                for sample in entry["samples"]:
                    try:
                        run = subprocess.run(run_command, input=sample["input"], text=True,
                                             capture_output=True, timeout=60)
                        passed = run.returncode == 0 and matches(entry, sample, run.stdout)
                        result["samples"].append(dict(
                            passed=passed, returncode=run.returncode, stdout=run.stdout,
                            stderr=relative_report_text(run.stderr, temporary)))
                    except (subprocess.TimeoutExpired, ValueError, IndexError) as error:
                        result["samples"].append(dict(
                            passed=False, error=relative_report_text(str(error), temporary)))
            result["passed"] = result["compile_ok"] and bool(result["samples"]) and all(s["passed"] for s in result["samples"])
            return result

        with ThreadPoolExecutor(max_workers=jobs) as pool:
            cases = ((entry, skip) for entry in entries for skip in (False, True))
            for result in pool.map(test, cases):
                results.append(result)
                print(result["id"], "skip" if result["skip_runtime_checks"] else "checked",
                      "OK" if result["passed"] else "FAIL", flush=True)
                output.write_text(json.dumps(dict(results=results), ensure_ascii=False, indent=2) + "\n")
    if not all(r["passed"] for r in results):
        raise SystemExit("失敗した検査があります: " + str(output))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--test", action="store_true")
    parser.add_argument("--stamp", metavar="ID", help="先頭にSHA-256を添えた提出ソースを標準出力へ書く")
    parser.add_argument("--profile", choices=("Variants/GCC", "Variants/Clang", "Fast/GCC", "Fast/Clang"),
                        help="--stampで書き出す生成版を指定する")
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--fallback", action="store_true")
    parser.add_argument("--id", action="append", help="検査対象ID。省略時は全件")
    parser.add_argument("--results", type=Path, default=BASE / "local_results.json")
    options = parser.parse_args()
    if options.profile and options.stamp is None:
        parser.error("--profileには--stampを指定してください")
    if options.stamp is not None:
        if options.check or options.test or options.id:
            parser.error("--stampは--check、--test、--idと同時に指定できません")
        entry = next((row for row in collect() if row["id"] == options.stamp), None)
        if entry is None:
            parser.error("存在しないID: " + options.stamp)
        try:
            sys.stdout.buffer.write(stamped_profile_source(entry, options.profile)
                                    if options.profile else stamped_source(entry))
        except ValueError as error:
            parser.error(str(error))
        return

    entries = prepare(options.check)
    print(f"{len(entries)}件の提出・補助コードを" + ("照合" if options.check else "生成") + "しました。")
    if options.test:
        if options.id:
            ids = set(options.id)
            unknown = ids - {e["id"] for e in entries}
            if unknown:
                raise ValueError("存在しないID: " + str(unknown))
            entries = [e for e in entries if e["id"] in ids]
        run_tests(entries, options.compiler, options.fallback, options.results)


if __name__ == "__main__":
    main()
