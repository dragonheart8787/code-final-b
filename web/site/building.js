// Cross section of the building, drawn in SVG from engine snapshots.
// Presentation only: it never calls the engine, and everything on screen is a
// function of the last snapshot. Motion is played only between two snapshots
// that are exactly one tick apart; any other change is shown at once.
"use strict";

window.BuildingView = (function () {
    const NS = "http://www.w3.org/2000/svg";
    const STEP_MS = 700;      // one single step while paused
    const SHORTEST_MS = 80;   // faster than this: no motion at all
    const LONGEST_MS = 1000;
    const RIDERS_DRAWN = 10;

    const clamp = (v, low, high) => Math.min(high, Math.max(low, v));

    function node(tag, attributes, parent) {
        const n = document.createElementNS(NS, tag);
        for (const name in attributes) n.setAttribute(name, attributes[name]);
        if (parent) parent.appendChild(n);
        return n;
    }
    const group = (parent, name) => node("g", name ? { class: name } : {}, parent);
    const rect = (parent, x, y, width, height, name) => node("rect",
        { x, y, width: Math.max(0, width), height: Math.max(0, height), class: name || "" }, parent);
    const line = (parent, x1, y1, x2, y2, name) =>
        node("line", { x1, y1, x2, y2, class: name }, parent);
    function write(parent, x, y, value, size, name, anchor) {
        const t = node("text",
            { x, y, "font-size": size, "text-anchor": anchor || "middle", class: name || "" }, parent);
        t.textContent = value;
        return t;
    }

    // A person: head, trunk with the destination symbol, two legs. Feet at (0, 0).
    // Inside a car only head and trunk are drawn, so that the symbol stays large.
    function person(parent, x, y, width, height, symbol, name, bust) {
        const g = group(parent, "person " + name);
        const head = Math.min(width * 0.36, height * 0.15);
        const top = -height + head * 2 + 0.5;
        const trunk = (-top) * (bust ? 1 : 0.7);
        node("circle", { cx: 0, cy: -height + head, r: head }, g);
        rect(g, -width / 2, top, width, trunk);
        if (!bust) {
            rect(g, -width * 0.34, top + trunk, width * 0.24, -top - trunk);
            rect(g, width * 0.10, top + trunk, width * 0.24, -top - trunk);
        }
        const size = Math.min(width * (bust ? 1.12 : 0.98), trunk * 0.95);
        write(g, 0, top + trunk / 2 + size * 0.36, symbol, size);
        g.setAttribute("transform", `translate(${x} ${y})`);
        return g;
    }

    // Position in floor units (0 = 1F), derived from the engine's timers.
    function position(car, ticksPerFloor) {
        if (!car.moveRemaining) return car.floor;
        const done = (ticksPerFloor - car.moveRemaining) / ticksPerFloor;
        return car.floor + (car.direction === "DOWN" ? -done : done);
    }
    const doorTarget = (car) => (car.state === "DOOR_OPEN" ? 1 : 0);
    const part = (p, from, to) => clamp((p - from) / (to - from), 0, 1);

    function create(svg, box, floors) {
        const reduced = window.matchMedia("(prefers-reduced-motion: reduce)");
        let geometry = null;
        let shown = null;     // snapshot on screen
        let run = null;
        let motion = null;
        let layers = null;
        let cars = [];

        // ---- geometry -----------------------------------------------------
        function measure(count) {
            const width = Math.floor(box.clientWidth);
            if (!width) return null;
            const top = box.getBoundingClientRect().top + window.scrollY;
            const height = Math.round(clamp(window.innerHeight - top - 6,
                floors.length * 38 + 20, floors.length * 74 + 34));
            const compact = width < 520;
            const labelW = compact ? 24 : 40;
            const infoW = compact ? 34 : 72;
            const shaftW = Math.floor(clamp((width - labelW - infoW) * (compact ? 0.69 : 0.5) / count,
                22, 118));
            const shaftX = width - shaftW * count;
            const roof = Math.round(clamp(height * 0.04, 18, 32));
            const floorH = (height - roof - 3) / floors.length;
            // about as tall as the doorway of a car
            const figureH = Math.min((floorH - 3) * 0.72, compact ? 34 : 42);
            const figureW = Math.min(figureH * 0.46, compact ? 11 : 17);
            const slot = figureW + (compact ? 1.5 : 3);
            const queueEnd = shaftX - 3;
            const queueStart = labelW + infoW;
            const more = compact ? 24 : 36;
            const gap = clamp(shaftW * 0.07, 2, 8);
            const carH = floorH - 3;
            return {
                key: [width, height, count].join("x"), width, height, compact, count,
                labelW, infoW, shaftW, shaftX, roof, floorH, figureH, figureW, slot,
                queueEnd, queueStart, gap, carW: shaftW - gap * 2, carH,
                indicatorH: clamp(carH * 0.24, 11, 15),
                places: Math.max(1, Math.floor((queueEnd - queueStart - more) / slot)),
                font: compact ? 11 : 13,
            };
        }
        const floorLine = (f) => geometry.roof + (floors.length - f) * geometry.floorH;
        const queueX = (index) => geometry.queueEnd - geometry.slot * (index + 0.5);
        const shaftLeft = (car) => geometry.shaftX + car * geometry.shaftW;
        const carTop = (at) => floorLine(at) - geometry.carH - 1;

        // ---- static parts -------------------------------------------------
        function build() {
            const g = geometry;
            svg.setAttribute("viewBox", `0 0 ${g.width} ${g.height}`);
            svg.setAttribute("width", g.width);
            svg.setAttribute("height", g.height);
            svg.replaceChildren();
            const back = group(svg);
            layers = { shafts: group(back), fixed: group(back), floors: group(svg),
                calls: group(svg), cars: group(svg), walkers: group(svg) };
            const bottom = floorLine(0);
            for (let i = 0; i < g.count; i++) {
                const x = shaftLeft(i);
                rect(layers.shafts, x + 1, g.roof, g.shaftW - 2, bottom - g.roof, "shaft-back");
            }
            for (let f = 0; f < floors.length; f++) {
                line(layers.fixed, 0, floorLine(f), g.width, floorLine(f), "slab");
                write(layers.fixed, 2, floorLine(f) - g.floorH / 2 + g.font * 0.36,
                    floors[f].label, g.font, "floor-name", "start");
            }
            line(layers.fixed, 0, g.roof, g.width, g.roof, "slab roof");
            for (let i = 0; i < g.count; i++) {
                const x = shaftLeft(i);
                const middle = x + g.shaftW / 2;
                line(layers.fixed, x, 0, x, bottom, "wall");
                // guide rails with a bracket at every floor
                for (const railX of [x + g.gap - 1.5, x + g.shaftW - g.gap + 1.5]) {
                    line(layers.fixed, railX, g.roof, railX, bottom, "rail");
                    for (let f = 0; f < floors.length; f++) {
                        line(layers.fixed, railX - 2, floorLine(f) - g.floorH / 2,
                            railX + 2, floorLine(f) - g.floorH / 2, "rail");
                    }
                }
                rect(layers.fixed, x + 3, 1, g.shaftW - 6, g.roof - 4, "machine");
                node("circle", { cx: middle, cy: g.roof - 3, r: 2.5, class: "sheave" }, layers.fixed);
                write(layers.fixed, middle, (g.roof - 3) / 2 + g.font * 0.36, "E" + (i + 1),
                    Math.min(g.font, g.roof - 6), "machine-name");
            }
            line(layers.fixed, g.width - 0.5, 0, g.width - 0.5, bottom, "wall");
            cars = [];
            for (let i = 0; i < g.count; i++) cars.push(buildCar(i));
        }

        function buildCar(index) {
            const g = geometry;
            const x = shaftLeft(index) + g.gap;
            const middle = x + g.carW / 2;
            const cable = line(layers.cars, middle, g.roof - 3, middle, g.roof, "cable");
            const body = group(layers.cars, "car-body");
            const inner = { x: 2, y: g.indicatorH, w: g.carW - 4, h: g.carH - g.indicatorH - 3 };
            rect(body, 0, 0, g.carW, g.carH, "car-frame");
            rect(body, g.carW * 0.3, -2, g.carW * 0.4, 2, "car-frame");
            const size = g.indicatorH * 0.82;
            const base = g.indicatorH / 2 + size * 0.36;
            const floor = write(body, 3, base, "", size, "indicator", "start");
            const arrow = node("polygon", { class: "indicator-arrow", points: "" }, body);
            const load = write(body, g.carW - 3, base, "", size, "indicator", "end");
            rect(body, inner.x, inner.y, inner.w, inner.h, "car-inside");
            line(body, inner.x, inner.y + inner.h - 1, inner.x + inner.w, inner.y + inner.h - 1,
                "car-floor");
            const riders = group(body);
            const doors = [rect(body, inner.x, inner.y, inner.w / 2, inner.h, "door"),
                rect(body, middle - x, inner.y, inner.w / 2, inner.h, "door")];
            const grips = [line(body, 0, inner.y + inner.h * 0.35, 0, inner.y + inner.h * 0.7, "grip"),
                line(body, 0, inner.y + inner.h * 0.35, 0, inner.y + inner.h * 0.7, "grip")];
            const fault = group(body, "fault-mark");
            line(fault, inner.x, inner.y, inner.x + inner.w, inner.y + inner.h, "fault-cross");
            line(fault, inner.x, inner.y + inner.h, inner.x + inner.w, inner.y, "fault-cross");
            const faultSize = Math.min(g.font + 1, inner.w * 0.4);
            rect(fault, g.carW / 2 - faultSize * 1.2, inner.y + inner.h / 2 - faultSize * 0.7,
                faultSize * 2.4, faultSize * 1.4, "fault-plate");
            write(fault, g.carW / 2, inner.y + inner.h / 2 + faultSize * 0.36, "故障", faultSize,
                "fault-text");
            return { x, body, cable, floor, arrow, load, riders, doors, grips, fault, inner,
                at: 0, open: 0, riderNodes: new Map() };
        }

        // ---- per snapshot -------------------------------------------------
        function drawFloors(s) {
            const g = geometry;
            layers.floors.replaceChildren();
            layers.calls.replaceChildren();
            s.floors.forEach((floor, f) => {
                const y = floorLine(f);
                const lamp = g.compact ? 8 : 11;
                const upper = y - g.floorH * 0.62;
                const waiting = floor.waiting.length;
                rect(layers.floors, g.labelW, upper - lamp / 2, lamp, lamp,
                    waiting ? "lamp lit" : "lamp");
                if (floor.assignee > 0) {
                    write(layers.floors, g.labelW + lamp + 3, upper + g.font * 0.36,
                        "E" + floor.assignee, g.font, "assignee", "start");
                }
                write(layers.floors, g.labelW, y - g.floorH * 0.14, "停 " + floor.staying,
                    g.font - 1, floor.staying ? "staying" : "staying none", "start");
                const places = Math.min(waiting, g.places);
                for (let i = 0; i < places; i++) {
                    person(layers.floors, queueX(i), y - 1, g.figureW, g.figureH, floor.waiting[i],
                        "queued");
                }
                if (waiting > places) {
                    write(layers.floors, queueX(places - 1) - g.slot / 2 - 2, y - g.floorH * 0.3,
                        "+" + (waiting - places), g.font, "more", "end");
                }
            });
            s.cars.forEach((car, i) => {
                for (const symbol of car.calls) {
                    const f = floors.findIndex((entry) => entry.symbol === symbol);
                    const size = g.compact ? 4 : 6;
                    rect(layers.calls, shaftLeft(i) + g.shaftW * 0.72 - size / 2,
                        floorLine(f) - g.floorH / 2 - size / 2, size, size, "call-mark");
                }
            });
        }

        // Up to five stand in one row; more of them in two. The open door panels
        // keep a strip at each side, so people stand between those strips.
        function riderPlace(view, index, count) {
            const columns = 5;
            const side = view.inner.w * 0.07;
            const w = (view.inner.w - side * 2) / columns;
            const rows = count > columns ? 2 : 1;
            const h = view.inner.h / rows;
            const back = index >= columns ? 1 : 0;  // front row is filled first
            const height = Math.min(h - 0.5, 26);
            return {
                x: view.inner.x + side + w * (index % columns + 0.5),
                y: view.inner.y + view.inner.h - 0.5 - back * h,
                width: Math.min(w - 0.8, height * 0.8),
                height,
            };
        }

        function drawRiders(view, car) {
            view.riders.replaceChildren();
            view.riderNodes.clear();
            const drawn = car.load > RIDERS_DRAWN ? RIDERS_DRAWN - 1 : car.load;
            for (let i = 0; i < drawn; i++) {
                const at = riderPlace(view, i, car.load);
                view.riderNodes.set(car.riderIds[i], person(view.riders, at.x, at.y,
                    at.width, at.height, car.riderTo[i], "rider", true));
            }
            if (car.load > drawn) {
                const at = riderPlace(view, drawn, car.load);
                write(view.riders, at.x, at.y - 2, "+" + (car.load - drawn),
                    at.width * 1.1, "more");
            }
        }

        function setArrow(view, direction) {
            const g = geometry;
            const x = g.carW / 2;
            const y = g.indicatorH / 2;
            const r = g.indicatorH * 0.28;
            let points = "";
            if (direction === "UP") points = `${x},${y - r} ${x + r},${y + r} ${x - r},${y + r}`;
            if (direction === "DOWN") points = `${x},${y + r} ${x + r},${y - r} ${x - r},${y - r}`;
            view.arrow.setAttribute("points", points);
        }

        function place(view, at, open) {
            view.at = at;
            view.open = open;
            const y = carTop(at);
            view.body.setAttribute("transform", `translate(${view.x} ${y})`);
            view.cable.setAttribute("y2", y - 2);
            const half = view.inner.w / 2;
            const width = half * (1 - 0.86 * open);
            const left = view.inner.x + width;
            const right = view.inner.x + view.inner.w - width;
            view.doors[0].setAttribute("width", width);
            view.doors[1].setAttribute("x", right);
            view.doors[1].setAttribute("width", width);
            for (const [grip, x] of [[view.grips[0], left - 2], [view.grips[1], right + 2]]) {
                grip.setAttribute("x1", x);
                grip.setAttribute("x2", x);
            }
        }

        function setFault(view, index, faulty) {
            view.body.classList.toggle("fault", faulty);
            view.cable.classList.toggle("fault", faulty);
            layers.shafts.children[index].classList.toggle("fault", faulty);
            view.fault.setAttribute("visibility", faulty ? "visible" : "hidden");
        }

        const indicator = (view, car) => {
            view.floor.textContent = floors[car.floor].label;
            view.load.textContent = car.loadSymbol;
        };

        // Everything exactly as the engine reports it.
        function rest() {
            motion = null;
            layers.walkers.replaceChildren();
            shown.cars.forEach((car, i) => {
                const view = cars[i];
                place(view, position(car, shown.ticksPerFloor), doorTarget(car));
                indicator(view, car);
                for (const rider of view.riderNodes.values()) rider.setAttribute("visibility", "visible");
            });
        }

        function describe(s) {
            const parts = s.cars.map((car, i) => car.state === "OUT_OF_SERVICE"
                ? `E${i + 1} 故障`
                : `E${i + 1} 在 ${floors[car.floor].label}，載 ${car.load} 人`);
            svg.setAttribute("aria-label", `大樓剖面圖。${parts.join("；")}。1F 候梯 ` +
                `${s.floors[0].waiting.length} 人。完整文字資料在「詳細資料」。`);
        }

        // ---- motion between two consecutive ticks --------------------------
        function plan(before, after, starts) {
            const g = geometry;
            const result = { start: null, cars: [], walkers: [] };
            layers.walkers.replaceChildren();
            after.cars.forEach((car, i) => {
                const old = before.cars[i];
                const faulted = car.state === "OUT_OF_SERVICE";
                const to = position(car, after.ticksPerFloor);
                let from = starts[i].at;
                // A failure or any larger jump is not a movement: show it at once.
                if (faulted || Math.abs(to - position(old, before.ticksPerFloor)) >
                    1 / after.ticksPerFloor + 1e-6) from = to;
                const entry = { from, to, openFrom: faulted ? 0 : starts[i].open,
                    openTo: doorTarget(car), old, car, boarding: [] };
                const boarded = [];
                const left = [];
                if (!faulted && !car.moveRemaining) {
                    car.riderIds.forEach((id, k) => {
                        if (!old.riderIds.includes(id)) boarded.push([id, car.riderTo[k]]);
                    });
                    old.riderIds.forEach((id, k) => {
                        if (!car.riderIds.includes(id)) left.push([id, old.riderTo[k]]);
                    });
                }
                const moves = Math.abs(entry.to - entry.from) > 1e-6;
                const doors = Math.abs(entry.openTo - entry.openFrom) > 1e-6;
                const walks = boarded.length + left.length > 0;
                // Phases as fractions of the tick: travel, then doors, then people.
                if (moves && (doors || walks)) {
                    entry.move = [0, 0.4]; entry.door = [0.4, 0.62]; entry.walk = [0.55, 1];
                } else if (moves) {
                    entry.move = [0, 1]; entry.door = [0, 1]; entry.walk = [0, 1];
                } else {
                    entry.move = [0, 0.01];
                    entry.door = entry.openTo > entry.openFrom ? [0, 0.35] : [0, 0.6];
                    entry.walk = doors ? [0.3, 1] : [0, 1];
                }
                const view = cars[i];
                const doorX = view.x + g.carW / 2;
                const ground = floorLine(car.floor) - 1;
                const queue = before.floors[car.floor].queue;
                const add = (list, way) => list.slice(0, RIDERS_DRAWN).forEach(([id, symbol], k) => {
                    const waitedAt = queue.indexOf(id);
                    const outside = way === "in"
                        ? queueX(clamp(waitedAt, 0, g.places - 1))
                        : queueX(Math.min(k, g.places - 1));
                    const walker = person(layers.walkers, 0, 0, g.figureW, g.figureH, symbol,
                        way === "in" ? "queued" : "leaving");
                    walker.setAttribute("visibility", "hidden");
                    result.walkers.push({
                        walker, id, car: i, way, ground,
                        from: way === "in" ? outside : doorX,
                        to: way === "in" ? doorX : outside,
                        delay: list.length > 1 ? 0.4 * k / (Math.min(list.length, RIDERS_DRAWN) - 1) : 0,
                    });
                });
                add(left, "out");
                add(boarded, "in");
                entry.boarding = boarded.map(([id]) => id);
                result.cars.push(entry);
            });
            return result;
        }

        function pose(p) {
            motion.cars.forEach((entry, i) => {
                const view = cars[i];
                const travelled = part(p, entry.move[0], entry.move[1]);
                const opened = part(p, entry.door[0], entry.door[1]);
                place(view, entry.from + (entry.to - entry.from) * travelled,
                    entry.openFrom + (entry.openTo - entry.openFrom) * opened);
                // The display changes when the car gets there, the load when people are in.
                view.floor.textContent = floors[(travelled >= 1 ? entry.car : entry.old).floor].label;
                view.load.textContent = (p >= 1 ? entry.car : entry.old).loadSymbol;
                for (const id of entry.boarding) {
                    const rider = view.riderNodes.get(id);
                    if (rider) rider.setAttribute("visibility", "hidden");
                }
            });
            for (const w of motion.walkers) {
                const entry = motion.cars[w.car];
                const all = part(p, entry.walk[0], entry.walk[1]);
                const own = part(all, w.delay, w.delay + 0.6);
                const rider = w.way === "in" ? cars[w.car].riderNodes.get(w.id) : null;
                if (rider && own >= 1) rider.setAttribute("visibility", "visible");
                // Somebody boarding stays where they queued until they set off; somebody
                // leaving appears when they step out. Both are gone when they arrive.
                const seen = own < 1 && (own > 0 || w.way === "in");
                w.walker.setAttribute("visibility", seen ? "visible" : "hidden");
                w.walker.setAttribute("transform",
                    `translate(${w.from + (w.to - w.from) * own} ${w.ground})`);
            }
        }

        function duration(s) {
            if (reduced.matches) return 0;
            if (s.paused) return STEP_MS;
            const interval = 1000 / s.speed;
            return interval < SHORTEST_MS ? 0 : Math.min(interval, LONGEST_MS);
        }

        function draw(s, animate) {
            const measured = measure(s.cars.length);
            if (!measured) return;
            const rebuilt = !geometry || geometry.key !== measured.key;
            const before = shown;
            const starts = rebuilt ? null : cars.map((view) => ({ at: view.at, open: view.open }));
            if (rebuilt) {
                geometry = measured;
                build();
            }
            shown = s;
            drawFloors(s);
            s.cars.forEach((car, i) => {
                setFault(cars[i], i, car.state === "OUT_OF_SERVICE");
                setArrow(cars[i], car.direction);
                drawRiders(cars[i], car);
            });
            describe(s);
            const time = animate && !rebuilt ? duration(s) : 0;
            if (!time) {
                rest();
                return;
            }
            motion = plan(before, s, starts);
            motion.duration = time;
            pose(0);
        }

        return {
            // runId changes on reset and load: never play movement across it.
            update(s, runId) {
                const oneTick = shown !== null && runId === run && s.tick === shown.tick + 1 &&
                    s.cars.length === shown.cars.length;
                run = runId;
                draw(s, oneTick);
            },
            frame(now) {
                if (!motion) return;
                if (motion.start === null) motion.start = now;
                const p = clamp((now - motion.start) / motion.duration, 0, 1);
                if (p >= 1) rest();
                else pose(p);
            },
            resize() {
                if (!shown) return;
                const measured = measure(shown.cars.length);
                if (measured && (!geometry || measured.key !== geometry.key)) draw(shown, false);
            },
        };
    }

    return { create };
})();
