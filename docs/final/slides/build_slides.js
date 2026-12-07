// Builds abyss-evolution-slides.pptx. See README.md for the rebuild command.
const path = require("path");
const pptxgen = require("pptxgenjs");

const BG = "0B1622";
const PANEL = "12263A";
const BORDER = "1F3A52";
const TEXT = "E8F1F2";
const MUTED = "8FA6B2";
const MINT = "5EE6A8"; // player / parallel work
const GOLD = "FFD58A"; // gang-up / central sequential work
const EMBER = "FF5A4E"; // danger / flee
const MINT_FILL = "123B36";
const GOLD_FILL = "2B2B2A";
const SANS = "Calibri";
const MONO = "Consolas";

const img = (name) => path.join(__dirname, "img", `${name}.jpg`);

const pres = new pptxgen();
pres.layout = "LAYOUT_16x9";
pres.author = "Chun-Chen Wu";
pres.title = "Abyss: Evolution";
pres.theme = { headFontFace: SANS, bodyFontFace: SANS };

// Every helper builds fresh option objects: PptxGenJS mutates them in place.
function text(slide, content, x, y, w, h, options = {}) {
  slide.addText(content, {
    x, y, w, h, fontFace: SANS, fontSize: 12, color: TEXT, margin: 0,
    align: "left", valign: "top", ...options,
  });
}

function panel(slide, x, y, w, h, options = {}) {
  const { fill = PANEL, line = BORDER, width = 0.75, radius = 0.08, transparency = 0 } = options;
  slide.addShape(pres.shapes.ROUNDED_RECTANGLE, {
    x, y, w, h, rectRadius: radius,
    fill: { color: fill, transparency },
    line: { color: line, width },
  });
}

function dot(slide, x, y, color, size = 0.11) {
  slide.addShape(pres.shapes.OVAL, {
    x, y, w: size, h: size, fill: { color }, line: { color, width: 0.5 },
  });
}

// Straight horizontal or vertical segment. `head` is "start" (left/top end),
// "end" (right/bottom end) or none.
function segment(slide, x1, y1, x2, y2, head, color = MUTED) {
  const line = { color, width: 1.5 };
  if (head === "start") line.beginArrowType = "triangle";
  if (head === "end") line.endArrowType = "triangle";
  slide.addShape(pres.shapes.LINE, {
    x: Math.min(x1, x2), y: Math.min(y1, y2),
    w: Math.abs(x2 - x1), h: Math.abs(y2 - y1), line,
  });
}

function chip(slide, label, x, y, w, h = 0.3, options = {}) {
  slide.addText(label, {
    shape: pres.shapes.ROUNDED_RECTANGLE, rectRadius: 0.06,
    x, y, w, h, margin: 0, align: "center", valign: "middle",
    fontFace: options.face || MONO, fontSize: options.size || 11.5,
    color: options.color || TEXT,
    fill: { color: options.fill || BG },
    line: { color: options.line || BORDER, width: 0.75 },
  });
}

function newSlide(number, title, notes) {
  const slide = pres.addSlide();
  slide.background = { color: BG };
  if (title) text(slide, title, 0.4, 0.28, 9.2, 0.6, { fontSize: 30, bold: true, valign: "middle" });
  if (number > 1) {
    text(slide, String(number), 9.15, 5.32, 0.45, 0.2, { fontSize: 9, color: MUTED, align: "right" });
  }
  slide.addNotes(notes);
  return slide;
}

// ---------------------------------------------------------------- 1. Title
function titleSlide() {
  const slide = newSlide(1, null,
    "Abyss: Evolution is a deep-sea survival game where you are not one fish but a whole school of small ones. " +
    "You eat, grow and dive until your school is big enough to defeat the Leviathan at the bottom. " +
    "Underneath the game is a C++20 simulation of about six thousand autonomous fish. " +
    "I will cover the goal, the tick flowchart, namespaces, classes and key functions, then show it live.");
  slide.addImage({ path: img("title-leviathan"), x: 0, y: 0, w: 10, h: 5.625, altText: "The player's school facing the Leviathan" });
  text(slide, "Abyss: Evolution", 0.55, 0.62, 6.0, 0.8, { fontSize: 44, bold: true, valign: "middle" });
  text(slide, [
    { text: "An agent-based deep-sea survival game", options: { breakLine: true } },
    { text: "in C++20" },
  ], 0.57, 1.5, 4.7, 0.65, { fontSize: 18, color: MINT });
  text(slide, [
    { text: "Chun-Chen Wu", options: { breakLine: true } },
    { text: "Final project, December 2026", options: { breakLine: true } },
    { text: "github.com/wulukewu/abyss-evolution" },
  ], 0.57, 4.42, 3.6, 0.72, { fontSize: 12, color: MUTED, paraSpaceAfter: 2 });
}

// ---------------------------------------------------------------- 2. Goal
function goalSlide() {
  const slide = newSlide(2, "Project goal",
    "The player steers the whole school with the mouse, eats, breeds, and picks one of three traits at each level. " +
    "Size alone decides who eats whom. The run is won by diving to the abyss and eating the Leviathan. " +
    "Compared with the proposal, playtests replaced the single leader with whole-school control, and the goal became the Leviathan. " +
    "The engineering goal is many agents with three backends that agree.");

  const shot = (name, zone, x, y, w, h) => {
    slide.addImage({ path: img(name), x, y, w, h, altText: `${zone} zone` });
    panel(slide, x, y, w, h, { transparency: 100 });
    chip(slide, zone, x + 0.1, y + 0.1, 0.92, 0.28, { face: SANS, size: 12, line: MUTED });
  };
  shot("zone-sunlight", "Sunlight", 0.4, 1.1, 2.6, 2.6 * 512 / 720);
  shot("zone-twilight", "Twilight", 3.12, 1.1, 2.6, 2.6 * 469 / 660);
  shot("zone-midnight", "Midnight", 0.4, 3.07, 5.32, 5.32 * 459 / 1120);

  const x = 6.4;
  const w = 3.2;
  const rows = [
    { y: 1.1, h: 0.7, body: "Steer the whole school with the mouse; eat, breed and level up (Lv 1-7), choosing 1 of 3 traits per level." },
    {
      y: 2.04, h: 0.7, body: [
        { text: "Size decides the food chain: prey at 0.8x your size or less, " },
        { text: "swallow", options: { color: MINT, bold: true } },
        { text: "; at 1.6x or more, " },
        { text: "flee", options: { color: EMBER, bold: true } },
        { text: "; in between, " },
        { text: "gang-bite", options: { color: GOLD, bold: true } },
        { text: "." },
      ],
    },
    { y: 2.98, h: 0.9, body: "Dive Sunlight -> Twilight -> Midnight, follow the canyon to the abyss and eat the Leviathan. Lose when the whole school dies." },
    { y: 4.12, h: 1.12, body: "Engineering goal: about 5,900 autonomous agents at a fixed 60 Hz tick, with three interchangeable simulation backends (brute force, uniform grid, thread pool) that must produce identical results." },
  ];
  rows.forEach((row) => text(slide, row.body, x, row.y, w, row.h, { fontSize: 13 }));
  dot(slide, 6.1, rows[0].y + 0.06, MINT);
  [MINT, GOLD, EMBER].forEach((color, i) => dot(slide, 6.1, rows[1].y + 0.06 + i * 0.19, color));
  dot(slide, 6.1, rows[2].y + 0.06, GOLD);
  dot(slide, 6.1, rows[3].y + 0.06, MUTED);
}

// ---------------------------------------------------------------- 3. Flowchart
function flowSlide() {
  const slide = newSlide(3, "One tick: Simulation::step (dt = 1/60 s)",
    "Each tick runs in a fixed order. The main thread applies input, rebuilds the grids and plans pack hunts. " +
    "Then every fish is steered and moved in parallel: workers read the current state and write only their own slot, never shared state. " +
    "After the barrier, bites, food, deaths and births are resolved centrally in a fixed order, so all three backends give the same world. " +
    "The proposal had per-worker event buffers instead.");

  const box = (x, y, w, h, kind, title, sub, file) => {
    const style = {
      plain: { fill: PANEL, line: BORDER, width: 0.75, title: TEXT },
      mint: { fill: MINT_FILL, line: MINT, width: 2.25, title: MINT },
      gold: { fill: GOLD_FILL, line: GOLD, width: 1.25, title: GOLD },
    }[kind];
    panel(slide, x, y, w, h, { fill: style.fill, line: style.line, width: style.width });
    text(slide, title, x + 0.1, y + 0.1, w - 0.16, 0.5, { fontSize: 14, bold: true, color: style.title, valign: "middle" });
    text(slide, sub, x + 0.1, y + 0.64, w - 0.18, h - 0.98, { fontSize: 12 });
    text(slide, file, x + 0.1, y + h - 0.28, w - 0.14, 0.2, { fontFace: MONO, fontSize: 9, color: MUTED });
  };

  const top = 1.05;
  const h = 1.45;
  const mid = top + h / 2;
  box(0.4, top, 1.76, h, "plain", "1  Input & routing", "sprint, spread, basin waypoints", "simulation.cpp");
  box(2.49, top, 2.18, h, "plain", "2  Index current state", "rebuild agent and food grids", "simulation.cpp");
  box(5.0, top, 1.5, h, "plain", "3  Plan hunts", "pack and flank assignment", "hunting.cpp");
  box(6.83, top, 2.77, h, "mint", "4  Steer & move every fish", "parallel: fish i reads current[], writes next[i]", "steering.cpp");
  segment(slide, 2.16, mid, 2.49, mid, "end");
  segment(slide, 4.67, mid, 5.0, mid, "end");
  segment(slide, 6.5, mid, 6.83, mid, "end");

  // Barrier between the parallel phase and central resolution.
  const row2 = 3.02;
  const mid2 = row2 + h / 2;
  segment(slide, 8.22, top + h, 8.22, row2, "end");
  slide.addShape(pres.shapes.RECTANGLE, { x: 7.52, y: 2.69, w: 1.4, h: 0.08, fill: { color: MINT }, line: { color: MINT, width: 0.5 } });
  text(slide, "barrier: all workers done", 5.1, 2.6, 2.3, 0.26, { fontSize: 12, color: MINT, align: "right", valign: "middle" });

  box(6.83, row2, 2.77, h, "gold", "5  Resolve centrally", "bites & kills -> species effects -> food contention", "combat/hunting/resources.cpp");
  box(3.61, row2, 2.77, h, "gold", "6  Commit", "deaths & births -> swap buffers -> replenish", "resources/simulation/ocean.cpp");
  box(0.4, row2, 2.76, h, "plain", "7  Level-up & progress", "3-card offer, milestones", "evolution.cpp, progress.cpp");
  segment(slide, 6.38, mid2, 6.83, mid2, "start");
  segment(slide, 3.16, mid2, 3.61, mid2, "start");

  const legend = [
    [MINT, "mint: runs on worker threads (parallel backend)"],
    [GOLD, "gold: main thread in a fixed order (deterministic)"],
    [MUTED, "grey: main-thread setup and bookkeeping"],
  ];
  legend.forEach(([color, label], i) => {
    const y = 4.66 + i * 0.24;
    dot(slide, 0.4, y + 0.06, color);
    text(slide, label, 0.6, y, 4.2, 0.23, { fontSize: 12, color: MUTED, valign: "middle" });
  });

  panel(slide, 5.4, 4.62, 4.2, 0.66);
  text(slide, [
    { text: "Frame loop (main.cpp)", options: { bold: true, breakLine: true, fontSize: 12 } },
    { text: "input -> up to 8 fixed steps (accumulator)", options: { fontSize: 11, color: MUTED, breakLine: true } },
    { text: "-> feedback & audio -> render", options: { fontSize: 11, color: MUTED } },
  ], 5.52, 4.65, 3.98, 0.6, { valign: "middle" });
}

// ---------------------------------------------------------------- 4. Namespaces
function architectureSlide() {
  const slide = newSlide(4, "Namespaces and architecture",
    "Dependencies go one way. The desktop game uses raylib for the window, input, drawing and audio. " +
    "It sends player input into the core and only reads the world back. " +
    "The core library has no raylib or display, so it runs headless in the benchmark and the tests, and a CMake option, ABYSS_BUILD_GAME=OFF, builds only that. " +
    "Namespaces are few: one project namespace plus small ones for portable math, synthesis and colours.");

  // Desktop layer.
  panel(slide, 0.4, 1.1, 4.3, 1.5);
  text(slide, "abyss (desktop game)", 0.55, 1.18, 3.8, 0.3, { fontSize: 16, bold: true });
  text(slide, "raylib 5.5: window, input, drawing, audio", 0.55, 1.49, 3.8, 0.24, { fontSize: 12, color: MUTED });
  [["FrameRenderer", "CreatureArt", "CreatureRig"], ["PostFx", "GameAudio", "UI"]].forEach((row, r) =>
    row.forEach((label, c) => chip(slide, label, 0.52 + c * 1.37, 1.82 + r * 0.37, 1.32)));

  segment(slide, 1.0, 2.6, 1.0, 3.12, "end", TEXT);
  text(slide, "PlayerInput in, const World& out", 1.15, 2.71, 3.4, 0.3, { fontFace: MONO, fontSize: 11, valign: "middle" });

  // Core library.
  panel(slide, 0.4, 3.12, 4.3, 2.03, { line: MINT, width: 1.75 });
  text(slide, "abyss_core (static library)", 0.55, 3.21, 3.8, 0.3, { fontSize: 16, bold: true, color: MINT });
  text(slide, "no raylib, no display, no wall clock in game logic", 0.55, 3.52, 3.8, 0.24, { fontSize: 12, color: MUTED });
  [["Simulation", "World/Agent", "SpatialGrid"], ["ThreadPool", "Boids", "steering"], ["combat", "resources", "evolution"]]
    .forEach((row, r) => row.forEach((label, c) => chip(slide, label, 0.52 + c * 1.37, 3.88 + r * 0.38, 1.32)));

  // Headless consumers of the core.
  const side = (y, name, sub) => {
    panel(slide, 4.98, y, 1.42, 0.86);
    text(slide, [
      { text: name, options: { bold: true, breakLine: true, fontSize: 12 } },
      { text: sub, options: { color: MUTED, fontSize: 12 } },
    ], 5.02, y + 0.04, 1.34, 0.78, { valign: "middle", align: "center" });
    segment(slide, 4.7, y + 0.43, 4.98, y + 0.43, "start");
  };
  side(3.22, "abyss_benchmark", "(headless timing)");
  side(4.19, "tests", "5 executables, 68 CTest cases");

  // Namespace list.
  panel(slide, 6.6, 1.1, 3.0, 4.05);
  text(slide, "Namespaces", 6.76, 1.24, 2.7, 0.32, { fontSize: 18, bold: true });
  const spaces = [
    ["abyss", "all project code"],
    ["abyss::portable_math", "fixed-order sin/cos/atan2 for cross-platform results"],
    ["abyss::synth", "synthesized sound effects"],
    ["abyss::ui_palette", "single colour source for the UI"],
  ];
  const ys = [1.74, 2.34, 3.14, 3.76];
  spaces.forEach(([name, purpose], i) => {
    text(slide, name, 6.76, ys[i], 2.74, 0.24, { fontFace: MONO, fontSize: 13, color: MINT });
    text(slide, purpose, 6.76, ys[i] + 0.26, 2.74, i === 1 ? 0.44 : 0.24, { fontSize: 12 });
  });
  text(slide, [
    { text: "+ " },
    { text: "detail", options: { fontFace: MONO } },
    { text: " and anonymous namespaces for internals" },
  ], 6.76, 4.5, 2.74, 0.5, { fontSize: 12, color: MUTED });
}

// ---------------------------------------------------------------- 5. Classes
function classSlide() {
  const slide = newSlide(5, "Core classes",
    "Simulation is the centre. It is move-only and owns everything that changes: the observable World, a second agent buffer, two spatial grids, the thread pool and the random generator used during play. " +
    "World holds the fish as one contiguous vector of Agent structs, sorted by id. " +
    "Rendering and audio live outside; they read a const World and never mutate the simulation, so the same core runs with or without a window.");

  const node = (x, y, w, h, name, purpose, options = {}) => {
    panel(slide, x, y, w, h, { line: options.line || BORDER, width: options.width || 0.75 });
    text(slide, [
      { text: name, options: { fontFace: MONO, fontSize: 13, color: TEXT, breakLine: true } },
      { text: purpose, options: { fontSize: 12, color: MUTED } },
    ], x + 0.12, y + 0.04, w - 0.2, h - 0.08, { valign: "middle" });
  };
  const owns = (x, y, w = 0.42) => text(slide, "owns", x, y, w, 0.2, { fontSize: 10, color: MUTED, align: "center" });

  // Centre.
  panel(slide, 3.45, 1.9, 2.5, 1.56, { line: MINT, width: 2 });
  text(slide, [
    { text: "Simulation", options: { fontFace: MONO, fontSize: 20, bold: true, color: MINT, breakLine: true } },
    { text: "fixed-step engine; owns all state, the RNG and scheduling", options: { fontSize: 12 } },
  ], 3.58, 1.96, 2.26, 1.44, { valign: "middle", align: "center" });

  // Left: World -> vector<Agent> -> Agent.
  node(0.4, 1.1, 2.45, 0.86, "World", "agents, food, hotspots, ink; plain observable state");
  node(0.4, 2.34, 2.45, 0.66, "std::vector<Agent>", "AoS, sorted by id");
  node(0.4, 3.34, 2.45, 0.88, "Agent", "id, species, position, velocity, size, health, timers, attack phase");
  segment(slide, 1.0, 1.96, 1.0, 2.34, "end");
  text(slide, "contains", 1.1, 2.05, 0.8, 0.2, { fontSize: 10, color: MUTED });
  segment(slide, 1.0, 3.0, 1.0, 3.34, "end");
  text(slide, "each element", 1.1, 3.07, 1.0, 0.2, { fontSize: 10, color: MUTED });

  segment(slide, 3.15, 2.68, 3.45, 2.68);
  segment(slide, 3.15, 1.53, 3.15, 2.68);
  segment(slide, 2.85, 1.53, 3.15, 1.53, "start");
  owns(2.87, 2.73);

  // Right: bus with four owned members.
  const targets = [
    ["next_agents_", "write buffer, swapped each tick"],
    ["SpatialGrid x2", "agents and food; counting-sort broad phase"],
    ["ThreadPool", "persistent fork/join workers, via unique_ptr"],
    ["std::mt19937", "main thread only; workers use no RNG"],
  ];
  const ys = [1.1, 1.9, 2.7, 3.5];
  targets.forEach(([name, purpose], i) => {
    node(6.65, ys[i], 2.95, 0.72, name, purpose);
    segment(slide, 6.35, ys[i] + 0.36, 6.65, ys[i] + 0.36, "end");
  });
  segment(slide, 5.95, 2.68, 6.35, 2.68);
  segment(slide, 6.35, ys[0] + 0.36, 6.35, ys[3] + 0.36);
  owns(5.94, 2.44, 0.4);

  // Presentation row (dimmer).
  text(slide, [
    { text: "Presentation (reads " },
    { text: "const World&", options: { fontFace: MONO } },
    { text: ")" },
  ], 0.4, 4.4, 5, 0.24, { fontSize: 12, bold: true, color: MUTED });
  const views = [
    ["FrameRenderer", "frame composition"],
    ["CreatureArt", "textured meshes"],
    ["CreatureRig", "swim/jaw/fin deformation"],
    ["PostFx", "glow, grading"],
    ["GameAudio", "music and effects"],
  ];
  views.forEach(([name, purpose], i) => {
    const x = 0.4 + i * 1.86;
    panel(slide, x, 4.69, 1.76, 0.56, { fill: BG });
    text(slide, [
      { text: name, options: { fontFace: MONO, fontSize: 12, color: TEXT, breakLine: true } },
      { text: purpose, options: { fontSize: 11, color: MUTED } },
    ], x + 0.02, 4.71, 1.72, 0.52, { valign: "middle", align: "center" });
  });
}

// ---------------------------------------------------------------- 6. Functions
function functionSlide() {
  const slide = newSlide(6, "Key functions",
    "Step fixes the order of every phase. Move_agent is const, and the pool hands each persistent worker a contiguous slice of fish, then waits for all of them; together they make the parallel phase safe. " +
    "The grid is a counting sort, and it returns candidates in index order, which is why grid results equal brute force even in floating point. " +
    "Combat resolves bites centrally by attacker id, and evolution handles level-ups.");

  const cards = [
    [GOLD, "Simulation::step(input)", "Fixes the order of every phase in a tick.", "src/simulation.cpp"],
    [MINT, "Simulation::move_agent(...) const", "Decides and integrates one fish; const, so it is safe to run on many threads.", "src/steering.cpp"],
    [MUTED, "SpatialGrid::rebuild / query", "Counting sort, O(cells + N); queries return candidates in index order so float sums match brute force.", "include/abyss/spatial_grid.hpp"],
    [MINT, "ThreadPool::run(count, task)", "Persistent workers, contiguous slices, waits for all, rethrows worker exceptions.", "src/thread_pool.cpp"],
    [GOLD, "resolve_combat() + food_relation()", "Central, attacker-id order; the size ratio decides swallow / gang-bite / danger.", "src/combat.cpp"],
    [GOLD, "update_evolution() / choose_upgrade()", "Level-up with a seeded 3-of-5 trait draw.", "src/evolution.cpp"],
  ];
  cards.forEach(([color, signature, explanation, file], i) => {
    const x = 0.4 + (i % 2) * 4.66;
    const y = 1.1 + Math.floor(i / 2) * 1.39;
    panel(slide, x, y, 4.54, 1.25);
    dot(slide, x + 0.16, y + 0.18, color);
    text(slide, signature, x + 0.37, y + 0.09, 4.07, 0.3, { fontFace: MONO, fontSize: 13, valign: "middle" });
    text(slide, explanation, x + 0.37, y + 0.46, 4.0, 0.48, { fontSize: 13 });
    text(slide, file, x + 0.37, y + 0.98, 4.0, 0.18, { fontFace: MONO, fontSize: 9.5, color: MUTED });
  });
}

// ---------------------------------------------------------------- 7. Results
function resultSlide() {
  const slide = newSlide(7, "Results",
    "On the official world a tick takes 46 milliseconds with brute force, 8.3 with the grid and 2.9 with eight workers, against a 16.7 millisecond budget at sixty hertz. " +
    "These timings come from a shared virtual machine, not the demo machine. " +
    "Correctness is checked by comparing the full state of all backends after every tick, and CI runs on three operating systems. " +
    "Now let me switch to the live demo.");

  const stats = [
    ["46.1 ms", "brute force", TEXT],
    ["8.33 ms", "uniform grid, 5.5x", GOLD],
    ["2.91 ms", "grid + 8 workers, 15.8x", MINT],
  ];
  stats.forEach(([value, label, color], i) => {
    const x = 0.4 + i * 1.93;
    panel(slide, x, 1.08, 1.83, 0.96);
    text(slide, value, x, 1.13, 1.83, 0.54, { fontSize: 32, bold: true, color, align: "center", valign: "middle" });
    text(slide, label, x, 1.7, 1.83, 0.24, { fontSize: 12, color: MUTED, align: "center", valign: "middle" });
  });
  text(slide, "per tick, official world (~5,900 fish)", 0.4, 2.12, 5.69, 0.22, { fontSize: 11, color: TEXT });

  slide.addChart(pres.charts.BAR, [{
    name: "ms per tick",
    labels: ["brute", "grid", "1 worker", "2 workers", "4 workers", "8 workers"],
    values: [46.1, 8.33, 9.78, 5.48, 3.82, 2.91],
  }], {
    x: 0.35, y: 2.34, w: 5.8, h: 1.68, barDir: "col",
    chartColors: [MUTED, GOLD, MINT, MINT, MINT, MINT],
    showValue: true, dataLabelPosition: "outEnd", dataLabelColor: TEXT,
    dataLabelFontSize: 11, dataLabelFontFace: SANS, dataLabelFormatCode: "0.00",
    catAxisLabelColor: TEXT, catAxisLabelFontSize: 11, catAxisLabelFontFace: SANS,
    catAxisLineColor: BORDER, valAxisHidden: true, valAxisMinVal: 0, valAxisMaxVal: 54,
    valGridLine: { style: "none" }, catGridLine: { style: "none" },
    showLegend: false, showTitle: false, barGapWidthPct: 55,
  });
  text(slide,
    "Ubuntu 22.04 VM, Xeon E5-2660 v2, 8 vCPU, GCC 11.4, -O3, median of 5 trials. " +
    "At 100 fish or fewer the pool costs more than it saves and the grid gains little or nothing; crossover not measured.",
    0.4, 4.09, 5.69, 0.42, { fontSize: 9.5, color: MUTED });

  panel(slide, 6.35, 1.08, 3.25, 3.43);
  text(slide, "Correctness", 6.55, 1.22, 2.9, 0.32, { fontSize: 18, bold: true });
  const checks = [
    "68 CTest tests",
    "Per-tick full-state equality: brute = grid = parallel",
    "Playthrough traces compared across glibc, musl, macOS arm64, Windows x64",
    "CI on Linux, macOS and Windows",
  ];
  text(slide, checks.map((item, i) => ({
    text: item, options: { bullet: { indent: 14 }, breakLine: i < checks.length - 1 },
  })), 6.55, 1.72, 2.9, 2.65, { fontSize: 15, paraSpaceAfter: 16 });

  panel(slide, 0.4, 4.65, 9.2, 0.56);
  text(slide, [
    { text: "Demo keys", options: { bold: true, breakLine: true, fontSize: 12 } },
    { text: "--demo-mode", options: { fontFace: MONO, fontSize: 10, color: MUTED } },
  ], 0.56, 4.68, 1.2, 0.5, { valign: "middle" });
  const keys = [["F2", "scenes"], ["F4", "switch backend"], ["F5", "level up"], ["F6", "add fish"], ["F7", "next zone"]];
  const widths = [1.2, 1.8, 1.3, 1.3, 1.4];
  let x = 1.86;
  keys.forEach(([key, action], i) => {
    slide.addText([
      { text: `${key}  `, options: { fontFace: MONO, bold: true, color: MINT } },
      { text: action },
    ], {
      shape: pres.shapes.ROUNDED_RECTANGLE, rectRadius: 0.17,
      x, y: 4.76, w: widths[i], h: 0.34, margin: 0, align: "center", valign: "middle",
      fontFace: SANS, fontSize: 12, color: TEXT, fill: { color: BG }, line: { color: BORDER, width: 0.75 },
    });
    x += widths[i] + 0.14;
  });
}

titleSlide();
goalSlide();
flowSlide();
architectureSlide();
classSlide();
functionSlide();
resultSlide();

pres.writeFile({ fileName: path.join(__dirname, "abyss-evolution-slides.pptx") });
