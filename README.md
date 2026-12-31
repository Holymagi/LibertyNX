<div align="center">

<h1>LibertyNX (Project Portland)</h1>

<p>
  <b>Native Nintendo Switch (HorizonOS / ARM64) Platform Port of Grand Theft Auto III (PC Classic)</b><br>
  Built with <code>devkitA64</code> / <code>libnx</code>, <code>librw</code> (Mesa <code>libdrm_nouveau</code>), <code>OpenAL Soft</code>, and <code>pl_mpeg</code> — based on <a href="https://github.com/Hezkore/hez-gta-re3">Hezkore/hez-gta-re3</a> (<code>re3</code>).
</p>

<p>
  <img src="https://img.shields.io/badge/Status-Early%20Development%20(WIP)-yellow?style=for-the-badge&logo=github" alt="Status WIP">
  <img src="https://img.shields.io/badge/Platform-Nintendo%20Switch-E60012?style=for-the-badge&logo=nintendoswitch&logoColor=white" alt="Nintendo Switch">
  <img src="https://img.shields.io/badge/Policy-100%25%20Free%20%7C%20BYOA-blue?style=for-the-badge" alt="Free & BYOA">
  <a href="https://github.com/Holymagi/GantonLauncher/releases">
    <img src="https://img.shields.io/badge/Companion%20Hub-GantonLauncher-0070D1?style=for-the-badge&logo=nintendoswitch&logoColor=white" alt="GantonLauncher">
  </a>
  <a href="https://discord.gg/zmZqHVWUhZ">
    <img src="https://img.shields.io/badge/Discord-Join%20Community-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord">
  </a>
  <a href="https://tako.id/hananookleafproject/gift">
    <img src="https://img.shields.io/badge/Support-Tako-FF5E5B?style=for-the-badge&logo=heart&logoColor=white" alt="Support on Tako">
  </a>
</p>

</div>

---

> [!WARNING]
> **Disclaimer, BYOA & Anti-Piracy Policy**
> - **100% FREE & Non-Commercial:** Never pay for LibertyNX or redistribute it behind paywalls/shortlinks.
> - **Strictly BYOA (Bring Your Own Assets):** Zero copyrighted game data files from Rockstar Games / Take-Two Interactive, executables, Android `.so`/APK binaries, `.nsp` packages, or `prod.keys` are included in this repository. You must supply your own legally obtained **GTA III (PC Classic)** game files.
> - **PC Classic Only:** Mobile (Android/iOS) and *The Definitive Edition* (Unreal Engine) assets are **NOT** supported.
> - *"NX"* refers strictly to **Nintendo Switch** (Nintendo's codename for the console).

> [!IMPORTANT]
> **Title Takeover Required:** Always hold **`R`** while launching an installed Switch title to enter Homebrew Menu with **Full RAM access**. **Applet Mode (Album) is NOT supported.**

---

## 🎯 Project Goals

LibertyNX brings a modern, clean-rebuilt **`re3`** Nintendo Switch port compatible with current **HorizonOS / Atmosphère (`21.0.0+`)** and **`libnx`**, inheriting stability and quality-of-life architecture from **[CarlNX](https://github.com/Holymagi/CarlNX)**:

- **Modern Switch Toolchain Rebuild:** Native ARM64 `.nro` built against current `devkitA64`, `libnx`, Mesa `libdrm_nouveau`, and `OpenAL Soft`.
- **Safe Atomic Save Data:** Hardened PC-compatible save handling (`GTA3sf1.b`–`GTA3sf8.b` & `re3.ini`) with temporary write, `fsync()`, `.bak` backup, 64-bit struct verification, and exit/sleep I/O guards.
- **Native Switch Controls & HD Rumble:** Isolated C11 `libnx` platform layer (`platform/switch/`) with Joy-Con / Pro Controller support and anti-stuck HD Rumble safeguards.
- **Display & Performance Options (Planned):** Native 720p Handheld / 1080p Docked scaling, vanilla `Display Setup` **`VSYNC`** toggle (`ON` by default), and experimental **SGSR v1 / FSR 1.0 / AMD CAS** upscalers with beginner-friendly mode presets (`Quality` / `Balanced` / `Perf` / `Ultra`).
- **Diagnostics & OTA Ready:** Arcade-style Boot Check, non-blocking logger, crash handler (`LibertyNX.elf.symbols.txt`), and planned **[GantonLauncher](https://github.com/Holymagi/GantonLauncher)** integration.

---

## 📁 Target SD Card Layout (`BYOA`)

```text
sdmc:/switch/LibertyNX/
├── LibertyNX.nro      # LibertyNX homebrew binary
├── re3.ini            # Auto-generated configuration
├── anim/              # [Required] From GTA III PC Classic
├── audio/             # [Required] From GTA III PC Classic
├── data/              # [Required] From GTA III PC Classic
├── models/            # [Required] From GTA III PC Classic
├── text/              # [Required] From GTA III PC Classic
├── txd/               # [Required] From GTA III PC Classic
├── movies/            # [Optional] Intro videos (pl_mpeg)
├── mp3/               # [Optional] Custom MP3 radio tracks
├── skins/             # [Optional] Custom .bmp player skins
└── userfiles/         # PC-compatible savegame slots (GTA3sf1..8.b)
```

---

## 🛠️ Roadmap

- **Stage 1 — Foundation & First Boot (`WIP`)**
  - [ ] Audit upstream `Hezkore/hez-gta-re3` CMake/Switch build & `devkitPro` portlibs
  - [ ] Isolated C11 `platform/switch/` layer (`libnx` input, Title Takeover guard, clean exit)
  - [ ] First clean `.nro` compile & boot on Eden emulator / Switch V2 hardware
  - [ ] Hardened atomic save/load (`GTA3sf1..8.b` + `.bak` + 64-bit compatibility check)
  - [ ] Audio (`OpenAL Soft` `48000 Hz`, `mpg123`, `libsndfile`) & `pl_mpeg` intro verification
- **Stage 2 — Performance & Polish**
  - [ ] Vanilla `Display Setup` **`VSYNC` (`ON`/`OFF`)** toggle saved in `re3.ini`
  - [ ] Experimental **SGSR v1 / FSR 1.0 / AMD CAS** + `Upscaler Mode` presets (`67% / 59% / 50% / 33%`)
  - [ ] Arcade-style Boot Check, HD Rumble tuning, and diagnostic logger
  - [ ] 4-language beginner dump guide (`EN / ID / ZH / RU`) & `GantonLauncher` manifest support

---

## 🤝 Community, Support & Credits

- **Sister Project (`CarlNX` — GTA: San Andreas NX)**: [https://github.com/Holymagi/CarlNX](https://github.com/Holymagi/CarlNX)
- **Companion OTA Hub (`GantonLauncher`)**: [https://github.com/Holymagi/GantonLauncher](https://github.com/Holymagi/GantonLauncher)
- **Discord** *(Ganton Project / NS3DX+ / CarlNX)*: [https://discord.gg/zmZqHVWUhZ](https://discord.gg/zmZqHVWUhZ)
- **WhatsApp Group**: [https://chat.whatsapp.com/LQ6Cns1es4vDcpIZIrSj9H](https://chat.whatsapp.com/LQ6Cns1es4vDcpIZIrSj9H)
- **WhatsApp Channel**: [https://whatsapp.com/channel/0029VbEK9YIJJhzdSMyR4B3L](https://whatsapp.com/channel/0029VbEK9YIJJhzdSMyR4B3L)
- **Optional Donation (Tako)**: [https://tako.id/hananookleafproject/gift](https://tako.id/hananookleafproject/gift)

### Credits & Notice
- **Original `re3` Team & Contributors** — Reverse-engineered PC engine codebase (`re3`)
- **[Hezkore/hez-gta-re3](https://github.com/Hezkore/hez-gta-re3)** — Active upstream fork (`master`), high-FPS interpolation, `pl_mpeg` integration, and fixes
- **`librw`** — Open-source RenderWare reimplementation
- **devkitPro / libnx**, **Mesa (`libdrm_nouveau`)**, **OpenAL Soft**, **`pl_mpeg` (Dominic Szablewski)**, **`libogg` / `opus` / `opusfile`**
- **Kishishako Magi / Holymagi (Project Ganton / Project Portland)** — Nintendo Switch port & maintenance

> **Upstream Notice:** The upstream `re3` codebase does not carry a standard OSI license and requests that derivative works remain open-source with proper credit to the original authors. All original **Grand Theft Auto III** game data, audio, and assets belong to Rockstar Games and Take-Two Interactive.
