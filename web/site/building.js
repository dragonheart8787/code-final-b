// Cross section of the building. The unchanging scenery is painted on a canvas;
// everything that depends on the simulation is SVG on top of it, so that it can
// be read back and compared with the engine snapshot. Both use one grid of art
// units that is scaled to fit the window. Pictures are pixel art; every letter
// and number is real text, so that it stays readable at any scale.
// Presentation only: it never calls the engine, and everything on screen is a
// function of the last snapshot. Motion is played only between two snapshots
// that are exactly one tick apart; any other change is shown at once.
"use strict";

window.BuildingView = (function () {
    const NS = "http://www.w3.org/2000/svg";
    const SLAB = 3;
    const GROUND = 8;
    const ROOF = 34;        // above the top floor: car plates and room for a car there
    const FLOOR = { min: 32, max: 44 };
    // A car is taller than a storey; its bottom is where the engine says it is.
    const CAR = { h: 43, plate: 11, jamb: 3, innerTop: 14, innerH: 26, openWidth: 3 };
    const WIDE = { compact: false, shaft: 60, car: 52, step: 32, bubble: 29, font: 8.4,
        label: 28, left: 26, queue: 190, room: 60 };
    const NARROW = { compact: true, shaft: 50, car: 44, step: 28, bubble: 26, font: 7.6,
        label: 26, left: 0, queue: 108, room: 0 };
    const ROOM_STEP = 11;
    const RIDERS_DRAWN = 10;
    const WAIT_MIDDLE = 60;  // ticks; the upper level is the engine's own threshold
    const STEP_MS = 700;     // one single step while paused
    const SHORTEST_MS = 80;  // faster than this: no motion at all
    const LONGEST_MS = 1000;

    const clamp = (v, low, high) => Math.min(high, Math.max(low, v));
    const part = (p, from, to) => clamp((p - from) / (to - from), 0, 1);

    function node(tag, attributes, parent) {
        const n = document.createElementNS(NS, tag);
        for (const name in attributes) n.setAttribute(name, attributes[name]);
        if (parent) parent.appendChild(n);
        return n;
    }
    const group = (parent, name) => node("g", name ? { class: name } : {}, parent);
    const rect = (parent, x, y, width, height, name) =>
        node("rect", { x, y, width, height, class: name }, parent);
    const picture = (parent, url, x, y, width, height) =>
        node("image", { href: url, x, y, width, height, class: "sprite" }, parent);
    function setWords(t, value) {
        if (t.textContent !== value) t.textContent = value;
        t.setAttribute("data-text", value);
    }
    function words(parent, value, x, y, size, name, anchor) {
        const t = node("text",
            { x, y, "font-size": size, "text-anchor": anchor || "middle", class: name }, parent);
        setWords(t, value);
        return t;
    }

    // Position in floor units (0 = 1F), derived from the engine's timers.
    function position(car, ticksPerFloor) {
        if (!car.moveRemaining) return car.floor;
        const done = (ticksPerFloor - car.moveRemaining) / ticksPerFloor;
        return car.floor + (car.direction === "DOWN" ? -done : done);
    }
    const doorTarget = (car) => (car.state === "DOOR_OPEN" ? 1 : 0);

    function waitLevel(ticks, limit) {
        if (ticks > limit) return 2;
        return ticks >= Math.min(WAIT_MIDDLE, limit) ? 1 : 0;
    }

    // `reserve(compact)` is the CSS width that a panel covers at the right edge.
    function create(svg, back, box, floors, reserve) {
        const Pixel = window.Pixel;
        const reduced = window.matchMedia("(prefers-reduced-motion: reduce)");
        let geometry = null;
        let shown = null;
        let layers = null;
        let cars = [];
        let seats = [];  // per floor: passenger number -> place in the room
        let run = null;
        let motion = null;

        // ---- geometry -------------------------------------------------------
        function measure(count) {
            const cssWidth = Math.floor(box.clientWidth);
            if (!cssWidth) return null;
            const top = box.getBoundingClientRect().top + window.scrollY;
            const available = window.innerHeight - top - 2;
            const compact = cssWidth < 700;
            const k = compact ? NARROW : WIDE;
            const covered = reserve(compact);
            const fullHeight = ROOF + floors.length * FLOOR.min + GROUND;
            const fullWidth = k.left + k.label + k.room + k.queue + count * k.shaft + (compact ? 4 : 18);
            // The whole building is scaled so that it fits in both directions.
            const scale = clamp(Math.min(2, available / fullHeight, (cssWidth - covered) / fullWidth),
                0.6, 2);
            const width = Math.floor(cssWidth / scale);
            const artHeight = Math.floor(available / scale);
            const floorH = clamp(Math.floor((artHeight - ROOF - GROUND) / floors.length),
                FLOOR.min, FLOOR.max);
            const height = Math.max(artHeight, floors.length * floorH + ROOF + GROUND);
            const margin = Math.ceil(covered / scale) + (compact ? 1 : 12);
            const shaftX = width - margin - 3 - count * k.shaft;
            const interiorX = k.left + k.label;
            const roomEnd = compact ? interiorX
                : interiorX + Math.round(clamp((shaftX - interiorX) * 0.2, k.room, 90));
            const queueEnd = shaftX - (compact ? 1 : 5);
            return Object.assign({}, k, {
                key: [width, height, count, margin, floorH, scale.toFixed(4)].join("x"),
                scale, width, height, count, floors: floors.length, floorH, slab: SLAB,
                groundH: GROUND, interiorX, shaftX, shaftW: k.shaft, roomEnd, queueEnd,
                top: height - GROUND - floors.length * floorH,
                floorLine: (f) => height - GROUND - SLAB - f * floorH,
                places: Math.max(1, Math.floor((queueEnd - roomEnd - 22) / k.step)),
                seats: compact ? 0 : Math.max(1, Math.floor((roomEnd - interiorX - 18) / ROOM_STEP)),
            });
        }

        const queueCentre = (index) => geometry.queueEnd - geometry.step * (index + 0.5);
        const shaftLeft = (car) => geometry.shaftX + car * geometry.shaft;

        function gradient(defs, id, stops) {
            const g = node("linearGradient", { id, x1: 0, y1: 0, x2: 0, y2: 1 }, defs);
            stops.forEach(([offset, colour]) => node("stop", { offset, "stop-color": colour }, g));
        }

        // ---- parts that only change with the window --------------------------
        function build() {
            const g = geometry;
            back.width = g.width;
            back.height = g.height;
            back.style.width = g.width * g.scale + "px";
            back.style.height = g.height * g.scale + "px";
            Pixel.scenery(back.getContext("2d"), g);

            svg.setAttribute("width", g.width * g.scale);
            svg.setAttribute("height", g.height * g.scale);
            svg.setAttribute("viewBox", `0 0 ${g.width} ${g.height}`);
            svg.setAttribute("data-scale", g.scale);
            svg.replaceChildren();
            layers = { back: group(svg), floors: group(svg), calls: group(svg), cars: group(svg),
                walkers: group(svg) };
            const defs = node("defs", {}, layers.back);
            gradient(defs, "metal", [[0, "#e2e6ee"], [0.35, "#a7aebe"], [1, "#5f6577"]]);
            gradient(defs, "warm", [[0, "#fff3c4"], [1, "#dcae6c"]]);
            const tints = group(layers.back, "shaft-tints");
            for (let i = 0; i < g.count; i++) {
                rect(tints, shaftLeft(i) + 3, g.top, g.shaft - 3, g.floorLine(0) - g.top, "shaft-back");
                words(layers.back, "E" + (i + 1), shaftLeft(i) + g.shaft / 2 + 1, 12, 10, "shaft-name");
            }
            for (let f = 0; f < floors.length; f++) {
                const y = g.floorLine(f);
                node("line", { x1: 0, y1: y, x2: g.width, y2: y, class: "slab" }, layers.back);
                words(layers.back, floors[f].label, g.left + (g.label - 2) / 2,
                    y - g.floorH + SLAB + (g.compact ? 10 : 13), g.compact ? 9.5 : 14, "floor-name");
            }
            if (!g.compact && g.roomEnd - g.interiorX >= 56) {
                words(layers.back, "ELEVATE", g.interiorX + 43, g.floorLine(0) - 10.5, 5.8, "sign");
            }
            seats = floors.map(() => new Map());
            cars = [];
            for (let i = 0; i < g.count; i++) cars.push(buildCar(i));
        }

        function buildCar(index) {
            const g = geometry;
            const w = g.car;
            const x = shaftLeft(index) + (g.shaft - w) / 2 + 1;
            const cable = node("line", { x1: x + w / 2, y1: 16, x2: x + w / 2, y2: g.top,
                class: "cable" }, layers.cars);
            const body = group(layers.cars, "car-body");
            const inner = w - CAR.jamb * 2;
            const floorOfCar = CAR.innerTop + CAR.innerH;
            rect(body, 1, 0, w - 2, CAR.plate + 1, "car-plate");
            const floor = words(body, "", 4, 9, 9, "indicator", "start");
            const arrow = node("path", { class: "indicator-arrow", d: "" }, body);
            const load = words(body, "", w - 4, 9, 9, "indicator", "end");
            // metal frame, ceiling lamp, back wall and floor
            rect(body, 0, CAR.plate, w, CAR.h - CAR.plate, "car-frame");
            rect(body, 1, CAR.plate + 0.7, w - 2, 0.8, "car-shine");
            rect(body, CAR.jamb, CAR.innerTop, inner, CAR.innerH, "car-inside");
            for (let k = 1; k < 3; k++) {
                rect(body, CAR.jamb + (inner * k) / 3, CAR.innerTop, 0.7, CAR.innerH, "car-panel");
            }
            rect(body, w / 2 - 9, CAR.plate + 1.6, 18, 1.6, "car-lamp");
            rect(body, w / 2 - 12, CAR.innerTop, 24, 2.4, "car-glow");
            rect(body, -1, floorOfCar, w + 2, CAR.h - floorOfCar, "car-floor");
            rect(body, 0, floorOfCar, w, 0.8, "car-shine");
            const riders = group(body, "heads");
            const half = inner / 2;
            const doors = [rect(body, CAR.jamb, CAR.innerTop, half, CAR.innerH, "door"),
                rect(body, CAR.jamb + half, CAR.innerTop, half, CAR.innerH, "door")];
            const edges = [rect(body, 0, CAR.innerTop, 1.3, CAR.innerH, "door-edge"),
                rect(body, 0, CAR.innerTop, 1.3, CAR.innerH, "door-edge")];
            // destinations are written above the doors: a seam never hides them
            const tags = group(body, "tags");
            const fault = group(body, "fault-mark");
            for (let sx = 2; sx < w - 6; sx += 7) {
                node("path", { d: `M${sx} ${CAR.h}l2.4 -3h3l-2.4 3z`, class: "hazard" }, fault);
            }
            rect(fault, w / 2 - 15, CAR.innerTop + 6, 30, 14, "fault-plate");
            words(fault, "故障", w / 2, CAR.innerTop + 17, 11, "fault-text");
            return { x, w, inner, body, cable, floor, arrow, load, riders, tags, doors, edges, fault,
                at: 0, open: 0, nodes: new Map() };
        }

        // ---- people ---------------------------------------------------------
        function speech(parent, x, y, to, up, level) {
            const g = geometry;
            const w = g.bubble;
            const bubble = group(parent, "bubble");
            bubble.setAttribute("transform", `translate(${x} ${y})`);
            node("rect", { x: 0, y: 0, width: w, height: 11, rx: 2.5, class: "bubble-box" }, bubble);
            node("path", { d: `M${w / 2 - 2} 10.7l2 2.3l2 -2.3z`, class: "bubble-tail" }, bubble);
            const at = g.compact ? 3.6 : 4.6;
            const arrow = up
                ? `M${at} 2l2.6 3.2h-1.6v3.8h-2v-3.8h-1.6z`
                : `M${at} 9l2.6 -3.2h-1.6v-3.8h-2v3.8h-1.6z`;
            node("path", { d: arrow, class: up ? "way up" : "way down" }, bubble);
            const face = g.compact ? 6.6 : 7.4;
            words(bubble, floors[to].label, (at + 2.4 + w - face - 1.6) / 2, 8.4, g.font, "bubble-text");
            picture(bubble, Pixel.face(level), w - face - 1.2, (11 - face) / 2, face, face);
        }

        function drawQueue(s, floor, f) {
            const g = geometry;
            const ground = g.floorLine(f);
            const total = floor.waiting.length;
            const places = Math.min(total, g.places);
            for (let i = 0; i < places; i++) {
                const symbol = floor.waiting[i];
                const to = floors.findIndex((entry) => entry.symbol === symbol);
                const centre = queueCentre(i);
                const level = waitLevel(floor.waited[i], s.starvationThreshold);
                const who = group(layers.floors, "person queued");
                who.setAttribute("data-to", symbol);
                who.setAttribute("data-x", centre);
                who.setAttribute("data-y", ground);
                who.setAttribute("data-level", level);
                picture(who, Pixel.person(floor.queue[i]), centre - 6.5, ground - Pixel.PERSON.h,
                    Pixel.PERSON.w, Pixel.PERSON.h);
                speech(who, centre - g.bubble / 2, ground - Pixel.PERSON.h - 12.5, to, to > f, level);
            }
            if (total > places) {
                const x = queueCentre(places - 1) - g.step / 2 - 11;
                rect(layers.floors, x - 10, ground - 14, 20, 12, "count-plate");
                words(layers.floors, "+" + (total - places), x, ground - 5, g.compact ? 8 : 9, "more")
                    .setAttribute("data-y", ground);
            }
        }

        // People keep their place in the room for as long as they stay there.
        function drawStaying(floor, f) {
            const g = geometry;
            const ground = g.floorLine(f);
            if (g.compact) {  // no rooms on a small screen: the number only
                words(layers.floors, "停" + floor.staying, 2, ground - 2, 7,
                    floor.staying ? "staying-count" : "staying-count none", "start")
                    .setAttribute("data-y", ground);
                return;
            }
            const taken = seats[f];
            const present = new Set(floor.stayingIds);
            for (const id of [...taken.keys()]) if (!present.has(id)) taken.delete(id);
            const used = new Set(taken.values());
            for (const id of floor.stayingIds) {
                if (taken.has(id) || used.size >= g.seats) continue;
                let seat = (id * 5) % g.seats;
                while (used.has(seat)) seat = (seat + 1) % g.seats;
                taken.set(id, seat);
                used.add(seat);
            }
            for (const [id, seat] of [...taken].sort((a, b) => a[1] - b[1])) {
                const who = group(layers.floors, "person staying-person");
                who.setAttribute("data-y", ground);
                picture(who, Pixel.person(id), g.interiorX + 3 + seat * ROOM_STEP,
                    ground - Pixel.PERSON.h - 1, Pixel.PERSON.w, Pixel.PERSON.h);
            }
            const others = floor.staying - taken.size;
            if (others > 0) {
                const x = g.roomEnd - 11;
                rect(layers.floors, x - 8, ground - 27, 16, 9, "count-plate");
                words(layers.floors, "+" + others, x, ground - 20, 7.5, "staying-more")
                    .setAttribute("data-y", ground);
            }
        }

        function drawFloors(s) {
            const g = geometry;
            layers.floors.replaceChildren();
            layers.calls.replaceChildren();
            s.floors.forEach((floor, f) => {
                const y = g.floorLine(f);
                drawStaying(floor, f);
                drawQueue(s, floor, f);
                const lampX = g.compact ? 2 : g.left + 3;
                const lampY = g.compact ? y - g.floorH / 2 - 2 : y - 11;
                rect(layers.floors, lampX, lampY, g.compact ? 5 : 6, g.compact ? 5 : 6,
                    floor.waiting.length ? "lamp lit" : "lamp");
                if (floor.assignee > 0) {
                    words(layers.floors, "E" + floor.assignee, lampX + (g.compact ? 7 : 9),
                        lampY + (g.compact ? 5 : 6), g.compact ? 7 : 7.5, "assignee", "start")
                        .setAttribute("data-y", y);
                }
            });
            s.cars.forEach((car, i) => {
                for (const symbol of car.calls) {
                    const f = floors.findIndex((entry) => entry.symbol === symbol);
                    rect(layers.calls, shaftLeft(i) + g.shaft - 8.5,
                        g.floorLine(f) - Math.round(g.floorH / 2), 3, 3, "call-mark");
                }
            });
        }

        // ---- cars -----------------------------------------------------------
        function fillCar(view, car, index) {
            const m = view.w / 2 + 0.5;
            let arrow = "";
            if (car.direction === "UP") arrow = `M${m} 3l4 5h-8z`;
            if (car.direction === "DOWN") arrow = `M${m} 9l4 -5h-8z`;
            view.arrow.setAttribute("d", arrow);
            view.arrow.setAttribute("class",
                "indicator-arrow " + (car.direction === "DOWN" ? "down" : "up"));

            const g = geometry;
            view.riders.replaceChildren();
            view.tags.replaceChildren();
            view.nodes.clear();
            const cell = view.inner / 5;
            const drawn = Math.min(car.load, RIDERS_DRAWN);
            for (let i = 0; i < drawn; i++) {
                const centre = CAR.jamb + cell * (i % 5 + 0.5);
                const bottom = CAR.innerTop + CAR.innerH - (i < 5 ? 0 : 13);
                const id = car.riderIds[i];
                const who = group(null, "person rider");
                who.setAttribute("data-to", car.riderTo[i]);
                who.setAttribute("data-order", i);
                picture(who, Pixel.head(id), centre - 3.5, bottom - 13, 7, 5.2);
                node("rect", { x: centre - cell / 2 + 0.2, y: bottom - 8, width: cell - 0.4, height: 8,
                    fill: Pixel.shirt(id) }, who);
                // the back row is drawn first, so that the front row stands before it
                view.riders.insertBefore(who, i < 5 ? null : view.riders.firstChild);
                const tag = group(view.tags, "rider-tag");
                tag.setAttribute("data-order", i);
                rect(tag, centre - cell / 2 + 0.6, bottom - 7.6, cell - 1.2, 7.4, "tag-box");
                words(tag, car.riderTo[i], centre, bottom - 1.3, g.font, "tag-text");
                view.nodes.set(id, [who, tag]);
            }

            const faulty = car.state === "OUT_OF_SERVICE";
            view.body.classList.toggle("fault", faulty);
            view.cable.classList.toggle("fault", faulty);
            layers.back.querySelector(".shaft-tints").children[index].classList.toggle("fault", faulty);
            view.fault.setAttribute("visibility", faulty ? "visible" : "hidden");
        }

        const showRider = (view, id, visible) => {
            for (const n of view.nodes.get(id) || []) {
                n.setAttribute("visibility", visible ? "visible" : "hidden");
            }
        };

        // Height of the car and how far its doors are open (0 closed, 1 open).
        function place(view, at, open) {
            view.at = at;
            view.open = open;
            const y = geometry.floorLine(at) - CAR.h;
            view.body.setAttribute("transform", `translate(${view.x} ${y})`);
            view.cable.setAttribute("y2", y);
            const half = view.inner / 2;
            const width = half - (half - CAR.openWidth) * open;
            const right = CAR.jamb + view.inner - width;
            view.doors[0].setAttribute("width", width);
            view.doors[1].setAttribute("x", right);
            view.doors[1].setAttribute("width", width);
            view.edges[0].setAttribute("x", CAR.jamb + width - 1.3);
            view.edges[1].setAttribute("x", right);
        }

        // Everything exactly as the engine reports it.
        function rest() {
            motion = null;
            layers.walkers.replaceChildren();
            shown.cars.forEach((car, i) => {
                const view = cars[i];
                place(view, position(car, shown.ticksPerFloor), doorTarget(car));
                setWords(view.floor, floors[car.floor].label);
                setWords(view.load, car.loadSymbol);
                for (const id of view.nodes.keys()) showRider(view, id, true);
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
                    car.riderIds.forEach((id) => { if (!old.riderIds.includes(id)) boarded.push(id); });
                    old.riderIds.forEach((id) => { if (!car.riderIds.includes(id)) left.push(id); });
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
                const doorX = view.x + view.w / 2;
                const ground = g.floorLine(car.floor);
                const queue = before.floors[car.floor].queue;
                const add = (list, way) => list.slice(0, RIDERS_DRAWN).forEach((id, k) => {
                    const waitedAt = queue.indexOf(id);
                    const outside = way === "in"
                        ? queueCentre(clamp(waitedAt, 0, g.places - 1))
                        : queueCentre(Math.min(k, g.places - 1));
                    const walker = group(layers.walkers, "walker " + way);
                    picture(walker, Pixel.person(id), -6.5, -Pixel.PERSON.h, Pixel.PERSON.w, Pixel.PERSON.h);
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
                entry.boarding = boarded;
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
                setWords(view.floor, floors[(travelled >= 1 ? entry.car : entry.old).floor].label);
                setWords(view.load, (p >= 1 ? entry.car : entry.old).loadSymbol);
                for (const id of entry.boarding) showRider(view, id, false);
            });
            for (const w of motion.walkers) {
                const entry = motion.cars[w.car];
                const own = part(part(p, entry.walk[0], entry.walk[1]), w.delay, w.delay + 0.6);
                if (w.way === "in" && own >= 1) showRider(cars[w.car], w.id, true);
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
            s.cars.forEach((car, i) => fillCar(cars[i], car, i));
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
                const same = runId === run;
                const oneTick = same && shown !== null && s.tick === shown.tick + 1 &&
                    s.cars.length === shown.cars.length;
                if (!same) seats = floors.map(() => new Map());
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

    return { create, WAIT_MIDDLE };
})();
