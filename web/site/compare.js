// Draws the committed experiment results. All statistics were computed by the
// C++ benchmark; nothing is recomputed or simulated here.
"use strict";

(function () {
    const $ = (id) => document.getElementById(id);
    const VARIANTS = [
        ["teacher_or_unloading", "Teacher or_unloading"],
        ["teacher_designated_only", "Teacher designated_only"],
        ["fcfs", "FCFS"], ["nearest", "Nearest"], ["scan", "SCAN"], ["look", "LOOK"],
        ["cost", "Cost-Based"], ["predictive", "Predictive"], ["adaptive", "Adaptive"],
    ];
    const SCENARIOS = ["normal", "morning", "evening", "lunch", "event", "low", "overload", "failure"];
    const METRICS = [
        ["mean_wait_with_pending", "主要：平均候梯（含仍在等，越小越好）", 1],
        ["p95_wait", "次要：P95 候梯（越小越好）", 0],
        ["completed_trips", "次要：完成趟次（越大越好）", 0],
        ["total_usage", "次要：總使用量（越小越好，僅為能耗代理指標）", 0],
        ["rejected", "次要：被拒人數（越小越好）", 0],
    ];

    let summary = null;
    let comparisons = new Map();
    let results = new Map();

    function fail(reason) {
        $("loading").hidden = true;
        $("content").hidden = true;
        $("failure-text").textContent = reason;
        $("failed").hidden = false;
    }

    async function read(path, type) {
        const response = await fetch(path);
        if (!response.ok) throw new Error(`${path}：HTTP ${response.status}`);
        return type === "json" ? response.json() : response.text();
    }

    function parseCsv(text) {
        const lines = text.trim().split(/\r?\n/);
        const names = lines[0].split(",");
        return lines.slice(1).map((line) =>
            Object.fromEntries(line.split(",").map((value, i) => [names[i], value])));
    }

    function element(tag, text, className) {
        const node = document.createElement(tag);
        if (text !== undefined) node.textContent = text;
        if (className) node.className = className;
        return node;
    }

    function table(target, header, rows) {
        const head = element("thead");
        const headRow = element("tr");
        headRow.append(...header.map((h) => element("th", h)));
        head.append(headRow);
        const body = element("tbody");
        for (const row of rows) {
            const tr = element("tr", undefined, row.className);
            tr.append(element("th", row.name), ...row.cells.map((c) => element("td", c)));
            body.append(tr);
        }
        target.replaceChildren(head, body);
    }

    const value = (scenario, variant, metric) => results.get(`${scenario}|${variant}`)[metric];
    const teacherClass = (key) => (key.startsWith("teacher") ? "teacher" : "");

    function drawMeans(metric, digits) {
        table($("means"), ["策略", ...SCENARIOS], VARIANTS.map(([key, name]) => ({
            name,
            className: teacherClass(key),
            cells: SCENARIOS.map((scenario) => {
                const v = value(scenario, key, metric);
                const half = (v.ci95[1] - v.ci95[0]) / 2;
                return v.mean.toFixed(digits) +
                    (metric === "mean_wait_with_pending" ? ` ±${half.toFixed(1)}` : "");
            }),
        })));
    }

    function drawImprovement(target, baseline, metric) {
        const others = VARIANTS.filter(([key]) => key !== baseline);
        table(target, ["策略", ...SCENARIOS], others
            .filter(([key]) => !key.startsWith("teacher") || comparisons.has(
                `${SCENARIOS[0]}|${key}|${baseline}|${metric}`))
            .map(([key, name]) => ({
                name,
                className: teacherClass(key),
                cells: SCENARIOS.map((scenario) => {
                    const row = comparisons.get(`${scenario}|${key}|${baseline}|${metric}`);
                    if (!row) return "無";
                    if (Number(row.baseline_mean) === 0) return "無";
                    const percent = Number(row.improvement_percent);
                    const unclear = Number(row.paired_diff_ci95_low) <= 0 &&
                        Number(row.paired_diff_ci95_high) >= 0;
                    return `${percent > 0 ? "+" : ""}${percent.toFixed(1)}%${unclear ? " ~" : ""}`;
                }),
            })));
    }

    function svg(tag, attributes, text) {
        const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
        for (const [name, v] of Object.entries(attributes)) node.setAttribute(name, v);
        if (text !== undefined) node.textContent = text;
        return node;
    }

    function drawChart(metric, digits) {
        const scenario = $("scenario").value;
        const narrow = window.innerWidth < 600;
        const width = narrow ? 360 : 760;
        const label = narrow ? 150 : 190;
        const row = 28;
        const space = width - label - 60;
        const peak = Math.max(...VARIANTS.map(([k]) => value(scenario, k, metric).ci95[1])) || 1;
        const root = svg("svg", {
            viewBox: `0 0 ${width} ${row * VARIANTS.length}`,
            class: "chart",
            role: "img",
            "aria-label": `${scenario} 情境各策略比較圖`,
        });
        VARIANTS.forEach(([key, name], i) => {
            const v = value(scenario, key, metric);
            const y = i * row;
            const scale = (x) => label + (Math.max(0, x) / peak) * space;
            root.append(
                svg("text", { x: 0, y: y + 18 }, name),
                svg("rect", {
                    x: label, y: y + 5, height: row - 10, width: scale(v.mean) - label,
                    class: key.startsWith("teacher") ? "teacher-fill" : "bar-fill",
                }),
                svg("line", { x1: scale(v.ci95[0]), x2: scale(v.ci95[1]), y1: y + row / 2, y2: y + row / 2 }),
                svg("text", { x: scale(v.ci95[1]) + 6, y: y + 18 }, v.mean.toFixed(digits)));
        });
        $("chart").replaceChildren(root);
    }

    function drawSweep(rows, metric, digits) {
        const mine = rows.filter((r) => r.metric === metric);
        const percents = [...new Set(mine.map((r) => Number(r.arrival_percent)))].sort((a, b) => a - b);
        table($("sweep"), ["到達機率", ...VARIANTS.map(([, name]) => name)], percents.map((p) => ({
            name: p + "%",
            cells: VARIANTS.map(([key]) => {
                const row = mine.find((r) => Number(r.arrival_percent) === p && r.algorithm === key);
                return row ? Number(row.mean).toFixed(digits) : "無";
            }),
        })));
        const seeds = mine.length ? Number(mine[0].n) : 0;
        $("sweep-note").textContent =
            `到達機率是每個時間單位 1F 出現 0 到 2 人的機率（老師規格為 100%）。` +
            `種子 4000 到 ${4000 + seeds - 1}（${seeds} 個），其餘條件同主實驗。`;
    }

    async function main() {
        const [info, comparisonText, sweepText, build] = await Promise.all([
            read("data/main_summary.json", "json"),
            read("data/comparison.csv"),
            read("data/load_sweep.csv"),
            read("data/build.json", "json"),
        ]);
        summary = info;
        results = new Map(summary.results.map((r) => [`${r.scenario}|${r.algorithm}`, r.metrics]));
        comparisons = new Map(parseCsv(comparisonText).map((r) =>
            [`${r.scenario}|${r.algorithm}|${r.baseline}|${r.metric}`, r]));
        const sweep = parseCsv(sweepText);
        for (const [key] of VARIANTS) {
            if (!results.has(`normal|${key}`)) throw new Error("資料缺少策略 " + key);
        }

        $("provenance").textContent =
            `資料版本（commit）${summary.commit}。測試種子 ${summary.first_seed} 到 ` +
            `${summary.first_seed + summary.runs - 1}（${summary.runs} 個），每次 ${summary.ticks} 個時間單位。`;
        $("build").textContent = "網頁建置版本 " + build.commit;
        $("metric").replaceChildren(...METRICS.map(([key, name]) => {
            const option = element("option", name);
            option.value = key;
            return option;
        }));
        $("scenario").replaceChildren(...SCENARIOS.map((s) => {
            const option = element("option", s);
            option.value = s;
            return option;
        }));

        const draw = () => {
            const [key, , digits] = METRICS.find(([k]) => k === $("metric").value);
            drawMeans(key, digits);
            drawChart(key, digits);
            drawImprovement($("versus-unloading"), "teacher_or_unloading", key);
            drawImprovement($("versus-strict"), "teacher_designated_only", key);
            drawSweep(sweep, key, digits);
        };
        $("metric").addEventListener("change", draw);
        $("scenario").addEventListener("change", draw);
        window.addEventListener("resize", draw);
        draw();
        $("loading").hidden = true;
        $("content").hidden = false;
    }

    main().catch((error) => fail(String(error.message || error)));
})();
