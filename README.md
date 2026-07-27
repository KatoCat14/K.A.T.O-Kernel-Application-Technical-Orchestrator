# K.A.T.O — Kernel & Application Technical Orchestrator

[![Release](https://img.shields.io/github/v/release/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator?label=release)](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/total)](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/releases/latest)
[![Build and release](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/actions/workflows/release.yml/badge.svg)](https://github.com/KatoCat14/K.A.T.O-Kernel-Application-Technical-Orchestrator/actions/workflows/release.yml)
[![License: PolyForm Noncommercial 1.0.0](https://img.shields.io/badge/License-PolyForm--Noncommercial--1.0.0-blue.svg)](./LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows-0078D6.svg)](#running-the-compiled-version)

**K.A.T.O** is a Windows desktop tool written in C++ (Win32 API directly, no
.NET/Electron/frameworks). It does two things:

1. **Basic system diagnostics** — shows you what hardware and software state
   a Windows install is actually in: CPU/GPU/RAM/storage/network specs and
   live usage, BIOS/Secure Boot/TPM status, driver versions, monitor refresh
   rate, and so on.
2. **Automation for setting a fresh Windows install up** — a set of one-click
   scripts for the stuff people commonly do after a reinstall: activating
   Windows, removing Windows bloatware, and installing a handful of specific
   tools.

It was originally built for a fairly specific use case: **reinstalling
Windows on a gaming PC and getting it back to a usable state quickly** — so
several of the diagnostic fields exist specifically to answer "is this PC
actually set up right for gaming" (refresh rate the monitor is actually
running at, GPU driver version, whether Secure Boot/TPM are on, VRAM,
resolution) rather than being a general enterprise system-info tool.

It is **not** a general-purpose system optimizer or "PC cleaner" — it doesn't
tweak registry settings, doesn't claim to boost FPS, and the one thing it
does modify (temp file cleanup) is limited and described exactly below. What
it downloads and runs is also spelled out in full further down — nothing
happens silently.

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
- [Everything it actually does, tab by tab](#everything-it-actually-does-tab-by-tab)
- [How the Tasks tab works](#how-the-tasks-tab-works)
- [How the Setup tab works, and everywhere it downloads from](#how-the-setup-tab-works-and-everywhere-it-downloads-from)
- [Where things get installed on disk](#where-things-get-installed-on-disk)
- [Recommended usage](#recommended-usage)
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
  it's a single statically-linked binary (see [Building it yourself](#building-it-yourself)
  for the exact link flags).

## Everything it actually does, tab by tab

**Dashboard** — CPU/GPU/RAM usage graphs covering the last 90 seconds, updated
every 100ms. Summary cards for CPU, GPU, Memory, Storage, Network, System.
Current download/upload speed and active connection type.

**CPU** — processor name, physical/logical core count, clock speed, socket
type, L2/L3 cache size, vendor, live usage %, temperature where ACPI exposes
it (not all systems report this).

**GPU** — name, vendor, dedicated VRAM, driver version and driver date,
current resolution and refresh rate, live utilization and temperature where
WMI/ACPI exposes it. Full temperature/utilization on NVIDIA/AMD cards would
need NVAPI/ADL, which this doesn't use — only what's available through
standard Windows APIs.

**Memory** — total/used/free RAM, and per-slot DIMM details (capacity, speed,
type, manufacturer, slot) where the motherboard/BIOS reports them via WMI.

**Storage** — physical disks (model, interface, media type, size) and logical
volumes (drive letter, filesystem, free/used/total space), plus a SMART
health summary where the drive and Windows privileges allow it.

**Tasks** — groups running processes by executable name (e.g. all `chrome.exe`
instances collapse into one row), expandable to see individual PIDs, with
right-click kill/suspend/resume/priority/CPU-limit and a name/path filter.
**This tab is genuinely unfinished** — see
[Known issues](#known-issues--the-honest-part) and
[How the Tasks tab works](#how-the-tasks-tab-works) below before relying on it,
especially the right-click behavior.

**Network** — adapters with MAC/IP, type (Ethernet/WiFi), operational status,
and a WiFi password viewer (needs Administrator, since Windows only exposes
saved WiFi keys to elevated processes).

**System Info** — OS build number, motherboard make/model, BIOS version and
date, Secure Boot / TPM 2.0 / Safe Boot status, connected monitor name and
its actual refresh rate, Windows activation status.

**Setup** — the automation buttons. Full breakdown of what each one does and
where it downloads from is in the next two sections, since this is the part
worth being careful with.

## How the Tasks tab works

Every refresh cycle, it takes a fresh snapshot of running processes and
groups them by executable name — 30 `chrome.exe` processes become one row
with a combined CPU/memory total. Clicking a group's expand arrow shows the
individual PIDs underneath it.

The known problem: the list is a flat Win32 listview mixing group rows and
expanded child rows together, but right-click actions and row coloring both
assume "position in the list" lines up with "index in the internal group
array." That's only true when nothing *above* the row you clicked is
expanded. Expand a group further up the list, and everything below it shifts
down — so a right-click Kill/Suspend/Priority action can end up targeting a
different process group than the one you actually clicked. Full detail is in
[Known issues](#known-issues--the-honest-part). Until that's fixed, treat
right-click actions as unreliable once more than one group is expanded at
once.

## How the Setup tab works, and everywhere it downloads from

Each button runs a Windows batch/PowerShell command directly — nothing is
bundled inside the exe, and nothing runs without you clicking the button
first. Below is exactly what each one does and every external URL involved,
so there's nothing hidden about what this program reaches out to:

| Button | What it does | Downloads from |
|---|---|---|
| Windows Activation | Runs a well-known public activation script | `get.activated.win` |
| Win11 Debloat (Chris Titus) | Runs Chris Titus Tech's public debloat script | `christitus.com/win` |
| Win11 Advanced Debloat (Raphire) | Runs Raphire's public debloat script | `debloat.raphi.re` |
| Install yt-dlp + FFmpeg + GUI | Downloads yt-dlp, FFmpeg, and a GUI front-end, adds a desktop shortcut | `github.com/yt-dlp/yt-dlp` (releases) · `github.com/BtbN/FFmpeg-Builds` (releases) · `github.com/ErrorFlynn/ytdlp-interface` (a pinned release, v2.19.1) · `7-zip.org` / `github.com/ip7z/7zip` (official 64-bit 7-Zip installer, only downloaded and silently installed if 7-Zip isn't already on the machine — this one step will prompt for admin/UAC even though the rest of this button doesn't need it) |
| Update yt-dlp | Runs `yt-dlp.exe -U` (yt-dlp's own built-in updater) | Whatever yt-dlp's updater itself contacts (GitHub, same as above) |
| Uninstall yt-dlp | Deletes the folders/shortcut created above | — (no network) |
| Install MPV (64-bit portable) | Downloads a portable MPV build, adds a desktop shortcut | `github.com/zhongfly/mpv-winbuild` (a pinned release build) |
| Uninstall MPV (portable) | Deletes the MPV folder created above | — (no network) |
| Install Node.js (direct download) | Skips if Node is already on PATH; otherwise downloads and silently installs the current LTS | `nodejs.org` (official installer) |
| Install Python (direct download) | Skips if a real (non-Microsoft-Store-stub) Python is already installed; otherwise scrapes the official downloads page for the current version link, then downloads and silently installs it for all users | `python.org` (official downloads page + installer) |
| Clean Temp Files (>7 days) | Deletes files (not folders) older than 7 days from your own `%TEMP%` folder only | — (no network, local disk only) |
| View Session Report | Shows the per-app CPU/GPU/RAM/temperature breakdown this session's background monitor has collected | — (no network) |

Nothing here phones home to anything the buttons don't say — every network
call above is either a well-known public script, or an official
vendor/GitHub download for the exact tool the button names.

## Where things get installed on disk

| Tool | Install location (env var form) | Full path, spelled out |
|---|---|---|
| yt-dlp + FFmpeg | `%LOCALAPPDATA%\ytdlp-interface\` (`yt-dlp.exe`, `ffmpeg.exe`) | `C:\Users\<you>\AppData\Local\ytdlp-interface\` |
| yt-dlp GUI | `%LOCALAPPDATA%\ytdlp-interface-gui\`, desktop shortcut `yt-dlp GUI.lnk` | `C:\Users\<you>\AppData\Local\ytdlp-interface-gui\` · `C:\Users\<you>\Desktop\yt-dlp GUI.lnk` |
| MPV | `%LOCALAPPDATA%\mpv\`, desktop shortcut `MPV.lnk` | `C:\Users\<you>\AppData\Local\mpv\` · `C:\Users\<you>\Desktop\MPV.lnk` |
| 7-Zip (only if not already installed, needed to extract the GUI's `.7z`) | Official installer's default location, system-wide | `C:\Program Files\7-Zip\` |
| Node.js | Wherever the official Node MSI installs it (default: `Program Files\nodejs\`), system-wide | `C:\Program Files\nodejs\` |
| Python | Wherever the official Python installer puts it with `InstallAllUsers=1` (default: `Program Files\PythonXY\`), system-wide, added to PATH | `C:\Program Files\Python3XX\` (exact folder name depends on the version fetched at install time) |
| Temporary downloads (installers, archives) | `%TEMP%`, cleaned up automatically after each install where the script does it, otherwise caught by "Clean Temp Files" after 7 days | `C:\Users\<you>\AppData\Local\Temp\` |

`<you>` is your Windows username. `%LOCALAPPDATA%` and `%TEMP%` both resolve
under `C:\Users\<you>\AppData\...` — you can paste either the env var or the
full path into File Explorer's address bar and land in the same place.

## Recommended usage

These are the author's own personal recommendations, not requirements — the
program doesn't enforce any of this, it's just how it was designed to be used.

**Tasks tab:** use the filter/search box at the top instead of manually
expanding groups. Since the known right-click bug (see
[How the Tasks tab works](#how-the-tasks-tab-works)) only happens when a
group *above* the one you're clicking is expanded, typing a process name into
the filter narrows the list down enough that you're rarely clicking a row
with anything expanded above it — it's a workaround, not a fix, but it avoids
the problem in practice for day-to-day use.

Setting a CPU priority or CPU/memory limit on a process is really only worth
doing for games or other performance-demanding software you're actively
trying to give more headroom to — leave everything else on its default
priority.

**Setup tab, recommended order for a fresh Windows install:**

1. **Windows Activation** first.
2. **Win11 Advanced Debloat (Raphire)**, left on its default settings — this
   is the author's primary debloat pass.
3. **Win11 Debloat (Chris Titus)** afterward, as a supplementary pass on top
   of Raphire's.

That's a personal preference on ordering/tooling, not a claim that this
combination is objectively "best" — both are independent, well-known public
scripts, and either can be run on its own.

**MPV** ships with no custom skin/theme — deliberately left at its default,
bare-bones appearance. Skinning is a personal preference thing, so it wasn't
baked in; if you want a themed look, MPV skins/configs can be found and
dropped in separately (search "mpv config" / "mpv skin").

**yt-dlp GUI** — the [ytdlp-interface](https://github.com/ErrorFlynn/ytdlp-interface)
front-end is bundled mainly because it's the one the author is familiar with,
not a claim that it's the best or only option out there. If you already use a
different yt-dlp GUI, there's no need to switch.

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
- **This code must be built with MinGW-w64 (`g++`), not MSVC (`cl.exe`).**
  Compiling with MSVC produces a binary where the Tasks tab dropdowns/expand
  behavior breaks. Root cause hasn't been tracked down (likely a genuine
  undefined-behavior spot in the custom-draw/listview code that the two
  compilers just handle differently) — but until it's found and fixed, build
  with the `g++` command in [Building it yourself](#building-it-yourself),
  not `build.bat`/`cl.exe`. The release workflow already does this correctly.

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
