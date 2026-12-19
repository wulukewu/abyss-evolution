Abyss: Evolution {#mainpage}
==================

\htmlonly
<section class="ae-hero ae-bleed" id="ae-hero">
  <img class="ae-hero-art" src="hero.jpg" alt="Illustration made from the game's own art: a small school of fish swims above the Leviathan near the seafloor of the abyss" width="2560" height="1440"/>
  <div class="ae-hero-shade" aria-hidden="true"></div>
  <canvas class="ae-school" aria-hidden="true"></canvas>
  <div class="ae-rays" aria-hidden="true"></div>
  <div class="ae-hero-inner">
    <div class="ae-hero-text">
      <p class="ae-eyebrow ae-rise" style="--d: 0">A 2D ocean survival game in C++20</p>
      <h2 class="ae-hero-title ae-rise" style="--d: 1">ABYSS<span>E V O L U T I O N</span></h2>
      <p class="ae-hero-lead ae-rise" style="--d: 2">Lead a school into the deep. Feed, evolve and take on the Leviathan.</p>
      <div class="ae-hero-actions ae-rise" style="--d: 3">
        <a class="ae-button ae-primary ae-dl-main" data-ae-dl-main href="https://github.com/wulukewu/abyss-evolution/releases/latest">
          <svg class="ae-dl-arrow" viewBox="0 0 24 24" aria-hidden="true"><path d="M12 4v11m0 0-4.5-4.5M12 15l4.5-4.5M5 19.5h14" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>
          <span class="ae-dl-text"><strong data-ae-dl-label>Download the game</strong><small data-ae-dl-meta>Windows &middot; macOS &middot; Linux &middot; free</small></span>
        </a>
        <a class="ae-button ae-ghost" href="play.html">How to play</a>
      </div>
      <p class="ae-dl-alt ae-rise" style="--d: 4" data-ae-dl-alt>Windows, macOS and Linux builds are on <a href="https://github.com/wulukewu/abyss-evolution/releases/latest">GitHub Releases</a>.</p>
    </div>
  </div>
  <p class="ae-hero-hint ae-rise" style="--d: 5">The fish behind this text flock with Boids rules, like the school in the game. Move your pointer to lead them.</p>
  <a class="ae-scroll-cue" href="#ae-features" aria-label="Scroll to the features"><span></span></a>
</section>

<section class="ae-section" id="ae-features">
  <p class="ae-eyebrow ae-reveal">The game</p>
  <h2 class="ae-section-title ae-reveal">One leader, a whole school behind you</h2>
  <p class="ae-section-lead ae-reveal">You steer the leader of a small school of fish with the mouse. The rest of the school follows on its
  own: it keeps formation, forages, bites prey that is too big for one fish, and scatters from predators.</p>
  <div class="ae-features">
    <article class="ae-feature ae-reveal" style="--d: 0">
      <svg viewBox="0 0 32 32" aria-hidden="true"><path d="M5 16c4-6 11-7 17-3l5-4v14l-5-4c-6 4-13 3-17-3Z" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"/><circle cx="10" cy="15" r="1.4" fill="currentColor"/></svg>
      <h3>Lead the school</h3>
      <p>Point the way and the school follows. Hold click or Space to sprint, right click to spread out and forage wider.</p>
    </article>
    <article class="ae-feature ae-reveal ae-gold" style="--d: 1">
      <svg viewBox="0 0 32 32" aria-hidden="true"><circle cx="9" cy="16" r="3.5" fill="none" stroke="currentColor" stroke-width="1.8"/><circle cx="18" cy="16" r="5" fill="none" stroke="currentColor" stroke-width="1.8"/><circle cx="18" cy="16" r="8.5" fill="none" stroke="currentColor" stroke-width="1.2" stroke-dasharray="2 2.5"/></svg>
      <h3>Read the food chain</h3>
      <p>Green prey you swallow, gold you bite together, red can swallow you. The colours shift every time you grow.</p>
    </article>
    <article class="ae-feature ae-reveal ae-violet" style="--d: 2">
      <svg viewBox="0 0 32 32" aria-hidden="true"><path d="M16 4v24M8 12l8-8 8 8M8 20l8-8 8 8" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>
      <h3>Evolve</h3>
      <p>Feeding breeds new fish and levels up the school. Each level makes it bigger and adds a trait, from faster swimming to sharper teeth.</p>
    </article>
    <article class="ae-feature ae-reveal ae-ember" style="--d: 3">
      <svg viewBox="0 0 32 32" aria-hidden="true"><path d="M4 18c5-8 15-10 24-4-4 1-6 3-7 6-6 1-12 1-17-2Z" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"/><path d="M12 18l2 3 2-3 2 3 2-3" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linejoin="round"/><circle cx="22" cy="15" r="1.3" fill="currentColor"/></svg>
      <h3>Face the Leviathan</h3>
      <p>Follow the canyon down through the Midnight Zone. Sprint out of its lunges, counterattack when it misses, and wear it down together.</p>
    </article>
  </div>
</section>

<section class="ae-section">
  <p class="ae-eyebrow ae-reveal">The ocean</p>
  <h2 class="ae-section-title ae-reveal">Three zones, one continuous basin</h2>
  <div class="ae-depth">
    <figure class="ae-reveal" style="--d: 0">
      <div class="ae-depth-img"><img src="zone-sunlight.jpg" alt="Illustration: the school heads for gold food in the Sunlight Zone, past a silver shoal and a puffer" width="1472" height="920" loading="lazy"/></div>
      <figcaption><span class="ae-depth-tag">01</span><strong>Sunlight Zone</strong>Shoals, shrimp, puffers and the first hunters. Feed and grow.</figcaption>
    </figure>
    <figure class="ae-reveal" style="--d: 1">
      <div class="ae-depth-img"><img src="zone-twilight.jpg" alt="Illustration: a barracuda winds up a dashed strike line at the school in the Twilight Zone, beside a jellyfish" width="1472" height="920" loading="lazy"/></div>
      <figcaption><span class="ae-depth-tag">02</span><strong>Twilight Zone</strong>The walls close in: lanternfish, jellyfish, squid ink and barracudas.</figcaption>
    </figure>
    <figure class="ae-reveal" style="--d: 2">
      <div class="ae-depth-img"><img src="zone-midnight.jpg" alt="Illustration: the school slips between a gulper eel and an angler by a vent in the Midnight Zone" width="1491" height="933" loading="lazy"/></div>
      <figcaption><span class="ae-depth-tag">03</span><strong>Midnight Zone</strong>Anglers, gulper eels and octopuses by the vents, then the canyon to the abyss.</figcaption>
    </figure>
  </div>
  <div class="ae-stats ae-reveal">
    <div><strong data-ae-count="3">3</strong><span>depth zones</span></div>
    <div><strong data-ae-count="12">12</strong><span>species to meet</span></div>
    <div><strong data-ae-count="90">90</strong><span>fish in a fully grown school</span></div>
    <div><strong data-ae-count="6000" data-ae-prefix="~">~6,000</strong><span>creatures in the world</span></div>
    <div><strong data-ae-count="3">3</strong><span>simulation backends</span></div>
  </div>
</section>

<section class="ae-section ae-engine">
  <div class="ae-engine-text ae-reveal">
    <p class="ae-eyebrow">Under the hood</p>
    <h2 class="ae-section-title">A deterministic simulation, written from scratch</h2>
    <p>Every creature is an agent that steers with Boids rules and a small state machine. Neighbor search runs on
    a uniform spatial grid, and a reusable thread pool can update all creatures in parallel. Each of these
    choices is checked against a sequential brute-force reference, tick by tick, so the fast paths give exactly
    the same game.</p>
    <p><a class="ae-link-arrow" href="architecture.html">How a tick works</a> <a class="ae-link-arrow" href="api.html">Browse the API</a></p>
  </div>
  <figure class="ae-bench ae-reveal" style="--d: 1">
    <figcaption><strong>One tick of the full world</strong><span>about 6,000 creatures, lower is faster</span></figcaption>
    <div class="ae-bench-row"><span>Brute force</span><div class="ae-bench-track"><i style="--w: 100%"></i></div><b>46.1 ms</b></div>
    <div class="ae-bench-row ae-cool"><span>Uniform grid</span><div class="ae-bench-track"><i style="--w: 18%"></i></div><b>8.3 ms</b></div>
    <div class="ae-bench-row ae-mint"><span>Grid + 8 workers</span><div class="ae-bench-track"><i style="--w: 6.3%"></i></div><b>2.9 ms</b></div>
    <p class="ae-bench-note">Median of five Release trials on an 8-vCPU Xeon VM with GCC 11; the machine was not idle. Protocol and
    caveats: <a href="https://github.com/wulukewu/abyss-evolution/blob/main/docs/PERFORMANCE.md">performance record</a>.</p>
  </figure>
</section>

<section class="ae-section ae-bleed ae-download" id="download">
  <div class="ae-download-inner">
    <p class="ae-eyebrow ae-reveal">Download</p>
    <h2 class="ae-section-title ae-reveal">Play it on your computer</h2>
    <p class="ae-release ae-reveal" data-ae-release>Latest release <a data-ae-release-link href="https://github.com/wulukewu/abyss-evolution/releases/latest"><span data-ae-release-tag>on GitHub</span></a> <span class="ae-release-date" data-ae-release-date></span></p>
    <div class="ae-platforms">
      <article class="ae-platform ae-reveal" data-ae-platform="windows" style="--d: 0">
        <span class="ae-platform-badge">Recommended for you</span>
        <svg viewBox="0 0 32 32" aria-hidden="true"><rect x="4" y="6" width="24" height="18" rx="2" fill="none" stroke="currentColor" stroke-width="1.8"/><path d="M16 6v18M4 15h24M11 28h10" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"/></svg>
        <h3>Windows</h3>
        <p class="ae-platform-req">64-bit (x64)</p>
        <a class="ae-button ae-primary" href="https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-windows-x64.zip">Download <span data-ae-size></span></a>
        <p class="ae-platform-file"><code>abyss-windows-x64.zip</code></p>
        <p class="ae-platform-how">Unzip and double-click <code>abyss.exe</code>. If SmartScreen appears, choose <em>More info &rarr; Run anyway</em>.</p>
      </article>
      <article class="ae-platform ae-reveal" data-ae-platform="macos" style="--d: 1">
        <span class="ae-platform-badge">Recommended for you</span>
        <svg viewBox="0 0 32 32" aria-hidden="true"><rect x="6" y="7" width="20" height="14" rx="1.6" fill="none" stroke="currentColor" stroke-width="1.8"/><path d="M3 25h26l-2 2H5Z" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"/></svg>
        <h3>macOS</h3>
        <p class="ae-platform-req">Intel and Apple Silicon, macOS 11 or newer</p>
        <a class="ae-button ae-primary" href="https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-macos-universal2.zip">Download <span data-ae-size></span></a>
        <p class="ae-platform-file"><code>abyss-macos-universal2.zip</code></p>
        <p class="ae-platform-how">Unzip, then right-click <code>abyss</code> in Finder and choose <em>Open</em> the first time.</p>
      </article>
      <article class="ae-platform ae-reveal" data-ae-platform="linux" style="--d: 2">
        <span class="ae-platform-badge">Recommended for you</span>
        <svg viewBox="0 0 32 32" aria-hidden="true"><rect x="4" y="6" width="24" height="20" rx="2" fill="none" stroke="currentColor" stroke-width="1.8"/><path d="M9 13l4 3-4 3M15 20h7" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>
        <h3>Linux</h3>
        <p class="ae-platform-req">Ubuntu 24.04 x86_64, X11 or XWayland</p>
        <a class="ae-button ae-primary" href="https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-linux-x86_64.tar.gz">Download <span data-ae-size></span></a>
        <p class="ae-platform-file"><code>abyss-linux-x86_64.tar.gz</code></p>
        <p class="ae-platform-how">Run <code>tar -xzf abyss-linux-x86_64.tar.gz</code>, then <code>./abyss</code>.</p>
      </article>
    </div>
    <p class="ae-download-note ae-reveal">Free and open source. Fonts, art and audio are built into the game, so it plays offline. The builds are
    not signed; check <code>SHA256SUMS.txt</code> on the release page, or <a href="build.html">build it from source</a>.</p>
  </div>
</section>
\endhtmlonly

## Explore the documentation

<div class="ae-cards">

- \subpage play <br/>Controls, the food-chain colors, Frenzy, evolution traits and the demo mode.
- \subpage build <br/>Download a desktop build, or build and test it on Windows, macOS or Ubuntu.
- \subpage architecture <br/>How a frame and a simulation tick flow, the three backends, the grid and the thread pool.
- \subpage api <br/>Generated reference for every public class, function and constant, with call graphs.
- \subpage credits <br/>Papers, libraries, fonts, music, sound effects and how AI tools were used.

</div>

## About the project

Abyss: Evolution is the final project for the Fall 2026 course *Computer Programming and
Application* at National Central University, Taiwan, by Chun-Chen Wu (Department of Mathematics). The
[submitted proposal](https://github.com/wulukewu/abyss-evolution/blob/main/docs/proposal.pdf) defines the
scope. Development happens in reviewed stages; the current status of each stage is tracked in the
[roadmap on GitHub](https://github.com/wulukewu/abyss-evolution/blob/main/docs/ROADMAP.md).

The [README](https://github.com/wulukewu/abyss-evolution#readme) and this site are in English; most
detailed project documents under `docs/` (design notes, stage records and test evidence) are written in
Traditional Chinese. The API reference is generated from the English comments in the source.
