# VoidGunner

Zero-menu vertical shmup RPG for the **M5Stack Core2** by Basalt Softworks.
The playfield is the interface. There are no menus, inventories, waypoints or
text logs. You read everything off the ship and the world.

## Controls

| Input | Action |
|-------|--------|
| Touch drag | Fly (the ship sits just above your finger) |
| Auto | Hull gun + every mounted module fire on their own |
| **A** | Overdrive, when the ship's core glows white |
| **B** | Pause / resume |
| **C** | Bomb |

## Reading the ship (zero-HUD telemetry)

- **Hull:** smoke under 60%, sparks and a red flicker under 30%.
- **Shield:** the hex bubble's opacity is its charge (AEGIS pods recharge it).
- **Overdrive:** the core glow grows with the meter and the thruster plume lengthens. A pulsing white core means it's ready.
- **Modules:** guns and pods physically mounted on the wings, nose and core. A glow under a module shows tier 2 or 3.
- **Bombs:** lime lights on the belly.
- **Score:** the only number on screen.

## Hangar and meta progression (`meta.cpp`)

The title screen has **LAUNCH** and **HANGAR**. Unlocks drip out blind, over many hours of play:
- **Launch hardpoints** (2 to 8) from total flight time: the hardpoint signal bar is the only visible goal
- **Hangar drops** bought with salvage at game over: new module types, +1 start level per module, shield generators, hull plating, bomb racks, wingman and drone bays
- **Proficiency**: modules you fly get permanent boosts while equipped (tiers 1 to 10)
- **Liveries**: 91 procedural skins (indexed palettes plus patterns, some animated), plus your own `.txt` skins from the SD card

Saves go to the SD card under `/voidgunner` (`profile.sav`, `settings.sav`, `skins/`). Without a card the game falls back to flash and writes only at game over. Details: the Field Guide (`website/guide.html`) sections 10, 12 and 13.

## Colour language

Lime and teal are **yours** (ship, shots, allies, pickups, quest objects). Plum and magenta are **hostile** (enemy lights, all enemy fire, armed hazards, boss cores). Grey is **solid**. Pickups also wear a pulsing lime halo. The slicer enforces this with its `PAL` table, so tag new sprites `hostile`, `fire` or `friendly`. Field Guide with screenshots: `website/guide.html` (the web flasher's second page; offline copy `docs/field-guide.html`).

## Systems

- **Pilot level (uncapped)** (`game.cpp`). XP drives everything: hull, up to 8 hardpoints (wings, nose, core, outriggers, wingtips), up to 4 trailing **option drones**, and five procedural **ascension tiers** past the three hull sprites: energy wings, outriggers, halo, seraph, void ascendant.
- **Modules level 1–10, then stars** (`weapons.cpp`). Ten modules: PULSE, RAIL, SCATTER, HUNTER, AEGIS, TRACTOR, ARC, ORBIT, NOVA, BEAM. Each **evolves at levels 5 and 10**. A card for a module you carry levels it up. With every socket full, a new card is **broken down for parts** (hull, XP, and module XP into your weakest weapon). Nothing is swapped out.
- **Wingmen** (rescued pilot pods, up to 4) fly in formation and scale with your level.
- **Scroll state machine** (`world.cpp`). `CRUISE`, then `APPROACH` (the scroll eases off so a landmark comes to rest), then `LOCKED_ARENA` (scroll 0, an encounter owns the screen), then `WARP` (star streaks, biome swap). No loading screens.
- **Depth** (`world.cpp`): six depths out from Haven Station. Space deepens with distance (nebula, planets, aurora, void motes, prismatic shifts), elites and **void lances** appear, and score climbs. An **intensity director** cycles build, peak and relief.
- **Run director** (`world.cpp`). Each sector is a queue of chunks, `combat`, `field`, `relay`, `gates`, a set-piece, then `miniboss` / `boss` and a `fork`. World tags (Plum Hostility, Bio Mutation, Convoy Saved/Lost, Relay Hidden, Salvage, Gate Ace) weight the set-piece choice, wave makeup, loot table, fork options and boss variants.
- **Kinetic quests** (`quest.cpp`). Each quest is a small spatial node graph, and progress shows as rings, conduits, sirens, hull welds and rising chimes:
  - *Relay chain:* shoot relays in conduit order inside the window. A wrong hit resets the chain. Success opens a cache and a hidden vault next sector.
  - *Gate run:* fly between bracket pairs. The brackets are solid.
  - *Freighter defense:* the scroll locks and raiders target the freighter. The siren ring fills over time; the freighter's sprite shows its damage, or green welds when it's saved.
  - *Salvage escort:* a drone welds three points on a derelict while you cover it. The welds glow and the hull is rebuilt.
  - *Dead warp gate:* tractor-tow three energy cores into receptacles. The conduits light, and the lit gate is an optional warp shortcut.
  - *Volatile tow:* haul a cargo pod through crossing mines. Towing fast overheats it.
  - *Fork:* two vortices split by a rock spine. The glow colour signposts the biome behind each one.
  - Every quest is **fail-forward**: a failure resolves and shifts the world tags instead of ending the run.
- **The Plum Armada**: a 4-step story arc woven through each run (courier, signal, defector, flagship). **Data cards** complete star charts (every 5, counted across runs).
- **Sub-space** (`quest.cpp` Q_PORTAL, `enterSubspace`; backdrop `vg_app.cpp` `drawSubspace`): the endgame. From depth 5, tow an anchor into a dormant portal, then choose to fly in. Endless deeper layers at medium difficulty with their own toughness floors, more score and bonus salvage. Normal space is untouched.
- **Bosses come back bigger** each loop: satellites, a gapped shield ring, a spike crown, enrage.
- **Bosses with structural clamps.** The Mantis Leviathan has 6 gun arms; with high Bio Mutation the arms regrow. The Plum Citadel has 4 turret pods, and launches interceptors at high Plum Hostility. The core stays shielded until enough clamps fall. HP scales to your loadout, so absurd firepower still gets a fight.
- **Hitboxes.** A 3.5 px cockpit core takes damage. A 13 px hull radius handles pickups, tethers and triggers.
- **Lifelines:** CORE OVERLOAD (once per sector, a killing blow leaves you at 1 hull and fires a shockwave), supply couriers when the hull runs low, guaranteed module drops after a 38 s drought, loot from every boss clamp, and a cap on enemy fire. The power curve should feel like steadily escalating overpowered fun, not attrition.
- **Toasts:** a small pill for quest instructions (first 2 times only), module names, bosses and outcomes.
- **Sound:** 90s-arcade chip voices (pulse / triangle / LFSR noise with pitch sweeps and arpeggios) in `src/engine/audio.cpp`; `tools/host/sfxtest.cpp` renders them all to WAV and stress-tests the synth.
- **Convoy escorts** return to fly with you after you save freighters. **Bounty hunters** come for you after you lose them.

## Build (device)

```bash
pio run -e m5stack-core2
```

Produces `firmware_merged.bin` via `merge_bin.py`. The C++ is kept to gnu++11 (the ESP32 Arduino toolchain).

## Sprites

The art comes from the source sheets in `assets/source/`. Every sprite is cut by name:

```bash
python3 tools/atlas/slice_sheets.py   # sheets -> assets/sprites/*.png (+ tools/out/atlas/sprites_preview.png)
python3 tools/atlas/bake_sprites.py   # assets/sprites -> src/gen/sprites.h + sprites_data.cpp
```

To replace art, either fix the sprite's box in `slice_sheets.py` or drop your own PNG in under the same name. See `assets/sprites/README.md`.

## PC harness (autopilot)

```bash
tools/host/build.sh
tools/host/vghost - 600 3                 # 10 min of autopilot play, prints the event log
tools/host/vghost /tmp/out 120 3 15       # also dump a PPM frame every 15th render frame
VG_FRAMES_FROM=200 tools/host/vghost /tmp/out 240 5 6   # frames only from t=200 s
VG_NODODGE=1 tools/host/vghost - 1800 7 15 2            # clumsy pilot: exercises death + restart
VG_PORTAL=0 tools/host/vghost - 2400 6                  # ignore sub-space portals (the bot takes them otherwise)
VG_LAYER=3 VG_LAYER_AT=800 tools/host/vghost /tmp/out 900 3   # drop into sub-space layer 3 at 800 s
```

The bot plays the quests (cued relays, next gate, towing, forks, the warp shortcut), dodges, and uses overdrive and bombs. The log shows every scroll state, chunk, quest outcome, tag change, mount/eject and evolution.

Screenshots for the website and the Field Guide: `sh tools/host/make_shots.sh`.

**Field Guide:** the source is `docs/DEV_GUIDE.md`. `python3 tools/host/make_guide.py` builds `website/guide.html` (images copied to `website/img/guide/`) and the self-contained `docs/field-guide.html`.

**Livery Studio:** `python3 tools/livery_studio/build_studio.py` bakes the hull sprites and built-in liveries into `website/downloads/voidgunner_livery_studio.py` (one stdlib-only file; rerun after changing `skins.cpp` or re-baking skins). `python3 tools/livery_studio/guide_images.py` redraws the livery images in the guide. Example liveries for download: `website/downloads/voidgunner-custom-liveries.zip` (from `sd_card/voidgunner/skins/`).

## CI / Web flasher

Push to `main` and GitHub Actions builds the firmware and deploys `website/` to GitHub Pages.

## Leftovers you can delete

The CI zip step copies files in but never removes them, so these stay in the repo until you delete them:
- `src/engine/_pinball_unused/`: pinball engine reference. It's excluded from the firmware build via `build_src_filter`.
- Old mislabeled PNGs in `assets/sprites/` (`bolt_a.png`, `explode_3.png`, `pickup_w.png`, …). The baker ignores any name it doesn't know.
