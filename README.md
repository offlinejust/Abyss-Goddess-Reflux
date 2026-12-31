<p align="center">
  <img src="cover.png" alt="Abyss Goddess Reflux — Deep Rock Galactic Mod" width="100%">
</p>

# Abyss Goddess Reflux (AGR)

**Abyss Goddess Reflux (AGR)** brings the drinking battle minigame from *Drunken Goddess Reflux* straight into **Deep Rock Galactic's** Abyss Bar.

Lloyd is replaced by **Femme Soule** — regular beer ordering still works as usual (served by retractable bar taps), and a new **Start Game** button in the bar menu flips the counter into a full drinking duel against the goddess.

- **mod.io Page:** https://mod.io/g/drg/m/abyss-goddess-reflux
- **Latest Release:** https://github.com/offlinejust/Abyss-Goddess-Reflux/releases/latest

---

## How to Start

1. Open the Abyss Bar menu and click **Start Game** (`500 Credits` buy-in → `100 Hell Coins`, paid once per Space Rig session or after cashing out).
2. Pick shots directly on the 3D bar counter, play trick cards from your 3D hand fan, and outdrink Femme across rounds and levels.

---

## Key Features

- **Femme Soule at the Abyss Bar:** 2D billboard with original sprites, full battle & defeat animations, voice lines, lip-sync, BGM jukebox takeover during rounds, vanilla jukebox beat-synced dancing between rounds, post-Overkill backroom retreat with a Mission Control easter egg, and auto-detected subtitles in 15 languages.
- **DRG Beers as Shots:** All 12 DGR drinks are reimagined as DRG beers (*Oily Oaf, Glyphid Slammer, Leaf Lover's Special, Blackout Stout, Wormhole Special*, etc.) with safe visual effects.
- **Full DGR Mechanics + Endless Mode:** 10 upgradeable trick cards (`R1–R4`), 18 of Femme's tricks & combos, Heaven/Hell coin flips, Overkill, Hard Mode, and infinite Level 5+ scaling.
- **Diegetic 3D Bar, Class Tricks & Hands:** Flipping counter, restraint stool & chains, 3D shot tray with hover selection, world-space screens, eye candelabra, 1P/3P class-specific trick animations (Scout grappling hook, Engineer laser scanner, Driller & Gunner tools), Obi choice hands, and a 3D card fan visible to everyone on the Space Rig.
- **Co-op Relay:** Tag-team Femme with your squad — boss progress is shared while Liver Level, Hell Coins, cards, and souls are personal. Higher Liver Level even increases your tolerance to regular Abyss Bar beers.
- **Souls, Flashbacks, Cosmetics & Cash-Out:** Collect 54 souls hidden inside glowing Abyss Bar props after victories (with animated mist flashbacks on story souls), spot the Rabbit for bonus coins, unlock a bonus headwear reward for clearing Level 4-3, and cash out Hell Coins into DRG Credits between rounds.

---

## Installation

### Option 1: mod.io (Recommended)
Subscribe directly on the official mod.io page:
https://mod.io/g/drg/m/abyss-goddess-reflux

### Option 2: DRG Mod Integration (MINT)
Add this permanent **always-latest** `.pak` URL directly in **MINT** (automatically resolves to the newest release):

```text
https://github.com/offlinejust/Abyss-Goddess-Reflux/releases/latest/download/DGR_Mod_P.pak
```

---

## Notes & Compatibility

- **Sandbox Mod:** This is a **Sandbox** mod because Hell Coins earned in the minigame can be cashed out into DRG Credits (requires a Sandbox save in DRG).
- **Multiplayer:** **Required by All** — both host and clients must have the mod installed.
- Does not modify regular missions or vanilla beers outside the minigame (except Liver Level alcohol tolerance).

---

## Build from Source

Requires Unreal Engine 4.27.2, `FSD-Template`, Python 3, and `repak.exe`:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build_dgr_pak.ps1 -Stage 1
```

---

## AI Disclosure

- AI tools were used during development for mod programming, Blueprint generation, auxiliary 3D props/animations, backroom sprites, and a Mission Control easter egg voice line.
- Femme Soule's main sprites, battle animations, voice lines, music, and core minigame rules are original assets from *Drunken Goddess Reflux* (not AI-generated).

## Credits

Original character, sprites, voice lines, audio, and core minigame rules belong to **Drunken Goddess Reflux**.
