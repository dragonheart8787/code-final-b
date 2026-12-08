// Native build vs WebAssembly build: the same command script must produce the
// same output, line by line (state hashes, save files, snapshots).
//
//   node web/test/consistency.mjs --wasm <dir with elevate.js> \
//        --native <elevate_web_replay> [--cli <elevate_cli>] [--inject-mismatch]
//
// Exit code 0 only when every line is identical. --inject-mismatch feeds the
// native side one different seed to prove that a difference is detected.
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createRequire } from "node:module";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

const args = process.argv.slice(2);
const option = (name) => {
    const i = args.indexOf(name);
    return i >= 0 ? args[i + 1] : undefined;
};
const wasmDir = option("--wasm");
const nativePath = option("--native");
const cliPath = option("--cli");
const inject = args.includes("--inject-mismatch");
if (!wasmDir || !nativePath) {
    console.error("usage: consistency.mjs --wasm DIR --native PROGRAM [--cli elevate_cli]");
    process.exit(2);
}

const require = createRequire(import.meta.url);
const createElevate = require(resolve(wasmDir, "elevate.js"));
const module = await createElevate();

// ---- the WebAssembly side of the command language ------------------------
const call = (name, result, types) => module.cwrap(name, result, types);
const el = {
    new: call("el_new", "number", ["number", "string", "string", "string", "string"]),
    error: call("el_error", "string", []),
    key: call("el_key", null, ["number"]),
    steps: call("el_steps", null, ["number"]),
    advance: call("el_advance", null, ["number"]),
    algorithm: call("el_choose_algorithm", "number", ["string"]),
    scenario: call("el_choose_scenario", "number", ["string"]),
    car: call("el_toggle_elevator", "number", ["number"]),
    hash: call("el_hash", "string", []),
    state: call("el_state", "string", []),
    options: call("el_options", "string", []),
    save: call("el_save", "string", []),
};

// Save files can be large: pass them through the heap, not the stack.
function load(text) {
    const size = module.lengthBytesUTF8(text) + 1;
    const pointer = module._malloc(size);
    module.stringToUTF8(text, pointer, size);
    const ok = module._el_load(pointer);
    module._free(pointer);
    return ok;
}

const oneLine = (text) => text.replace(/\r/g, "").replace(/\n/g, "\\n");

function runWasm(script) {
    const out = [];
    let lastSave = "";
    for (const line of script) {
        const [command, ...rest] = line.split(" ");
        switch (command) {
            case "new": {
                const ok = el.new(Number(rest[0]), rest[1], rest[2], rest[3], rest[4]);
                out.push(`new ${ok} ${el.error()}`);
                break;
            }
            case "key": el.key(Number(rest[0])); break;
            case "steps": el.steps(Number(rest[0])); break;
            case "advance": el.advance(Number(rest[0])); break;
            case "alg": out.push(`alg ${el.algorithm(rest[0])}`); break;
            case "scen": out.push(`scen ${el.scenario(rest[0])}`); break;
            case "car": out.push(`car ${el.car(Number(rest[0]))}`); break;
            case "hash": out.push(`hash ${el.hash()}`); break;
            case "state": out.push(`state ${el.state()}`); break;
            case "options": out.push(`options ${el.options()}`); break;
            case "save":
                lastSave = el.save();
                out.push(`save ${oneLine(lastSave)}`);
                break;
            case "reload": out.push(`reload ${load(lastSave)} ${el.error()}`); break;
            default: throw new Error(`unknown command: ${line}`);
        }
    }
    return out;
}

function runNative(script) {
    const result = spawnSync(resolve(nativePath), [], {
        input: script.join("\n") + "\n",
        encoding: "utf8",
        maxBuffer: 256 * 1024 * 1024,
    });
    if (result.status !== 0) {
        throw new Error(`native replay failed: ${result.status} ${result.stderr}`);
    }
    return result.stdout.replace(/\r/g, "").split("\n").filter((l) => l !== "");
}

// ---- the scripts ---------------------------------------------------------
const algorithms = ["teacher", "fcfs", "nearest", "scan", "look", "cost", "predictive", "adaptive"];
const rules = ["designated_or_unloading", "designated_only"];
const variants = algorithms.flatMap((a) =>
    a === "teacher" ? rules.map((r) => [a, r]) : [[a, rules[0]]]);
const scenarios = ["normal", "morning", "evening", "lunch", "event", "low", "overload",
    "failure", "custom"];
// The last seed uses all 64 bits: wasm32 has 32 bit long and size_t.
const seeds = ["1", "4242", "18446744073709551615"];
const TICKS = 5000;
const CHECKPOINT = 1000;

function matrixScript() {
    const script = ["options"];
    for (const [algorithm, rule] of variants) {
        for (const scenario of scenarios) {
            for (const seed of seeds) {
                script.push(`new 1 ${algorithm} ${scenario} ${rule} ${seed}`);
                for (let t = 0; t < TICKS; t += CHECKPOINT) {
                    script.push(`steps ${CHECKPOINT}`, "hash");
                }
                script.push("state");
            }
        }
    }
    return script;
}

const key = (c) => `key ${c.charCodeAt(0)}`;

// Manual actions through the same entry points the page uses, then save/load.
function interventionScript() {
    const script = [];
    for (const [algorithm, rule] of variants) {
        for (const scenario of ["normal", "lunch", "failure"]) {
            script.push(`new 1 ${algorithm} ${scenario} ${rule} 77`, "steps 400", "hash");
            for (const c of ["1", "5", "9", "a", "b", "c", "C", "-", "-"]) script.push(key(c), "hash");
            script.push("steps 30", key("r"), "hash", "steps 25", "car 1", "hash", "steps 200",
                "car 1", "hash", key("e"), key("3"), "steps 60", key("e"), key("3"), "hash",
                key("m"), "steps 100", "hash", key("f"), "steps 100", "hash",
                "alg look", "scen morning", "steps 150", "hash", `alg ${algorithm}`, "steps 50",
                // display pacing path used by the running page
                key(" "), key("+"), key("+"), "advance 0.25", "advance 0.4", "advance 0.016",
                key(" "), "hash", key("["), "state", "save", "reload", "hash",
                "steps 500", "hash", "state");
        }
    }
    // Classic Mode refuses algorithm, scenario and failure changes.
    script.push("new 0 look morning designated_only 5", "steps 300", "hash",
        "alg look", "scen morning", "car 0", key("m"), "state", key("f"), key("e"), "hash",
        key("3"), key("-"), key("r"), "steps 300", "hash", "state", "save", "reload", "hash",
        "state");
    // Rejected input.
    script.push("new 1 nope normal designated_only 1", "new 1 look normal designated_only -1",
        "new 1 look normal everybody 1", "new 0 a b c 12x");
    return script;
}

// ---- compare -------------------------------------------------------------
function compare(title, script, nativeScript = script) {
    const expected = runNative(nativeScript);
    const actual = runWasm(script);
    const length = Math.max(expected.length, actual.length);
    const differences = [];
    for (let i = 0; i < length; i++) {
        if (expected[i] !== actual[i]) differences.push(i);
    }
    const count = (prefix) => actual.filter((l) => l.startsWith(prefix)).length;
    console.log(`${title}: ${length} output lines (${count("hash ")} state hashes, ` +
        `${count("save ")} save files, ${count("state ")} snapshots), ` +
        `${differences.length} differences`);
    if (differences.length) {
        const i = differences[0];
        console.log(`  first difference at output line ${i}`);
        console.log(`  native: ${String(expected[i]).slice(0, 300)}`);
        console.log(`  wasm  : ${String(actual[i]).slice(0, 300)}`);
    }
    return { differences: differences.length, actual };
}

if (inject) {
    const script = ["new 1 look normal designated_only 1", "steps 200", "hash"];
    const altered = ["new 1 look normal designated_only 2", "steps 200", "hash"];
    const result = compare("injected mismatch (must differ)", script, altered);
    process.exit(result.differences > 0 ? 0 : 1);
}

console.log(`matrix: ${variants.length} strategy variants x ${scenarios.length} scenarios x ` +
    `${seeds.length} seeds = ${variants.length * scenarios.length * seeds.length} runs of ` +
    `${TICKS} ticks, hash every ${CHECKPOINT}`);
const matrix = compare("matrix", matrixScript());
const replay = compare("manual interventions", interventionScript());
let failures = matrix.differences + replay.differences;

// The scripts must really have done what they claim.
const expect = (condition, message) => {
    if (!condition) {
        console.log(`CHECK FAILED: ${message}`);
        failures++;
    }
};
const expectedHashes = variants.length * scenarios.length * seeds.length * (TICKS / CHECKPOINT);
expect(matrix.actual.filter((l) => /^hash \d+$/.test(l)).length === expectedHashes,
    "matrix hash count");
expect(matrix.actual.filter((l) => l.startsWith("new 1")).length ===
    variants.length * scenarios.length * seeds.length, "every matrix run was created");
const reloads = replay.actual.filter((l) => l.startsWith("reload "));
expect(reloads.length === variants.length * 3 + 1 && reloads.every((l) => l === "reload 1 "),
    "every save file loads again");
expect(replay.actual.filter((l) => l.startsWith("new 0 ")).length === 4, "bad input is rejected");
// Advanced runs accept the changes; the Classic run refuses all three.
const answers = replay.actual.filter((l) => /^(alg|scen|car) [01]$/.test(l));
expect(answers.length === variants.length * 3 * 5 + 3, "number of selection commands");
expect(answers.slice(-3).join(",") === "alg 0,scen 0,car 0", "Classic Mode refuses changes");
expect(answers.slice(0, -3).every((l) => l.endsWith(" 1")), "Advanced Mode accepts changes");

// Cross load: a file saved by one side is accepted by the other with equal state.
const folder = mkdtempSync(join(tmpdir(), "elevate-"));
try {
    const setup = ["new 1 adaptive failure designated_only 9", "steps 900", key("7"), "car 0",
        "steps 100"];
    const wasmOut = runWasm([...setup, "hash"]);
    const wasmHash = wasmOut.at(-1);
    const fromWasm = join(folder, "from-wasm.sav");
    writeFileSync(fromWasm, el.save());
    const nativeLoaded = runNative([`loadfile ${fromWasm}`, "hash"]);
    expect(nativeLoaded[0] === "loadfile 1 " && nativeLoaded[1] === wasmHash,
        `native loads the WebAssembly save (${nativeLoaded.join(" | ")})`);

    const fromNative = join(folder, "from-native.sav");
    const nativeOut = runNative([...setup, "hash", `writesave ${fromNative}`]);
    runWasm(["new 0 a b c 1"]);
    expect(load(readFileSync(fromNative, "utf8")) === 1 && `hash ${el.hash()}` === nativeOut.at(-1),
        "WebAssembly loads the native save");
    expect(readFileSync(fromNative, "utf8") === readFileSync(fromWasm, "utf8"),
        "both sides write identical save files");

    if (cliPath) {
        const cli = spawnSync(resolve(cliPath), ["replay", fromWasm], { encoding: "utf8" });
        expect(cli.status === 0, `desktop elevate_cli accepts the web save: ${cli.stderr}`);
        console.log(`desktop elevate_cli replay of the web save: exit ${cli.status}`);
    }
    console.log("cross loading of save files checked");
} finally {
    rmSync(folder, { recursive: true, force: true });
}

console.log(failures === 0 ? "CONSISTENCY PASS" : `CONSISTENCY FAIL (${failures})`);
process.exit(failures === 0 ? 0 : 1);
