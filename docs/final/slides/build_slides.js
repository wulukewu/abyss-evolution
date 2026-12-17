// Builds abyss-evolution-slides.pptx. See README.md for the rebuild command.
const path = require("path");
const pptxgen = require("pptxgenjs");

const BG = "0B1622";
const PANEL = "12263A";
const BORDER = "1F3A52";
const TEXT = "E8F1F2";
const MUTED = "8FA6B2";
const BRIGHT_MUTED = "BCCDD6";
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
function segment(slide, x1, y1, x2, y2, head, color = MUTED, dashType = "solid") {
  const line = { color, width: 1.5, dashType };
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
    text(slide, String(number), 9.15, 5.31, 0.45, 0.22, { fontSize: 11, color: MUTED, align: "right" });
  }
  slide.addNotes(notes);
  return slide;
}

// ---------------------------------------------------------------- 1. Title
function titleSlide() {
  const slide = newSlide(1, null,
    "Abyss: Evolution is a deep-sea survival game where you are not one fish but a whole school of small ones. " +
    "You eat, grow and dive until your school is big enough to defeat the Leviathan at the bottom. " +
    "Underneath the game is a C++20 simulation of about six thousand autonomous agents. " +
    "I will cover the goal, the tick flowchart, namespaces, classes and key functions, then show it live.");
  slide.addImage({ path: img("title-leviathan"), x: 0, y: 0, w: 10, h: 5.625, altText: "The player's school facing the Leviathan" });
  text(slide, "Abyss: Evolution", 0.55, 0.3, 6.0, 0.76, { fontSize: 44, bold: true, valign: "middle" });
  text(slide, "An agent-based deep-sea survival game in C++20", 0.57, 1.13, 6.4, 0.32, { fontSize: 18, color: MINT });
  text(slide, [
    { text: "Chun-Chen Wu", options: { breakLine: true } },
    { text: "Final project, December 2026", options: { breakLine: true } },
    { text: "github.com/wulukewu/abyss-evolution" },
  ], 0.57, 4.3, 3.8, 0.85, { fontSize: 14, color: BRIGHT_MUTED, paraSpaceAfter: 2 });
}

// ---------------------------------------------------------------- 2. Goal
function goalSlide() {
  const slide = newSlide(2, "Project goal",
    "The player steers the whole school with the mouse, eats and breeds; each level makes every fish bigger and adds a fixed trait, without pausing the game. " +
    "Size alone decides who eats whom; bites on a much bigger fish only rarely land. The run is won by diving to the abyss and eating the Leviathan. " +
    "Compared with the proposal, playtests replaced the single leader with whole-school control, and the goal became the Leviathan. " +
    "The engineering goal is many agents with three backends that agree.");

  const shot = (name, zone, x, y, w, h) => {
    slide.addImage({ path: img(name), x, y, w, h, altText: `${zone} zone` });
    panel(slide, x, y, w, h, { transparency: 100 });
    chip(slide, zone, x + 0.1, y + 0.1, 0.92, 0.28, { face: SANS, size: 12, line: MUTED });
  };
  shot("zone-sunlight", "Sunlight", 0.4, 1.05, 2.6, 2.6 * 512 / 720);
  shot("zone-twilight", "Twilight", 3.12, 1.05, 2.6, 2.6 * 469 / 660);
  shot("zone-midnight", "Midnight", 0.4, 3.02, 5.32, 5.32 * 459 / 1120);

  const item = (y, h, body) => {
    dot(slide, 6.1, y + 0.08, MUTED);
    text(slide, body, 6.4, y, 3.2, h, { fontSize: 15 });
  };
  item(1.08, 0.5, "Steer the whole school; eat, breed, grow a level and gain a trait.");
  item(1.9, 0.26, "Size decides the food chain:");
  [
    [MINT, "\u2264 0.8\u00d7 your size: swallow"],
    [GOLD, "0.8\u00d7\u20131.6\u00d7: gang-bite"],
    [EMBER, "\u2265 1.6\u00d7: danger, long shot"],
  ].forEach(([color, label], i) => {
    const y = 2.28 + i * 0.36;
    dot(slide, 6.43, y + 0.08, color);
    text(slide, label, 6.68, y, 2.92, 0.26, { fontSize: 15 });
  });
  item(3.6, 0.5, "Win: eat the Leviathan in the abyss. Lose: the school is wiped out.");
  item(4.45, 0.75, "Engineering: ~5,900 agents at 60 Hz; three backends, identical results.");
}

// ---------------------------------------------------------------- 3. Flowchart
function flowSlide() {
  const slide = newSlide(3, "One tick: Simulation::step (dt = 1/60 s)",
    "A tick is skipped once the game is over. Otherwise the main thread applies input, rebuilds the grids and plans pack hunts. " +
    "Then every agent is steered and moved in parallel, each writing only its own slot. " +
    "After the barrier, bites, food, deaths and births are resolved centrally in a fixed order, so all three backends give the same world. " +
    "The proposal had per-worker event buffers instead.");

  const colW = 1.99;
  const colX = (i) => 0.75 + i * (colW + 0.3);
  const centre = (i) => colX(i) + colW / 2;

  // Row A: start terminal, early-return decision and its "yes" branch.
  const terminal = (label, x, w) => chip(slide, label, x, 1.14, w, 0.4, { face: SANS, size: 13, line: MUTED, fill: PANEL });
  terminal("tick begins", 0.75, 1.35);
  slide.addShape(pres.shapes.DIAMOND, { x: 2.38, y: 0.95, w: 3.31, h: 0.78, fill: { color: PANEL }, line: { color: MUTED, width: 1 } });
  text(slide, [
    { text: "game over?" },
  ], 3.04, 1.13, 1.99, 0.42, { fontSize: 12, align: "center", valign: "middle" });
  terminal("skip tick", 6.3, 1.2);
  segment(slide, 2.1, 1.34, 2.38, 1.34, "end");
  segment(slide, 5.69, 1.34, 6.3, 1.34, "end");
  text(slide, "yes", 5.75, 1.09, 0.45, 0.22, { fontSize: 12, align: "center" });

  // "no" elbow into stage 1.
  const rowB = 2.01;
  const rowC = 3.43;
  const h = 1.02;
  segment(slide, centre(1), 1.73, centre(1), 1.86);
  segment(slide, centre(0), 1.86, centre(1), 1.86);
  segment(slide, centre(0), 1.86, centre(0), rowB, "end");
  text(slide, "no", centre(1) + 0.08, 1.72, 0.35, 0.2, { fontSize: 12 });

  const box = (col, y, kind, title, sub) => {
    const style = {
      plain: { fill: PANEL, line: BORDER, width: 0.75, title: TEXT },
      mint: { fill: MINT_FILL, line: MINT, width: 2.25, title: MINT },
      gold: { fill: GOLD_FILL, line: GOLD, width: 1.25, title: GOLD },
    }[kind];
    const x = colX(col);
    panel(slide, x, y, colW, h, { fill: style.fill, line: style.line, width: style.width });
    text(slide, title, x + 0.1, y + 0.08, colW - 0.14, 0.26, { fontSize: 13, bold: true, color: style.title, valign: "middle" });
    text(slide, sub, x + 0.1, y + 0.4, colW - 0.16, 0.58, { fontSize: 12 });
  };
  box(0, rowB, "plain", "1  Input & routing", "sprint, spread, basin waypoints");
  box(1, rowB, "plain", "2  Index current state", "rebuild agent and food grids");
  box(2, rowB, "plain", "3  Plan hunts", "pack and flank assignment");
  box(3, rowB, "mint", "4  Steer & move agents", "parallel: agent i reads current[], writes next[i]");
  box(3, rowC, "gold", "5  Resolve centrally", "bites & kills \u2192 species effects \u2192 food contention");
  box(2, rowC, "gold", "6  Commit", "deaths & births \u2192 swap buffers \u2192 replenish");
  box(1, rowC, "plain", "7  Level-up & progress", "fixed trait, milestones");
  [0, 1, 2].forEach((i) => segment(slide, colX(i) + colW, rowB + h / 2, colX(i + 1), rowB + h / 2, "end"));
  [1, 2].forEach((i) => segment(slide, colX(i) + colW, rowC + h / 2, colX(i + 1), rowC + h / 2, "start"));

  // Barrier between the parallel phase and central resolution.
  segment(slide, centre(3), rowB + h, centre(3), rowC, "end");
  slide.addShape(pres.shapes.RECTANGLE, { x: centre(3) - 0.7, y: 3.17, w: 1.4, h: 0.08, fill: { color: MINT }, line: { color: MINT, width: 0.5 } });
  text(slide, "barrier: all workers done", centre(3) - 3.12, 3.08, 2.3, 0.26, { fontSize: 12, color: MINT, align: "right", valign: "middle" });

  // Loop back to the start.
  segment(slide, 0.46, rowC + h / 2, colX(1), rowC + h / 2);
  segment(slide, 0.46, 1.34, 0.46, rowC + h / 2);
  segment(slide, 0.46, 1.34, 0.75, 1.34, "end");
  text(slide, "next tick", 0.75, rowC + h / 2 - 0.3, 1.2, 0.24, { fontSize: 12 });

  const entry = (x, y, w, color, label) => {
    dot(slide, x, y + 0.06, color);
    text(slide, label, x + 0.18, y, w, 0.22, { fontSize: 11, color: BRIGHT_MUTED, valign: "middle" });
  };
  entry(0.4, 4.6, 2.3, MINT, "worker threads (parallel backend)");
  entry(3.0, 4.6, 2.2, GOLD, "central resolution & commit");
  entry(0.4, 4.82, 3.0, MUTED, "main-thread setup and bookkeeping");
  text(slide, "All non-mint steps run on the main thread in a fixed order.", 0.4, 5.04, 5.1, 0.22, { fontSize: 11, color: BRIGHT_MUTED, valign: "middle" });

  panel(slide, 5.75, 4.55, 3.85, 0.7);
  text(slide, [
    { text: "Frame loop (main.cpp)", options: { bold: true, breakLine: true, fontSize: 12 } },
    { text: "input \u2192 up to 8 fixed steps (accumulator)", options: { fontSize: 11, color: BRIGHT_MUTED, breakLine: true } },
    { text: "\u2192 feedback & audio \u2192 render", options: { fontSize: 11, color: BRIGHT_MUTED } },
  ], 5.93, 4.61, 3.52, 0.58, { valign: "middle" });
}

// ---------------------------------------------------------------- 4. Namespaces
function architectureSlide() {
  const slide = newSlide(4, "Namespaces and architecture",
    "Dependencies go one way. The desktop game uses raylib; it sends player input into the core and only reads the world back. " +
    "With ABYSS_BUILD_GAME=OFF (the default), CMake builds the core, the benchmark and the tests without raylib; turning it on adds the desktop game. " +
    "Namespaces are few: one project namespace, portable math in the core, and synthesis and colours on the desktop side.");

  const heading = (label, y) => text(slide, label, 0.55, y, 3.9, 0.2, { fontSize: 11, color: BRIGHT_MUTED, bold: true });
  const chips = (labels, y) => labels.forEach((label, i) =>
    chip(slide, label, 0.52 + (i % 3) * 1.37, y + Math.floor(i / 3) * 0.33, 1.32, 0.28));

  // Desktop layer.
  panel(slide, 0.4, 1.0, 4.3, 1.62);
  text(slide, "abyss (desktop game)", 0.55, 1.07, 3.9, 0.28, { fontSize: 16, bold: true });
  text(slide, "raylib 5.5: window, input, drawing, audio", 0.55, 1.37, 3.9, 0.22, { fontSize: 12, color: MUTED });
  heading("classes", 1.66);
  chips(["FrameRenderer", "CreatureArt", "CreatureRig", "PostFx", "GameAudio"], 1.88);

  segment(slide, 1.0, 2.62, 1.0, 3.04, "end", TEXT);
  text(slide, "depends on", 1.1, 2.72, 0.9, 0.22, { fontSize: 12, valign: "middle" });
  text(slide, "data: PlayerInput in, const World& out", 2.15, 2.72, 3.3, 0.22, { fontSize: 11, color: BRIGHT_MUTED, valign: "middle" });

  // Core library.
  panel(slide, 0.4, 3.04, 4.3, 2.18, { line: MINT, width: 1.75 });
  text(slide, "abyss_core (static library)", 0.55, 3.11, 3.9, 0.28, { fontSize: 16, bold: true, color: MINT });
  text(slide, "no raylib, no display, no wall clock in game logic", 0.55, 3.41, 3.9, 0.22, { fontSize: 12, color: MUTED });
  heading("classes and structs", 3.69);
  chips(["Simulation", "World", "Agent", "SpatialGrid", "ThreadPool"], 3.91);
  heading("modules (.cpp)", 4.65);
  text(slide, "boids, steering, combat, resources, evolution", 0.55, 4.89, 4.05, 0.22, { fontSize: 13 });

  // Headless consumers of the core.
  const side = (y, name, sub) => {
    panel(slide, 5.52, y, 1.36, 0.88);
    text(slide, [
      { text: name, options: { bold: true, breakLine: true, fontSize: 12 } },
      { text: sub, options: { color: MUTED, fontSize: 12 } },
    ], 5.54, y + 0.04, 1.32, 0.8, { valign: "middle", align: "center" });
    segment(slide, 4.7, y + 0.44, 5.52, y + 0.44, "start");
    text(slide, "depends on", 4.72, y + 0.18, 0.8, 0.22, { fontSize: 11, color: BRIGHT_MUTED, align: "center" });
  };
  side(3.22, "abyss_benchmark", "(headless timing)");
  side(4.22, "tests", "72 CTest tests");

  // Namespace list, tagged with the layer it lives in.
  panel(slide, 7.05, 1.0, 2.55, 4.22);
  text(slide, "Namespaces", 7.2, 1.12, 2.3, 0.3, { fontSize: 18, bold: true });
  const spaces = [
    [1.52, 0.22, "abyss", "both layers", "all project code"],
    [2.22, 0.62, "abyss::portable_math", "core", "fixed-order sin/cos/atan2 for cross-platform results"],
    [3.1, 0.4, "abyss::synth", "desktop", "synthesized sound effects"],
    [3.96, 0.4, "abyss::ui_palette", "desktop", "single colour source for the UI"],
  ];
  spaces.forEach(([y, h, name, layer, purpose]) => {
    text(slide, name, 7.2, y, 2.35, 0.22, { fontFace: MONO, fontSize: 12, color: MINT });
    text(slide, [
      { text: `${layer}: `, options: { bold: true } },
      { text: purpose },
    ], 7.2, y + 0.25, 2.3, h, { fontSize: 12 });
  });
  text(slide, [
    { text: "+ " },
    { text: "detail", options: { fontFace: MONO } },
    { text: " and anonymous namespaces for internals" },
  ], 7.2, 4.76, 2.3, 0.42, { fontSize: 11, color: BRIGHT_MUTED });
}

// ---------------------------------------------------------------- 5. Classes
function classSlide() {
  const slide = newSlide(5, "Core classes and ownership",
    "Simulation is the centre. It is move-only and owns everything that changes: the observable World, a second agent buffer, two spatial grids, the thread pool and the random generator used during play. " +
    "World holds all agents as one contiguous vector of Agent structs, sorted by id. " +
    "Rendering and audio live outside; they read a const World and never mutate the simulation, so the same core runs with or without a window.");

  const node = (x, y, w, h, name, purpose) => {
    panel(slide, x, y, w, h);
    text(slide, [
      { text: name, options: { fontFace: MONO, fontSize: 13, color: TEXT, breakLine: true } },
      { text: purpose, options: { fontSize: 12, color: MUTED } },
    ], x + 0.12, y + 0.03, w - 0.18, h - 0.06, { valign: "middle" });
  };
  const label = (value, x, y, w, align = "left") =>
    text(slide, value, x, y, w, 0.22, { fontSize: 11, color: BRIGHT_MUTED, align });

  // Simulation, with World directly below it.
  panel(slide, 3.45, 1.0, 2.5, 1.3, { line: MINT, width: 2 });
  text(slide, [
    { text: "Simulation", options: { fontFace: MONO, fontSize: 20, bold: true, color: MINT, breakLine: true } },
    { text: "fixed-step engine; owns all state, the RNG and scheduling", options: { fontSize: 12 } },
  ], 3.55, 1.04, 2.3, 1.22, { valign: "middle", align: "center" });
  node(3.45, 2.82, 2.5, 0.96, "World", "agents, food, hotspots, ink; plain observable state");
  segment(slide, 4.7, 2.3, 4.7, 2.82, "end");
  label("owns", 4.8, 2.45, 0.6);

  node(0.4, 2.97, 2.35, 0.66, "std::vector<Agent>", "AoS, sorted by id");
  segment(slide, 2.75, 3.3, 3.45, 3.3, "start");
  label("contains", 2.75, 3.05, 0.7, "center");
  node(0.4, 1.4, 2.35, 1.0, "Agent", "id, species, position, velocity, size, health, timers, attack phase");
  segment(slide, 1.575, 2.4, 1.575, 2.97, "start");
  label("each element", 1.675, 2.57, 1.1);

  // Right: bus with the other owned members.
  const targets = [
    ["next_agents_", "write buffer, swapped each tick"],
    ["SpatialGrid x2", "agents and food; counting-sort broad phase"],
    ["ThreadPool", "persistent fork/join workers, via unique_ptr"],
    ["std::mt19937", "main thread only; workers use no RNG"],
  ];
  const ys = [1.0, 1.77, 2.54, 3.31];
  targets.forEach(([name, purpose], i) => {
    node(6.7, ys[i], 2.9, 0.7, name, purpose);
    segment(slide, 6.38, ys[i] + 0.35, 6.7, ys[i] + 0.35, "end");
  });
  segment(slide, 5.95, 1.65, 6.38, 1.65);
  segment(slide, 6.38, ys[0] + 0.35, 6.38, ys[3] + 0.35);
  label("owns", 5.95, 1.4, 0.43, "center");

  // Presentation layer reads the world.
  panel(slide, 0.4, 4.28, 9.2, 0.94, { fill: BG });
  segment(slide, 4.7, 3.78, 4.7, 4.28, "start", MUTED, "dash");
  label("reads const World&", 4.8, 3.92, 1.8);
  text(slide, "Presentation", 0.54, 4.35, 3, 0.22, { fontSize: 12, bold: true, color: MUTED });
  const views = [
    ["FrameRenderer", "frame composition"],
    ["CreatureArt", "textured meshes"],
    ["CreatureRig", "swim/jaw/fin deformation"],
    ["PostFx", "glow, grading"],
    ["GameAudio", "music and effects"],
  ];
  views.forEach(([name, purpose], i) => {
    const x = 0.5 + i * 1.81;
    panel(slide, x, 4.62, 1.76, 0.52);
    text(slide, [
      { text: name, options: { fontFace: MONO, fontSize: 12, color: TEXT, breakLine: true } },
      { text: purpose, options: { fontSize: 11, color: MUTED } },
    ], x + 0.02, 4.64, 1.72, 0.48, { valign: "middle", align: "center" });
  });
}

// ---------------------------------------------------------------- 6. Functions
function functionSlide() {
  const slide = newSlide(6, "Key functions",
    "Step fixes the order of every phase. Move_agent reads only the current state and writes only its own slots, so the pool can hand each worker a contiguous slice of agents and run them without locks, then wait for all. " +
    "The grid is a counting sort that returns candidates in index order, which is why its floating-point results equal brute force. " +
    "Combat resolves bites centrally by attacker id, and evolution handles level-ups.");

  const cards = [
    [["Simulation::step(input)"], "Fixes the order of every phase in a tick.", "src/simulation.cpp"],
    [["Simulation::move_agent(...) const"], "Reads only the current state and writes only its own next-state slot, so many threads can run it without locks.", "src/steering.cpp"],
    [["SpatialGrid::rebuild / query"], "Counting sort, O(cells + N); queries return candidates in index order so float sums match brute force.", "include/abyss/spatial_grid.hpp"],
    [["ThreadPool::run(count, task)"], "Persistent workers, contiguous slices, waits for all, rethrows worker exceptions.", "src/thread_pool.cpp"],
    [["Simulation::resolve_combat()", "+ food_relation()"], "Central, attacker-id order; the size ratio decides swallow / gang-bite / danger.", "src/combat.cpp"],
    [["Simulation::update_evolution()", "+ trait_for_level()"], "Level-up without pausing: bigger body, fixed trait per level, no random draw.", "src/evolution.cpp"],
  ];
  cards.forEach(([signature, explanation, file], i) => {
    const x = 0.4 + (i % 2) * 4.65;
    const y = 0.98 + Math.floor(i / 2) * 1.5;
    const sigH = 0.23 * signature.length;
    panel(slide, x, y, 4.55, 1.25);
    text(slide, signature.map((line, n) => ({ text: line, options: { breakLine: n < signature.length - 1 } })),
      x + 0.18, y + 0.07, 4.25, sigH, { fontFace: MONO, fontSize: 13 });
    text(slide, explanation, x + 0.18, y + 0.09 + sigH, 4.25, 0.44, { fontSize: 12.5 });
    text(slide, file, x + 0.18, y + 1.02, 4.25, 0.2, { fontFace: MONO, fontSize: 11, color: MUTED });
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
    ["46.1 ms", "brute force", "baseline", TEXT],
    ["8.33 ms", "uniform grid", "5.5\u00d7 vs brute", GOLD],
    ["2.91 ms", "grid + 8 workers", "15.8\u00d7 vs brute", MINT],
  ];
  stats.forEach(([value, name, ratio, color], i) => {
    const x = 0.4 + i * 1.93;
    panel(slide, x, 1.0, 1.83, 1.04);
    text(slide, value, x, 1.03, 1.83, 0.5, { fontSize: 31, bold: true, color, align: "center", valign: "middle" });
    text(slide, [
      { text: name, options: { breakLine: true } },
      { text: ratio },
    ], x, 1.56, 1.83, 0.42, { fontSize: 12, color: BRIGHT_MUTED, align: "center", valign: "middle" });
  });
  text(slide, "per tick, official world (~5,900 agents)", 0.4, 2.1, 5.69, 0.22, { fontSize: 12 });

  // Bar chart from native shapes, so the budget line is exact in any renderer.
  const base = 3.88;
  const perMs = 1.36 / 46.1;
  const bars = [
    ["brute", 46.1, MUTED], ["grid", 8.33, GOLD], ["grid+pool 1", 9.78, MINT],
    ["grid+pool 2", 5.48, MINT], ["grid+pool 4", 3.82, MINT], ["grid+pool 8", 2.91, MINT],
  ];
  bars.forEach(([name, ms, color], i) => {
    const x = 0.4 + i * 0.95;
    const height = ms * perMs;
    slide.addShape(pres.shapes.RECTANGLE, { x: x + 0.17, y: base - height, w: 0.6, h: height, fill: { color }, line: { color, width: 0.5 } });
    text(slide, ms.toFixed(2), x, base - height - 0.2, 0.94, 0.19, { fontSize: 11, align: "center", valign: "bottom" });
    text(slide, name, x, base + 0.04, 0.94, 0.2, { fontSize: 11, align: "center" });
  });
  segment(slide, 0.4, base, 6.09, base, undefined, BORDER);
  const budget = base - 16.7 * perMs;
  segment(slide, 0.4, budget, 6.09, budget, undefined, EMBER, "dash");
  text(slide, "60 Hz budget 16.7 ms", 3.6, budget - 0.23, 2.45, 0.2, { fontSize: 11, color: EMBER, align: "right" });

  text(slide,
    "Ubuntu 22.04 VM (Xeon E5-2660 v2, 8 vCPU), GCC 11.4 -O3, median of 5. The grid is slower than brute force for sparse small populations " +
    "(2.3\u20133.4\u00d7 slower at 25\u2013100 agents in the big world) and in clustered/dense cases (e.g. clustered 2,000: 0.68\u00d7).",
    0.4, 4.22, 9.2, 0.44, { fontSize: 11, color: BRIGHT_MUTED });

  panel(slide, 6.35, 1.0, 3.25, 3.12);
  text(slide, "Correctness", 6.55, 1.12, 2.9, 0.3, { fontSize: 18, bold: true });
  const checks = [
    "72 CTest tests",
    "Per-tick full-state equality: brute = grid = parallel",
    "Playthrough traces compared across glibc, musl, macOS arm64, Windows x64",
    "CI on Linux, macOS and Windows",
  ];
  text(slide, checks.map((item, i) => ({
    text: item, options: { bullet: { indent: 14 }, breakLine: i < checks.length - 1 },
  })), 6.55, 1.56, 2.9, 2.5, { fontSize: 14, paraSpaceAfter: 10 });

  panel(slide, 0.4, 4.74, 9.2, 0.5);
  text(slide, [
    { text: "Demo keys", options: { bold: true, breakLine: true, fontSize: 12 } },
    { text: "--demo-mode", options: { fontFace: MONO, fontSize: 11, color: MUTED } },
  ], 0.52, 4.76, 1.15, 0.46, { valign: "middle" });
  const keys = [
    ["F1", "all keys", 0.98], ["F2", "scenes", 0.96], ["F4", "backend", 1.04], ["F5", "level up", 1.04],
    ["F8", "Frenzy", 0.96], ["F10", "fast-fwd", 1.08], ["F12", "boss 1 HP", 1.2],
  ];
  let x = 1.66;
  keys.forEach(([key, action, w]) => {
    slide.addText([
      { text: `${key} `, options: { fontFace: MONO, bold: true, color: MINT } },
      { text: action },
    ], {
      shape: pres.shapes.ROUNDED_RECTANGLE, rectRadius: 0.16,
      x, y: 4.83, w, h: 0.32, margin: 0, align: "center", valign: "middle",
      fontFace: SANS, fontSize: 11.5, color: TEXT, fill: { color: BG }, line: { color: BORDER, width: 0.75 },
    });
    x += w + 0.07;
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
