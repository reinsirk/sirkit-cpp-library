// SPDX-License-Identifier: CC0-1.0

function normalize(text) {
    return text.normalize("NFKC")
        .replace(/([a-z0-9])([A-Z])/g, "$1 $2")
        .toLowerCase()
        .replace(/[ァ-ヶ]/g, letter => String.fromCharCode(letter.charCodeAt(0) - 0x60))
        .replace(/[^\p{L}\p{N}\p{M}+#]+/gu, " ")
        .trim();
}

// 同じ手法・操作を表す語だけをまとめる。解法の用途は各ライブラリのキーワードに置く。
const aliasGroups = [
    ["最短経路", "最短路", "最短パス", "shortest path", "shortest paths"],
    ["幅優先探索", "幅優先走査", "breadth first search", "BFS"],
    ["深さ優先探索", "深さ優先走査", "深さ優先検索", "depth first search", "DFS"],
    ["最小全域木", "最小スパニング木", "最小スパニングツリー", "minimum spanning tree", "MST"],
    ["最大流", "最大フロー", "max flow", "maximum flow"],
    ["最小費用流", "最小コスト流", "最小費用フロー", "min cost flow", "minimum cost flow"],
    ["二部マッチング", "2部マッチング", "二部グラフマッチング", "bipartite matching"],
    ["強連結成分", "強連結分解", "strongly connected components", "SCC"],
    ["トポロジカル順序", "トポロジカルソート", "トポソ", "topological order", "topological sort", "topological sorting"],
    ["最近共通祖先", "最小共通祖先", "lowest common ancestor", "LCA"],
    ["重軽分解", "HL分解", "heavy light decomposition", "HLD"],
    ["最近傍", "最近点", "nearest neighbor", "nearest neighbors"],
    ["ユニオンファインド", "素集合データ構造", "union find", "disjoint set union", "DSU", "UF"],
    ["セグメント木", "セグメントツリー", "セグ木", "segment tree", "segment trees", "segtree", "seg tree"],
    ["フェニック木", "フェンウィック木", "フェニックツリー", "fenwick tree", "fenwick trees", "fenwick木", "fenwick 木",
     "binary indexed tree", "BIT"],
    ["累積和", "累積総和", "prefix sum", "prefix sums"],
    ["座標圧縮", "座圧", "coordinate compression"],
    ["順序統計木", "順位付き木", "order statistic tree", "order statistics tree"],
    ["凸包トリック", "convex hull trick", "CHT"],
    ["尺取り法", "しゃくとり法", "two pointers", "two pointer"],
    ["区間動的計画法", "区間DP", "interval DP", "range DP"],
    ["桁動的計画法", "桁DP", "digit DP"],
    ["部分集合動的計画法", "部分集合DP", "subset DP"],
    ["接尾辞配列", "サフィックスアレイ", "サフィックス配列", "suffix array"],
    ["最長増加部分列", "最長単調増加部分列", "longest increasing subsequence", "LIS"],
    ["ローリングハッシュ", "転がしハッシュ", "ロリハ", "rolling hash"],
    ["畳み込み", "たたみ込み", "convolution"],
    ["形式的冪級数", "形式的べき級数", "形式冪級数", "formal power series", "FPS"],
    ["最大公約数", "gcd", "greatest common divisor"],
    ["最小公倍数", "lcm", "least common multiple"],
    ["中国剰余定理", "CRT", "chinese remainder theorem"],
];

const aliasToCanonical = new Map(aliasGroups.flatMap(([canonical, ...aliases]) =>
    [canonical, ...aliases].map(alias => [normalize(alias), normalize(canonical)])));
const aliasPattern = new RegExp([...aliasToCanonical.keys()].sort((a, b) => b.length - a.length)
    .map(alias => {
        const escaped = alias.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
        const start = /^[a-z0-9]/.test(alias) ? "(?<![a-z0-9+#])" : "";
        const end = /[a-z0-9]$/.test(alias) ? "(?![a-z0-9+#])" : "";
        return start + escaped + end;
    }).join("|"), "g");

function canonicalizeAliases(normalized) {
    return normalized.replace(aliasPattern, alias => aliasToCanonical.get(alias));
}

function makeField(value, weight) {
    return {value, compact: value.replaceAll(" ", ""), words: value.split(" "), weight};
}

export function prepareSearchIndex(entries) {
    return entries.map(entry => {
        const basename = entry.source.split("/").at(-1);
        const stem = basename.replace(/\.cpp$/, "");
        const names = [[entry.source, 54], [basename, 48], [stem, 36]]
            .map(([text, weight]) => makeField(normalize(text), weight));
        const fields = [[entry.title, 40],
                        ...entry.keywords.map(term => [term, 28]),
                        [entry.group, 8], [entry.source.split("/")[0], 8]];
        const direct = names.concat(fields.map(([text, weight]) => makeField(normalize(text), weight)));
        const related = direct.map(field => {
            const value = canonicalizeAliases(field.value);
            return value === field.value ? field : makeField(value, field.weight);
        });
        return {entry, names, direct, related};
    });
}

function fieldScore(query, field) {
    const {value, compact, words, weight} = field;
    const joined = query.replaceAll(" ", "");
    if (value === query || compact === joined) return weight + 64;
    if (words.includes(query)) return weight + 48;
    if (words.some(word => word.startsWith(query)) || value.startsWith(query)) return weight + 16;
    if (/^[a-z0-9+#]{1,3}$/.test(joined)) return 0;
    if (value.includes(query) || compact.includes(joined)) return weight;
    return 0;
}

function queryScore(query, terms, fields) {
    const best = term => Math.max(...fields.map(field => fieldScore(term, field)));
    let total = 0;
    for (const term of terms) {
        const score = best(term);
        if (!score) return 0;
        total += score;
    }
    return total + 2 * best(query);
}

export function searchLibraries(index, text) {
    const query = normalize(text);
    if (!query) return [];
    const terms = query.split(" ");
    const canonical = canonicalizeAliases(query);
    const canonicalTerms = canonical.split(" ");
    const compact = query.replaceAll(" ", "");
    const exact = [];
    const ranked = [];
    for (const {entry, names, direct, related} of index) {
        // 検索語全体がパスかファイル名に一致するときだけ、用途や別名の一致より優先する。
        if (names.some(field => field.compact === compact)) {
            exact.push(entry);
            continue;
        }
        const directScore = queryScore(query, terms, direct);
        if (directScore) {
            ranked.push({entry, direct: true, score: directScore});
        } else {
            const score = queryScore(canonical, canonicalTerms, related);
            if (score) ranked.push({entry, direct: false, score});
        }
    }
    ranked.sort((a, b) => Number(b.direct) - Number(a.direct) || b.score - a.score
                       || a.entry.title.localeCompare(b.entry.title, "ja"));
    return exact.concat(ranked.map(result => result.entry));
}

function mountSearch(section) {
    const form = section.querySelector("form");
    const input = section.querySelector("input");
    const status = section.querySelector('[role="status"]');
    const results = section.querySelector("ul");
    const catalog = document.querySelector("[data-library-catalog]");
    const versionRows = new Map([...catalog?.querySelectorAll("[data-library-source]") ?? []]
        .map(row => [row.dataset.librarySource, row]));
    const indexUrl = new URL(section.dataset.searchIndex, document.baseURI);
    const libraryRoot = new URL("../", indexUrl);
    let indexPromise;
    let updateNumber = 0;

    function loadIndex() {
        indexPromise ??= fetch(indexUrl)
            .then(response => {
                if (!response.ok) throw new Error(`HTTP ${response.status}`);
                return response.json();
            })
            .then(prepareSearchIndex)
            .catch(error => {
                indexPromise = undefined;
                throw error;
            });
        return indexPromise;
    }

    function resultRow(entry) {
        const versionRow = versionRows.get(entry.source);
        if (versionRow) {
            const row = versionRow.cloneNode(true);
            row.removeAttribute("data-library-source");
            return row;
        }
        const row = document.createElement("li");
        const name = document.createElement("div");
        const link = document.createElement("a");
        link.href = new URL(entry.path, libraryRoot);
        link.textContent = entry.title;
        const filename = document.createElement("small");
        filename.textContent = entry.source;
        name.append(link, filename);
        row.append(name);
        return row;
    }

    async function update() {
        const number = ++updateNumber;
        const text = input.value;
        if (!normalize(text)) {
            results.replaceChildren();
            results.hidden = true;
            status.textContent = "";
            if (catalog) catalog.hidden = false;
            return;
        }

        if (!indexPromise) status.textContent = "検索データを読み込み中…";
        try {
            const index = await loadIndex();
            if (number !== updateNumber) return;
            const matches = searchLibraries(index, text);
            results.replaceChildren(...matches.map(resultRow));
            results.hidden = !matches.length;
            status.textContent = matches.length ? `${matches.length}件` : "一致するライブラリはありません。";
            if (catalog) catalog.hidden = true;
        } catch {
            if (number !== updateNumber) return;
            results.replaceChildren();
            results.hidden = true;
            status.textContent = "検索データを読み込めませんでした。もう一度検索してください。";
            if (catalog) catalog.hidden = false;
        }
    }

    section.hidden = false;
    input.addEventListener("input", event => {
        if (!event.isComposing) update();
    });
    input.addEventListener("compositionend", update);
    input.addEventListener("keydown", event => {
        if (event.key === "Escape" && !event.isComposing && input.value) {
            event.preventDefault();
            input.value = "";
            update();
        }
    });
    form.addEventListener("submit", event => {
        event.preventDefault();
        update();
    });
    update();
}

if (typeof document !== "undefined") {
    for (const section of document.querySelectorAll("[data-library-search]")) mountSearch(section);
}
