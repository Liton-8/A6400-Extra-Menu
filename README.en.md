<div align="center">

# A6400 Extra-Menu

### Sony α6400 Native Tab 7 (11 Mods) · Native Double Exposure & 40% Ghost Overlay · Silent Shutter Unlock · Live Film LUTs · UI 60fps · Custom WAV Shutter

<p>
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/latest"><img src="https://img.shields.io/github/v/release/PCIEARIA/A6400-Extra-Menu?label=Latest%20Release&color=f97316&style=flat-square" alt="Latest Release" /></a>
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/stargazers"><img src="https://img.shields.io/github/stars/PCIEARIA/A6400-Extra-Menu?color=eab308&style=flat-square" alt="GitHub Stars" /></a>
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases"><img src="https://img.shields.io/github/downloads/PCIEARIA/A6400-Extra-Menu/total?color=22c55e&style=flat-square" alt="Downloads" /></a>
  <img src="https://img.shields.io/badge/Target-ILCE--6400%20FW%202.00%20(2019%2F2021)-0ea5e9?style=flat-square" alt="Target A6400" />
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.3.2-a6100-universal"><img src="https://img.shields.io/badge/A6100%20Upgraded-V5.3.2%20Universal%20(S--Log%2FPP)-14b8a6?style=flat-square" alt="A6100 V5.3.2 Universal" /></a>
  <img src="https://img.shields.io/badge/Mode-100%25%20RAM--Only%20Safe-10b981?style=flat-square" alt="RAM-Only" />
  <a href="#-community-qq-group"><img src="https://img.shields.io/badge/QQ%20Group-1067950967-12b7f5?style=flat-square&logo=tencentqq&logoColor=white" alt="QQ Group 1067950967" /></a>
  <a href="https://github.com/sponsors/PCIEARIA"><img src="https://img.shields.io/github/sponsors/PCIEARIA?label=Sponsor&logo=githubsponsors&color=ea4aaa&style=flat-square" alt="GitHub Sponsors" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-PolyForm%20Noncommercial%201.0.0-6366f1?style=flat-square" alt="License" /></a>
</p>

<p>
  <a href="README.md">繁體中文</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a> &nbsp;·&nbsp; <b>English</b>
</p>

<p>
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/latest"><b>📦 Download A6400 V5.5.1-Hotfix</b></a> &nbsp;|&nbsp;
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v.lite-1"><b>🪶 V Lite V1 (Pure LUT Edition)</b></a> &nbsp;|&nbsp;
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/wiki"><b>📚 Official Wiki</b></a> &nbsp;|&nbsp;
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.4.5-universal"><b>🛡️ V5.4.5 (Legacy Stable)</b></a> &nbsp;|&nbsp;
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.3.2-a6100-universal"><b>📷 A6100 V5.3.2 Universal (S-Log/PP Unlock)</b></a> &nbsp;|&nbsp;
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.2.7-universal"><b>👆 V5.2.7 (Last Menu-Touch Version)</b></a> &nbsp;|&nbsp;
  <a href="#-built-in-10-film-simulations-family-showcase"><b>🎨 10 Film Showcase</b></a> &nbsp;|&nbsp;
  <a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/download/v5.5.1-hotfix/A6400-Factory-Color-Reset-Patch-NoWSL-WSL2.zip"><b>🩺 Stock Color Reset</b></a> &nbsp;|&nbsp;
  <a href="docs/V5.4.2-Video-and-Safety-Guide.en.md"><b>🎬 V5.4.2 Video & Safety Guide</b></a> &nbsp;|&nbsp;
  <a href="skills/macos-install/SKILL.md"><b>🍎 macOS AI Installer Skill</b></a> &nbsp;|&nbsp;
  <a href="docs/部署與操作規範.md"><b>📖 Docs & Guide</b></a> &nbsp;|&nbsp;
  <a href="#-community-qq-group"><b>💬 QQ Group</b></a> &nbsp;|&nbsp;
  <a href="SPONSOR.md"><b>☕ Sponsor</b></a>
</p>

</div>

> [!IMPORTANT]
> **🙏 Sincere Apology & Urgent Hotfix [`V5.5.1-Hotfix`](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.5.1-hotfix) (`package_id: 0100e3b18c3d1bac`) — All `V5.4.6-SKer` & `V5.5.0-SELDv1` users please upgrade!**
> - **Our Apology**: In `V5.4.6-SKer` and `V5.5.0-SELDv1`, the power-off restore guard did not account for Sony A6400's **WBI Suspend-to-RAM** warm wake cycle — causing `Film Sim LUT` to stay permanently locked out after flipping Power OFF → ON (until a battery pull). We sincerely apologize for missing this in our release testing!
> - **What's Fixed & Improved in `V5.5.1-Hotfix`**:
>   1. **Fixed WBI Power-Cycle LUT Lockout**: Opening `Film Sim LUT` after waking from power-off now automatically clears `powering_off` and `/tmp_bt/mods/lut_shutdown.lock` and restarts the ISP keepalive worker while keeping power-off stock ISP restoration 100% intact.
>   2. **Added Right-Edge Swipe-Left LUT Summon (`LutSwipe_2019/2021.mod`, `2.3 KB`)**: Swipe left from the right edge of the Live View screen to immediately summon Sony's native transparent `ViewCreativeStyle` LUT wheel (auto-ignored in MENU/Playback, zero interference with Touch AF; physical long-press hotkeys remain supported).
>   3. **Removed `ModsTabLook` ("Mods Tab Icon")**: Drops 1 unnecessary `libObj.so` hook; Tab 7 cleanly reuses Sony's stock 6th-tab icon.

> [!NOTE]
> **🧭 Three Official Release Tracks (see [Official Wiki](https://github.com/PCIEARIA/A6400-Extra-Menu/wiki))**
> 1. **`V x.xx` (Full Mainline Track — current: [`v5.5.1-hotfix`](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.5.1-hotfix))**: Full Tab 7 suite (Live Film LUTs, Native Double Exposure + Ghost Overlay, 3-Sound / SD WAV Shutter, Cine 10-bit 4:2:2, Silent Shutter Unlock, UI 60fps, DisplayCal, 5GHz Wi-Fi, etc.).
> 2. **`V Test` (Experimental Track — current: [`v.test-2`](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v.test-2))**: High-risk / cutting-edge Pre-release experiments for advanced testers only.
> 3. **`V Lite` (Pure LUT Track — current: [`v.lite-1`](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v.lite-1) ⭐ NEW)**: **Contains ONLY Film Simulation LUT features** (`FilmSimLUT` + `SD_LUT_Pack` + right-edge `LutSwipe` + `SafeReset`). Over 55% smaller (`91 KB` boot bundle), zero audio/video/double-exposure/overclock hooks — **future updates on this track will exclusively focus on LUT film simulation**!

> [!WARNING]
> **⚠️ 2019 Early Batch (FW 2.00) Hardware-Untested Notice**: `DoubleExp_2019.mod` and `LutSwipe_2019.mod` offsets and prologues have been statically verified byte-for-byte against retail 2019 `libmpr.so` / `libObj.so`, but **have NOT yet been tested on a physical 2019 body**. BootGuard auto-rollback + SD-pull stock boot protect all units, and 2019 test feedback via GitHub Issues is welcome! Double Exposure outputs a crisp `1616×1080` in-camera JPEG (JPEG / RAW+JPEG only; playback zoom disabled due to stock 6000×4000 EXIF tags).

> [!TIP]
> **🍎 macOS Users (No Windows / No WSL2)**: Hand [`skills/macos-install/SKILL.md`](skills/macos-install/SKILL.md) directly to your AI coding agent (Claude Code, Antigravity, Cursor, Codex, Hermes, etc.) to auto-fetch the latest release, install `libusb`, unmount Sony volumes, flash your camera, and verify `--diag` (macOS hardware path credited to `@wenxixixi-miao`).

> [!TIP]
> **🎉 Sony α6100 (ILCE-6100 FW 1.00) support has been upgraded to [`V5.3.2-Universal`](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.3.2-a6100-universal)!**
> Auto-detects both **2019 & 2021-08-10 factory revisions**, adds **S-Log / Picture Profile (PP) Unlock**, full Tab 7 mods, and SD Pull-to-Stop safety.

---

| Native Transparent Live-View Hardware LUT (`Portra 400 · 100%`) | Native Sony MENU Tab 7 "Mods" (`SD LUT Pack / 10 Films`) |
| :---: | :---: |
| <img src="docs/images/a6400-v523-live-lut.jpg" alt="Sony A6400 V5.2.6 native transparent ViewCreativeStyle live hardware ISP LUT (Portra 400)" width="440"> | <img src="docs/images/a6400-v523-tab7-menu.jpg" alt="Sony A6400 V5.2.6 native MENU Tab 7 Mods and SD LUT Pack manager" width="440"> |

<p align="center">
  <em>Sony ILCE-6400 <b>V5.5.0-SELDv1 (11-Module Tab 7 Edition)</b>: adds <b>Canon-grade Native In-Camera Double Exposure (5 blend modes, direct playback) + 40% Translucent Live-View Ghost Overlay + Synchronous VSync OSD Commit Hook (0-flicker 60fps AF-C &amp; EVF)</b>, plus <b>Silent Shutter Unlock (PP / HDR·DRO / MFNR / Auto·SCN)</b>, <b>PR #35 Power-Off ISP Restore Hardening</b>, <b>5-Slot SD <code>/SOUNDS/</code> <code>.wav</code> Custom Shutter Sounds</b>, <b>Cine 10-bit 4:2:2</b>, <b>No-SD Stock Boot &amp; <code>A6400_OFF</code> Killswitch</b>, <b>UI 60fps</b>, <b>VPH Rear LCD Color Cal</b>, and <b>18-Slot SD LUTs</b>.</em>
</p>

---

## ✨ V5.5.0-SELDv1 Highlights (`v5.5.0-seldv1`)

> **What's New in V5.5.0-SELDv1** (built on dual-batch stable baseline `V5.4.6-SKer`):
> 1. **Native In-Camera Double Exposure (`DoubleExp`, Tab 7 Mod #11)**: Zero `mpr_monio` / zero SD scanning — hooks `MprIf::WriteStill` in DRAM to blend Shot #1 + Shot #2 in-place for crisp instant `1616×1080` (`Q=92`) native `▶` playback; includes **5 Canon blend modes** (`Screen` / `Lighten` / `Average` / `Add` / `Darken`) and **Single-shot auto-OFF** (`DOFF` handshake flips Tab 7 back to OFF) or **Continuous pairs**.
> 2. **40% Translucent Ghost Overlay + Synchronous VSync Hook (`VdfIf::update_osd`, Zero-Flicker AF-C & EVF)**: Reads `im.elf`'s own mapped RGBA4444 OSD A/B buffers (never opens `/dev/stream` externally), aligns 1:1 to the 3:2 Live View region, preserves Sony HUD & auto-hides on `MENU`; synchronously composites the ghost onto the back-buffer right before VPH `ch53` flips for **0% flicker during 60fps AF-C and EVF switching** (verified on 2021 hardware; ⚠️ 2019 early batch untested — see warning above).
> 3. **Includes Everything from `V5.4.6-SKer` / `V5.4.5` / `V5.4.4`**: **Silent Shutter Unlock (`SilentShutterUnlock`)**, **PR #35 / Issue #34 Power-Off ISP Restore Hardening**, **5-Slot SD `/SOUNDS/` `.wav` Custom Shutter Sounds**, **Cine 10-bit 4:2:2 (with trilingual video guide)**, **No-SD Stock Boot & `A6400_OFF`**, and **FastBoot**.

<table>
  <tr>
    <td width="50%" valign="top">
      <h3>⚡ UI 60fps Boost + VPH Rear LCD Color Cal</h3>
      <ul>
        <li><b>★ New <code>UI 60fps Boost</code> (<code>PerfFix</code>)</b>: lifts <code>WidgetSystem</code> 30fps throttling, cuts key-repeat lag, and tightens menu transition / grid-scroll animations (persistent across reboots).</li>
        <li><b>★ New <code>DisplayCal</code> (5 Presets)</b>: RAM-only writes to CXD90045 VPH rear-panel 3×3 CCM registers (<code>Apple P3 De-green</code> / <code>D65 Neutral</code> / <code>Warm Cinema</code> / <code>Outdoor Vivid</code> / <code>Stock OFF</code>). <b>100% display-only — zero impact on JPG, RAW (.ARW), video, or HDMI</b>.</li>
      </ul>
    </td>
    <td width="50%" valign="top">
      <h3>🎨 Custom LUT Hotkey + 18-Slot SD LUT + Keepalive</h3>
      <ul>
        <li><b>★ Selectable LUT Summon Hotkey + 18 SD Slots</b>: pick <code>Hold MENU</code> (default) / <code>Hold C1</code> / <code>Hold C2</code> / <code>Hold AEL</code> / <code>OFF</code> inside <code>SD LUT Pack</code> (<b>Important</b>: before assigning <code>C1</code>/<code>C2</code>/<code>AEL</code>, first clear its original action to <b><code>Not Set</code></b> in Sony's <code>Custom Key (Shoot)</code> menu to avoid conflicting actions); supports up to <b>18 custom <code>.cube</code> LUTs</b> from SD (<code>All-SD 18-Slot</code> mode included).</li>
        <li>Keeps <b>full-pipeline 5-point ISP keepalive (60 ms) + half-press shutter auto-lock</b>, 10 built-in films, and 7-slot live grading.</li>
      </ul>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>🔊 V4.3 Burst + Rapid-Tap Shutter Sounds (<code>0x33/0x34/0x35</code>)</h3>
      <ul>
        <li><b>★ Fixed Single-Beep Burst Bug</b>: combines zero-latency <code>KEY_SHUTTER_FULL</code> rapid single-tap triggers with <code>InfraInput(0xa7)</code> hold polling (<code>180 ms</code> hold delay → <code>95 ms</code> high-speed repeat).</li>
        <li><b>100% Stock Touch Integrity</b>: removed third-party menu touch hooks so Sony's native Touch AF, Touch Tracking, and Playback zoom-pan operate completely natively.</li>
      </ul>
    </td>
    <td width="50%" valign="top">
      <h3>🛡️ 2019/2021 Universal + Multi-Layer Safety</h3>
      <ul>
        <li>Auto-detects both <b>2019</b> and <b>2021</b> <code>ILCE-6400</code> FW 2.00 factory revisions with strict fail-closed ISP fingerprinting, plus RAM-only <code>5GHz Wi-Fi</code> and <code>Rear LCD 60fps</code>.</li>
        <li><b>100% RAM-only</b> (never modifies <code>/usr</code> or <code>WBI1</code>); includes <code>freekb.elf</code> flash shield and 2-strike <code>boot.guard</code> auto-fuse.</li>
        <li>Ships with a 15 KB <b><a href="https://github.com/PCIEARIA/A6400-Extra-Menu/releases/download/v5.3.0-universal/A6400-Factory-Color-Reset-Patch-NoWSL-WSL2.zip">One-Click Stock Color Reset Patch</a></b> to return to 100% pure stock anytime.</li>
      </ul>
    </td>
  </tr>
</table>

---

## 📦 Quick Download & Prerequisites

> [!IMPORTANT]
> **Required Camera Settings & LUT Hotkey Note**:
> 1. **`Bluetooth Function = On`** (`Airplane Mode = Off`, **no phone pairing needed** — A6400 relies on the Bluetooth child process to trigger `/etc/ld.so.preload`).
> 2. **`Touch Operation = On`**, USB Connection = **`Mass Storage`**, USB LUN Setting = **`Multi`**.
> 3. **⚠️ Important LUT Hotkey Rule**: **Whenever a button (`C1` / `C2` / `AEL`) is assigned as the LUT Hotkey, it MUST NOT have any camera function assigned in Sony `MENU` → `Custom Key (Shoot)` — set it to `Not Set`** (otherwise Sony's stock binding conflicts with the LUT summon; not needed for the default **`Hold MENU`**).
> 4. After installing or rolling back: **Unplug USB → Power Off → Pull Battery for 10 seconds** → Power On.

| Package | Platform | Download |
| :--- | :--- | :--- |
| **V5.5.0-SELDv1 (Win No-WSL, Latest)** | Windows 10 / 11 (No WSL needed) | Native DoubleExp + 40% Ghost + 0-Flicker AF-C (2021 verified, ⚠️2019 untested) 👉 **[Download Win-NoWSL](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/download/v5.5.0-seldv1/A6400-Tab7-LUT-3Sound-Win-NoWSL-V5.5.0-SELDv1.zip)** |
| **V5.5.0-SELDv1 (WSL2 One-Click, Latest)** | Windows 10 / 11 (Recommended on Win11) | Zero Windows driver swaps, auto-restores Mass Storage (2021 verified, ⚠️2019 untested) 👉 **[Download WSL2](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/download/v5.5.0-seldv1/A6400-Tab7-LUT-3Sound-WSL2-OneClick-V5.5.0-SELDv1.zip)** |
| **V5.4.6-SKer (Dual-Batch Stable)** | ILCE-6400 2019 & 2021 Universal | Silent Shutter Unlock + PR #35 Hardening (recommended conservative baseline for 2019) 👉 **[V5.4.6-SKer Release](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.4.6-sker)** |
| **A6100 V5.3.2 Universal (2019 + 2021)** | **ILCE-6100 FW 1.00 (2019 & 2021 revs)** | S-Log / PP Unlock + Tab 7 mods + auto-detect dual-batch + SD Pull-to-Stop (**NOT for A6400**) 👉 **[A6100 Universal Release](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.3.2-a6100-universal)** |
| **Factory Color Reset Patch (15 KB)** | Win No-WSL & WSL2 Universal | Clears DRAM ISP `RefAdr0` / `CC_TUNING` & self-deletes all mod residues 👉 **[Download Reset Patch](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/download/v5.5.0-seldv1/A6400-Factory-Color-Reset-Patch-NoWSL-WSL2.zip)** |
| **V4.3 SLEM (Standalone Overlay)** | A6400 / A6100 / A6600 | 2×2 grid overlay, 1.7MP/6MP/12MP LUT Gallery & Double Exposure 👉 **[Browse Releases](https://github.com/PCIEARIA/A6400-Extra-Menu/releases)** |

![Method 1 Win-NoWSL vs Method 2 WSL2-OneClick Comparison](docs/images/a6400-wsl2-vs-nowsl.png)

### ❓ Frequently Asked Questions (FAQ)

![Sony A6400 / A6100 Extra-Menu FAQ](docs/images/a6400-faq.png)

> [!WARNING]
> **PC Compatibility Notice (Huawei PCs & HarmonyOS)**:
> - **Huawei Windows PCs are NOT recommended for deployment**: **Across ALL versions (V4.x / V5.x) and BOTH Win-NoWSL and WSL2 installers**, Huawei Windows laptops may fail to connect to the camera for unknown reasons (e.g., troubleshooting V4.3 on an A6100 using a Huawei Windows laptop previously took ~4 hours and required a custom AI-generated deployment script). Please use another standard Windows / macOS / Linux PC instead.
> - **HarmonyOS PC (HMOS) is completely unsupported.**

---

## 🎨 Built-in 10 Film Simulations Family Showcase

> Hardware ISP full-pipeline comparison (`EC` curve + `3×3` color matrix + `FC` curve + `5×9×9 RefAdr0` 3D LUT): `Stock OFF`, `Portra 400`, `CineStill 800T`, `Fuji Provia`, `Kodak Gold`, `Tri-X 400`, `Classic Chrome`, `Agfa Ultra 100`, `Polaroid 669`, `Fuji Acros`, `Polaroid PX680+`.

![Sony ILCE-6400 Built-in 10 Film Simulations Family Comparison](docs/images/a6400-10films-family.png)

### Straight-Out-of-Camera Samples

| Backlit Flowers & Blue Sky (with Halation) | Sunlit Cirrus Clouds & Highlight Bloom | V5.5.0-SELDv1 Native Double Exposure SOOC (40% Ghost) |
| :---: | :---: | :---: |
| <img src="docs/images/sample-bougainvillea-sky.jpg" alt="Sony A6400 film sample: flowers and sky" width="280"> | <img src="docs/images/sample-clouds-sunlight.jpg" alt="Sony A6400 film sample: sunlit clouds" width="280"> | <img src="docs/images/sample-double-exposure-v550.jpg" alt="Sony A6400 V5.5.0-SELDv1 native in-camera double exposure sample" width="280"> |

---

## 🕰️ Version Evolution & Community Ports (V0 → V5.5.0-SELDv1)

<details>
<summary><b>Expand: V0 → V5.5.0-SELDv1 Release History & Benchmarks</b></summary>

<br>

| Version | Milestones & Measurements |
| :--- | :--- |
| **[V5.5.0-SELDv1](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.5.0-seldv1) (Latest)**<br>`package=8fb83e3586d9e503` | 11-module Tab 7: adds **Canon-grade Native In-Camera Double Exposure (5 blend modes, `1616×1080 Q=92`) + 40% Translucent Ghost Overlay + Synchronous VSync OSD Commit Hook (0-flicker 60fps AF-C & EVF)**; verified on 2021 hardware (⚠️ 2019 early batch static-aligned, untested). |
| **[V5.4.6-SKer](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.4.6-sker) (Dual-Batch Stable)**<br>`package=611b0deff6fa9cb4` | Adds **`SilentShutterUnlock`** (unlocks PP / Picture Effect / HDR·DRO / MFNR / Auto·SCN while keeping stock flash safety) + PR #35 Power-Off ISP Restore Hardening + trilingual 10-bit 4:2:2 guide. |
| **V5.4.4 – V5.4.5 Universal**<br>`cb4c53d1` / `b594a73f` | 5-slot SD `/SOUNDS/` `.wav` custom shutter sounds (unified Priority=2), drive-mode single/burst gating, FastBoot startup, Issue #34 power-off hook keepalive & debounce race hotfix. |
| **V5.4.2 Universal**<br>`package=f69d9122ba282cf7` | Adds `Cine422` 10-bit 4:2:2 (auto 4K/1080p green-screen guard), No-SD Stock Boot + `A6400_OFF` killswitch, and `SafeReset` one-click restore. |
| **V5.3.0 Universal**<br>`package=0041dbe4309cc1c8` | Clean 8-module Tab 7 (100% stock Sony touch): `UI 60fps Boost`, `DisplayCal` VPH 5-preset LCD calibration, V4.3 continuous-burst 3-sound shutter (`180/95ms`), customizable LUT hotkeys & 18-slot SD LUTs, 5-point ISP keepalive, 5GHz Wi-Fi, 60fps LCD, `boot.guard`, 2019/2021 universal. |
| **[V5.2.7 Universal](https://github.com/PCIEARIA/A6400-Extra-Menu/releases/tag/v5.2.7-universal) (Last Menu-Touch Version)**<br>`package=ac3da60cc74f5cf1` | **Last release with built-in Menu Touch (`MTF2 v3`)**; includes long-press `MENU` transparent LUT summon, 5-point ISP keepalive & half-press shutter auto-lock, RAM-only 5GHz Wi-Fi, 60fps rear LCD, and `CamShadow` power-off restoration. |
| **V4.3 SLEM (`hany`)**<br>`With Touch / With no Touch` + `Sound Lite` | Hasselblad-style 2×2 touch grid, persistent SD LUT Gallery (16-slot RAM LRU cache + EXIF rotation), 1.7MP Double Exposure, 52% smaller `gzip` boot bundle, plus Sound Lite branch. |
| **V4.1 – V4.2.1 SLEM** | 100% preserved stock Sony playback (`▶`) + `240×160` native preview popup, `12MP Ultra`, Double Exposure, and MTF2 native menu touch. |
| **V3.9 SSLF** | Bit-exact non-NEON `picojpeg.c` acceleration (`6MP decode_ms: 249 → 138 ms`), multi-slot 24 kHz Sony SDS shutter sounds, `--safe-serial`, and A6100 support. |
| **V3.1 – V3.5.1 Fast SP** | Grain (`0–3`) / Halation toggles, `O(1)` sliding-window halation, half-scale IDCT (`1.7MP`: `5.65–5.95 s`, `6MP`: `17.49 s` on Cortex-A5 without NEON). |

</details>

<details>
<summary><b>Expand: Legacy UI Gallery & Community Camera Ports (A6100 / A6600 / A7R4A)</b></summary>

<br>

| Version / Camera | Notes & On-Camera Photos |
| :--- | :--- |
| **V4.3 SLEM (2×2 Grid Overlay)** | Hasselblad-style 2×2 touch overlay, persistent SD LUT Gallery, and Double Exposure.<br><img src="docs/images/a6400-extra-menu-v43-slem.jpg" alt="A6400 V4.3 SLEM" width="440"> |
| **V3.9 SSLF / V3.1 CLite / V3.2 Charo** | 4-row card HUD and early custom shutter sound UI.<br><img src="docs/images/a6400-extra-menu-v39-sslf.jpg" alt="V3.9 SSLF" width="215"> <img src="docs/images/a6400-extra-menu-v3-clite.jpg" alt="V3.1 CLite" width="215"> <img src="docs/images/a6400-extra-menu-v32-charo.jpg" alt="V3.2 Charo" width="215"> |
| **V1 Beta / V0 Prototype** | Early full-screen English button menu and initial OSD touch prototype.<br><img src="docs/images/a6400-extra-menu-camera.jpg" alt="V1 Beta" width="215"> <img src="docs/images/a6400-extra-menu-v0-early.jpg" alt="V0 Prototype" width="215"> |
| **Community Camera Ports** | Verified on Sony **α6100** (ASFC-CYJ), **α6600** (子康), and **A7R4A**.<br><img src="docs/images/a6100-extra-menu-camera.jpg" alt="Sony a6100" width="215"> <img src="docs/images/a6600-extra-menu-camera.jpg" alt="Sony a6600" width="215"> <img src="docs/images/community-a7r4a-film-menu.jpg" alt="Sony A7R4A" width="215"> |

</details>

---

## 🛠️ Local Build & Host Tests

**The core V5.5.0-SELDv1 (Tab 7 native 11-module) source tree is open-sourced under [`v5-tab7/`](v5-tab7/)** (`core_qemu.c`, `double_exp.c`, `dexp_worker.cpp`, `silent_shutter_unlock.c`, `cine422.c`, `safe_reset.c`, `film_sim_tab7.c`, `shutter_sound.c`, `sd_raw_reader.h`, `cube2a6400.py`, factory color reset, and packaging scripts), reproducible with Zig without any Sony proprietary binaries. Host tests run strictly on synthetic data in temp directories — **never connecting to a camera or SD card**:

```sh
git clone https://github.com/PCIEARIA/A6400-Extra-Menu.git
cd A6400-Extra-Menu
python3 -m unittest discover -p 'test_*.py' -v
python3 tools/check_public_tree.py

# Reproducibly build V5.3.0 Tab 7 from source (requires Python 3.10+ & zig / pip install ziglang)
sh v5-tab7/tools/build_tab7.sh
```

---

## 💬 Community (QQ Group)

Join our official QQ community group to share film samples, custom `.cube` LUTs, test feedback, and installation help:

- **QQ Group**: `1067950967`
- **Passcode**: `PCIE0701`

---

## ☕ Sponsorship & Donors Hall of Thanks

This project is **100% free and open-source** with no paywalls. If it breathes new life into your camera, voluntary tips via **GitHub Sponsors** or WeChat help support hardware testing and maintenance (see [SPONSOR.md](SPONSOR.md)):

> 💖 **Special thanks to our donors & sponsors (full list in [DONORS.md](DONORS.md))**:
> **槿澄** · **995** · **Nuts** · **ing** · **冇錢** · **雲虎** · **达叔** · **溜出来看一眼** · **HYZVT** · **Jovelo** · **艾尔.李斯特.x** · **衝** · **阿傑** · **links Hong** · **fly** · **匿名人士** 🙏

<p align="center">
  <a href="https://github.com/sponsors/PCIEARIA"><img src="https://img.shields.io/badge/Sponsor%20%40PCIEARIA-GitHub%20Sponsors-ea4aaa?style=for-the-badge&logo=githubsponsors&logoColor=white" alt="Sponsor @PCIEARIA on GitHub" /></a>
</p>

<p align="center">
  <img src="docs/images/wechat-sponsor.jpg" alt="WeChat Sponsor QR" width="210" />
</p>

## 📜 License & Acknowledgements

- **License**: **[PolyForm Noncommercial 1.0.0](LICENSE)** (free for personal/non-commercial use). Third-party MIT / Public Domain components (`picojpeg`, `jpge`, etc.) are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
- **Code Contributors**: **[Merlin218 (@Merlin218)](https://github.com/Merlin218)** ([PR #27](https://github.com/PCIEARIA/A6400-Extra-Menu/pull/27) fixed Hold `C1`/`C2` LUT hotkey twin-event interruption & hardened hotkey state machine), **[晓风晨语 (@dawnwindyj)](https://github.com/dawnwindyj)** ([PR #25](https://github.com/PCIEARIA/A6400-Extra-Menu/pull/25) full Sony ILCE-6100 FW 1.00 8-module Tab 7 port, long-press hotkey hold-event fix & A6100 dual-installer hardware verification), **[CloudTiger666 (Even)](https://github.com/CloudTiger666)** ([PR #15](https://github.com/PCIEARIA/A6400-Extra-Menu/pull/15) persistent SD LUT Gallery).
- **Special Thanks**: **ASFC-CYJ** (A6100 & `--safe-serial`), **阿杰** (Windows driver/upgrade guide & `V5.3.0` 2021 hardware testing), **子康** (A6600 verification), **杰** (A6400 Tab 7 testing & 2021 `libObj.so` offsets), **杜** (real-camera testing), **links** (`V5.2.6–V5.3.0` field debugging & hotkey conflict guide), **Jovelo** (`V5.3.0` multi-round real-camera & burst testing), **十一**, **2010**, **活死人** (real-camera boot, display calibration & UI video testing), and all contributors in [ACKNOWLEDGEMENTS.md](ACKNOWLEDGEMENTS.md).
- Sony, Kodak, Fujifilm, and CineStill are trademarks of their respective owners; this project is not affiliated with or endorsed by them.
