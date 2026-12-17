Download and build {#build}
==================

\htmlonly<p class="ae-eyebrow">Getting started</p>\endhtmlonly

The game runs on Windows x64, macOS (Intel and Apple Silicon, one universal2 package) and Ubuntu 24.04
x86_64. Fonts and audio are embedded in
the executable, so a build has no data files to copy and plays offline.

## Download a desktop build

Published releases are attached to
[GitHub Releases](https://github.com/wulukewu/abyss-evolution/releases), no GitHub account needed. The
package for the system you are browsing from is marked; every button points at the newest published
release.

\htmlonly
<p class="ae-release" data-ae-release>Latest release <a data-ae-release-link href="https://github.com/wulukewu/abyss-evolution/releases/latest"><span data-ae-release-tag>on GitHub</span></a> <span class="ae-release-date" data-ae-release-date></span></p>
<div class="ae-platforms">
  <article class="ae-platform" data-ae-platform="windows" style="--d: 0">
    <span class="ae-platform-badge">Recommended for you</span>
    <svg viewBox="0 0 32 32" aria-hidden="true"><rect x="4" y="6" width="24" height="18" rx="2" fill="none" stroke="currentColor" stroke-width="1.8"/><path d="M16 6v18M4 15h24M11 28h10" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"/></svg>
    <h3>Windows</h3>
    <p class="ae-platform-req">64-bit (x64)</p>
    <a class="ae-button ae-primary" href="https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-windows-x64.zip">Download <span data-ae-size></span></a>
    <p class="ae-platform-file"><code>abyss-windows-x64.zip</code></p>
    <p class="ae-platform-how">Unzip and double-click <code>abyss.exe</code>. If SmartScreen appears, choose <em>More info &rarr; Run anyway</em>.</p>
  </article>
  <article class="ae-platform" data-ae-platform="macos" style="--d: 1">
    <span class="ae-platform-badge">Recommended for you</span>
    <svg viewBox="0 0 32 32" aria-hidden="true"><rect x="6" y="7" width="20" height="14" rx="1.6" fill="none" stroke="currentColor" stroke-width="1.8"/><path d="M3 25h26l-2 2H5Z" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round"/></svg>
    <h3>macOS</h3>
    <p class="ae-platform-req">Intel and Apple Silicon, macOS 11 or newer</p>
    <a class="ae-button ae-primary" href="https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-macos-universal2.zip">Download <span data-ae-size></span></a>
    <p class="ae-platform-file"><code>abyss-macos-universal2.zip</code></p>
    <p class="ae-platform-how">Unzip, then right-click <code>abyss</code> in Finder and choose <em>Open</em> the first time.</p>
  </article>
  <article class="ae-platform" data-ae-platform="linux" style="--d: 2">
    <span class="ae-platform-badge">Recommended for you</span>
    <svg viewBox="0 0 32 32" aria-hidden="true"><rect x="4" y="6" width="24" height="20" rx="2" fill="none" stroke="currentColor" stroke-width="1.8"/><path d="M9 13l4 3-4 3M15 20h7" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>
    <h3>Linux</h3>
    <p class="ae-platform-req">Ubuntu 24.04 x86_64, X11 or XWayland</p>
    <a class="ae-button ae-primary" href="https://github.com/wulukewu/abyss-evolution/releases/latest/download/abyss-linux-x86_64.tar.gz">Download <span data-ae-size></span></a>
    <p class="ae-platform-file"><code>abyss-linux-x86_64.tar.gz</code></p>
    <p class="ae-platform-how">Run <code>tar -xzf abyss-linux-x86_64.tar.gz</code>, then <code>./abyss</code>.</p>
  </article>
</div>
\endhtmlonly

Filenames are version-stable; every release page records which date-version (`vYYYY.MM.DD[.N]`) and commit
they were built from, together with `SHA256SUMS.txt` to verify the download. Each package contains a
`HOW_TO_RUN.txt`. The builds are neither signed nor notarized. After checking where
the file came from:

- **Windows:** in the SmartScreen dialog choose *More info → Run anyway*.
- **macOS:** right-click `abyss` in Finder and choose *Open*, or run `xattr -d com.apple.quarantine ./abyss`.
- **Ubuntu:** an X11 or XWayland session with OpenGL 3.3 is required. Missing libraries can be installed with
  `sudo apt install libgl1 libx11-6 libxrandr2 libxinerama1 libxcursor1 libxi6`.

### Development builds from Actions

Current packages are also produced by every full run of the
[Build and test](https://github.com/wulukewu/abyss-evolution/actions/workflows/build.yml) workflow as
artifacts. Use this when you want the desktop build of a specific branch or commit rather than the newest
published release:

1. Sign in to GitHub (artifacts are only downloadable when signed in).
2. Open **Actions → Build and test** and choose a successful run of the branch you want, usually `main`.
3. Scroll to **Artifacts** and download the one for your platform (`abyss-windows-x64`,
   `abyss-macos-universal2`, `abyss-linux-x86_64`). Artifacts expire after 90 days.

## Build from source

You need a C++20 compiler, CMake 3.22 or newer and Ninja (Windows uses the Visual Studio generator). Every
configuration is a CMake preset:

| Preset | Builds | Needs raylib |
|---|---|---|
| `headless-debug`, `headless-release` | Simulation core, tests and benchmark tools | No |
| `desktop-debug`, `desktop-release` | Everything above plus the `abyss` game | Yes, fetched at configure time |
| `windows-release` | The Windows game and tests with MSVC | Yes, fetched at configure time |

The desktop presets download a pinned raylib 5.5 source archive (verified by SHA-256) the first time you
configure. After that, building and running need no network.

### Ubuntu: headless build and tests

This build has no graphics, audio or network dependencies.

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build git
cmake --preset headless-debug
cmake --build --preset headless-debug
ctest --preset headless-debug --output-on-failure
```

Use the release preset for the long full-game regressions, and run a complete headless playthrough with any
seed, backend and worker count:

```sh
cmake --preset headless-release
cmake --build --preset headless-release
ctest --preset headless-release --output-on-failure
./build/headless-release/abyss_playthrough
./build/headless-release/abyss_playthrough 73 parallel 4
```

### Ubuntu: desktop game

The game uses X11. Install the development packages, then build, test and run:

```sh
sudo apt install libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake --preset desktop-release
cmake --build --preset desktop-release
ctest --preset desktop-release --output-on-failure
./build/desktop-release/abyss
```

### macOS (Intel and Apple Silicon)

The release preset builds a universal2 binary (`x86_64;arm64`, minimum macOS 11). Run in a native
terminal. The first time, install the tools with `xcode-select --install` and
`brew install cmake ninja`.

```sh
cmake --preset desktop-release
cmake --build --preset desktop-release --parallel 4
ctest --preset desktop-release --no-tests=error --output-on-failure
./build/desktop-release/abyss
```

### Windows x64

Install Visual Studio 2022 or Build Tools 2022 with the *Desktop development with C++* workload (MSVC v143
x64 and a Windows SDK) and CMake 3.22 or newer. In PowerShell, from the repository root:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release --parallel 4
ctest --preset windows-release --output-on-failure
.\build\windows-release\Release\abyss.exe
```

The game is a GUI program. To read the output of `--help` in PowerShell, wait for it and redirect it:

```powershell
Start-Process .\build\windows-release\Release\abyss.exe -ArgumentList '--help' -Wait -RedirectStandardOutput help.txt
Get-Content help.txt
```

## What the tests cover

CTest runs 72 tests:

- 58 simulation cases (controls, schooling, feeding competition, life cycle, evolution, combat and long-shot
  bites, the Leviathan, resources and invariants), 2 more functional cases (the synthesized sound clips and
  the saved settings file) and 1 same-platform replay;
- 4 optimization cases: grid candidates, sequential and parallel tick-by-tick equivalence, the thread pool and
  a backend switch in the middle of a run;
- 2 official playthroughs, each run on all three backends, where Grid and Parallel are compared with Brute on
  every tick;
- 4 naive-player survival cases (5 seeds each; the patrol case also checks its total losses over 30 more
  seeds against a floor derived from `main`) and 1 dodge regression.

Continuous integration runs these on Linux, Windows and macOS, and compares tick-by-tick traces from four
toolchains (Ubuntu glibc, Alpine musl, macOS and Windows). Matching traces on these toolchains are test
evidence, not a promise of bitwise determinism across all platforms.

## Generate this site locally

This site is generated by Doxygen 1.9.8 with Graphviz from `docs/site/` and the header comments in
`include/` and `src/`:

```sh
doxygen Doxyfile        # writes build/docs/html/index.html
```

When CMake finds Doxygen, `cmake --build <build-dir> --target docs` does the same. Warnings are written to
`build/docs/warnings.log`. The `Docs` workflow builds the site for every pull request (as a downloadable
artifact) and publishes it to GitHub Pages from `main`.
