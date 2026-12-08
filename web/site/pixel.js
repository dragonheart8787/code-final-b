// Pixel art made in code: two bitmap fonts, passengers, speech bubbles, icons
// and the scenery. No image, font or icon file is loaded. Nothing here knows
// anything about the simulation.
"use strict";

window.Pixel = (function () {
    // ---- bitmap fonts: rows from top to bottom, "1" = lit ------------------
    const SMALL = {  // 3 x 5
        0: "111101101101111", 1: "010110010010111", 2: "111001111100111", 3: "111001111001111",
        4: "101101111001001", 5: "111100111001111", 6: "111100111101111", 7: "111001001010010",
        8: "111101111101111", 9: "111101111001111", A: "010101111101101", B: "110101110101110",
        C: "011100100100011", E: "111100110100111", F: "111100110100100", "+": "000010111010000",
        "-": "000000111000000", " ": "000000000000000",
    };
    const LARGE = {  // 5 x 7
        0: "01110100011001110101110011000101110", 1: "00100011000010000100001000010001110",
        2: "01110100010000100010001000100011111", 3: "11110000010000101110000010000111110",
        4: "00010001100101010010111110001000010", 5: "11111100001111000001000011000101110",
        6: "00110010001000011110100011000101110", 7: "11111000010001000100010000100001000",
        8: "01110100011000101110100011000101110", 9: "01110100011000101111000010001001100",
        A: "01110100011000111111100011000110001", B: "11110100011000111110100011000111110",
        C: "01110100011000010000100001000101110", E: "11111100001000011110100001000011111",
        F: "11111100001000011110100001000010000", L: "10000100001000010000100001000011111",
        T: "11111001000010000100001000010000100", V: "10001100011000110001100010101000100",
        "+": "00000001000010011111001000010000000", "-": "00000000000000011111000000000000000",
        " ": "00000000000000000000000000000000000",
    };
    const FONTS = { small: { glyphs: SMALL, w: 3, h: 5 }, large: { glyphs: LARGE, w: 5, h: 7 } };

    const textWidth = (value, font, scale) =>
        Math.max(0, String(value).length * (FONTS[font].w + 1) - 1) * (scale || 1);

    function eachPixel(value, x, y, font, scale, visit) {
        const f = FONTS[font];
        [...String(value)].forEach((character, i) => {
            const bits = f.glyphs[character] || f.glyphs[" "];
            for (let k = 0; k < bits.length; k++) {
                if (bits[k] === "1") {
                    visit(x + (i * (f.w + 1) + k % f.w) * scale, y + Math.floor(k / f.w) * scale);
                }
            }
        });
    }

    // Path data for an SVG <path>, so that text stays crisp at any scale.
    function textPath(value, x, y, font, scale) {
        let d = "";
        eachPixel(value, x, y, font, scale || 1, (px, py) => {
            d += `M${px} ${py}h${scale || 1}v${scale || 1}h-${scale || 1}z`;
        });
        return d;
    }

    function box(ctx, x, y, w, h, colour) {
        ctx.fillStyle = colour;
        ctx.fillRect(Math.round(x), Math.round(y), Math.round(w), Math.round(h));
    }
    const dot = (ctx, x, y, colour) => box(ctx, x, y, 1, 1, colour);
    const drawText = (ctx, value, x, y, font, colour, scale) =>
        eachPixel(value, x, y, font, scale || 1, (px, py) => box(ctx, px, py, scale || 1, scale || 1, colour));

    function canvas(w, h) {
        const c = document.createElement("canvas");
        c.width = w;
        c.height = h;
        return c;
    }
    const cache = new Map();
    function sprite(key, w, h, paint) {
        let url = cache.get(key);
        if (!url) {
            const c = canvas(w, h);
            paint(c.getContext("2d"));
            url = c.toDataURL();
            cache.set(key, url);
        }
        return url;
    }

    // ---- passengers: the look depends only on the passenger number ---------
    const SKIN = ["#f6cfa6", "#e9b489", "#cf9266", "#a66b45"];
    const HAIR = ["#2a1d19", "#4a2c1c", "#7a4a24", "#b9863f", "#d9d3c8", "#1d2233", "#8c3b2b"];
    const SHIRT = ["#2f4a78", "#8a2f3c", "#2f6b52", "#c8873a", "#5b4b8a", "#d9d4c4", "#3d7f95",
        "#b4607a", "#4a4f5e", "#7c8c3f"];
    const TROUSERS = ["#222838", "#3a3330", "#4d5a73", "#55473a", "#1f2d2a"];

    function hash(id) {
        let h = (Number(id) >>> 0) + 0x9e3779b9;
        h = Math.imul(h ^ (h >>> 16), 0x21f0aaad);
        h = Math.imul(h ^ (h >>> 15), 0x735a2d97);
        return (h ^ (h >>> 15)) >>> 0;
    }
    // A fixed number of looks keeps the picture cache bounded in long runs.
    const LOOKS = 96;
    const variant = (id) => hash(id) % LOOKS;
    function look(number) {
        let h = hash(number);
        const pick = (list) => {
            const item = list[h % list.length];
            h = hash(h);
            return item;
        };
        return {
            skin: pick(SKIN), hair: pick(HAIR), shirt: pick(SHIRT), trousers: pick(TROUSERS),
            style: pick([0, 1, 2, 3, 4]),            // short, long, bun, cap, side parting
            extra: pick([0, 0, 1, 2, 3, 4]),         // none, tie, backpack, briefcase, skirt
        };
    }

    function outline(ctx, w, h, colour) {
        const data = ctx.getImageData(0, 0, w, h).data;
        const solid = (x, y) => x >= 0 && y >= 0 && x < w && y < h && data[(y * w + x) * 4 + 3] > 0;
        for (let y = 0; y < h; y++) {
            for (let x = 0; x < w; x++) {
                if (!solid(x, y) && (solid(x - 1, y) || solid(x + 1, y) || solid(x, y - 1) || solid(x, y + 1))) {
                    dot(ctx, x, y, colour);
                }
            }
        }
    }

    const PERSON = { w: 13, h: 18 };
    function person(id) {
        const v = variant(id);
        return sprite("p" + v, PERSON.w, PERSON.h, (ctx) => {
            const p = look(v);
            // legs and shoes
            if (p.extra === 4) {
                box(ctx, 3, 11, 7, 3, p.shirt);
                box(ctx, 2, 13, 9, 1, p.shirt);
                box(ctx, 4, 14, 2, 2, p.skin);
                box(ctx, 7, 14, 2, 2, p.skin);
            } else {
                box(ctx, 4, 12, 2, 4, p.trousers);
                box(ctx, 7, 12, 2, 4, p.trousers);
                box(ctx, 4, 12, 5, 1, p.trousers);
            }
            box(ctx, 3, 16, 3, 1, "#17131a");
            box(ctx, 7, 16, 3, 1, "#17131a");
            // trunk and arms
            box(ctx, 3, 8, 7, 4, p.shirt);
            box(ctx, 2, 8, 1, 4, p.shirt);
            box(ctx, 10, 8, 1, 4, p.shirt);
            dot(ctx, 2, 12, p.skin);
            dot(ctx, 10, 12, p.skin);
            box(ctx, 5, 8, 3, 1, "#efe9dc");
            if (p.extra === 1) box(ctx, 6, 8, 1, 4, "#a8322d");
            // head
            box(ctx, 4, 2, 5, 5, p.skin);
            box(ctx, 5, 7, 3, 1, p.skin);
            dot(ctx, 5, 4, "#1c1512");
            dot(ctx, 7, 4, "#1c1512");
            box(ctx, 4, 1, 5, 2, p.hair);
            if (p.style === 0) box(ctx, 3, 2, 1, 2, p.hair);
            if (p.style === 1) { box(ctx, 3, 2, 1, 6, p.hair); box(ctx, 9, 2, 1, 6, p.hair); }
            if (p.style === 2) { box(ctx, 5, 0, 3, 1, p.hair); box(ctx, 3, 2, 1, 3, p.hair); box(ctx, 9, 2, 1, 3, p.hair); }
            if (p.style === 3) { box(ctx, 4, 1, 5, 2, p.shirt); box(ctx, 8, 2, 3, 1, p.shirt); box(ctx, 3, 3, 1, 1, p.hair); }
            if (p.style === 4) { box(ctx, 3, 2, 1, 3, p.hair); box(ctx, 6, 2, 3, 1, p.hair); dot(ctx, 9, 2, p.hair); }
            if (p.extra === 2) box(ctx, 11, 8, 1, 4, "#b0563a");
            if (p.extra === 3) { box(ctx, 10, 13, 3, 3, "#5a3a22"); dot(ctx, 11, 12, "#2b1c11"); }
            outline(ctx, PERSON.w, PERSON.h, "#241a22");
        });
    }

    // A rider seen through the doors: head, and a chest carrying the symbol of
    // the destination floor.
    const BUST = { w: 7, h: 14 };
    function bust(id, symbol) {
        const v = variant(id);
        return sprite("b" + v + "/" + symbol, BUST.w, BUST.h, (ctx) => {
            const p = look(v);
            box(ctx, 1, 0, 5, 2, p.hair);
            box(ctx, 1, 2, 5, 3, p.skin);
            if (p.style === 1 || p.style === 2) { box(ctx, 0, 1, 1, 5, p.hair); box(ctx, 6, 1, 1, 5, p.hair); }
            if (p.style === 3) box(ctx, 0, 1, 7, 1, p.shirt);
            dot(ctx, 2, 3, "#1c1512");
            dot(ctx, 4, 3, "#1c1512");
            box(ctx, 0, 5, 7, 9, p.shirt);
            dot(ctx, 3, 5, "#efe9dc");
            box(ctx, 1, 6, 5, 7, "#1f1b30");
            drawText(ctx, symbol, 2, 7, "small", "#ffe9a8");
        });
    }

    // ---- speech bubble: direction, destination, face of the waiting time ----
    const BUBBLE = { w: 23, h: 10 };
    const FACE = ["#63c466", "#f2c14e", "#ee6a55"];
    function face(ctx, x, y, level) {
        box(ctx, x + 1, y, 4, 6, FACE[level]);
        box(ctx, x, y + 1, 6, 4, FACE[level]);
        const ink = "#2a1c18";
        dot(ctx, x + 1, y + 1, ink);
        dot(ctx, x + 4, y + 1, ink);
        if (level === 0) { dot(ctx, x + 1, y + 3, ink); dot(ctx, x + 4, y + 3, ink); box(ctx, x + 2, y + 4, 2, 1, ink); }
        if (level === 1) box(ctx, x + 1, y + 4, 4, 1, ink);
        if (level === 2) { box(ctx, x + 2, y + 3, 2, 1, ink); dot(ctx, x + 1, y + 4, ink); dot(ctx, x + 4, y + 4, ink); }
    }
    const ARROW_UP = ["00100", "01110", "11111", "01110", "01110", "00000"];
    function bubble(label, up, level) {
        return sprite(`s${label}${up ? 1 : 0}${level}`, BUBBLE.w, BUBBLE.h, (ctx) => {
            box(ctx, 1, 0, 21, 8, "#2a2236");
            box(ctx, 0, 1, 23, 6, "#2a2236");
            box(ctx, 1, 1, 21, 6, "#f9f3e3");
            box(ctx, 10, 7, 3, 2, "#2a2236");
            box(ctx, 10, 7, 3, 1, "#f9f3e3");
            dot(ctx, 11, 8, "#f9f3e3");
            dot(ctx, 11, 9, "#2a2236");
            const rows = up ? ARROW_UP : [...ARROW_UP].reverse();
            const colour = up ? "#14804a" : "#b53a2a";
            rows.forEach((row, y) => [...row].forEach((bit, x) => {
                if (bit === "1") dot(ctx, 2 + x, 1 + y, colour);
            }));
            drawText(ctx, label, 8, 1, "small", "#231c30");
            face(ctx, 16, 1, level);
        });
    }

    // ---- small icons for the top bar and panels ----------------------------
    const ICONS = {
        pause: ["110011", "110011", "110011", "110011", "110011", "110011", "110011"],
        play: ["1100000", "1111000", "1111110", "1111111", "1111110", "1111000", "1100000"],
        step: ["1000011", "1100011", "1111011", "1111111", "1111011", "1100011", "1000011"],
        minus: ["0000000", "0000000", "1111111", "1111111", "0000000", "0000000", "0000000"],
        plus: ["0011100", "0011100", "1111111", "1111111", "1111111", "0011100", "0011100"],
        reset: ["0011101", "0100011", "1000111", "1000000", "1000001", "0100010", "0011100"],
        clock: ["0011100", "0101010", "1001001", "1001111", "1000001", "0100010", "0011100"],
        hourglass: ["1111111", "0100010", "0010100", "0001000", "0010100", "0101110", "1111111"],
        people: ["0110110", "0110110", "0000000", "1111111", "1111111", "1101011", "1101011"],
        long: ["0001000", "0011100", "0111110", "1111111", "0011100", "0011100", "0011100"],
        done: ["0000000", "0000001", "0000011", "1000110", "1101100", "0111000", "0010000"],
        busy: ["0000011", "0000011", "0011011", "0011011", "1111011", "1111011", "1111011"],
        logo: ["0001000", "0011100", "0111111", "0101101", "0111111", "0101101", "1111111"],
    };
    function icon(name) {
        const rows = ICONS[name];
        const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
        svg.setAttribute("viewBox", "0 0 7 7");
        svg.setAttribute("class", "icon");
        svg.setAttribute("aria-hidden", "true");
        let d = "";
        rows.forEach((row, y) => [...row].forEach((bit, x) => {
            if (bit === "1") d += `M${x} ${y}h1v1h-1z`;
        }));
        const path = document.createElementNS("http://www.w3.org/2000/svg", "path");
        path.setAttribute("d", d);
        svg.appendChild(path);
        return svg;
    }

    // ---- scenery ------------------------------------------------------------
    function random(seed) {
        let s = seed >>> 0;
        return () => {
            s = (s + 0x6d2b79f5) >>> 0;
            let t = Math.imul(s ^ (s >>> 15), 1 | s);
            t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
            return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
        };
    }
    function fade(ctx, x, y, w, h, stops) {
        const g = ctx.createLinearGradient(0, y, 0, y + h);
        stops.forEach(([at, colour]) => g.addColorStop(at, colour));
        ctx.fillStyle = g;
        ctx.fillRect(x, y, w, h);
    }

    function sky(ctx, g) {
        fade(ctx, 0, 0, g.width, g.height,
            [[0, "#141b3c"], [0.42, "#323665"], [0.72, "#7a5884"], [0.9, "#c9776f"], [1, "#e9a66e"]]);
        const r = random(11);
        for (let i = 0; i < 70; i++) {
            dot(ctx, r() * g.width, r() * g.height * 0.35, r() < 0.2 ? "#f4e7c0" : "#8d93c4");
        }
        for (const [colour, top, spread, seed] of [["#3a3a66", 0.42, 0.34, 5], ["#252a4a", 0.6, 0.3, 9]]) {
            const rr = random(seed);
            for (let x = -4; x < g.width;) {
                const w = 14 + Math.floor(rr() * 22);
                const y = Math.floor(g.height * (top + rr() * spread));
                box(ctx, x, y, w, g.height - y, colour);
                box(ctx, x, y, w, 1, "#53527f");
                for (let wy = y + 4; wy < g.height - 12; wy += 5) {
                    for (let wx = x + 2; wx < x + w - 2; wx += 4) {
                        if (rr() < 0.22) box(ctx, wx, wy, 2, 2, rr() < 0.7 ? "#f2c879" : "#9fc4e8");
                    }
                }
                x += w + Math.floor(rr() * 3);
            }
        }
    }

    function blob(ctx, cx, cy, radius, colour) {
        for (let y = -radius; y <= radius; y++) {
            const half = Math.floor(Math.sqrt(radius * radius - y * y));
            box(ctx, cx - half, cy + y, half * 2 + 1, 1, colour);
        }
    }
    function tree(ctx, x, ground, size, seed) {
        const r = random(seed);
        box(ctx, x - 1, ground - size, 3, size, "#3b2a24");
        const crown = ground - size - 4;
        for (const [colour, count, radius, lift] of [["#1e4a3c", 7, 9, 0], ["#2f6a47", 6, 7, 3], ["#4d8c52", 5, 4, 6]]) {
            for (let i = 0; i < count; i++) {
                blob(ctx, x + Math.floor((r() - 0.5) * 18), crown - lift + Math.floor((r() - 0.5) * 14),
                    Math.floor(radius * (0.6 + r() * 0.4)), colour);
            }
        }
        for (let i = 0; i < 26; i++) {
            dot(ctx, x + (r() - 0.5) * 24, crown - 4 + (r() - 0.5) * 20, "#8fbf6a");
        }
    }
    function streetLamp(ctx, x, ground) {
        box(ctx, x, ground - 30, 2, 30, "#1a1c2a");
        box(ctx, x - 3, ground - 36, 8, 7, "#1a1c2a");
        ctx.globalAlpha = 0.18;
        blob(ctx, x + 1, ground - 33, 11, "#ffd98a");
        ctx.globalAlpha = 1;
        box(ctx, x - 2, ground - 35, 6, 5, "#ffe2a0");
    }

    function plant(ctx, x, floor, tall) {
        box(ctx, x, floor - 4, 6, 4, "#8a5638");
        box(ctx, x, floor - 4, 6, 1, "#b0744c");
        blob(ctx, x + 3, floor - 7 - tall, 3, "#2f6a47");
        blob(ctx, x + 1, floor - 6, 2, "#3f8050");
        blob(ctx, x + 5, floor - 7, 2, "#58985a");
        box(ctx, x + 3, floor - 6 - tall, 1, tall + 2, "#2a5a3c");
    }
    function desk(ctx, x, floor) {
        box(ctx, x, floor - 7, 16, 2, "#7a5236");
        box(ctx, x + 1, floor - 5, 1, 5, "#5a3a26");
        box(ctx, x + 14, floor - 5, 1, 5, "#5a3a26");
        box(ctx, x + 4, floor - 13, 8, 5, "#232a3e");
        box(ctx, x + 5, floor - 12, 6, 3, "#7fb8e0");
        box(ctx, x + 7, floor - 8, 2, 1, "#232a3e");
        box(ctx, x + 17, floor - 9, 2, 9, "#33384c");
        box(ctx, x + 17, floor - 5, 6, 2, "#33384c");
    }
    function windowPane(ctx, x, y, w, h) {
        box(ctx, x - 1, y - 1, w + 2, h + 2, "#6b5a52");
        fade(ctx, x, y, w, h, [[0, "#5a6aa8"], [1, "#d89a86"]]);
        for (let i = 2; i < w - 2; i += 5) box(ctx, x + i, y + h - 4 - (i % 3), 3, 4 + (i % 3), "#3f4570");
        for (let i = Math.floor(w / 3); i < w; i += Math.floor(w / 3) + 1) box(ctx, x + i, y, 1, h, "#6b5a52");
    }
    function picture(ctx, x, y) {
        box(ctx, x, y, 9, 7, "#6b4a30");
        box(ctx, x + 1, y + 1, 7, 5, "#d9e3ef");
        box(ctx, x + 1, y + 4, 7, 2, "#5f8f62");
        dot(ctx, x + 6, y + 2, "#f2c14e");
    }
    function shelf(ctx, x, floor) {
        box(ctx, x, floor - 17, 14, 17, "#6a4630");
        const colours = ["#a8322d", "#2f4a78", "#c8873a", "#2f6b52", "#d9d4c4"];
        for (let row = 0; row < 3; row++) {
            for (let i = 0; i < 6; i++) {
                box(ctx, x + 1 + i * 2, floor - 15 + row * 5 + (i % 2), 1, 4 - (i % 2), colours[(i + row) % 5]);
            }
            box(ctx, x + 1, floor - 11 + row * 5, 12, 1, "#432b1d");
        }
    }
    function ceilingLight(ctx, x, y) {
        ctx.globalAlpha = 0.3;
        for (let i = 0; i < 4; i++) box(ctx, x - i * 2, y + 1 + i * 2, 10 + i * 4, 2, "#fff0c0");
        ctx.globalAlpha = 1;
        box(ctx, x, y, 10, 1, "#fff6d4");
        box(ctx, x - 1, y - 1, 12, 1, "#8d7a5a");
    }

    // What is behind the people who wait: glass walls, doors, seats, pictures.
    function hallway(ctx, g, index, from, top, floor) {
        const things = [
            (x) => { windowPane(ctx, x + 2, top + 6, 30, 12); return 38; },
            (x) => { plant(ctx, x + 1, floor, 5); return 11; },
            (x) => {  // office door
                box(ctx, x + 1, floor - 20, 12, 20, "#8d6a4a");
                box(ctx, x + 2, floor - 19, 10, 8, "#b9cbe0");
                dot(ctx, x + 10, floor - 8, "#f2d27a");
                return 18;
            },
            (x) => {  // sofa
                box(ctx, x + 1, floor - 9, 20, 4, "#7a4a52");
                box(ctx, x, floor - 6, 22, 4, "#935c64");
                box(ctx, x + 2, floor - 2, 2, 2, "#3a2a2c");
                box(ctx, x + 18, floor - 2, 2, 2, "#3a2a2c");
                return 28;
            },
            (x) => { picture(ctx, x + 2, top + 8); return 16; },
            (x) => { desk(ctx, x + 1, floor); return 28; },
            (x) => {  // water cooler
                box(ctx, x + 2, floor - 15, 6, 6, "#9fd0ee");
                box(ctx, x + 1, floor - 9, 8, 9, "#d8d4ce");
                dot(ctx, x + 3, floor - 7, "#3a6ea8");
                return 13;
            },
        ];
        let next = index * 3 + 1;
        for (let x = from; x < g.shaftX - 44;) {
            x += things[next % things.length](x) + 3;
            next += (index % 2) ? 3 : 2;
        }
    }

    // One storey of the interior. `floor` = y of the floor surface.
    function storey(ctx, g, index, top, floor) {
        const x = g.interiorX;
        const w = g.shaftX - x;
        fade(ctx, x, top, w, floor - top, [[0, "#f6e2ba"], [1, "#d3b287"]]);
        box(ctx, x, top, w, 2, "#7d6a62");
        box(ctx, x, floor - 2, w, 2, "#9a7452");
        box(ctx, x, floor - 3, w, 1, "#c19b72");
        for (let lx = x + 16; lx < g.shaftX - 14; lx += 44) ceilingLight(ctx, lx, top + 1);
        const wall = g.roomEnd;
        if (index === 0) {  // lobby: glass entrance, sign, planters, queue posts
            box(ctx, x + 3, floor - 21, 24, 21, "#4a4256");
            fade(ctx, x + 5, floor - 19, 20, 19, [[0, "#ffe9b0"], [1, "#c9955c"]]);
            box(ctx, x + 14, floor - 19, 2, 19, "#4a4256");
            box(ctx, x + 12, floor - 10, 1, 4, "#4a4256");
            box(ctx, x + 17, floor - 10, 1, 4, "#4a4256");
            box(ctx, x + 31, floor - 21, 47, 11, "#1c2340");
            box(ctx, x + 31, floor - 21, 47, 1, "#6b739c");
            drawText(ctx, "ELEVATE", x + 34, floor - 19, "large", "#f5dfa4");
            plant(ctx, x + 51, floor, 1);
            for (let px = wall + 6; px < g.shaftX - 4; px += 30) {
                box(ctx, px, floor - 8, 1, 8, "#c9a44e");
                dot(ctx, px, floor - 9, "#f2d27a");
                if (px + 30 < g.shaftX - 4) box(ctx, px + 1, floor - 6, 29, 1, "#9c2f36");
            }
        } else {  // offices and lounges, then the hallway
            const kind = (index * 7) % 4;
            windowPane(ctx, x + 18 + kind * 3, top + 5, 34, 13);
            if (kind === 0) { desk(ctx, x + 8, floor - 2); plant(ctx, x + 62, floor - 2, 3); }
            if (kind === 1) { shelf(ctx, x + 4, floor - 2); desk(ctx, x + 40, floor - 2); }
            if (kind === 2) { plant(ctx, x + 5, floor - 2, 5); desk(ctx, x + 24, floor - 2); desk(ctx, x + 54, floor - 2); }
            if (kind === 3) { desk(ctx, x + 14, floor - 2); shelf(ctx, x + 60, floor - 2); plant(ctx, x + 4, floor - 2, 2); }
            hallway(ctx, g, index, wall + 4, top, floor - 2);
        }
        // partition with a doorway between the rooms and the hallway
        box(ctx, wall, top, 3, floor - top, "#8d7360");
        box(ctx, wall + 1, top, 1, floor - top, "#a98d76");
        // call panel beside the elevators
        box(ctx, g.shaftX - 5, floor - 14, 3, 6, "#4a4256");
        dot(ctx, g.shaftX - 4, floor - 12, "#ffcf6a");
    }

    // Everything that never changes while the window keeps its size.
    function scenery(ctx, g) {
        ctx.imageSmoothingEnabled = false;
        sky(ctx, g);
        const ground = g.height - g.groundH;
        const right = g.shaftX + g.shaftW * g.count;
        // street
        box(ctx, 0, ground + 3, g.width, g.groundH - 3, "#2b2c42");
        box(ctx, 0, ground + 3, g.width, 1, "#7a7590");
        for (let x = 0; x < g.width; x += 12) box(ctx, x, ground + 5, 1, g.groundH - 5, "#3b3c56");

        // shell of the building
        box(ctx, g.left - 4, g.top - 5, right - g.left + 8, ground - g.top + 8, "#20243a");
        box(ctx, g.left - 3, g.top - 4, right - g.left + 6, 4, "#6c7088");
        box(ctx, g.left - 3, g.top - 4, right - g.left + 6, 1, "#a4a7bd");
        for (let i = 0; i < g.floors; i++) {
            const floor = g.floorLine(i);
            const top = floor - g.floorH + g.slab;
            storey(ctx, g, i, top, floor);
            box(ctx, g.left, top - g.slab, g.interiorX - g.left, g.floorH, "#252c4c");
            box(ctx, g.interiorX - 2, top - g.slab, 2, g.floorH, "#12162a");
            box(ctx, g.left - 4, floor, g.shaftX - g.left + 4, 1, "#9ea2b8");
            box(ctx, g.left - 4, floor + 1, g.shaftX - g.left + 4, g.slab - 1, "#4a4f68");
        }

        // shafts: dark, with side columns, guide rails and a lamp per floor
        const bottom = g.floorLine(0);
        for (let i = 0; i < g.count; i++) {
            const x = g.shaftX + i * g.shaftW;
            fade(ctx, x, g.top, g.shaftW, bottom - g.top, [[0, "#1b2033"], [1, "#2c3249"]]);
            box(ctx, x, g.top - 4, 3, bottom - g.top + 4, "#575d76");
            box(ctx, x, g.top - 4, 1, bottom - g.top + 4, "#838aa4");
            for (const rail of [x + 5, x + g.shaftW - 4]) {
                box(ctx, rail, g.top, 1, bottom - g.top, "#8a90a8");
                for (let y = g.top + 6; y < bottom; y += 10) box(ctx, rail - 1, y, 3, 1, "#5d637c");
            }
            for (let f = 0; f < g.floors; f++) {
                box(ctx, x + 3, g.floorLine(f), g.shaftW - 3, 1, "#3d435c");
                box(ctx, x + 1, g.floorLine(f) - 18, 1, 4, "#ffcf78");
            }
        }
        box(ctx, right, g.top - 4, 3, bottom - g.top + 4, "#575d76");
        // machine room with the car number plates
        for (let i = 0; i < g.count; i++) {
            const x = g.shaftX + i * g.shaftW;
            box(ctx, x + 1, 1, g.shaftW - 2, g.top - 5, "#4c5169");
            box(ctx, x + 1, 1, g.shaftW - 2, 1, "#8a90a8");
            box(ctx, x + Math.floor(g.shaftW / 2) - 5, 16, 10, 3, "#2d3145");
            const label = "E" + (i + 1);
            const w = textWidth(label, "large", 1);
            const px = x + Math.floor((g.shaftW - w) / 2);
            box(ctx, px - 4, 3, w + 8, 11, "#10202a");
            drawText(ctx, label, px, 5, "large", "#7ff0c4");
        }
        box(ctx, g.left - 4, bottom + g.slab - 1, right - g.left + 11, 3, "#161a2c");

        // greenery and street lamps on both sides of the building
        tree(ctx, g.left - 16, ground + 3, 30, 21);
        streetLamp(ctx, g.left - 9, ground + 3);
        for (const [dx, size, seed] of [[12, 24, 31], [40, 40, 41], [60, 22, 51]]) {
            if (right + dx - 8 < g.width) tree(ctx, right + dx, ground + 3, size, seed);
        }
        if (right + 28 < g.width) streetLamp(ctx, right + 27, ground + 3);
    }

    return { PERSON, BUST, BUBBLE, textWidth, textPath, person, bust, bubble, icon, scenery };
})();
