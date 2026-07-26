# K.A.T.O — Kernel & Application Technical Orchestrator

[![Release](https://img.shields.io/github/v/release/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator?label=release)](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/total)](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/releases/latest)
[![Build and release](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/actions/workflows/release.yml/badge.svg)](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/actions/workflows/release.yml)
[![License: PolyForm Noncommercial 1.0.0](https://img.shields.io/badge/License-PolyForm--Noncommercial--1.0.0-blue.svg)](./LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows-0078D6.svg)](#running-the-compiled-version)

**K.A.T.O** is a comprehensive, open-source system monitoring and automation suite
for Windows, written in C++. It combines a real-time performance dashboard with a
toolbox for system administration, debloating, and software deployment — a
single-file, dependency-free program built directly on Win32 + WMI + PDH
(no .NET, no Electron, no third-party DLLs).

## Downloads

| | |
|---|---|
| **Compiled (recommended)** | [⬇ KATO.exe](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/releases/latest/download/KATO.exe) — clean release build, no console/log output, just run it |
| **Debug / test build** | [⬇ KATO-debug.exe](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/releases/latest/download/KATO-debug.exe) — same program with every error catcher and file logger left in, writes `C_automation_error.log` next to itself if something throws |
| **Source code** | [⬇ Source (zip)](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/archive/refs/heads/main.zip) · [Browse `source/`](./source) — build it yourself, see [Building it yourself](#building-it-yourself) |

The first two are built automatically by [GitHub Actions](.github/workflows/release.yml)
from `source/` and `test/` every time a new version tag is pushed, so they're
never stale relative to what's actually in the repo — no manually re-uploaded
binaries.

This repo also keeps all three flavors of the source itself, in case you'd
rather build it yourself than grab a release:

| Folder | What it is | Use it if you want to... |
|---|---|---|
| [`test/`](./test) | Full source, with every error catcher and debug logger left in | Debug a crash, or change the code and want to know *why* it broke |
| [`source/`](./source) | Same source, error catchers/logging stripped out | Read or build clean code, no log-file side effects |
| [`compile/`](./compile) | Pre-built binary, committed for convenience | Grab it directly from the repo instead of the Releases page |

## Table of contents

- [Downloads](#downloads)
- [Which version should I use?](#which-version-should-i-use)
- [Running the compiled version](#running-the-compiled-version)
- [What actually needs to ship with the exe](#what-actually-needs-to-ship-with-the-exe)
- [Building it yourself](#building-it-yourself)
- [Known issues / the honest part](#known-issues--the-honest-part)
- [What's working well](#whats-working-well)
- [License](#license)

## Which version should I use?

**`test/`** — this is the "if it breaks, tell me why" build. Every risky block
(WMI queries, PDH sampling, the background refresh thread, the process
snapshotting) is wrapped in `try/catch`, and on failure it appends a line to
`C_automation_error.log` next to the exe. Good for chasing down a bug or
running on a machine you don't fully trust yet. The trade-off: it writes a log
file to disk during normal use, and the catch blocks quietly swallow errors
that you might otherwise want to see fail loudly.

**`source/`** — identical program, minus `LogError()` and the log-writing
catch bodies. No `C_automation_error.log` will ever appear. This is what you'd
build for a "clean" release or if you're reading through the code and don't
want the noise. Trade-off: the `try/catch` shells are still there (so a stray
exception in the background thread won't take the whole app down), but nothing
gets recorded if something does throw — you'd only notice symptoms (a stat not
updating, etc.), not a cause.

**`compile/`** — a ready-to-run build of the `source/` version, so you don't
need Visual Studio or MinGW installed at all.

## Running the compiled version

Download `compile/KATO.exe` and run it. That's it — no installer.

A few things worth knowing:

- **Some features need Administrator.** Killing/suspending processes you
  don't own, setting CPU limits via Job Objects, and the "install Node/Python"
  shortcuts under Setup all either fail silently or trigger a UAC prompt
  depending on what you're doing. If something in the Tasks tab doesn't seem
  to work, try running as admin first.
- **Windows only**, obviously — it's built directly on Win32/WMI/PDH.
- No .NET runtime, no Visual C++ Redistributable, no other installs needed —
  see the next section for why.

## What actually needs to ship with the exe

You mentioned getting `main.exe`, `main.exe.manifest`, and `main.obj` out of a
Visual Studio build — here's what each one actually is:

- **`main.exe`** — the actual program. This is the only file you *need*.
- **`main.exe.manifest`** — tells Windows to use the modern themed version of
  the common controls (list views, buttons, etc.) instead of the flat
  Windows-2000-style ones. If you build with MSVC the way `build.bat` does
  (plain `cl.exe`, no `/MANIFEST:EMBED`), the linker writes this out as a
  side-by-side file, and the exe expects to find it next to itself at
  startup. Delete it and the app still runs, it'll just look dated.
  **The `compile/KATO.exe` in this repo doesn't have this problem** — the
  manifest is embedded directly into the binary as a resource, so there's
  nothing extra to ship.
- **`main.obj`** — the intermediate compiled object file from the *first*
  compilation step, before linking. You never need this to run the program.
  It's a build artifact, not a program dependency — safe to delete, and it's
  `.gitignore`'d in this repo so it never gets committed. (It's also the
  single biggest file in the original zip, at ~2.6 MB, for something that
  does nothing once `main.exe` exists.)

So: to hand someone a working copy, `main.exe` alone is enough if it was built
with an embedded manifest (like `compile/KATO.exe`); if it was built with
plain `cl.exe` like `build.bat` does, ship `main.exe` + `main.exe.manifest`
together and never `main.obj`.

Also — since it's a single statically-compiled Win32 program, there's no
separate runtime to install (no VC++ Redistributable, no .NET). If you build
it yourself with MSVC's defaults instead of the static MinGW build in this
repo, you may need the VC++ Redistributable on machines that don't already
have it, since `build.bat` doesn't pass a static-runtime flag.

## Building it yourself

Each of `test/` and `source/` ships its own `build.bat` (MSVC, matches the
original project) and `.vscode/tasks.json`. Open a Developer Command Prompt
for VS, `cd` into either folder, and run `build.bat`.

If you don't have Visual Studio, both also build fine with MinGW-w64:

```
g++ -std=c++17 -DUNICODE -D_UNICODE -O2 -static -static-libgcc -static-libstdc++ -mwindows -o KATO.exe main.cpp -lcrypt32 -lcomctl32 -lgdi32 -luser32 -lshell32 -ladvapi32 -lpsapi -lpdh -lwbemuuid -lole32 -loleaut32 -ltaskschd -liphlpapi -lws2_32 -ldwmapi -lwlanapi -luxtheme -ldxgi
```

That's exactly how `compile/KATO.exe` in this repo was produced (with an
extra embedded-manifest resource — see `main()`/`WinMain` for the manifest
dependency pragma if you want to do the same with MSVC's `/MANIFEST:EMBED`
instead).

## Known issues / the honest part

This project went through a "working version" and a "last version" that fixed
a bunch of things but broke the Tasks tab, and this repo is the merge of the
two. A few things are worth knowing about before you rely on it:

- **Right-click / row-coloring can target the wrong process group once a
  group above it is expanded.** The Tasks list mixes group rows and expanded
  child (PID) rows in the same flat list, but the context menu and row
  coloring both assume "row position in the list" == "index in the group
  array." That's only true when nothing above the clicked row is expanded —
  expand a group higher up in the list and everything below shifts, so
  right-click actions (Kill/Suspend/Resume/Set Priority) can silently act on
  a different process than the one you clicked. This bug exists in both
  original versions and wasn't introduced by the merge — it's just never been
  fixed. Worth knowing before you use "Kill All Instances" on a machine where
  it matters.
- **Expand/collapse is done by parsing the row's own display text** (looking
  for a `▶ ` / `▼ ` prefix and a `[group]` suffix) rather than tracking state
  by an ID. It works, but it's fragile — anything that changes how a group
  row's text is formatted will quietly break expand/collapse too.
- **No sorting inside an expanded group.** Groups are sorted by whichever
  column you clicked, but the child PID rows underneath a group always show
  up in raw snapshot order.
- **Full listview rebuild on every refresh**, not a virtual/owner-data list.
  Fine at normal process counts, but on a machine with an unusually large
  number of running processes this will get slower than it needs to be.
- **The Node.js/Python "quick install" buttons under Setup** run inline
  PowerShell and, in Python's case, always request admin elevation
  (`InstallAllUsers=1`). Reasonable default, but know that it'll trigger a UAC
  prompt every time even if Python's already installed for the current user
  only.

None of the above cause crashes in normal use — they're correctness/UX rough
edges, not stability problems.

## What's working well

- CPU/GPU/RAM/storage/network dashboards, all sourced from PDH/WMI directly
  — no scraping other tools, no elevated-only APIs required for the read-only
  stats.
- The actual **process grouping and refresh logic** (`RefreshProcesses()`) is
  solid — it computes both the grouped totals and the raw per-PID rows in one
  pass, and the merge in this repo means expanding a group now correctly
  shows its individual PIDs (that part was silently broken — always
  empty — in the original "working" version, since it computed groups but
  never actually populated the per-PID list the UI needed).
- Priority/CPU-limit/kill/suspend/resume all work correctly *as long as
  you're clicking on a row above which nothing is expanded* (see the caveat
  above).
- Background sampling runs on its own thread with the UI thread only ever
  touching a locked, copied snapshot — no UI-thread blocking on WMI calls.

## License

[PolyForm Noncommercial License 1.0.0](./LICENSE).

In plain terms: you're free to use, modify, and share K.A.T.O for personal,
educational, research, or hobby purposes — but not for anything commercial
(selling it, bundling it into a paid product, using it as part of a
revenue-generating service, etc.) without permission from the author
(KatoCat14). This is a "source-available" license, not an OSI-approved
open-source license — that trade-off is intentional here, since the goal is
free personal use while keeping commercial rights reserved.

Want to use K.A.T.O commercially? Open an issue or reach out to discuss a
separate commercial license.

## Publishing this repo to GitHub

If you're setting this up for the first time from a local folder (e.g.
`D:\Kato Junk Box\C automation Project work\GIT version 1.0`), here's the
whole flow:

1. **Create the GitHub repo first** (empty, no README/license — this folder
   already has those). On github.com: **New repository** → name it `KATO`
   (or whatever you like) → **Create repository**. Don't tick "Add a
   README", or the first push will conflict with the one already here.
2. **Open a terminal in the project folder** and turn it into a git repo:

   ```bat
   cd /d "D:\Kato Junk Box\C automation Project work\GIT version 1.0"
   git init
   git add .
   git commit -m "Initial commit: K.A.T.O v1.0"
   git branch -M main
   git remote add origin https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator.git
   git push -u origin main
   ```

   This README is already set up for the
   `KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator` repo. If
   you ever rename the repo on GitHub, do a find-and-replace for the repo
   name in the URLs above so the badges and download links keep resolving.
3. **Tag a release so the Downloads links work.** The badges/links above
   point at `releases/latest`, which doesn't exist until you push a tag —
   the [workflow](.github/workflows/release.yml) picks it up automatically:

   ```bat
   git tag v1.0
   git push origin v1.0
   ```

   Check the **Actions** tab on GitHub — it'll compile both `source/` and
   `test/` on a real Windows runner and attach `KATO.exe` and
   `KATO-debug.exe` to the release a minute or two later. GitHub adds the
   "Source code (zip/tar.gz)" links to that same release automatically.
4. **Don't have git installed?** [GitHub Desktop](https://desktop.github.com/)
   does steps 2–3 through a GUI: **File → Add local repository** (point it
   at the folder), **Publish repository**, then use the **Create a new tag**
   option under the History view to tag and push a release.

From then on, any time you want a new release: bump the version comment at
the top of `main.cpp`, commit, tag with the next version (`v1.1`, `v1.2`,
...), and push the tag — the binaries build and attach themselves.
