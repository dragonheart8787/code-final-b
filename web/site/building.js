// Cross section of the building. The unchanging scenery is painted on a canvas;
// everything that depends on the simulation is SVG on top of it, so that it can
// be read back and compared with the engine snapshot. Both use the same grid:
// one art pixel is SCALE CSS pixels.
// Presentation only: it never calls the engine, and everything on screen is a
// function of the last snapshot. Stage 1: still pictures, no motion yet.
"use strict";

window.BuildingView = (function () {
    const NS = "http://www.w3.org/2000/svg";
    const SCALE = 2;
    const SLAB = 3;
    const GROUND = 8;
    const SHAFT = 48;
    const CAR = { w: 40, h: 43, plate: 11 };  // taller than a storey
    const DOOR = { half: 18, open: 1 };  // open: only the edge stays in sight
    const QUEUE_STEP = 24;
    const ROOM_STEP = 11;
    const RIDERS_DRAWN = 10;
    const WAIT_MIDDLE = 60;  // ticks; the upper level is the engine's own threshold

    const clamp = (v, low, high) => Math.min(high, Math.max(low, v));

    function node(tag, attributes, parent) {
        const n = document.createElementNS(NS, tag);
        for (const name in attributes) n.setAttribute(name, attributes[name]);
        if (parent) parent.appendChild(n);
        return n;
    }
    const group = (parent, name) => node("g", name ? { class: name } : {}, parent);
    const rect = (parent, x, y, width, height, name) =>
        node("rect", { x, y, width, height, class: name }, parent);
    const picture = (parent, url, x, y, size) => node("image",
        { href: url, x, y, width: size.w, height: size.h, class: "sprite" }, parent);

    // Pixel lettering that still carries its text.
    function setLettering(path, value, x, y, font, scale) {
        path.setAttribute("d", window.Pixel.textPath(value, x, y, font, scale));
        path.setAttribute("data-text", value);
    }
    function lettering(parent, value, x, y, font, scale, name) {
        const path = node("path", { class: name }, parent);
        setLettering(path, value, x, y, font, scale);
        return path;
    }

    // Position in floor units (0 = 1F), derived from the engine's timers.
    function position(car, ticksPerFloor) {
        if (!car.moveRemaining) return car.floor;
        const done = (ticksPerFloor - car.moveRemaining) / ticksPerFloor;
        return car.floor + (car.direction === "DOWN" ? -done : done);
    }

    function waitLevel(ticks, limit) {
        if (ticks > limit) return 2;
        return ticks >= Math.min(WAIT_MIDDLE, limit) ? 1 : 0;
    }

    // `reserve` returns the CSS width that a panel covers at the right edge.
    function create(svg, back, box, floors, reserve) {
        const Pixel = window.Pixel;
        let geometry = null;
        let shown = null;
        let layers = null;
        let cars = [];
        let seats = [];  // per floor: passenger number -> place in the room
        let run = null;

        function measure(count) {
            const cssWidth = Math.floor(box.clientWidth);
            if (!cssWidth) return null;
            const top = box.getBoundingClientRect().top + window.scrollY;
            const width = Math.floor(cssWidth / SCALE);
            const room = Math.floor((window.innerHeight - top - 2) / SCALE);
            // room above the top floor for a car that stands there, and for its label
            const floorH = clamp(Math.floor((room - GROUND - 32) / floors.length), 30, 40);
            const height = Math.max(room, floorH * floors.length + GROUND + 32);
            const left = 26;  // room for the tree beside the building
            const interiorX = left + 28;
            const margin = Math.ceil(reserve() / SCALE) + 4;
            const shaftX = width - margin - 3 - count * SHAFT;
            const roomEnd = interiorX + Math.round(clamp((shaftX - interiorX) * 0.26, 82, 100));
            return {
                key: [width, height, count, margin].join("x"), width, height, count,
                floors: floors.length, floorH, slab: SLAB, groundH: GROUND, left, interiorX,
                shaftX, shaftW: SHAFT, roomEnd, top: height - GROUND - floors.length * floorH,
                floorLine: (f) => height - GROUND - SLAB - f * floorH,
                queueEnd: shaftX - 6,
                places: Math.max(1, Math.floor((shaftX - 6 - roomEnd - 24) / QUEUE_STEP)),
                seats: Math.max(1, Math.floor((roomEnd - interiorX - 20) / ROOM_STEP)),
            };
        }

        const queueCentre = (index) => geometry.queueEnd - QUEUE_STEP * (index + 0.5);
        const shaftLeft = (car) => geometry.shaftX + car * SHAFT;

        function gradient(defs, id, stops) {
            const g = node("linearGradient", { id, x1: 0, y1: 0, x2: 0, y2: 1 }, defs);
            stops.forEach(([offset, colour]) => node("stop", { offset, "stop-color": colour }, g));
        }

        function build() {
            const g = geometry;
            back.width = g.width;
            back.height = g.height;
            back.style.width = g.width * SCALE + "px";
            back.style.height = g.height * SCALE + "px";
            Pixel.scenery(back.getContext("2d"), g);

            svg.setAttribute("width", g.width * SCALE);
            svg.setAttribute("height", g.height * SCALE);
            svg.setAttribute("viewBox", `0 0 ${g.width} ${g.height}`);
            svg.replaceChildren();
            layers = { back: group(svg), floors: group(svg), calls: group(svg), cars: group(svg),
                walkers: group(svg) };
            const defs = node("defs", {}, layers.back);
            gradient(defs, "metal", [[0, "#c3c8d4"], [0.5, "#858b9d"], [1, "#5b6072"]]);
            gradient(defs, "warm", [[0, "#fff1bd"], [1, "#d9a865"]]);
            const tints = group(layers.back, "shaft-tints");
            for (let i = 0; i < g.count; i++) {
                rect(tints, shaftLeft(i) + 3, g.top, SHAFT - 3, g.floorLine(0) - g.top, "shaft-back");
            }
            for (let f = 0; f < floors.length; f++) {
                const y = g.floorLine(f);
                node("line", { x1: 0, y1: y, x2: g.width, y2: y, class: "slab" }, layers.back);
                const label = floors[f].label;
                const x = g.left + Math.round((26 - Pixel.textWidth(label, "large", 2)) / 2);
                lettering(layers.back, label, x, y - g.floorH + SLAB + 3, "large", 2, "floor-name");
            }
            seats = floors.map(() => new Map());
            cars = [];
            for (let i = 0; i < g.count; i++) cars.push(buildCar(i));
        }

        function buildCar(index) {
            const x = shaftLeft(index) + 6;
            const cable = node("line", { x1: x + CAR.w / 2, y1: geometry.top - 4, x2: x + CAR.w / 2,
                y2: geometry.top, class: "cable" }, layers.cars);
            const body = group(layers.cars, "car-body");
            const inside = CAR.h - CAR.plate - 3;
            rect(body, 0, CAR.plate, CAR.w, CAR.h - CAR.plate, "car-frame");
            rect(body, -1, CAR.h - 1, CAR.w + 2, 2, "car-sill");
            rect(body, 1, 0, CAR.w - 2, CAR.plate + 1, "car-plate");
            const floor = lettering(body, "", 3, 3, "large", 1, "indicator");
            const arrow = node("path", { class: "indicator-arrow", d: "" }, body);
            const load = lettering(body, "", 0, 3, "large", 1, "indicator");
            rect(body, 2, CAR.plate + 2, CAR.w - 4, inside, "car-inside");
            for (const lx of [7, 18, 29]) rect(body, lx, CAR.plate + 2, 4, 1, "car-light");
            const riders = group(body);
            const doors = [rect(body, 2, CAR.plate + 2, DOOR.half, inside, "door"),
                rect(body, CAR.w / 2, CAR.plate + 2, DOOR.half, inside, "door")];
            const edges = [rect(body, 0, CAR.plate + 2, 1, inside, "door-edge"),
                rect(body, 0, CAR.plate + 2, 1, inside, "door-edge")];
            const fault = group(body, "fault-mark");
            for (let sx = 2; sx < CAR.w - 6; sx += 7) {
                node("path", { d: `M${sx} ${CAR.h - 1}l3 -4h3l-3 4z`, class: "hazard" }, fault);
            }
            rect(fault, 6, CAR.plate + 9, CAR.w - 12, 13, "fault-plate");
            const words = node("text", { x: CAR.w / 2, y: CAR.plate + 19.5, "font-size": 11,
                "text-anchor": "middle", class: "fault-text" }, fault);
            words.textContent = "故障";
            return { x, body, cable, floor, arrow, load, riders, doors, edges, fault };
        }

        // ---- people ---------------------------------------------------------
        function drawQueue(s, floor, f) {
            const g = geometry;
            const ground = g.floorLine(f);
            const total = floor.waiting.length;
            const places = Math.min(total, g.places);
            for (let i = 0; i < places; i++) {
                const symbol = floor.waiting[i];
                const to = floors.findIndex((entry) => entry.symbol === symbol);
                const x = Math.round(queueCentre(i)) - 7;
                const level = waitLevel(floor.waited[i], s.starvationThreshold);
                const who = group(layers.floors, "person queued");
                who.setAttribute("data-to", symbol);
                who.setAttribute("data-x", x);
                who.setAttribute("data-y", ground);
                who.setAttribute("data-level", level);
                picture(who, Pixel.person(floor.queue[i]), x, ground - Pixel.PERSON.h, Pixel.PERSON);
                picture(who, Pixel.bubble(floors[to].label, to > f, level), x - 5,
                    ground - Pixel.PERSON.h - Pixel.BUBBLE.h + 1, Pixel.BUBBLE);
            }
            if (total > places) {
                const value = "+" + (total - places);
                const width = Pixel.textWidth(value, "large", 1);
                const x = Math.round(queueCentre(places - 1)) - 15 - width;
                rect(layers.floors, x - 3, ground - 14, width + 6, 11, "count-plate");
                lettering(layers.floors, value, x, ground - 12, "large", 1, "more")
                    .setAttribute("data-y", ground);
            }
        }

        // People keep their place in the room for as long as they stay there.
        function drawStaying(floor, f) {
            const g = geometry;
            const ground = g.floorLine(f);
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
                const x = g.interiorX + 3 + seat * ROOM_STEP;
                const who = group(layers.floors, "person staying-person");
                who.setAttribute("data-y", ground);
                picture(who, Pixel.person(id), x, ground - Pixel.PERSON.h - 1, Pixel.PERSON);
            }
            const others = floor.staying - taken.size;
            if (others > 0) {
                const value = "+" + others;
                const width = Pixel.textWidth(value, "small", 1);
                const x = g.roomEnd - width - 3;
                rect(layers.floors, x - 2, ground - 10, width + 4, 8, "count-plate");
                lettering(layers.floors, value, x, ground - 8, "small", 1, "staying-more")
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
                const lampY = y - g.floorH + SLAB + 20;
                rect(layers.floors, g.left + 3, lampY - 1, 6, 6, floor.waiting.length ? "lamp lit" : "lamp");
                if (floor.assignee > 0) {
                    lettering(layers.floors, "E" + floor.assignee, g.left + 13, lampY - 1, "small", 1,
                        "assignee").setAttribute("data-y", y);
                }
            });
            s.cars.forEach((car, i) => {
                for (const symbol of car.calls) {
                    const f = floors.findIndex((entry) => entry.symbol === symbol);
                    rect(layers.calls, shaftLeft(i) + SHAFT - 14, g.floorLine(f) - Math.round(g.floorH / 2),
                        3, 3, "call-mark");
                }
            });
        }

        // ---- cars -----------------------------------------------------------
        function drawCar(view, car, index, ticksPerFloor) {
            const y = geometry.floorLine(position(car, ticksPerFloor)) - CAR.h;
            view.body.setAttribute("transform", `translate(${view.x} ${y})`);
            view.cable.setAttribute("y2", y);

            setLettering(view.floor, floors[car.floor].label, 3, 3, "large", 1);
            setLettering(view.load, car.loadSymbol, CAR.w - 8, 3, "large", 1);
            const m = 21;
            let arrow = "";
            if (car.direction === "UP") arrow = `M${m} 4h1v1h1v1h1v1h1v2h-7v-2h1v-1h1v-1h1z`;
            if (car.direction === "DOWN") arrow = `M${m - 3} 4h7v2h-1v1h-1v1h-1v1h-1v-1h-1v-1h-1v-1h-1z`;
            view.arrow.setAttribute("d", arrow);
            view.arrow.setAttribute("class",
                "indicator-arrow " + (car.direction === "DOWN" ? "down" : "up"));

            view.riders.replaceChildren();
            const drawn = Math.min(car.load, RIDERS_DRAWN);
            for (let i = 0; i < drawn; i++) {
                const x = 2 + (i % 5) * 7;
                const top = CAR.h - 1 - Pixel.BUST.h - (i < 5 ? 0 : 13);
                const who = group(null, "person rider");
                who.setAttribute("data-to", car.riderTo[i]);
                who.setAttribute("data-order", i);
                picture(who, Pixel.bust(car.riderIds[i], car.riderTo[i]), x, top, Pixel.BUST);
                // the back row is drawn first, so that the front row stands before it
                view.riders.insertBefore(who, i < 5 ? null : view.riders.firstChild);
            }

            const width = car.state === "DOOR_OPEN" ? DOOR.open : DOOR.half;
            view.body.classList.toggle("open", car.state === "DOOR_OPEN");
            const right = CAR.w - 2 - width;
            view.doors[0].setAttribute("width", width);
            view.doors[1].setAttribute("x", right);
            view.doors[1].setAttribute("width", width);
            view.edges[0].setAttribute("x", 2 + width - 1);
            view.edges[1].setAttribute("x", right);

            const faulty = car.state === "OUT_OF_SERVICE";
            view.body.classList.toggle("fault", faulty);
            view.cable.classList.toggle("fault", faulty);
            layers.back.querySelector(".shaft-tints").children[index].classList.toggle("fault", faulty);
            view.fault.setAttribute("visibility", faulty ? "visible" : "hidden");
        }

        function describe(s) {
            const parts = s.cars.map((car, i) => car.state === "OUT_OF_SERVICE"
                ? `E${i + 1} 故障`
                : `E${i + 1} 在 ${floors[car.floor].label}，載 ${car.load} 人`);
            svg.setAttribute("aria-label", `大樓剖面圖。${parts.join("；")}。1F 候梯 ` +
                `${s.floors[0].waiting.length} 人。完整文字資料在「詳細資料」。`);
        }

        function draw(s) {
            const measured = measure(s.cars.length);
            if (!measured) return;
            if (!geometry || geometry.key !== measured.key) {
                geometry = measured;
                build();
            }
            shown = s;
            drawFloors(s);
            s.cars.forEach((car, i) => drawCar(cars[i], car, i, s.ticksPerFloor));
            describe(s);
        }

        return {
            // runId changes on reset and load: places in the rooms are dealt again.
            update(s, runId) {
                if (runId !== run) seats = floors.map(() => new Map());
                run = runId;
                draw(s);
            },
            frame() {},
            resize() {
                if (!shown) return;
                const measured = measure(shown.cars.length);
                if (measured && (!geometry || measured.key !== geometry.key)) draw(shown);
            },
        };
    }

    return { create, WAIT_MIDDLE };
})();
