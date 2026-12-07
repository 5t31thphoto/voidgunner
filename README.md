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

The title screen has **LAUNCH** and **HANGAR**. Rank XP from every run raises your rank, which unlocks:
- more starting hardpoints
- modules for the starting loadout
- a higher starting module level
- extra bombs and a wingman at launch

Achievements unlock 8 liveries (palette swaps across hull, plumes, drones, wingmen and halo). Reaching module level 6 in a run ("mastery") also unlocks that module. The profile is saved on the device (`vg_profile`). Details: `docs/DEV_GUIDE.md`.

## Colour language

Lime and teal are **yours** (ship, shots, allies, pickups, quest objects). Plum and magenta are **hostile** (enemy lights, all enemy fire, armed hazards, boss cores). Grey is **solid**. Pickups also wear a pulsing lime halo. The slicer enforces this with its `PAL` table, so tag new sprites `hostile`, `fire` or `friendly`. Dev notes with screenshots: `docs/DEV_GUIDE.md` (or `docs/dev-guide.html`).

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
```

The bot plays the quests (cued relays, next gate, towing, forks, the warp shortcut), dodges, and uses overdrive and bombs. The log shows every scroll state, chunk, quest outcome, tag change, mount/eject and evolution.

Screenshots for the website and the dev guide: `sh tools/host/make_shots.sh`.

## CI / Web flasher

Push to `main` and GitHub Actions builds the firmware and deploys `website/` to GitHub Pages.

## Leftovers you can delete

The CI zip step copies files in but never removes them, so these stay in the repo until you delete them:
- `src/engine/_pinball_unused/`: pinball engine reference. It's excluded from the firmware build via `build_src_filter`.
- Old mislabeled PNGs in `assets/sprites/` (`bolt_a.png`, `explode_3.png`, `pickup_w.png`, …). The baker ignores any name it doesn't know.
