<div align="center">

<img src="docs/logo.png" alt="Colmeia" width="620">

### A free, open-source macro for Bee Swarm Simulator

*Lightweight, written in C, with a local AI Gather.*

![Status](https://img.shields.io/badge/status-beta-F35433?style=for-the-badge)
![Windows](https://img.shields.io/badge/Windows-10%20%7C%2011-1C313E?style=for-the-badge&logo=windows&logoColor=white)
![Linux & macOS](https://img.shields.io/badge/Linux%20%26%20macOS-coming%20soon-8DAEB7?style=for-the-badge)
![License](https://img.shields.io/badge/license-GPL--3.0-1C313E?style=for-the-badge)
![Made with C](https://img.shields.io/badge/made%20with-C%20%2B%20Lua-F35433?style=for-the-badge)

<img src="docs/coleta.png" alt="Colmeia gather screen" width="760">

</div>

---

> [!WARNING]
> **Colmeia is in beta.** It already gathers, converts, uses the cannon and handles much of what a full macro does, but we're still fine-tuning paths and detection after the game update that changed the interface fonts. Try it, test it and tell us what went wrong.

## 🐝 What it is

Colmeia is a **free and open-source** macro for Bee Swarm Simulator. It plays for you — gathering, returning to your hive, converting pollen, grabbing collectibles and hunting mobs — while you do something else.

- **Truly lightweight.** The whole app is a ~1.5 MB `colmeia.exe` written in C, with a hand-drawn interface. No Python, no Electron, no installer.
- **Reads the current game.** Bee Swarm changed its interface font and many macros stopped understanding the screen. Colmeia has its own reader for the new font: Pollen, Honey, prompts and buffs.
- **Open and auditable.** All of the code is right here for anyone to read. No accounts, no logins, nothing hidden.

## ✨ Features

| | |
|---|---|
| 🌻 **Gathering** | Rotation of up to 5 fields, classic patterns (Snake, XSnake, Auryn, e_lol…), size, camera rotation, per-field time and backpack limits, live pattern preview |
| 🧭 **Paths** | Routes to every field, walking or by **cannon**, with speed recalculated in real time from your buffs (Haste, Haste+, Bear Morph, Oil, Super Smoothie…) |
| 💧 **Sprinklers** | Basic, Silver, Golden, Diamond and Supreme, placed where you choose |
| 🍯 **Hive** | Launches the game, waits for it to load, claims a free hive, converts and reconnects if you disconnect |
| 🎁 **Collectibles** | Wealth Clock, dispensers, Ant Pass, Robo Pass, Field Boosters, Honeystorm and Beesmas items |
| 🚀 **Boost** | Gathers in the boosted field and keeps the boost going with Field Dice or Glitter |
| 🐞 **Hunting** | Bug runs (Ladybug, Rhino Beetle, Spider, Mantis, Scorpion, Werewolf) and bosses (King Beetle, Tunnel Bear, Stump Snail, Commando Chick, Coconut Crab) |
| 🌱 **Planters** | Three manual planter slots with harvest timers |
| ⌨️ **Hotbar** | Uses slots 1–7 on a timer: always, only while gathering, or only at the hive |
| 📊 **Discord** | Webhook with status updates, screenshots, honey per hour and reports with charts |
| 🎨 **Look** | Dark Colmeia-style interface, color themes, animated intro, system tray icon |
| 📥 **Patterns** | Imports community `.ahk` patterns and includes an editor to make your own |

### 🤖 AI Gather

Instead of a fixed pattern, **AI Gather** watches the screen, recognizes tokens and power-ups and goes after the ones that matter for your hive — with **Normal**, **Red**, **Blue** and **White** modes.

It runs **100% on your PC** with a small detector (YOLO + ONNX Runtime): on your graphics card when you have one, or on the CPU alone. Nothing goes to the cloud — no language models, no paid services.

> AI Gather is still learning. The model gets better as we collect real gameplay examples — it teaches itself which tokens it picked up by watching which buffs appear.

## 🛡️ Safety

- Colmeia **only simulates keyboard and mouse input and reads the screen** — exactly what the Bee Swarm developer allows for macros. It never injects into Roblox, reads memory or touches game files.
- **It only uses the internet for the Discord webhook**, and only if you paste your webhook URL. Without one, it never opens a connection.
- It never asks for logins, passwords, tokens or accounts.

## 🚀 Getting started

1. Download the latest version from **[Releases](../../releases)** and extract it to a folder.
2. Open `colmeia.exe` inside the `Colmeia` folder. The `rotas`, `padroes` and `ai` folders must stay next to it.
3. Pick your fields under **Gather**, set your **base movespeed (without buffs)** under **Settings › Game** and press **Start**.

| Hotkey | Action |
|---|---|
| `F1` | Start |
| `F2` | Pause / resume |
| `F3` | Stop |

> The interface is currently in Portuguese. An English translation is on the way.

<div align="center">
<img src="docs/editor.png" alt="Field editor" width="49%">
<img src="docs/coletaveis.png" alt="Collectibles" width="49%">
</div>

## 🗺️ Roadmap

- [ ] Perfect paths for every route and collectible
- [ ] AI Gather trained on real gameplay data
- [ ] Repeatable and story quests
- [ ] Vicious Bee hunting with server hopping
- [ ] English interface
- [ ] **Linux** (via [Sober](https://sober.vinegarhq.org/))
- [ ] **macOS**

## 🔧 Building

The project builds with MinGW (on WSL or Linux):

```sh
sh build.sh
```

Output: a static `colmeia.exe` with no extra DLLs (`onnxruntime.dll` is only needed for AI Gather).

## 💛 Credits

- **[Natro Macro](https://github.com/NatroTeam/NatroMacro)** — the routes, patterns and much of the macro logic come from Natro (GPL-3.0). Huge thanks to the Natro community: none of this would exist without you.
- **[Lua](https://www.lua.org/)** (MIT) — runs the routes and patterns.
- **[ONNX Runtime](https://onnxruntime.ai/)** (MIT) — runs the AI Gather model.
- **[Ultralytics YOLO](https://github.com/ultralytics/ultralytics)** (AGPL-3.0) — used to train the AI Gather detector.
- Game icons and images: **Bee Swarm Simulator** © Onett, via the [Bee Swarm Simulator Wiki](https://bee-swarm-simulator.fandom.com/).

Colmeia is not affiliated with Roblox or Bee Swarm Simulator.

## 🤖 AI-assisted

Colmeia is an **AI-assisted** project: it's developed with the help of **Claude Opus 5.5**, a model by [Anthropic](https://www.anthropic.com/).

## 📜 License

[GPL-3.0](LICENSE) — you're free to use, study, modify and share it, as long as it stays open source under the same license.
