<div align="center">

<p align="center">
  <img src="https://files.catbox.moe/rqwrl7.png" alt="LibertyNX" width="400">
</p>

<h3>Project Portland</h3>

<p>
  <b>Native Nintendo Switch (HorizonOS / ARM64) Port of Grand Theft Auto III (PC Classic)</b><br>
  Built with <code>devkitA64</code> / <code>libnx</code>, <code>librw</code> on OpenGL (Mesa), <code>SDL2</code> and <code>OpenAL Soft</code> — based on <a href="https://github.com/Hezkore/hez-gta-re3">Hezkore/hez-gta-re3</a> (<code>re3</code>).
</p>

<p>
  <a href="https://github.com/Holymagi/LibertyNX/releases">
    <img src="https://img.shields.io/badge/Release-v0.1.0-brightgreen?style=for-the-badge&logo=github" alt="Release v0.1.0">
  </a>
  <img src="https://img.shields.io/badge/Platform-Nintendo%20Switch-E60012?style=for-the-badge&logo=nintendoswitch&logoColor=white" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/Policy-100%25%20Free%20%7C%20BYOA-blue?style=for-the-badge" alt="Free & BYOA">
  <a href="https://discord.gg/zmZqHVWUhZ">
    <img src="https://img.shields.io/badge/Discord-Join%20Community-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord">
  </a>
  <a href="https://tako.id/hananookleafproject/gift">
    <img src="https://img.shields.io/badge/Support-Tako-FF5E5B?style=for-the-badge" alt="Support on Tako">
  </a>
</p>

<p>
  <a href="#-highlights-v010">Highlights</a> •
  <a href="#-current-status-v010">Status</a> •
  <a href="#-installation">Installation</a> •
  <a href="#-controls--settings">Controls</a> •
  <a href="#-known-issues">Known Issues</a> •
  <a href="#-building-from-source">Build</a> •
  <a href="#-credits">Credits</a>
</p>

</div>

---

**LibertyNX is a native port, not an emulator.** The game code of `re3` is compiled for the Switch's ARM64 CPU and runs directly on HorizonOS through `libnx`. It needs the data files of your own copy of GTA III for PC.

> [!WARNING]
> **Disclaimer & BYOA (Bring Your Own Assets)**
> - **100% free and non-commercial:** never pay for LibertyNX or share it behind paywalls or shortlinks.
> - **No game files included:** you need the files of your own, legally obtained copy of **GTA III for PC (the original 2002 version)**.
> - **PC Classic only:** the mobile versions and *The Definitive Edition* do **not** work.
> - LibertyNX is a fan project. It is not affiliated with or endorsed by Rockstar Games, Take-Two Interactive or Nintendo. *"NX"* only refers to the Nintendo Switch.

> [!IMPORTANT]
> **Title Takeover required:** hold **`R`** while you start an installed game to open the Homebrew Menu with full memory access. Applet Mode (opening it from the Album) does **not** work.

---

## ✨ Highlights (`v0.1.0`)

### Native Switch port
- **ARM64 `.nro`** on SDL2 and an OpenGL 3.3 core renderer, with no emulation or translation layer.
- **Controllers and HD Rumble**, with Switch button names in the menus.
- **48 kHz audio** through OpenAL Soft, and the original **intro videos** through `pl_mpeg`.
- **Safe saves:** each save is written to a temporary file and verified before it replaces the old one, which is kept as a backup. A missing or empty slot is restored from it.
- **Startup check:** missing game files are listed on screen instead of causing a crash.

### Stability fixes
- **New Game crash:** starting a new game from inside a running game could crash in the Callahan Bridge scene. The state of one car's wheels leaked into the next car.
- **Mission Retry and Save Lock:** a retry could report a corrupt file while the debug menu had saving locked. It now works with the lock on or off, and the lock stays on after the retry.
- **Upstream fixes from `hez-gta-re3`:** a freeze and a crash while loading, and object pool errors on mission retry and restart.
- **Smoother streaming:** textures load in small steps over several frames and reuse their upload buffers, which removes most of the stutter while driving.

### Tools
- **FPS overlay with two modes:** `FPS` shows the frame rate, frame time and 1% low. `DETAILS` adds the time per engine part, clocks, temperature and memory use.
- **Debug menu (`L3 + R3`):** player, weapons, vehicles, spawner, teleport, missions, weather, free camera and more. Saving locks itself after a cheat, so your real saves stay clean.
- **Clean logging:** `libertynx.log` is written in the background, so the game never waits for the SD card. A crash adds a report that can be traced to the source code.

---

## 📊 Current Status (`v0.1.0`)

Tested on a **Switch V2 (Mariko)** in handheld mode, on HOS 22.1.0 and Atmosphère 1.11.1.

| Component | Status | Details |
| :--- | :---: | :--- |
| **Boot, menus & intro videos** | ✅ | Starts through Title Takeover and exits cleanly |
| **Gameplay** | ✅ | Free roam, missions, retry and island changes; the full story has not been played through yet |
| **Performance** | 🟡 | About **43–48 FPS** on average at stock handheld clocks (720p) |
| **Audio & radio** | ✅ | Runs at 48 kHz |
| **Save / load** | ✅ | 8 slots; saves made on the Switch also load on PC |
| **Controllers & HD Rumble** | ✅ | Tested in handheld mode; other controllers go through SDL2 |
| **Sleep / resume** | 🟡 | Works, but not yet tested in long sessions |
| **Docked mode (1080p)** | ⚪ | Built in, not yet tested on hardware |
| **Loading saves made on PC** | ⚪ | Built in, not yet tested on hardware |
| **SaltyNX / Status Monitor** | ❌ | Not supported yet; use the built-in FPS overlay |
| **ASI / CLEO mods** | ❌ | Not supported |

✅ works · 🟡 works with limits · ⚪ not tested yet · ❌ not supported

---

## 🚀 Installation

### Requirements
- A Nintendo Switch with **Atmosphère** and the Homebrew Menu
- Your own copy of **GTA III for PC (original version)**
- Free space on the SD card for the game files

### Steps
1. Create the folder `sdmc:/switch/LibertyNX/` on your SD card.
2. Copy `anim`, `audio`, `data`, `models`, `text` and `txd` from your GTA III folder into it. Copy `movies` too if you want the intro videos.
3. Download **`LibertyNX.nro`** from [Releases](https://github.com/Holymagi/LibertyNX/releases) and put it in the same folder.
4. Hold **`R`** while you start an installed game, then open **LibertyNX** in the Homebrew Menu.

> [!NOTE]
> The **first start takes about two minutes longer**, because the textures are converted once for the Switch. Don't close the game while the progress bar is on screen.

```text
sdmc:/switch/LibertyNX/
├── LibertyNX.nro
├── anim/              # required
├── audio/             # required
├── data/              # required
├── models/            # required
├── text/              # required
├── txd/               # required
├── movies/            # optional: intro videos
├── libertynx.log      # created by the game
└── userfiles/         # created by the game: saves and re3.ini
```

**Updating:** replace `LibertyNX.nro` and keep everything else. Your saves and settings are in `userfiles/`.

---

## 🎮 Controls & Settings

- **`L3 + R3`** opens and closes the debug menu, in the game and in the main menu.
- **FPS overlay:** debug menu → **SETTINGS** → **FPS / Frametime Overlay** → `OFF`, `FPS` or `DETAILS`.
- **VSync and frame limiter** are in the graphics settings of the game's options menu.
- All settings are saved in `userfiles/re3.ini`.

---

## 🐞 Known Issues

- Changing islands shows a loading screen of about 2–3 seconds.
- Short frame drops can still happen when many new textures load at once.
- The game's own menus confirm with **`B`** (the bottom button), as on other platforms, and not with `A`.
- The FPS overlay counts sleep time as one very long frame, which spoils its statistics for that session.

### Reporting a bug
Please include your Switch model, firmware and Atmosphère version, the steps that lead to the problem, and both **`libertynx.log`** and **`libertynx.previous.log`** from `sdmc:/switch/LibertyNX/`.

---

## 📌 Roadmap

- [ ] **GantonLauncher and installer support**, for easier setup and updates (next update)
- [ ] SaltyNX / Status Monitor support
- [ ] Optional upscaling for a higher frame rate
- [ ] Menu confirmation with `A`, and a Switch controller diagram
- [ ] Hardware tests in docked mode and on more Switch models

---

## 🧱 Building from Source

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with `switch-dev`, `switch-sdl2`, `switch-mesa`, `switch-openal-soft` and `switch-mpg123`, plus CMake and Ninja. Releases are built with devkitA64 r30.

```bash
git clone --recursive https://github.com/Holymagi/LibertyNX.git
cd LibertyNX
cmake -S . -B build/switch -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/switch
```

This creates `LibertyNX.nro`, its SHA-256 and the symbol list for crash reports in `build/switch/src/`. The Switch code is in [`platform/switch/`](platform/switch) and [`src/skel/sdl2/`](src/skel/sdl2).

---

## 🤝 Credits

LibertyNX only exists because of the people who rebuilt GTA III's source code. Thank you to:

- **The original `re3` team and contributors** (aap, erorcun, Fire_Head, Nick007J, Serge, shfil and many more), who reverse-engineered the game. Their last README is kept as [ORIGINAL_README.md](ORIGINAL_README.md).
- **[Hezkore](https://github.com/Hezkore/hez-gta-re3) and contributors**, for the `hez-gta-re3` fork that this port is based on. Its README is kept as [UPSTREAM_README.md](UPSTREAM_README.md).
- **aap and contributors**, for `librw`, the open-source RenderWare replacement.
- **devkitPro** and **switchbrew**, for `devkitA64` and `libnx`.
- **SDL2**, **Mesa / nouveau**, **OpenAL Soft**, **mpg123** and **[`pl_mpeg`](https://github.com/phoboslab/pl_mpeg)** (Dominic Szablewski).
- **Kishishako Magi / Holymagi** — Nintendo Switch port and maintenance.
- **Claude** — AI contributor (porting, debugging and documentation).

### Community
- **Discord:** [discord.gg/zmZqHVWUhZ](https://discord.gg/zmZqHVWUhZ)
- **WhatsApp:** [group](https://chat.whatsapp.com/LQ6Cns1es4vDcpIZIrSj9H) · [channel](https://whatsapp.com/channel/0029VbEK9YIJJhzdSMyR4B3L)
- **Sister projects:** [CarlNX](https://github.com/Holymagi/CarlNX) (GTA: San Andreas) · [GantonLauncher](https://github.com/Holymagi/GantonLauncher)
- **Optional donation:** [Tako](https://tako.id/hananookleafproject/gift). LibertyNX always stays free.

---

## 📄 License & Legal

The `re3` code base has **no standard open-source license**. Its authors ask that it is used for educational, documentation and modding purposes only, and that derivative work stays open source and gives proper credit. LibertyNX follows that request. Third-party libraries keep their own licenses.

Grand Theft Auto III, its name, logo and all game content belong to Rockstar Games and Take-Two Interactive.
