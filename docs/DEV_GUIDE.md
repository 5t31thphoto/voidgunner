# VoidGunner field guide (dev notes)

Private working notes, not the public guide. Screenshots come from the PC harness (seed 5, fresh profile): `sh tools/host/make_shots.sh` regenerates them, and `python3 tools/host/make_guide.py` rebuilds `docs/dev-guide.html`.

![Title](guide_img/title.png)

## 1. The shape of a run

Every run launches from **Haven Station** and flies outward through about 25–30 sectors in 45 minutes. The further out you get, the deeper space looks, the tougher the threats, and the more absurd the ship becomes. Each sector is a queue of chunks: combat, a corridor quest, a set piece, an optional miniboss or boss (every 2nd sector), and a fork.

| Time (autopilot) | What's happening |
| --- | --- |
| 0–5 min | 2–3 hardpoints, first evolutions; Leviathan / Citadel generation 1 |
| 5–12 min | Hull stage 3, 6 hardpoints, first wingmen; Armada arc runs |
| 12–20 min | 8 hardpoints, modules reach level 10 ("endgame starts"), depth 3 brings void lances |
| 20–30 min | Option drones, halo and seraph tiers; bosses on their 3rd and 4th loops (shield rings, enrage) |
| 30–45 min | Void Ascendant tier, depth 5 prismatic space; survival becomes the story |

## 2. Friend or foe: the colour rule

**Lime and teal are yours. Plum and magenta hurt you. Grey is solid.** The slicer enforces it, so new art drops in on-language.

![Friend/foe legend](guide_img/friend_foe.png)

- Pickups wear a **pulsing lime halo**: fly into it.
- **Enemy fire is drawn above everything** and is always magenta.
- **Elite enemies** glow magenta, and their affixes show:
  - shield plates: a segmented magenta ring
  - armor: a grey double ring
  - haste: a magenta afterimage
  - splitter: two orbiting sparks
- **Void lances** warn with a dashed magenta line, then fire white-hot.
- Player shots fade slightly as their number climbs, so magenta threats keep reading through the light show.

## 3. Pilot level: the long spine

XP crystals (richer with depth), scrap, credits, quests and bosses feed an uncapped pilot level. Each level adds hull and heals 25%. Milestones:

| Level | Unlock |
| --- | --- |
| 4 | Hull stage 2 (sprite), nose hardpoint |
| 9 | Hull stage 3 (mutated sprite), core hardpoint |
| 15 | **Ascension 1: energy wings**; outrigger hardpoints (6 total) |
| 22 | **Ascension 2: outriggers** (pylons, outrigger plumes) |
| 24 | Wingtip hardpoints (8 total) |
| 30 | **Ascension 3: halo**; 1st option drone |
| 35 / 40 / 46 | 2nd / 3rd / 4th option drone |
| 38 | **Ascension 4: seraph** (gold pinions, sparkles) |
| 48 | **Ascension 5: void ascendant** (prismatic wings, afterimage, star core) |

| Halo tier | Seraph tier | Seraph close-up |
| --- | --- | --- |
| ![Halo](guide_img/tier_halo.png) | ![Seraph](guide_img/tier_seraph.png) | ![Seraph close](guide_img/ship_seraph.png) |

**Option drones** trail your flight path (Gradius-style). Each carries a copy of one of your best weapons at about half damage. They fan out around you when you sit still.

**Wingmen:** stranded pilot pods (a green dome with a blinking light) appear in combat. Grab one and the pilot joins your V-formation for the run, up to 4. They fire harder as your level rises.

## 4. Modules: stack, evolve, never throw away

Each socket holds a module with its own **level 1–10** and then **stars** (up to 5, for extra damage).

- **A card for a module you carry** feeds that module's XP.
- **A card for a new module** mounts in a free socket.
- **With every socket full**, a new card is **broken down for parts**: +hull, +pilot XP, and module XP into your weakest weapon. Nothing is ever ejected or wasted.
- **Mastery:** reaching level 6 with a module in a run unlocks it for the hangar loadout.

| Module | Does | Level 5 evolution | Level 10 evolution |
| --- | --- | --- | --- |
| PULSE | Rapid bolts (up to 4) | Helix: bolts weave | Nova Pulse: 12-bolt ring every 1.4 s |
| RAIL | Piercing lance | Twin Rail | Storm Rail: hits chain lightning |
| SCATTER | Plasma fan (3/5/7) | Flak: shells burst into shards | Supernova: shells pierce |
| HUNTER | Homing missiles | Swarm: twice the missiles | Cluster: splash on impact |
| AEGIS | Shield charges (max 4) | Reflect: absorbed hits fire back a ring | Bastion: +1 charge |
| TRACTOR | Magnet + tow reach | Vacuum: screen-wide XP pull every 4 s | Singularity: shreds nearby enemy fire every 6 s |
| ARC | Chain lightning | Forked: two chains | Tempest: also zaps enemy shots |
| ORBIT | Blades circle the hull, cut ships and swat shots | Twin Orbit: second counter-ring | Blade Storm: blades throw bolts |
| NOVA | Radial blast | Wide: bigger, clears shots | Supernova Core: double pulse |
| BEAM | Continuous hitscan lance | Prism: three beams | Annihilator: pierces everything |

Module glows on the hull brighten with level, gold sparks orbit starred modules, and every level-up toasts its name.

| Modules on the hull | Evolution moment |
| --- | --- |
| ![Modules](guide_img/ship_modules.png) | ![Evolution](guide_img/evolution.png) |

## 5. Quests, the Armada arc, collections

Each quest shows its instructions the first two times it appears. Failing never ends the run; it shifts the world tags instead.

| Quest | Do | Win → | Lose → |
| --- | --- | --- | --- |
| Relay chain | Shoot relays in conduit order | Cache + data card chance, vault next sector | Plum hostility |
| Gate run | Fly between bracket pairs | XP shower | Nothing |
| Freighter defense | Hold until the siren ring fills | Escort wingmen later | Bounty hunters later |
| Salvage escort | Cover the welding drone | Modules, better loot | Hive spawns |
| Dead warp gate | Tow 3 cores into receptacles | Optional warp shortcut | Mines |
| Volatile tow | Tow the pod slowly (it heats) | Credits + module | Explodes |
| Fork | Fly into a vortex (colour = biome) | Picks your route | Auto-picks your side |

**The Plum Armada** is a 4-step story arc woven into the run. Steps start from sector 2, one per couple of sectors; a failed step comes back next sector.

1. **Stop the courier:** a shielded runner flees across the screen. Kill it before it escapes. It drops a data card.
2. **Cut their signal:** a relay chain with a longer window.
3. **Save the defector:** a tougher, longer freighter defense.
4. **The flagship:** a Citadel two generations up (shield ring, satellites).

Breaking the Armada gives every weapon +10 module XP and a wingman, and unlocks the SERAPH livery for good.

| Courier | Flagship |
| --- | --- |
| ![Courier](guide_img/courier.png) | ![Flagship](guide_img/flagship.png) |

**Data cards** drop from bosses, couriers, vaults and caches. Every 5 (counted across all runs) completes a **star chart**: an XP shower, a hidden vault next sector, and progress toward the OBSIDIAN livery.

![Relay](guide_img/relay.png) ![Gates](guide_img/gates.png) ![Defend](guide_img/defend.png) ![Salvage](guide_img/salvage.png) ![Jumpstart](guide_img/jumpstart.png) ![Tow](guide_img/tow.png) ![Fork](guide_img/fork.png) ![Warp](guide_img/warp.png)

## 6. Bosses that come back bigger

Bosses arrive every second sector. Each time one returns, its **generation** goes up. Toasts name the version: MK II, MK III, MK IV, then OMEGA from the fifth return on.

| Generation | Adds |
| --- | --- |
| 1 | Base fight: clamps → core |
| 2 | Magenta aura, 2 orbiting satellite turrets |
| 3 | Rotating spike crown + a **shield ring** with 3 gaps (shoot through the gaps) |
| 4 | **Enrage** when the core opens: magenta tint, spiral fire, lightning between parts |
| 5+ | 4 satellites, more of everything |

**Rhythm:** about 4.5 s of fire, then a 1.8 s breather.

**Rewards:** every clamp drops loot. The kill drops a data card and 2 modules, and **gives every mounted weapon module XP** (the boss's heart).

**HP** scales gently with depth, generation and your firepower. Fights run 10–20 s early and 45–75 s deep in a run.

| Leviathan gen 1 | gen 2 | gen 4 (enraged) |
| --- | --- | --- |
| ![L1](guide_img/leviathan_g1.png) | ![L2](guide_img/leviathan_g2.png) | ![L4](guide_img/leviathan_g4.png) |

## 7. Depth: space gets deeper, the threats get real

| Depth | Sectors | Name | Backdrop | Threat |
| --- | --- | --- | --- | --- |
| 1 | 0–2 | Near space | Stars, faint nebula | — |
| 2 | 3–5 | The Driftlands | Nebula clouds | Elites start (sector 3+) |
| 3 | 6–8 | Nebula belt | + a planet per sector, twinkling stars | More elites |
| 4 | 9–11 | The Deep | + aurora ribbons, gold/coloured stars | **Void lances**; elites can stack 2 affixes |
| 5 | 12–15 | Void shallows | + void motes, distant lightning | Faster lances |
| 6 | 16+ | Void heart | + prismatic colour shifting | Everything |

Two more systems shape the deep:

- **Score multiplier:** +25% per depth level, and crystals are worth more out there.
- **Intensity director:** each cycle runs a 30 s build, a 14 s peak (more spawns, elites, lances, an "INCOMING" toast early on), then a 9 s relief that rains crystals.

**Void lances** are the one threat no shield, blade or nova can stop: they burn through AEGIS. They exist so the late game stays white-knuckle without bullet soup. Enemy fire on screen is also capped at 16 + 2 per sector (max 34).

| Depth 5 with a lance | The deep, late |
| --- | --- |
| ![Lance](guide_img/depth5_lance.png) | ![Deep](guide_img/citadel_deep.png) |

## 8. Lifelines and comebacks

The aim is comebacks, not attrition. In autopilot tests a good pilot dies somewhere between 13 and 35 minutes. A pilot that never dodges still lasts 45 minutes on lifelines: 250 hits, 2 core overloads and 14 courier drops.

- **CORE OVERLOAD:** once per sector, a killing hit leaves you at 1 hull instead. You also get 2.6 s of invulnerability, a shockwave and full overdrive.
- **Supply courier:** when your hull is at a third or less, a friendly ship drops a repair (and a bomb if you're out). 32 s cooldown.
- **Level-ups heal 25%.** Evolutions and ascensions fire shockwaves.
- **No power droughts:** a module is guaranteed if none has dropped for 34 s.

| Core overload | Courier drop | Damaged hull |
| --- | --- | --- |
| ![Overload](guide_img/core_overload.png) | ![Courier](guide_img/courier_drop.png) | ![Damaged](guide_img/ship_damaged.png) |

## 9. Hangar and meta progression (saved on the device)

From the title screen, tap **HANGAR** (or press C).

![Hangar](guide_img/hangar.png)

- **Loadout:** tap a socket to select it, then tap it again to cycle through your unlocked modules. Each module can only go in one socket. Where it sits matters: wing sockets toe out, outriggers spread wider. Locked sockets show the rank that opens them.
- **Livery:** tap the arrows (or press C) to cycle the liveries you've unlocked. The panel lists the next locked livery and how to earn it. Liveries recolour the hull, plumes, drones, wingmen, halo and wings.
- **Rank** grows from rank XP earned every run:
  - 12 per pilot level
  - 20 per sector
  - 60 per boss
  - 8 per quest
  - 15 per data card
  - 10 per pilot rescued
  - score ÷ 5000
  
  The game-over screen shows what you earned and anything unlocked.
- **Hidden:** tap the RANK badge to toggle an FPS readout (top right). Use it to check frame rate on the device.

| Rank | Reward | Rank | Reward |
| --- | --- | --- | --- |
| 1 | RAIL for loadout | 11 | ARC for loadout |
| 2 | 3 start hardpoints | 12 | Start with a wingman |
| 3 | SCATTER for loadout | 13 | 6 start hardpoints |
| 4 | Start modules LV 2 | 14 | ORBIT for loadout |
| 5 | HUNTER for loadout | 15 | Start modules LV 4 |
| 6 | 4 start hardpoints | 16 | NOVA for loadout |
| 7 | AEGIS for loadout | 17 | +1 start bomb |
| 8 | +1 start bomb | 18 | BEAM for loadout |
| 9 | TRACTOR for loadout | 19 | 8 start hardpoints |
| 10 | Start modules LV 3 | 20 | Start modules LV 5 (then +1 per 3 ranks, max 7) |

Rank XP needed: `250·r + 75·r²` cumulative. That's about 1 long run per rank early and 2–3 runs per rank past rank 10.

| Livery | Unlock |
| --- | --- |
| STANDARD | — |
| ARCTIC | Reach sector 5 |
| VERDANT | Save 5 freighters (total) |
| COBALT | Defeat 10 bosses (total) |
| SOLAR | Reach pilot level 25 |
| OBSIDIAN | Complete a star chart |
| SERAPH | Break the Armada |
| PRISM | Reach sector 20 |

![Game over](guide_img/game_over.png)

**Saving:** the profile is a small struct saved as the `vg_profile` blob a moment after it changes. Wiping NVS resets it. Future ships plug in through `Profile.shipType`.

## 10. Controls, toasts, tuning knobs

**Controls:** drag to fly; fire is automatic. **A** overdrive · **C** bomb · **B** pause. In pause, **C** abandons the run (rank XP still counts).

**Toast colours:** lime = good, magenta = danger, cyan = route, **gold = epic** (evolutions, ascensions, unlocks).

| Knob | Where | Now |
| --- | --- | --- |
| Pilot XP curve | `game.cpp` `xpNeed` | `12 + 7k + 0.35k²` (k = level−1) |
| Hardpoints / options / tiers by level | `game.cpp` `socketsAt`, `optionsAt`, `vtierAt`, `stageAt` | see section 3 |
| Module XP curve | `game.cpp` `modXpNeed` | `5 + 3·level`; 40 per star |
| Weapon stats + evolutions | `weapons.cpp` `fireModule` | per module |
| Damage scaling | `weapons.cpp` `dmgMulFor` | +14%/level, +12%/star, +1.5%/pilot level |
| Enemy HP | `world.cpp` `hpScale` × `game.cpp` `spawnEnemy` | `1 + 0.16s + 0.012s²`, × (1 + 0.045·power) |
| Elites | `game.cpp` `spawnEnemy` / `makeElite` | 6%/depth (+8% at peaks), from sector 3 |
| Intensity | `world.cpp` `intensity`, `stepDirector` | build 30 s / peak 14 s / relief 9 s |
| Void lances | `game.cpp` `stepLances` | from depth 4; warning 1.2 s → 0.75 s |
| Boss scaling + loops | `quest.cpp` `bossStart` | (1 + 0.3·power) × (1 + 0.22·(gen−1)) |
| Armada arc | `world.cpp` `planSector`, `startChunk(CK_ARC)` | step n at sector ≥ 2 + 2n |
| Pilot pods | `world.cpp` `spawnWave` | 1.8% + 0.4%/depth per wave |
| Rank ladder | `meta.cpp` `REWARDS`, `rankXpAt` | see section 9 |
| Liveries | `sprites_draw.h` `LIVERIES`, `meta.cpp` `checkLiveries` | 8 |
| SFX | `audio.cpp` VoidGunner `chipv(...)` block | chip voices |

**Hearing the SFX:** `g++ -std=gnu++11 -O2 -I tools/host/stubs tools/host/sfxtest.cpp src/engine/audio.cpp -o /tmp/sfxtest && /tmp/sfxtest` writes every sound to `tools/out/sfx/*.wav` and stress-tests the synth.
