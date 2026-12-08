// User interface only: every rule, decision and number comes from the C++
// engine through the bridge. This file shows the snapshot and forwards actions;
// building.js draws the cross section.
"use strict";

(function () {
    const $ = (id) => document.getElementById(id);
    const DEFAULT_RULE = "designated_or_unloading";
    const RULE_NAMES = {
        designated_or_unloading: "designated_or_unloading（預設）",
        designated_only: "designated_only（嚴格）",
    };
    const STATE_NAMES = {
        IDLE: "閒置", MOVING_UP: "上行", MOVING_DOWN: "下行",
        DOOR_OPEN: "開門", OUT_OF_SERVICE: "故障",
    };
    const METRICS = [
        ["tick", "時間（tick）"], ["active", "在場人數"], ["waiting", "候梯人數"],
        ["riding", "搭乘中"], ["staying", "停留中"], ["meanWait", "平均候梯（已登梯）"],
        ["meanWaitWithPending", "平均候梯（含仍在等）"], ["p95Wait", "P95 候梯"],
        ["maxWait", "最大候梯"], ["totalWaitingTime", "總等待時間"],
        ["meanWaitPerPassenger", "每人平均等待"], ["completedTrips", "完成趟次"],
        ["completedPassengers", "已離開人數"], ["rejected", "被拒人數"],
        ["totalUsage", "總使用量"],
    ];
    // The few values shown next to the building; the rest is in the details.
    const KEY_METRICS = [
        ["tick", "時間（tick）"], ["waiting", "候梯人數"],
        ["meanWaitWithPending", "平均候梯"], ["maxWait", "最大候梯"],
        ["completedTrips", "完成趟次"],
    ];
    const WAITING_SHOWN = 20;
    const MAX_FILE_BYTES = 5 * 1024 * 1024;

    let engine = null;
    let options = null;
    let lastSnapshot = "";
    let lastTime = 0;
    let carCount = 0;
    let broken = false;
    let scene = null;
    let runId = 0;  // a new run or a loaded file: positions jump, nothing moves

    function show(id) {
        for (const other of ["loading", "failed", "app"]) $(other).hidden = other !== id;
    }

    function fail(reason) {
        broken = true;
        $("failure-text").textContent = reason;
        show("failed");
    }

    // ---- engine loading ---------------------------------------------------
    function load() {
        if (typeof WebAssembly !== "object") {
            fail("這個瀏覽器不支援 WebAssembly。");
            return;
        }
        const script = document.createElement("script");
        script.src = "elevate.js";
        script.onerror = () => fail("無法下載 elevate.js。");
        script.onload = () => {
            const timer = setTimeout(() => fail("載入逾時（30 秒）。"), 30000);
            window.createElevate({ printErr: (text) => console.error(text) })
                .then((module) => {
                    clearTimeout(timer);
                    if (!broken) start(module);
                })
                .catch((error) => {
                    clearTimeout(timer);
                    fail("WebAssembly 初始化失敗：" + String(error && error.message || error));
                });
        };
        document.head.appendChild(script);
    }

    function bind(module) {
        const c = (name, result, types) => module.cwrap(name, result, types);
        return {
            create: c("el_new", "number", ["number", "string", "string", "string", "string"]),
            error: c("el_error", "string", []),
            key: c("el_key", null, ["number"]),
            advance: c("el_advance", null, ["number"]),
            algorithm: c("el_choose_algorithm", "number", ["string"]),
            scenario: c("el_choose_scenario", "number", ["string"]),
            car: c("el_toggle_elevator", "number", ["number"]),
            state: c("el_state", "string", []),
            options: c("el_options", "string", []),
            save: c("el_save", "string", []),
            load(text) {  // through the heap: save files can exceed the stack
                const size = module.lengthBytesUTF8(text) + 1;
                const pointer = module._malloc(size);
                module.stringToUTF8(text, pointer, size);
                const ok = module._el_load(pointer);
                module._free(pointer);
                return ok;
            },
        };
    }

    // Any engine failure stops the page instead of showing stale numbers.
    function guard(action) {
        if (broken) return undefined;
        try {
            return action();
        } catch (error) {
            fail("模擬引擎發生錯誤：" + String(error && error.message || error));
            return undefined;
        }
    }

    function start(module) {
        guard(() => {
            engine = bind(module);
            options = JSON.parse(engine.options());
            buildControls();
            if (!engine.create(0, "teacher", "normal", DEFAULT_RULE, "1")) {
                throw new Error(engine.error());
            }
            show("app");
            syncForm(render());
            requestAnimationFrame(frame);
        });
    }

    function frame(now) {
        if (broken) return;
        const seconds = lastTime ? (now - lastTime) / 1000 : 0;
        lastTime = now;
        guard(() => {
            engine.advance(seconds);
            render();
            scene.frame(now);
        });
        requestAnimationFrame(frame);
    }

    // ---- drawing ----------------------------------------------------------
    function element(tag, text, className) {
        const node = document.createElement(tag);
        if (text !== undefined) node.textContent = text;
        if (className) node.className = className;
        return node;
    }

    function setText(node, text) {
        if (node.textContent !== String(text)) node.textContent = String(text);
    }

    // Text tables: the same state for screen readers and for checking the drawing.
    function buildTables(cars) {
        carCount = cars;
        const head = element("tr");
        head.append(element("th", "樓層"), element("th", "候梯（目的地）"),
            element("th", "候", "num"), element("th", "停", "num"));
        for (let i = 0; i < cars; i++) head.append(element("th", "E" + (i + 1), "shaft"));
        $("building").tHead.replaceChildren(head);

        const rows = [];
        for (let floor = options.floors.length - 1; floor >= 0; floor--) {
            const row = element("tr");
            row.dataset.floor = floor;
            row.append(element("th", options.floors[floor].label, "floor"),
                element("td", "", "waiting"), element("td", "", "num"), element("td", "", "num"));
            for (let i = 0; i < cars; i++) row.append(element("td", "", "shaft"));
            rows.push(row);
        }
        $("building").tBodies[0].replaceChildren(...rows);

        const fields = ["樓層", "狀態", "載客", "車內目的地", "待停樓層", "使用量", "移動層數", "完成趟次"];
        const carRows = [element("tr")];
        carRows[0].append(element("th", ""));
        for (let i = 0; i < cars; i++) carRows[0].append(element("th", "E" + (i + 1)));
        for (const name of fields) {
            const row = element("tr");
            row.append(element("th", name));
            for (let i = 0; i < cars; i++) row.append(element("td"));
            carRows.push(row);
        }
        $("cars").tBodies[0].replaceChildren(...carRows);

        const buttons = [];
        for (let i = 0; i < cars; i++) {
            const button = element("button", "E" + (i + 1));
            button.type = "button";
            button.addEventListener("click", () => act(() => engine.car(i)));
            buttons.push(button);
        }
        $("failures").replaceChildren(...buttons);
    }

    function render() {
        const text = engine.state();
        const s = JSON.parse(text);
        if (text === lastSnapshot) return s;
        lastSnapshot = text;
        if (s.cars.length !== carCount) buildTables(s.cars.length);
        const classic = s.mode === "CLASSIC";

        setText($("flag-mode"), classic ? "Classic Mode" : s.mode === "SANDBOX" ? "Sandbox" : "Advanced Mode");
        setText($("flag-run"), `${s.algorithmName}・${s.scenarioName}・seed ${s.seed}` +
            (s.algorithm === "teacher" ? `・1F ${s.lobbyRule}` : ""));
        $("flag-manual").hidden = !s.intervened;
        $("flag-deviation").hidden = s.deviations.length === 0;
        if ($("deviations").dataset.value !== s.deviations.join("\n")) {
            $("deviations").dataset.value = s.deviations.join("\n");
            $("deviations").replaceChildren(...s.deviations.map((d) => element("li", d)));
        }

        setText($("pause"), s.paused ? "繼續" : "暫停");
        setText($("speed"), s.speed + "/秒");
        setText($("message"), s.message);
        $("switch").disabled = classic;

        for (const row of $("building").tBodies[0].rows) {
            const floor = Number(row.dataset.floor);
            const f = s.floors[floor];
            const more = f.waiting.length - WAITING_SHOWN;
            setText(row.cells[1], more > 0 ? f.waiting.slice(0, WAITING_SHOWN) + " +" + more : f.waiting);
            setText(row.cells[2], f.waiting.length);
            setText(row.cells[3], f.staying);
            s.cars.forEach((car, i) => drawShaft(row.cells[4 + i], car, floor));
        }

        const carRows = $("cars").tBodies[0].rows;
        s.cars.forEach((car, i) => {
            const values = [
                s.floors[car.floor].label, STATE_NAMES[car.state] || car.state,
                `${car.loadSymbol}（${car.load}/${car.capacity}）`, car.riders || "無",
                car.stops || "無", car.usage, car.distance, car.trips,
            ];
            values.forEach((value, row) => setText(carRows[row + 1].cells[i + 1], value));
        });

        const values = Object.assign({ tick: s.tick }, s.metrics);
        values.active = `${s.metrics.active} / ${s.metrics.cap}`;
        for (const [id, list] of [["metrics", METRICS], ["key-metrics", KEY_METRICS]]) {
            list.forEach(([name], i) => {
                const value = values[name];
                setText($(id).tBodies[0].rows[i].cells[1],
                    typeof value === "number" && !Number.isInteger(value) ? value.toFixed(1) : value);
            });
        }

        [...$("failures").children].forEach((button, i) => {
            button.disabled = classic;
            setText(button, `E${i + 1} ${s.cars[i].state === "OUT_OF_SERVICE" ? "復原" : "故障"}`);
        });
        // Last, so that every other change in height has already happened.
        scene.update(s, runId);
        return s;
    }

    function drawShaft(cell, car, floor) {
        let key = "";
        if (car.floor === floor) key = `car|${car.state}|${car.loadSymbol}`;
        else if (car.calls.includes(options.floors[floor].symbol)) key = "call";
        if (cell.dataset.key === key) return;
        cell.dataset.key = key;
        if (key === "call") {
            cell.replaceChildren(element("span", "*", "call"));
        } else if (key) {
            const box = element("div", undefined, "car " + car.state);
            box.append(element("b", car.loadSymbol), element("span", STATE_NAMES[car.state]));
            cell.replaceChildren(box);
        } else {
            cell.replaceChildren();
        }
    }

    // ---- controls ---------------------------------------------------------
    function fill(select, entries) {
        select.replaceChildren(...entries.map(([value, label]) => {
            const option = element("option", label);
            option.value = value;
            return option;
        }));
    }

    function act(action) {
        guard(() => {
            action();
            render();
        });
    }

    const press = (character) => act(() => engine.key(character.charCodeAt(0)));

    // Show what is running; Classic Mode fixes algorithm, scenario and rule.
    function syncForm(s) {
        if (!s) return;
        $("mode").value = s.mode === "CLASSIC" ? "0" : "1";
        $("seed").value = s.seed;
        for (const [id, value, label] of [["algorithm", s.algorithm, s.algorithmName],
            ["scenario", s.scenario, s.scenarioName]]) {
            if (![...$(id).options].some((o) => o.value === value)) {
                const extra = element("option", label);
                extra.value = value;
                $(id).append(extra);
            }
            $(id).value = value;
        }
        $("rule").value = s.lobbyRule;
        lockClassic();
    }

    function lockClassic() {
        const classic = $("mode").value === "0";
        if (classic) {
            $("algorithm").value = "teacher";
            $("scenario").value = "normal";
            $("rule").value = DEFAULT_RULE;
        }
        for (const id of ["algorithm", "scenario", "rule"]) $(id).disabled = classic;
    }

    function restart() {
        act(() => {
            const ok = engine.create(Number($("mode").value), $("algorithm").value,
                $("scenario").value, $("rule").value, $("seed").value.trim());
            if (!ok) {
                window.alert("無法開始：" + engine.error());
                return;
            }
            lastSnapshot = "";
            runId++;
            syncForm(render());
        });
    }

    function download() {
        guard(() => {
            const text = engine.save();
            if (!text) {
                window.alert("無法存檔：" + engine.error());
                return;
            }
            const link = element("a");
            link.href = URL.createObjectURL(new Blob([text], { type: "text/plain" }));
            link.download = "elevate.sav";
            document.body.appendChild(link);
            link.click();
            link.remove();
            setTimeout(() => URL.revokeObjectURL(link.href), 1000);
        });
    }

    async function upload(file) {
        if (!file) return;
        if (file.size > MAX_FILE_BYTES) {
            window.alert("檔案超過 5 MB，不是合理的 Elevate 存檔。");
            return;
        }
        let text;
        try {
            text = await file.text();
        } catch (error) {
            window.alert("無法讀取檔案：" + error.message);
            return;
        }
        $("message").textContent = "讀取存檔中（依紀錄重播）。";
        // Let the message appear before the replay occupies the thread.
        setTimeout(() => act(() => {
            lastSnapshot = "";
            if (!engine.load(text)) {
                window.alert("無法載入存檔：" + engine.error());
                return;
            }
            runId++;
            syncForm(render());
        }), 30);
    }

    function buildControls() {
        fill($("algorithm"), options.algorithms.map((a) => [a.key, a.name]));
        fill($("scenario"), options.scenarios.map((s) => [s.key, s.name]));
        fill($("rule"), options.lobbyRules.map((r) => [r, RULE_NAMES[r] || r]));
        for (const [id, list] of [["metrics", METRICS], ["key-metrics", KEY_METRICS]]) {
            $(id).tBodies[0].replaceChildren(...list.map(([, label]) => {
                const row = element("tr");
                row.append(element("th", label), element("td"));
                return row;
            }));
        }
        scene = window.BuildingView.create($("scene"), $("scene-box"), options.floors);
        const refit = () => guard(() => scene.resize());
        window.addEventListener("resize", refit);
        new ResizeObserver(refit).observe($("scene-box"));
        $("floors").replaceChildren(...options.floors.map((floor) => {
            const button = element("button", floor.label);
            button.type = "button";
            button.addEventListener("click", () => press(floor.symbol));
            return button;
        }));

        $("pause").addEventListener("click", () => press(" "));
        $("step").addEventListener("click", () => press("n"));
        $("slower").addEventListener("click", () => press("["));
        $("faster").addEventListener("click", () => press("]"));
        $("reset").addEventListener("click", restart);
        $("remove").addEventListener("click", () => press("-"));
        $("recall").addEventListener("click", () => press("r"));
        $("mode").addEventListener("change", lockClassic);
        $("setup").addEventListener("submit", (event) => {
            event.preventDefault();
            restart();
        });
        $("switch").addEventListener("click", () => act(() => {
            engine.algorithm($("algorithm").value);
            engine.scenario($("scenario").value);
        }));
        $("download").addEventListener("click", download);
        $("upload").addEventListener("click", () => $("file").click());
        $("file").addEventListener("change", () => {
            upload($("file").files[0]);
            $("file").value = "";
        });

        document.addEventListener("keydown", (event) => {
            if (event.ctrlKey || event.metaKey || event.altKey || broken) return;
            const tag = event.target.tagName;
            if (tag === "INPUT" || tag === "SELECT" || tag === "TEXTAREA") return;
            // A focused button or section title reacts to space and enter by itself.
            if ((tag === "BUTTON" || tag === "SUMMARY") &&
                (event.key === " " || event.key === "Enter")) return;
            const key = event.key;
            if (key.length !== 1) return;
            if (key === "s" || key === "S") download();
            else if (key === "l" || key === "L") $("file").click();
            else press(key);
            if (key === " ") event.preventDefault();
        });
    }

    $("retry").addEventListener("click", () => window.location.reload());
    fetch("data/build.json")
        .then((response) => (response.ok ? response.json() : null))
        .then((info) => {
            if (info) $("build").textContent = "網頁建置版本 " + info.commit;
        })
        .catch(() => {});
    load();
})();
