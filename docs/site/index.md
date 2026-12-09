Abyss: Evolution {#mainpage}
==================

\htmlonly
<section class="ae-hero">
  <div class="ae-hero-text">
    <p class="ae-eyebrow">A 2D ocean survival game in C++20</p>
    <h2 class="ae-hero-title">ABYSS<span>E V O L U T I O N</span></h2>
    <p class="ae-hero-lead">Lead a school into the deep. Feed, evolve and take on the Leviathan.</p>
    <p class="ae-hero-actions">
      <a class="ae-button ae-primary" href="https://github.com/wulukewu/abyss-evolution/releases/latest">Download the game</a>
      <a class="ae-button" href="play.html">How to play</a>
      <a class="ae-button" href="build.html">Download and build</a>
    </p>
  </div>
  <figure class="ae-hero-shot">
    <img src="hero.jpg" alt="A school of about twenty fish meets the Leviathan head-on near the seafloor of the Midnight Zone" width="800" height="450"/>
  </figure>
</section>
\endhtmlonly

You steer the leader of a small school of fish with the mouse. The rest of the school follows on its own:
it keeps formation, forages, bites prey that is too big for one fish, and scatters from predators. Eat to
breed new members and gain levels, gain a new trait at every level, and dive from the bright Sunlight Zone to
the dark seafloor of the Midnight Zone, where the Leviathan waits.

Behind the game is a deterministic simulation core written from scratch. Every creature is an agent that
steers with Boids rules and a small state machine. Neighbor search runs on a uniform spatial grid, and a
reusable thread pool can update all creatures in parallel. Each of these choices is checked against a
sequential brute-force reference, tick by tick.

\htmlonly
<div class="ae-stats">
  <div><strong>3</strong><span>depth zones</span></div>
  <div><strong>12</strong><span>species to meet</span></div>
  <div><strong>90</strong><span>fish in a fully grown school</span></div>
  <div><strong>3</strong><span>simulation backends</span></div>
</div>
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
