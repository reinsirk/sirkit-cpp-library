#!/usr/bin/env python3
# SPDX-License-Identifier: CC0-1.0
"""現行ソース・オンライン判定・CI結果からcompetitive-verifierのページを生成する。"""
from __future__ import annotations

import argparse
from collections import Counter
from contextlib import contextmanager
import hashlib
import html
from html.parser import HTMLParser
import importlib.metadata
import json
import os
from pathlib import Path, PurePosixPath, PureWindowsPath
import re
import shutil
import subprocess
import sys
import tempfile
import unicodedata
from urllib.parse import quote, unquote, urlsplit
from urllib.request import urlopen

sys.dont_write_bytecode = True
try:
    from . import ci_quality_report, update_verify_status
    from .generate_variants import ARCHITECTURE_LABELS, architecture_source
except ImportError:
    import ci_quality_report
    import update_verify_status
    from generate_variants import ARCHITECTURE_LABELS, architecture_source

ROOT = Path(__file__).resolve().parents[1]
REPOSITORY = "reinsirk/sirkit-cpp-library"
VERIFIER_VERSION = "4.2.2"
VERIFIER_REVISION = "d6bfe076aa6ae891f93588d470c7886ad6208bd9"
# 原文はGit管理せず、固定commitから取得して生成サイトだけへ同梱する。
VERIFIER_LICENSES = (
    ("MIT-competitive-verifier.txt", "LICENSE",
     "13dc1487cea52dcd08c7f9781785f8bacac416e670d20e7fe3e07d67d80bf56c"),
    ("competitive-verifier-third-party-notices.txt", "3rd-party-license.txt",
     "d4c98d6e36d0a70b1ec89304693e3314c4063341a6d988c15a7f6288205617ce"),
)
SOURCE_GROUPS = {"DataStructure": "データ構造", "Graph": "グラフ", "Math": "数学", "String": "文字列",
                 "Geometry": "幾何", "Algorithm": "アルゴリズム", "Internal": "内部部品"}
VARIANT_MANIFEST = "Variants/manifest.json"
VARIANT_GUIDE = "Document/fast_variants.md"
AUTO_GUIDES = {
    "Auto/README.md": "auto/index.html",
    **{f"Auto/{name}.md": f"auto/{name}.html" for name in (
        "synthesis", "weighted_automaton", "array_dp", "dfa", "recurrence", "sparse_interpolation",
        "monoid", "incremental", "greedy", "oracle_batch",
    )},
}
PAGE_KEYWORDS = ".competitive-verifier/page-keywords.json"
SEARCH_INDEX = "assets/library-search.json"
SEARCH_SCRIPT = "assets/library-search.mjs"
COMPILER_LABELS = {"Portable": "コンパイラ共通", "GCC": "GCC専用", "Clang": "Clang専用", "MSVC": "MSVC専用"}
PROFILE_LABELS = {False: "通常版", True: "速度優先版"}
PROFILE_NOTES = {
    False: "入力検査が既定で有効です。<code>#define SKIP_RUNTIME_CHECKS</code> で対象の検査を省けます。",
    True: "競技プログラミングの提出向けです。<code>SKIP_RUNTIME_CHECKS</code> の対象となる入力検査を生成時に省きます。"
          "一部の実装ではメモリの解放も省きます。通常版との速度差はライブラリ、入力、処理系によって変わります。",
}
CATEGORIES = {"normal": "正常系", "failure": "失敗系", "library_checker": "Library Checker公式ケース",
              "performance": "性能測定", "sanitizers": "ASan/UBSan", "coverage": "カバレッジ"}
LABELS = {"PASS": "合格", "FAIL": "失敗", "STALE": "ソース変更後は未検証", "UNAVAILABLE": "未実施",
          "NOT_APPLICABLE": "無し",
          "PARTIAL": "一部のみ", "current_ac": "現行AC", "source_changed": "現行未照合・要再提出",
          "tests_changed": "旧テストAC・要再提出",
          "unsubmitted": "未提出", "non_ac": "非AC", "local_only": "ローカル補足"}
LINK = re.compile(r'(!?\[[^\]\n]*\])\((<[^>\n]+>|(?:[^\s()]|\([^()\s]*\))+)(?:\s+"[^"]*")?\)')


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def dump(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


PRIVATE_QUALITY_FIELDS = frozenset({"command", "compile_command", "generation_command", "execution_command",
                                    "error", "error_details", "message", "stdout", "stderr"})


def public_quality_report(value):
    # 元の実行記録で照合した後、公開ページには作業環境固有の引数やログを含めない。
    if isinstance(value, dict):
        return {key: public_quality_report(item) for key, item in value.items() if key not in PRIVATE_QUALITY_FIELDS}
    if isinstance(value, list):
        return [public_quality_report(item) for item in value]
    if isinstance(value, str):
        for path in (PureWindowsPath(value), PurePosixPath(value)):
            if path.is_absolute():
                return path.name
    return value


def md(value: object) -> str:
    return update_verify_status.markdown(value).replace("{", "&#123;").replace("}", "&#125;")


def site_link(path: str) -> str:
    return "{{ '/" + quote(path, safe="/._-") + "' | relative_url }}"


def github_link(path: str, revision: str, *, directory: bool = False) -> str:
    view = "/tree/" if directory else "/blob/"
    return "https://github.com/" + REPOSITORY + view + quote(revision, safe="") + "/" + quote(path, safe="/._-")


def last_commit(root: Path, revision: str, *paths: str) -> tuple[str, str]:
    result = subprocess.check_output(["git", "log", "-1", "--format=%H %cs", revision, "--", *paths],
                                     cwd=root, text=True).strip()
    commit, _, date = result.partition(" ")
    return commit, date


def literal_liquid(text: str) -> str:
    """C++の{{...}}等を、Jekyllの式ではなく元の文字として一度だけ出力する。"""
    return re.sub(r"\{\{|\{%", lambda match: "{{ '" + match[0] + "' }}", text)


def protect_reference_literals(text: str) -> str:
    """説明中の|を表と誤認させず、演算子の見出しを組版による変換から守る。"""
    lines, output, fence = text.splitlines(keepends=True), [], None
    pipe = re.compile(r"(?<!\\)\|")
    table_separator = re.compile(r" {0,3}\|?[ \t]*:?-{3,}:?[ \t]*(?:\|[ \t]*:?-{3,}:?[ \t]*)*\|?[ \t]*")
    in_table = False
    for index, line in enumerate(lines):
        delimiter = re.match(r"^ {0,3}(`{3,}|~{3,})", line)
        if delimiter:
            token = delimiter[1]
            if fence is None:
                fence = token
            elif token[0] == fence[0] and len(token) >= len(fence):
                fence = None
            in_table = False
            output.append(line)
            continue
        if fence is not None:
            output.append(line)
            continue
        following_line = lines[index + 1].rstrip("\r\n") if index + 1 < len(lines) else ""
        if pipe.search(line) and (in_table or (pipe.search(following_line) and table_separator.fullmatch(following_line))):
            in_table = True
            output.append(line)
            continue
        in_table = False
        heading = re.fullmatch(r"(#{2,6}) ([^`\n]+)\n?", line)
        if heading and re.fullmatch(r"[A-Za-z_][A-Za-z_0-9:<>\[\]()*~^|+./ =-]*", heading[2]):
            following = next((value.strip() for value in lines[index + 1:] if value.strip()), "")
            if following == "```text":
                line = heading[1] + " `" + heading[2] + "`\n"
        cursor, parts = 0, []
        for code in re.finditer(r"(`+)(.*?)\1", line):
            parts.extend([pipe.sub(r"\\|", line[cursor:code.start()]), code[0]])
            cursor = code.end()
        parts.append(pipe.sub(r"\\|", line[cursor:]))
        output.append("".join(parts))
    return "".join(output)


def explicit_page_links(value: object, pages: set[str]) -> None:
    """CVのリンク情報だけに.htmlを付け、通常の静的サーバーでも辿れるようにする。"""
    if isinstance(value, dict):
        if "icon" in value and value.get("path") in pages:
            value["path"] += ".html"
        for item in value.values():
            explicit_page_links(item, pages)
    elif isinstance(value, list):
        for item in value:
            explicit_page_links(item, pages)


def distinguish_page_titles(files: dict) -> None:
    """共通の説明・問題名を使う別ページは、対象ファイルも名前に含める。"""
    grouped = {}
    for path, data in files.items():
        title = data["document_attributes"]["TITLE"]
        grouped.setdefault(title, []).append(path)
    for title, paths in grouped.items():
        if len(paths) > 1:
            for path in paths:
                files[path]["document_attributes"]["TITLE"] = title + "（" + path + "）"
    titles = [data["document_attributes"]["TITLE"] for data in files.values()]
    if len(set(titles)) != len(titles):
        raise ValueError("ページタイトルが重複しています。page-titles.jsonを確認してください")


def validate_site(site: Path, pages: set[str], baseurl: str,
                  expected_apis: dict[str, str] | None = None,
                  expected_downloads: dict[str, dict[str, str]] | None = None,
                  expected_version_links: dict[str, set[str]] | None = None, *,
                  expected_search: list[dict] | None = None,
                  expected_navigation: dict[str, set[str]] | None = None) -> dict:
    class Links(HTMLParser):
        def __init__(self):
            super().__init__()
            self.urls = []
            self.code_downloads = []
            self.version_links = []
            self.version_anchors = set()
            self.search_indexes = []
            self.api_blocks = []
            self.api_text = None

        def handle_starttag(self, tag, attributes):
            self.urls.extend(value for key, value in attributes if key in {"href", "src"} and value)
            attrs = dict(attributes)
            if "data-library-search" in attrs:
                self.search_indexes.append(attrs.get("data-search-index"))
            classes = (attrs.get("class") or "").split()
            if tag == "a" and "code-variant-download" in classes:
                self.code_downloads.append(attrs.get("href") if "download" in attrs else None)
            if tag == "a" and "code-version-link" in classes:
                self.version_links.append(attrs.get("href"))
            identifier = attrs.get("id") or ""
            if identifier.startswith("code-version-"):
                self.version_anchors.add(identifier)
            if tag == "pre" and "api-reference-text" in classes:
                self.api_text = ""

        def handle_data(self, data):
            if self.api_text is not None:
                self.api_text += data

        def handle_endtag(self, tag):
            if tag == "pre" and self.api_text is not None:
                self.api_blocks.append(self.api_text)
                self.api_text = None

    missing = [path + ".html" for path in sorted(pages) if not (site / (path + ".html")).is_file()]
    missing += [path for path in ("index.html", "quality.html") if not (site / path).is_file()]
    broken, api_mismatches, download_link_mismatches, count = [], [], [], 0
    downloads = expected_downloads or {}
    versions = expected_version_links or {}
    navigation = expected_navigation or {}
    search_pages = {"index", *downloads.keys()} if expected_search is not None else set()
    search_mismatches = []
    missing_navigation = []
    version_link_mismatches, version_anchors = [], {}
    for path in site.rglob("*.html"):
        count += 1
        links = Links()
        links.feed(path.read_text(encoding="utf-8"))
        source = path.relative_to(site).as_posix().removesuffix(".html")
        if source in navigation:
            actual = {unquote(parts.path) for url in links.urls
                      if not (parts := urlsplit(url)).scheme and not parts.netloc}
            missing_navigation.extend({"page": source, "url": baseurl + "/" + target}
                                      for target in sorted(navigation[source])
                                      if baseurl + "/" + target not in actual)
        if source in search_pages and (links.search_indexes != [f"{baseurl}/{SEARCH_INDEX}"]
                                       or f"{baseurl}/{SEARCH_SCRIPT}" not in links.urls):
            search_mismatches.append(source)
        if expected_apis is not None and source in expected_apis:
            if links.api_blocks != [expected_apis[source]]:
                api_mismatches.append(source)
        if source in downloads:
            expected = {baseurl + "/" + name for name in downloads[source]}
            # relative_urlが括弧を復号した場合も同じパスとして扱う。
            actual = {unquote(link) if link is not None else None for link in links.code_downloads}
            if actual != expected or len(links.code_downloads) != len(expected):
                download_link_mismatches.append(source)
        if source in versions:
            expected = {baseurl + "/" + name for name in versions[source]}
            actual = {unquote(link) if link is not None else None for link in links.version_links}
            direct_docs = ({unquote(urlsplit(url).path) for url in links.urls}
                           & {f"{baseurl}/{name}.html" for name in expected_apis or ()}) if source == "index" else set()
            if actual != expected or len(links.version_links) != len(expected) or direct_docs:
                version_link_mismatches.append(source)
        if links.version_anchors:
            version_anchors[source] = links.version_anchors
        for url in links.urls:
            parts = urlsplit(url)
            if parts.scheme or parts.netloc or not parts.path:
                continue
            target = unquote(parts.path)
            if baseurl and (target == baseurl or target.startswith(baseurl + "/")):
                target = target[len(baseurl):] or "/"
            resolved = site / target.lstrip("/") if target.startswith("/") else path.parent / target
            if resolved.is_dir():
                resolved /= "index.html"
            if not resolved.resolve().is_relative_to(site.resolve()) or not resolved.is_file():
                broken.append({"page": path.relative_to(site).as_posix(), "url": url})
    assets = {name: digest for per_page in downloads.values() for name, digest in per_page.items()}
    download_mismatches = [name for name, digest in assets.items()
                           if not (site / name).is_file() or sha(site / name) != digest]
    missing_version_anchors = sorted({link for links in versions.values() for link in links
                                      if (parts := urlsplit(link)).fragment and parts.fragment
                                      not in version_anchors.get(parts.path.removesuffix(".html"), ())})
    if expected_search is not None:
        index_path = site / SEARCH_INDEX
        if not index_path.is_file() or json.loads(index_path.read_text(encoding="utf-8")) != expected_search:
            search_mismatches.append(SEARCH_INDEX)
        search_mismatches.extend(entry["path"] for entry in expected_search if not (site / unquote(entry["path"])).is_file())
    return {"html_pages": count, "missing_pages": missing, "broken_local_links": broken,
            "api_mismatches": api_mismatches, "api_pages_checked": len(expected_apis or {}),
            "download_mismatches": download_mismatches, "download_link_mismatches": download_link_mismatches,
            "downloads_checked": len(assets), "version_link_mismatches": version_link_mismatches,
            "missing_version_anchors": missing_version_anchors, "search_mismatches": search_mismatches,
            "missing_navigation_links": missing_navigation,
            "passed": not (missing or broken or api_mismatches or download_mismatches or download_link_mismatches
                           or version_link_mismatches or missing_version_anchors or search_mismatches
                           or missing_navigation)}


def source_paths(root: Path) -> list[str]:
    result = []
    for folder in SOURCE_GROUPS:
        for path in (root / folder).rglob("*.cpp"):
            if "components" not in path.relative_to(root).parts:
                if path.is_symlink() or not path.resolve().is_relative_to(root.resolve()):
                    raise ValueError("ライブラリのsymlinkは対象にできません: " + str(path))
                result.append(path.relative_to(root).as_posix())
    return sorted(result)


def read_page_keywords(root: Path) -> bytes:
    path = root / PAGE_KEYWORDS
    if path.is_symlink() or not path.is_file():
        raise ValueError(f"検索キーワードを登録してください（{PAGE_KEYWORDS}）")
    return path.read_bytes()


def page_keywords(root: Path, sources: list[str], *, contents: bytes | None = None) -> dict[str, list[str]]:
    def unique_paths(pairs):
        keywords = dict(pairs)
        if len(keywords) != len(pairs):
            raise ValueError(f"{PAGE_KEYWORDS} に同じファイルが複数あります")
        return keywords

    if contents is None:
        contents = read_page_keywords(root)
    value = json.loads(contents.decode("utf-8"), object_pairs_hook=unique_paths)
    if not isinstance(value, dict):
        raise ValueError(f"{PAGE_KEYWORDS} は原本パスからキーワード一覧への対応を指定してください")
    missing, extra = sorted(set(sources) - value.keys()), sorted(value.keys() - set(sources))
    if missing or extra:
        reasons = []
        if missing:
            reasons.append("未登録 " + ", ".join(missing))
        if extra:
            reasons.append("対象外 " + ", ".join(extra))
        raise ValueError(f"{PAGE_KEYWORDS} の原本が一致しません（{' / '.join(reasons)}）")
    for source, keywords in value.items():
        if (not isinstance(keywords, list) or not keywords
                or any(not isinstance(term, str) or not term or term.strip() != term
                       or not term.isprintable() or not any(char.isalnum() for char in term) for term in keywords)):
            raise ValueError(f"検索キーワードは空でない文字列の一覧を指定してください（{source}）")
        normalized = {" ".join(unicodedata.normalize("NFKC", term).casefold().split()) for term in keywords}
        if len(normalized) != len(keywords):
            raise ValueError(f"検索キーワードが重複しています（{source}）")
    return value


def search_index(titles: dict[str, str], keywords: dict[str, list[str]]) -> list[dict]:
    return [{"source": source, "title": titles[source], "group": SOURCE_GROUPS[source.split("/", 1)[0]],
             "path": quote(source + ".html", safe="/._-"), "keywords": keywords[source]}
            for source in sorted(keywords)]


def variant_entries(manifest: bytes, sources: list[str]) -> dict[str, dict[tuple[str, bool], dict]]:
    value = json.loads(manifest)
    if (not isinstance(value, dict) or type(value.get("format")) is not int or value["format"] != 1
            or value.get("generated_by") != "Scripts/generate_variants.py" or not isinstance(value.get("entries"), list)):
        raise ValueError("コンパイラ別版のmanifest形式が不正です")
    by_source: dict[str, dict[tuple[str, bool], dict]] = {source: {} for source in sources}
    for entry in value["entries"]:
        if not isinstance(entry, dict) or not isinstance(entry.get("source"), str):
            raise ValueError("コンパイラ別版のmanifest項目が不正です")
        source = entry["source"]
        if source not in by_source:
            continue
        compiler, fast = entry.get("compiler"), entry.get("fast")
        if not isinstance(compiler, str) or compiler not in COMPILER_LABELS or type(fast) is not bool:
            raise ValueError("コンパイラ別版の種別が不正です: " + source)
        folder = "Fast" if fast else "Variants"
        origins = {source, "Fast/Source/" + source} if fast else {source}
        if (entry.get("path") != f"{folder}/{compiler}/{source}"
                or not isinstance(entry.get("origin"), str) or entry["origin"] not in origins
                or any(not isinstance(entry.get(key), str) or not re.fullmatch(r"[0-9a-f]{64}", entry[key])
                       for key in ("sha256", "source_sha256"))):
            raise ValueError("コンパイラ別版のパスまたはSHA-256が不正です: " + source)
        if (compiler, fast) in by_source[source]:
            raise ValueError("コンパイラ別版が重複しています: " + entry["path"])
        by_source[source][compiler, fast] = entry
    expected = {(compiler, fast) for compiler in COMPILER_LABELS for fast in (False, True)}
    for source, entries in by_source.items():
        if entries.keys() != expected:
            raise ValueError("安全版・速度優先版の全4構成を生成してください: " + source)
    return by_source


def write_architecture_downloads(root: Path, jekyll: Path, variants: dict[str, dict[tuple[str, bool], dict]]) -> dict:
    """対象外のSIMDを除いたコードを生成し、同一のファイルは共有する。"""
    by_source: dict[str, dict[tuple[str, str, bool], dict]] = {}
    for source, entries in variants.items():
        downloads: dict[tuple[str, str, bool], dict] = {}
        for (compiler, fast), entry in entries.items():
            original = (root / entry["path"]).read_bytes()
            if hashlib.sha256(original).hexdigest() != entry["sha256"]:
                raise ValueError("読込中にコンパイラ別版が変更されました: " + entry["path"])
            code = original.decode("utf-8")
            architectures_by_code: dict[bytes, list[str]] = {}
            for cpu in ARCHITECTURE_LABELS:
                data = architecture_source(code, cpu).encode("utf-8")
                architectures_by_code.setdefault(data, []).append(cpu)
            for data, cpus in architectures_by_code.items():
                # 既存のダウンロードURLは汎用版を指す。
                prefix = "" if "other" in cpus else "_".join(cpus) + "/"
                path = prefix + entry["path"]
                asset = "assets/code/" + path
                target = jekyll / asset
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(data)
                digest = hashlib.sha256(data).hexdigest()
                for cpu in cpus:
                    downloads[cpu, compiler, fast] = {"asset": asset, "sha256": digest}
        by_source[source] = downloads
    return by_source


def version_key(architecture: str, compiler: str, fast: bool) -> str:
    prefix = "" if architecture == "other" else architecture + "-"
    return prefix + ("fast-" if fast else "safe-") + compiler.lower()


def version_profile_note(fast: bool) -> str:
    note = PROFILE_NOTES[fast]
    if fast:
        note += f' <a href="{site_link("fast-guide.html")}">残る検査とメモリ管理</a>'
    return note


def version_context() -> str:
    lines = ['<div class="code-version-context">']
    for architecture, cpu_label in ARCHITECTURE_LABELS.items():
        for fast, profile in PROFILE_LABELS.items():
            for compiler, label in COMPILER_LABELS.items():
                key = version_key(architecture, compiler, fast)
                url = site_link(f"versions/{key}.html")
                lines.append(f'<p class="code-version-selected" id="code-version-{key}">'
                             f'{cpu_label}・{profile}・{label} · <a href="{url}">この版の一覧へ</a></p>')
    lines.append('</div>')
    return "\n".join(lines) + "\n\n"


def version_picker() -> str:
    lines = ['<section class="code-version-selection" aria-labelledby="choose-code-version">',
             '<h2 id="choose-code-version">CPUに合うコードを選ぶ</h2>',
             '<p>x86-64版とARM64版にはSIMD経路と標準C++経路を収めます。RISC-Vなどでは「その他（標準C++）」を選んでください。</p>',
             '<div class="code-version-picker">']
    for architecture, cpu_label in ARCHITECTURE_LABELS.items():
        heading = f"architecture-{architecture}"
        lines += [f'<section aria-labelledby="{heading}">', f'<h3 id="{heading}">{cpu_label}</h3>']
        for fast, profile in PROFILE_LABELS.items():
            lines += [f"<h4>{profile}</h4>", '<ul>']
            for compiler, label in COMPILER_LABELS.items():
                url = site_link(f"versions/{version_key(architecture, compiler, fast)}.html")
                lines.append(f'<li><a class="code-version-link" href="{url}">{label}</a></li>')
            lines.append('</ul>')
        lines.append('</section>')
    return "\n".join([*lines, '</div>', '</section>']) + "\n"


def write_version_lists(jekyll: Path, variants: dict[str, dict[tuple[str, str, bool], dict]],
                        titles: dict[str, str], verification: dict[str, str]) -> tuple[dict[str, dict[str, str]], dict[str, set[str]]]:
    """版ごとの一覧と、生成後に照合するナビゲーション・配布コードへのリンク。"""
    (jekyll / "_includes/code-version-picker.html").write_text(version_picker(), encoding="utf-8")
    (jekyll / "versions").mkdir()
    downloads = {}
    links: dict[str, set[str]] = {"index": set()}
    editions = ((cpu, cpu_label, fast, profile, compiler, label)
                for cpu, cpu_label in ARCHITECTURE_LABELS.items() for fast, profile in PROFILE_LABELS.items()
                for compiler, label in COMPILER_LABELS.items())
    for cpu, cpu_label, fast, profile, compiler, label in editions:
        key = version_key(cpu, compiler, fast)
        page = f"versions/{key}"
        links["index"].add(page + ".html")
        links[page], downloads[page] = set(), {}
        title = f"{cpu_label}・{profile}・{label}のライブラリ一覧"
        lines = ["---", "layout: default", f"permalink: /{page}.html", f"title: {title}", "---", "",
                 f'<nav><a href="{site_link("")}">版を選び直す</a> · '
                 f'<a href="{site_link(AUTO_GUIDES["Auto/README.md"])}">Auto の使い方</a> · '
                 f'<a href="{site_link("quality.html")}">テスト・性能</a> · '
                 f'<a href="{site_link("licenses/index.html")}">ライセンス</a></nav>',
                 f'<h1>{title}</h1>', f'<p>{version_profile_note(fast)}</p>',
                 '<p><span class="verify-check" aria-hidden="true">✓</span> 通常版の現行ACまたはローカルVerifyの通過を示します。</p>',
                 '{% include library-search.html %}', '<div data-library-catalog>']
        for folder, group in SOURCE_GROUPS.items():
            sources = [source for source in variants if source.startswith(folder + "/")]
            if not sources:
                continue
            lines += [f'<h2>{group}</h2>', '<ul class="code-version-list">']
            for source in sources:
                entry = variants[source][cpu, compiler, fast]
                asset = entry["asset"]
                downloads[page][asset] = entry["sha256"]
                fragment = f"code-version-{key}"
                links[page].add(source + ".html#" + fragment)
                api_url = site_link(source + ".html") + "#" + fragment
                name = html.escape(titles[source]).replace("{", "&#123;").replace("}", "&#125;")
                filename = html.escape(source.removeprefix(folder + "/")).replace("{", "&#123;").replace("}", "&#125;")
                label = verification.get(source)
                check = (f'<span class="verify-check" role="img" aria-label="{html.escape(label)}" '
                         f'title="{html.escape(label)}">✓</span> ' if label else "")
                item_source = html.escape(source).replace("{", "&#123;").replace("}", "&#125;")
                lines.append(f'<li data-library-source="{item_source}"><div>{check}<a class="code-version-link" href="{api_url}">{name}</a> '
                             f'<small>{filename}</small></div>'
                             f'<a class="code-variant-download" href="{site_link(asset)}" download '
                             f'aria-label="{name}のC++コードを取得">.cppを取得</a></li>')
            lines.append('</ul>')
        lines.append('</div>')
        (jekyll / (page + ".md")).write_text("\n".join(lines) + "\n", encoding="utf-8")
    return downloads, links


def document_path(root: Path, source: str) -> str | None:
    text = (root / source).read_text(encoding="utf-8")
    match = re.search(r"Document/([A-Za-z0-9_./-]+\.md)", text[:12000])
    if match:
        path = "Document/" + match[1]
        resolved = (root / path).resolve()
        if (resolved.is_relative_to(root.resolve()) and resolved.is_relative_to((root / "Document").resolve())
                and resolved.is_file() and not (root / path).is_symlink()):
            return path
    return None


def scoped_document_path(root: Path, source: str, overrides: dict[str, str]) -> str | None:
    if source not in overrides:
        return document_path(root, source)
    name = overrides[source]
    if not isinstance(name, str):
        raise ValueError("ページの説明文書はDocument内のパスを指定してください")
    path = root / name
    if (not name.startswith("Document/") or not name.endswith(".md") or path.is_symlink()
            or not path.resolve().is_relative_to(root.resolve())
            or not path.resolve().is_relative_to((root / "Document").resolve()) or not path.is_file()):
        raise ValueError("ページの説明文書が見つからないか、Document外を指しています: " + name)
    return name


def source_api_text(text: str) -> str:
    """先頭に集約されたAPIコメントだけを取得し、実装や書き換え用印は混ぜない。"""
    header = re.split(r"(?m)^#include\b", text, maxsplit=1)[0]
    marker = re.search(r"(?m)^// API一覧[^\n]*\n", header)
    if not marker:
        raise ValueError("ソース先頭にAPI一覧がありません")
    lines = []
    for line in header[marker.end():].splitlines():
        if line.startswith("// SIRKIT_NAMESPACE"):
            break
        if line.startswith("//"):
            lines.append(line[2:].removeprefix(" "))
        elif line.strip():
            break
        else:
            lines.append("")
    result = "\n".join(lines).strip()
    if not result:
        raise ValueError("ソース先頭のAPI一覧が空です")
    return result


def api_reference(text: str) -> str:
    # Liquidより前にエスケープし、テンプレート型・波括弧・式を元の文字として表示する。
    escaped = html.escape(text).replace("{", "&#123;").replace("}", "&#125;")
    return ('\n<details class="api-reference"><summary>ソースのAPI注記</summary>\n'
            '<pre class="api-reference-text">' + escaped + '</pre>\n</details>\n')


def api_page_targets(documents: dict[str, str | None]) -> dict[str, str]:
    """複数のソースで共有する文書は、特定の実装のページへ誘導しない。"""
    counts = Counter(documents.values())
    return {path: source for source, path in documents.items()
            if path and counts[path] == 1 and not path.startswith("Document/algorithms/")}


def rewrite_links(text: str, document: str, root: Path, sources: set[str], revision: str,
                  api_targets: dict[str, str] | None = None) -> str:
    def replace(line, match):
        label = line[match.start(1):match.end(1)]
        destination = line[match.start(2):match.end(2)]
        destination = destination.removeprefix("<").removesuffix(">")
        if destination.startswith(("#", "https://", "http://", "mailto:", "{{")):
            return line[match.start():match.end()]
        parts = urlsplit(destination)
        target = (root / document).parent / unquote(parts.path)
        resolved = target.resolve()
        if not resolved.is_relative_to(root.resolve()):
            return label + "(" + github_link(document, revision) + ")"
        relative = resolved.relative_to(root.resolve()).as_posix()
        if relative in AUTO_GUIDES:
            url = site_link(AUTO_GUIDES[relative])
        elif relative in sources:
            url = site_link(relative + ".html")
        elif api_targets and relative in api_targets and not parts.fragment and not parts.query:
            # 見出しのIDはGitHubと生成先で異なるため、節を指定したリンクは元の文書に残す。
            url = site_link(api_targets[relative] + ".html")
        else:
            url = github_link(relative, revision, directory=resolved.is_dir())
        if parts.fragment:
            url += "#" + quote(parts.fragment, safe="-_")
        return label + "(" + url + ")"
    lines, fence = [], None
    for line in text.splitlines(keepends=True):
        delimiter = re.match(r"^ {0,3}(`{3,}|~{3,})", line)
        if delimiter:
            value = delimiter[1]
            if fence is None:
                fence = value
            elif value[0] == fence[0] and len(value) >= len(fence):
                fence = None
            lines.append(line)
        elif fence is not None:
            lines.append(line)
        else:
            # リンクの位置だけを求める。ラベル内の `a[i]` も、コード内の [i](x) もそのまま残す。
            masked = re.sub(r"(?<!`)(`+)(?!`).*?(?<!`)\1(?!`)", lambda m: " " * len(m[0]), line)
            cursor, parts = 0, []
            for match in LINK.finditer(masked):
                parts += [line[cursor:match.start()], replace(line, match)]
                cursor = match.end()
            parts.append(line[cursor:])
            lines.append("".join(parts))
    return "".join(lines)


def current_ac(entry: dict) -> bool:
    return (entry["status"] == "current_ac"
            and entry.get("submission_policy", {}).get("kind") not in {"documentation_only", "reference"})


def library_verification_label(entries: list[dict], library: dict | None) -> str:
    if any(current_ac(entry) for entry in entries):
        return "現行ACあり"
    normal = (library or {}).get("categories", {}).get("normal", {})
    if normal.get("status") == "PASS" and any(
        row["status"] == "PASS" and row.get("tested_source_sha256") for row in normal.get("evidence", ())
    ):
        return "通常版のローカルVerify通過"
    return ""


def online_table(entries: list[dict], verify_pages: set[str] | None = None) -> str:
    lines = ["### Verifyプログラム", "", "通常版の検証結果です。", "",
             "| 問題 | プログラム | 現行ソースの状態 | 提出結果 |", "| --- | --- | --- | --- |"]
    if not entries:
        return "### Verifyプログラム\n\n対応するVerifyは未登録です。\n"
    for entry in entries:
        problem = md(entry["title"])
        if entry.get("problem_url"):
            problem = "[" + problem + "](" + update_verify_status.safe_url(entry["problem_url"]) + ")"
        submission = entry.get("submission", "")
        program = ("[" + md(Path(submission).name) + "](" + site_link(submission + ".html") + ")"
                   if verify_pages is not None and submission in verify_pages else "—")
        record = entry.get("judgement", {})
        result = "—"
        if record.get("url"):
            result = "[" + md(record.get("status", "記録")) + "](" + update_verify_status.safe_url(record["url"]) + ")"
        policy = entry.get("submission_policy", {}).get("kind")
        condition = ("説明変更のみ・再提出不要" if policy == "documentation_only" else
                     "参考検証・移行先あり" if policy == "reference" else LABELS[entry["status"]])
        if current_ac(entry):
            condition = "✓ " + condition
        lines.append("| " + " | ".join((problem, program, condition, result)) + " |")
    lines += ["", "✓ " + update_verify_status.CURRENT_AC_NOTE]
    return "\n".join(lines) + "\n"


def performance_table(evidence: list[dict]) -> str:
    rows = [item for item in evidence if "median_ns" in item]
    if not rows:
        return ""
    def safe(value):
        return ci_quality_report.inline(value).replace("{", "&#123;").replace("}", "&#125;")
    lines = ["起動と入出力を含むVerify全体はCPU時間、本体だけの測定は経過時間で判定します。"]
    lines += ci_quality_report.worst_case_table([("", item) for item in rows], include_library=False)
    lines += ["", "| 測定範囲 | ケース | 規模 | 現行 wall ms | 現行 CPU ms | 比較元 ms | 現行/比較元 | 上限 ms | 判定 | 状態 |",
             "| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | --- | --- |"]
    for item in rows:
        workload = item.get("workload", {})
        scale = workload.get("dimensions") or workload.get("input_header") or str(item["size"]) + (" bytes" if item.get("size_unit") == "input_bytes" else "要素")
        scope = item["scope"] + ("・縮小確認のみ" if item.get("size_profile") == "quick_smoke" or item.get("scale_scope") == "smoke_only" else "")
        if item.get("baseline_driver", {}).get("same_as_current") is False:
            scope += "・比較元は旧driver"
        cells = [safe(scope), safe(item["pattern"]), safe(scale),
                 *ci_quality_report.performance_timing_cells(item), LABELS[item["status"]]]
        lines.append("| " + " | ".join(cells) + " |")
    environments = set()
    for item in rows:
        compiler = item.get("compiler", {})
        environment = (compiler.get("version", "記録なし") if isinstance(compiler, dict) else compiler,
                       " ".join(item.get("flags", [])), item.get("cpu_model") or "記録なし",
                       item.get("repetitions"), item.get("warmups"), item.get("base_revision"))
        if environment not in environments:
            environments.add(environment)
            baseline = " 比較元 " + safe(environment[5]) + "。" if environment[5] else ""
            lines += ["", "測定環境は " + safe(environment[0]) + " / " + safe(environment[1]) + " / " + safe(environment[2])
                      + f"。測定{environment[3]}回、ウォームアップ{environment[4]}回。" + baseline]
    return "\n".join(lines) + "\n"


def quality_table(library: dict | None) -> str:
    categories = (library or {}).get("categories", {})
    lines = ["### ローカル・CI検査", "", "| 検査 | 状態 |", "| --- | --- |"]
    for key, label in CATEGORIES.items():
        status = categories.get(key, {}).get("status", "UNAVAILABLE")
        fallback = "未測定" if key in {"failure", "library_checker"} else "未実施"
        text = fallback if status == "UNAVAILABLE" else LABELS.get(status, fallback)
        lines.append("| " + label + " | " + text + " |")
    lines += ["", "到達不能と証明した箇所を除き、通常版本体のカバレッジは行・直接分岐とも100%が合格条件です。未計測の場合も不合格です。"]
    coverage = categories.get("coverage", {}).get("evidence", [])
    shown = set()
    for row in coverage:
        metrics = row.get("metrics")
        if metrics and row.get("report") not in shown:
            shown.add(row.get("report"))
            parts = []
            for key, label in (("lines", "行"), ("branches", "分岐")):
                metric = metrics[key]
                percent = ci_quality_report.coverage_percent(metric) + ("%" if metric["count"] else "")
                parts.append(f"{label} {metric['covered']}/{metric['count']}（{percent}）")
            lines += ["", " · ".join(parts)]
    lines += ["", "[実行条件・件数・測定結果](" + site_link("quality.html") + ") · "
              "[結果JSON](" + site_link("assets/quality.json") + ")"]
    for key in ("failure", "performance", "library_checker", "coverage"):
        evidence = categories.get(key, {}).get("evidence", [])
        if not evidence:
            continue
        lines += ["", '<details markdown="1"><summary>' + CATEGORIES[key] + "の詳細</summary>", ""]
        if key == "performance":
            lines += [performance_table(evidence), "<details><summary>測定の生データ</summary>", ""]
        for item in evidence:
            # 表示内容もJSON由来。生のHTML・コマンドを解釈しない。
            encoded = html.escape(json.dumps(item, ensure_ascii=False, indent=2))
            encoded = encoded.replace("{", "&#123;").replace("}", "&#125;")
            lines += ["<pre><code class=\"language-json\">" + encoded + "</code></pre>", ""]
        if key == "performance":
            lines += ["</details>"]
        lines += ["</details>"]
    return "\n".join(lines) + "\n"


@contextmanager
def isolated_index(root: Path, paths: list[str]):
    """通常index・object DBを変更せず、新規ソースと生成Markdownも収集する。"""
    with tempfile.TemporaryDirectory(prefix="sirkit-pages-index-") as directory:
        temporary = Path(directory)
        objects = temporary / "objects"
        objects.mkdir()
        original = subprocess.check_output(["git", "rev-parse", "--git-path", "objects"], cwd=root, text=True).strip()
        environment = dict(os.environ)
        environment.update(GIT_INDEX_FILE=str(temporary / "index"), GIT_OBJECT_DIRECTORY=str(objects),
                           GIT_ALTERNATE_OBJECT_DIRECTORIES=str((root / original).resolve()))
        subprocess.run(["git", "read-tree", "--empty"], cwd=root, env=environment, check=True)
        names = temporary / "paths"
        names.write_bytes(b"".join(path.encode("utf-8") + b"\0" for path in paths))
        subprocess.run(["git", "-c", "core.hooksPath=/dev/null", "add", "-f", "--pathspec-from-file=" + str(names),
                        "--pathspec-file-nul"], cwd=root, env=environment, check=True)
        yield environment


def write_auto_guides(root: Path, jekyll: Path, sources: set[str], revision: str) -> None:
    for document, permalink in AUTO_GUIDES.items():
        text = (root / document).read_text(encoding="utf-8")
        title = text.splitlines()[0].removeprefix("# ")
        content = rewrite_links(literal_liquid(protect_reference_literals(text)), document, root, sources, revision)
        page = jekyll / Path(permalink).with_suffix(".md")
        page.parent.mkdir(parents=True, exist_ok=True)
        navigation = "[ライブラリページ](" + site_link("") + ")"
        if document != "Auto/README.md":
            navigation += " · [Auto の使い方](" + site_link(AUTO_GUIDES["Auto/README.md"]) + ")"
        page.write_text(
            "---\nlayout: default\npermalink: /" + permalink
            + "\ntitle: " + json.dumps(title, ensure_ascii=False) + "\n---\n\n"
            + navigation + "\n\n" + content, encoding="utf-8")


def upstream_license_sources() -> dict:
    return {"version": VERIFIER_VERSION, "revision": VERIFIER_REVISION, "files": [
        {"filename": name, "url": "https://raw.githubusercontent.com/competitive-verifier/"
         "competitive-verifier/" + VERIFIER_REVISION + "/" + path, "sha256": digest}
        for name, path, digest in VERIFIER_LICENSES]}


def fetch_upstream_licenses() -> dict[str, bytes]:
    result = {}
    for entry in upstream_license_sources()["files"]:
        with urlopen(entry["url"], timeout=30) as response:
            data = response.read(1024 * 1024 + 1)
        if hashlib.sha256(data).hexdigest() != entry["sha256"]:
            raise ValueError("固定版ライセンスのSHA-256が一致しません: " + entry["filename"])
        result[entry["filename"]] = data
    return result


def prepare_output(root: Path, output: Path) -> None:
    output = output.resolve()
    if output == root or root.is_relative_to(output):
        raise ValueError("出力先にリポジトリやその親は指定できません")
    if output.is_relative_to(root) and not output.is_relative_to(root / ".competitive-verifier/build"):
        raise ValueError("リポジトリ内の出力先は.competitive-verifier/build以下にしてください")
    marker = output / ".sirkit-pages-output"
    if output.exists() and any(output.iterdir()) and not marker.is_file():
        raise ValueError("既存データのある出力先は使えません: " + str(output))
    output.mkdir(parents=True, exist_ok=True)
    marker.write_text("sirkit library pages\n")
    for name in ("jekyll", "site", "reports", "docs"):
        path = output / name
        if path.is_symlink():
            raise ValueError("出力先のsymlinkは使用できません")
        if path.exists():
            shutil.rmtree(path)


def build(root: Path, output: Path, reports: list[Path], *, production: bool = False,
          baseurl: str = "/sirkit-cpp-library", render: bool = False) -> dict:
    root, output = root.resolve(), output.resolve()
    if not re.fullmatch(r"(?:/[A-Za-z0-9_.-]+)*", baseurl):
        raise ValueError("baseurlは空文字か安全なパスを指定してください")
    try:
        version = importlib.metadata.version("competitive-verifier")
    except importlib.metadata.PackageNotFoundError as error:
        raise ValueError(".competitive-verifier/requirements.txtをインストールしてください") from error
    if version != VERIFIER_VERSION:
        raise ValueError("competitive-verifierは固定版" + VERIFIER_VERSION + "を使用してください: " + version)
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()
    dirty = bool(subprocess.check_output(["git", "status", "--porcelain", "--untracked-files=normal"], cwd=root))
    if production and dirty:
        raise ValueError("公開版は未コミットの変更を含まないcheckoutで生成してください")
    sources = source_paths(root)
    source_set = set(sources)
    keyword_contents = read_page_keywords(root)
    keywords = page_keywords(root, sources, contents=keyword_contents)
    # 通信失敗・内容不一致のときは既存のプレビューも上書きしない。
    license_files = fetch_upstream_licenses()
    manifest_path = root / VARIANT_MANIFEST
    if manifest_path.resolve() != manifest_path:
        raise ValueError("コンパイラ別版のmanifestにsymlinkは使用できません")
    manifest = manifest_path.read_bytes()
    variants = variant_entries(manifest, sources)
    variant_hashes = {entry["path"]: entry["sha256"] for entries in variants.values() for entry in entries.values()}
    titles_path = root / ".competitive-verifier/page-titles.json"
    title_overrides = json.loads(titles_path.read_text(encoding="utf-8"))
    if (not isinstance(title_overrides, dict) or set(title_overrides) - source_set
            or any(not isinstance(title, str) or not title.strip() for title in title_overrides.values())):
        raise ValueError("page-titles.jsonは存在する通常版ファイルと空でないタイトルを指定してください")
    documents_path = root / ".competitive-verifier/page-documents.json"
    document_overrides = json.loads(documents_path.read_text(encoding="utf-8"))
    if not isinstance(document_overrides, dict) or set(document_overrides) - source_set:
        raise ValueError("page-documents.jsonは存在する通常版ファイルを指定してください")
    watched_paths = set(sources)
    watched_paths.add(titles_path.relative_to(root).as_posix())
    watched_paths.add(documents_path.relative_to(root).as_posix())
    watched_paths.add(PAGE_KEYWORDS)
    variant_inputs = variant_hashes.keys() | {entry["origin"] for entries in variants.values() for entry in entries.values()}
    for name in variant_inputs:
        path = root / name
        if path.resolve() != path or not path.is_file():
            raise ValueError("コンパイラ別版の入力が見つからないか、symlinkです: " + name)
    watched_paths.update(variant_inputs)
    for pattern in ("Document/**/*.md", *AUTO_GUIDES, "Verify/current/drivers/*", "Verify/current/common/*",
                    "Verify/current/groups/*.json", "Verify/current/submissions/*.cpp"):
        for path in root.glob(pattern):
            if path.is_symlink() or not path.resolve().is_relative_to(root):
                raise ValueError("ページの入力にsymlinkは使用できません: " + str(path))
            if path.is_file():
                watched_paths.add(path.relative_to(root).as_posix())
    watched_paths.update(["Verify/current/manifest.json", "Verify/current/judgements.json"])
    watched = {name: sha(root / name) for name in sorted(watched_paths)}
    watched[VARIANT_MANIFEST] = hashlib.sha256(manifest).hexdigest()
    watched[PAGE_KEYWORDS] = hashlib.sha256(keyword_contents).hexdigest()
    for entries in variants.values():
        for entry in entries.values():
            if watched[entry["path"]] != entry["sha256"] or watched[entry["origin"]] != entry["source_sha256"]:
                raise ValueError("コンパイラ別版が同期していません: " + entry["path"])
    prepare_output(root, output)
    status = update_verify_status.build_status(root)
    quality = public_quality_report(ci_quality_report.aggregate(root, reports))
    for entry in status["entries"]:
        for name, recorded in entry["source_hashes"].items():
            if recorded != watched.get(name):
                raise ValueError("判定集計中にソースが変更されました: " + name)
    for library in quality["libraries"]:
        if library["path"] in watched and library["source_sha256"] != watched[library["path"]]:
            raise ValueError("テスト集計中にソースが変更されました: " + library["path"])
    dump(output / "reports/quality.json", quality)
    (output / "reports/quality.md").write_text(ci_quality_report.markdown(quality), encoding="utf-8")
    dump(output / "reports/online-status.json", status)
    by_library = {item["path"]: item for item in quality["libraries"]}
    verify_pages = {entry["submission"] for entry in status["entries"] if (root / entry["submission"]).is_file()}
    snapshot = {"format": 1, "revision": revision, "dirty": dirty, "production": production,
                "source_hashes": {path: watched[path] for path in sources},
                "variant_source_hashes": variant_hashes, "variant_manifest_sha256": watched[VARIANT_MANIFEST],
                "online_status": "computed_from_current_submission_sha256", "competitive_verifier": version}
    generated = root / ".competitive-verifier/generated"
    generated.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="pages-", dir=generated) as folder:
        wrappers = Path(folder)
        files, results, paths, page_content, page_apis = {}, {}, [], {}, {}
        verification: dict[str, str] = {}
        documents = {source: scoped_document_path(root, source, document_overrides) for source in sources}
        api_targets = api_page_targets(documents)
        for source in sources:
            source_text = (root / source).read_text(encoding="utf-8")
            api = source_api_text(source_text)
            page_apis[source] = api
            document = documents[source]
            content = (root / document).read_text(encoding="utf-8") if document else ""
            title = content.splitlines()[0].removeprefix("# ") if content.startswith("# ") else Path(source).stem
            title = title_overrides.get(source, title)
            if content.startswith("# "):
                content = "\n".join(content.splitlines()[1:]).lstrip()
            if document:
                content = protect_reference_literals(content)
                content = literal_liquid(content)
                content = rewrite_links(content, document, root, source_set, revision, api_targets)
            related = [entry for entry in status["entries"] if source in entry["libraries"]]
            body = version_context() + (content or "ソース先頭のAPI一覧を参照してください。\n")
            body += api_reference(api)
            body += ('\n<details class="verification-details" markdown="1"><summary id="verification-results">Verifyプログラムと検証結果</summary>\n\n'
                     + online_table(related, verify_pages) + "\n" + quality_table(by_library.get(source)) + '\n</details>\n')
            page_content[source] = {"document": document, "source_sha256": watched[source],
                                    "api_sha256": hashlib.sha256(api.encode("utf-8")).hexdigest()}
            path = wrappers / (source + ".md")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("---\ndocumentation_of: " + json.dumps("//" + source) + "\n---\n\n" + body, encoding="utf-8")
            attrs = {"TITLE": title, "SIRKIT_SOURCE_SHA256": sha(root / source)}
            commit, date = last_commit(root, revision, source)
            if commit:
                attrs.update(SIRKIT_LAST_COMMIT=commit, SIRKIT_LAST_COMMIT_DATE=date)
            label = library_verification_label(related, by_library.get(source))
            if label:
                verification[source] = label
                attrs["SIRKIT_VERIFY_LABEL"] = label
            if document:
                attrs["SIRKIT_DOCUMENT"] = document
            files[source] = {"document_attributes": attrs}
            paths += [source, path.relative_to(root).as_posix()]
        for entry in status["entries"]:
            path = entry["submission"]
            if path not in verify_pages:
                continue
            files[path] = {"dependencies": [name for name in entry["libraries"] if name in source_set],
                           "verification": {"type": "const", "status": "skipped"},
                           "document_attributes": {"TITLE": entry["title"], "DISPLAY": "no-index"}}
            results[path] = {"verifications": []}
            paths.append(path)
        distinguish_page_titles(files)
        titles = {path: data["document_attributes"]["TITLE"] for path, data in files.items()}
        dump(output / "reports/page-titles.json", titles)
        dump(output / "reports/page-content.json", page_content)
        dump(output / "verification-input.json", {"files": files})
        # CV自身の検証を実行したことにはしない。実証された結果は本文の別表で表示する。
        dump(output / "verification-result.json", {"total_seconds": 0, "files": results})
        docs_source = root / ".competitive-verifier/docs"
        if (not docs_source.resolve().is_relative_to(root) or docs_source.is_symlink()
                or any(path.is_symlink() for path in docs_source.rglob("*"))):
            raise ValueError("ページの設定・静的ファイルにsymlinkは使用できません")
        docs = output / "docs"
        shutil.copytree(docs_source, docs, dirs_exist_ok=True)
        import yaml
        config = yaml.safe_load((docs / "_config.yml").read_text(encoding="utf-8"))
        _, revision_date = last_commit(root, revision)
        config.update(baseurl=baseurl, branch_name=revision, sirkit_preview=not production,
                      sirkit_revision_date=revision_date, url=config.get("url", "") if production else "")
        # 固定の公開情報は明示し、ローカルHTML生成時のGitHub APIアクセスを不要にする。
        config["github"] = {"repository_url": "https://github.com/" + REPOSITORY,
                            "repository_nwo": REPOSITORY, "repository_name": REPOSITORY.split("/")[1],
                            "project_tagline": config["description"],
                            "owner_name": REPOSITORY.split("/")[0], "owner_url": "https://github.com/" + REPOSITORY.split("/")[0],
                            "is_project_page": True, "is_user_page": False, "build_revision": revision}
        with isolated_index(root, paths) as environment:
            environment["COMPETITIVE_VERIFY_DOCS_CONFIG_YML"] = json.dumps(config, ensure_ascii=False)
            environment["COMPETITIVE_VERIFY_CONFIG_PATH"] = str(output / "cv-cache")
            subprocess.run([sys.executable, "-c", "from competitive_verifier.app import main; raise SystemExit(main())", "docs", "--verify-json",
                            str(output / "verification-input.json"), str(output / "verification-result.json"),
                            "--docs", str(docs), "--destination", str(output / "jekyll")],
                           cwd=root, env=environment, check=True)
    # CVの標準リンクは拡張子なし。GitHub以外のローカルサーバーにも対応する。
    for path in (output / "jekyll").rglob("*.md"):
        text = path.read_text(encoding="utf-8")
        if text.startswith("---\n"):
            front, body = text[4:].split("\n---", 1)
            data = yaml.safe_load(front)
            explicit_page_links(data, set(files))
            path.write_text("---\n" + yaml.safe_dump(data, allow_unicode=True, sort_keys=False) + "---" + body, encoding="utf-8")
    # ドット付き一時ディレクトリ内のplain MarkdownはJekyllが除外するため、補助ページはルートへ置く。
    (output / "jekyll/quality.md").write_text(
        "---\nlayout: default\npermalink: /quality.html\ntitle: テスト・性能\n---\n\n"
        "[版を選ぶ](" + site_link("") + ")\n\n# テスト・性能\n\n" +
        "[手元でライブラリの性能を測る](" + github_link("Document/performance_measurement.md", revision) + ")\n\n" +
        ci_quality_report.markdown(quality) + "\n[結果JSON](" + site_link("assets/quality.json") + ")\n", encoding="utf-8")
    guide = (root / VARIANT_GUIDE).read_text(encoding="utf-8")
    guide = rewrite_links(literal_liquid(guide), VARIANT_GUIDE, root, source_set, revision)
    (output / "jekyll/fast-guide.md").write_text(
        "---\nlayout: default\npermalink: /fast-guide.html\ntitle: 通常版と速度優先版\n---\n\n"
        "[版を選ぶ](" + site_link("") + ")\n\n" + guide, encoding="utf-8")
    write_auto_guides(root, output / "jekyll", source_set, revision)
    download_variants = write_architecture_downloads(root, output / "jekyll", variants)
    downloads, version_links = write_version_lists(output / "jekyll", download_variants, titles, verification)
    files_to_download = {asset: digest for assets_dict in downloads.values() for asset, digest in assets_dict.items()}
    snapshot["download_source_hashes"] = files_to_download
    dump(output / "reports/snapshot.json", snapshot)
    assets = output / "jekyll/assets"
    assets.mkdir(parents=True, exist_ok=True)
    index = search_index(titles, keywords)
    dump(output / "jekyll" / SEARCH_INDEX, index)
    for src, dst in (("quality.json", "quality.json"), ("online-status.json", "online-status.json"), ("snapshot.json", "snapshot.json")):
        shutil.copyfile(output / "reports" / src, assets / dst)
    licenses = output / "jekyll/licenses"
    licenses.mkdir(parents=True, exist_ok=True)
    for name, data in license_files.items():
        (licenses / name).write_bytes(data)
    dump(licenses / "sources.json", upstream_license_sources())
    # GitHub APIへの接続を要するmetadata pluginは使わず、表示に必要なgemだけを固定する。
    shutil.copyfile(root / ".competitive-verifier/Gemfile", output / "jekyll/Gemfile")
    lockfile = root / ".competitive-verifier/Gemfile.lock"
    if lockfile.is_file():
        shutil.copyfile(lockfile, output / "jekyll/Gemfile.lock")
    changed = [name for name, recorded in watched.items() if not (root / name).is_file() or sha(root / name) != recorded]
    latest_revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, text=True).strip()
    if changed or latest_revision != revision:
        raise ValueError("ページ生成中に入力が変更されました。再生成してください: " + ", ".join(changed[:10]))
    if render:
        subprocess.run(["bundle", "config", "set", "--local", "path", str(output / "bundle")], cwd=output / "jekyll", check=True)
        subprocess.run(["bundle", "install", "--jobs", "4", "--retry", "2"], cwd=output / "jekyll", check=True)
        subprocess.run(["bundle", "exec", "jekyll", "build", "--destination", str(output / "site")], cwd=output / "jekyll", check=True)
        auto_pages = {page.removesuffix(".html") for page in AUTO_GUIDES.values()}
        auto_home = AUTO_GUIDES["Auto/README.md"]
        auto_details = set(AUTO_GUIDES.values()) - {auto_home}
        navigation = {page: {auto_home} for page in ("index", *downloads)}
        navigation[auto_home.removesuffix(".html")] = auto_details
        for guide in auto_details:
            navigation[guide.removesuffix(".html")] = {auto_home}
        validation = validate_site(output / "site",
                                   set(files) | set(downloads) | auto_pages | {"fast-guide", "licenses/index"}, baseurl,
                                   page_apis, downloads, version_links, expected_search=index,
                                   expected_navigation=navigation)
        dump(output / "reports/html-validation.json", validation)
        if not validation["passed"]:
            raise ValueError("ページ・リンク・コードの生成結果が不整合です。reports/html-validation.jsonを確認してください")
    result = {**snapshot, "library_pages": len(sources), "search_entries": len(index), "verify_pages": len(results),
              "version_list_pages": len(downloads), "code_downloads": len(files_to_download),
              "jekyll": str(output / "jekyll"), "site": str(output / "site") if render else None,
              "quality_status": quality["status"], "published": False}
    dump(output / "build-result.json", result)
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--report", type=Path, action="append", default=[])
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--production", action="store_true")
    parser.add_argument("--baseurl", default="/sirkit-cpp-library")
    parser.add_argument("--render", action="store_true")
    args = parser.parse_args(argv)
    try:
        result = build(args.root, args.output, args.report, production=args.production,
                       baseurl=args.baseurl, render=args.render)
        print(json.dumps(result, ensure_ascii=False, indent=2))
        return 0
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(str(error), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
