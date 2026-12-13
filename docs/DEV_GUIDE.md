# VoidGunner Field Guide

How the game works under the hood: what to shoot, what to grab, how your ship grows, what the hangar gives you, and how to make your own liveries. Every screenshot is from the real game.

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
- **Proficiency:** every module you fly with gets better at being yours across runs (section 10). It boosts the module while equipped; it never unlocks anything.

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

Breaking the Armada gives every weapon +10 module XP and a wingman, plus a 50% chance at a livery drop.

| Courier | Flagship |
| --- | --- |
| ![Courier](guide_img/courier.png) | ![Flagship](guide_img/flagship.png) |

**Data cards** drop from bosses, couriers, vaults and caches. Every 5 (counted across all runs) completes a **star chart**: an XP shower, a hidden vault next sector, and a 30% chance at a livery drop.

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

## 9. Sub-space: the endgame

Sub-space is compactified space you can tunnel through: cosmic shortcuts, folded away under normal space, with deeper layers below each one. It's the prestige realm. The main game stays the power fantasy it always was; sub-space is where the game plays at a normal, medium difficulty. It's harder, never punishing, and it goes on forever.

**Opening a portal.** Out in the Void Shallows (depth 5, from sector 12), every other sector brings a dormant **sub-space portal**: a dim, arc-ringed star whose lightning sputters now and then, drifting down while the scroll eases off. A glowing **anchor** (a lime star in a teal ring) rises from a low corner. Tow it into the portal (the tractor tether grabs it like any core) and the portal blazes open, breathing light and drawing motes in.

![Towing the anchor](guide_img/portal_tow.png) ![The open portal](guide_img/portal_open.png)

**Entering is always a choice.** The open portal hangs high on the screen for about 14 seconds. To go through, fly into it and hold there for a moment (a white ring fills); brushing past or towing the anchor in doesn't take you through. Ignore it and it seals, at no cost. Inside sub-space, a deeper portal turns up after a few sectors (3 into layer 1, 4 into layer 2, and so on).

**What changes in sub-space** (normal space is untouched):

| | In sub-space, layer L |
| --- | --- |
| Enemy toughness | × (1.6 + 0.4·L), and never easier than sector 16 + 4·L, however early you dive in |
| Enemy damage | × (1.6 + 0.3·L) |
| Enemy fire | fires (1.2 + 0.08·L)× as often, bullets slightly faster, up to 60 shots on screen |
| Spawns | more of them, shorter breathers between waves |
| Elites | +8% chance, +6% per layer |
| Bosses | × (1.4 + 0.3·L) |
| Supply couriers | rarer (every 50 + 8·L seconds at most) |
| Score | × (2 + L) |
| Salvage | a bonus of 0.5 + 0.25·L per second flown in sub-space |

Your firepower still pushes toughness up a little, as in the main game, but each layer has its own floor, so diving in early doesn't make it easy.

**The first time you reach a new layer** you get a special drop toast, a guaranteed livery, and a gold line on the game-over screen. Your deepest layer shows on the title screen next to your best score.

**What it looks like.** Each layer is a plane of cloud under the ship, carved into wavefronts by slow ripples, with faint curtains of light drifting over it. Deeper layers swirl harder and bring in more colours: lime from layer 2, gold from layer 3, white highlights from layer 5. It stays in the game's palette and stays dark, so enemy fire always reads; enemy shots also get a dark halo in sub-space.

![Sub-space layers 1, 3 and 6](guide_img/subspace_layers.png)

**Under the hood.** Going through a portal clears enemy fire and merges your own shots in pairs (same total damage), and sub-space runs a leaner shot budget (56 instead of 84) to leave room for the extra enemy fire. You won't notice; the frame rate will. The backdrop is evaluated on an 8 px grid about ten times a second and blended per pixel, so it costs about what the normal backdrop does. The autopilot, which dodges poorly, lasts anywhere from 3 to 25 minutes in sub-space.

## 10. Hangar and meta progression (saved to the SD card)

From the title screen, tap **HANGAR** (or press C). Every run still launches from Haven at pilot level 1. What the hangar gives you is a better *start*, and it drips out slowly and blind: there is no list of what's coming.

![Hangar](guide_img/hangar.png)

- **Loadout:** tap a socket to select it, then tap it again to cycle through your unlocked modules. Each module can only go in one socket. Where it sits matters: wing sockets toe out, outriggers spread wider. Locked sockets say KEEP FLYING.
- **Info panel:** the selected module's **START LV** (the level it launches at) and its **proficiency** pips.
- **Bay line:** only what you've earned (SHIELD, ARMOR, DRONE, WING, BOMB).
- **Livery:** tap the arrows (or press C) to cycle the liveries you own. The name shows in its rarity colour, with how many you've collected.
- **The one visible goal: HARDPOINT SIGNAL.** The bar at the top fills with total flight time. When it fills, a new launch hardpoint comes online mid-run (gold drop toast).
- **Hidden:** tap the top-left corner to toggle an FPS readout (top right).

### What drops, and how fast

| Unlock | How | Pace (autopilot sim, ~6,800 salvage/hour) |
| --- | --- | --- |
| **Launch hardpoint** (2 → 8) | Hardpoint signal: total flight time 3 / 7 / 11.5 / 16.5 / 22 / 28 h | one per ~4–5 h |
| **Hangar drop** (one random item) | Salvage at game over. The nth drop costs `2000 + 80·n` | ~3/h early, ~1/h past 30 h |
| **Livery** | Game-over rolls plus feat drops mid-run | ~4–5/h, rarer ones later |
| **Proficiency tier** | Flying a module | tier 1 in a run, tier 10 after ~25 h with it |

**Salvage** per run: 1 per second flown + 15 per sector + 60 per boss + 10 per quest + 20 per data card + 10 per pilot rescued + 5 per pilot level. Score doesn't count, so farming score doesn't speed anything up.

**Hangar drop pool** (each drop picks one item, weighted, from what is eligible right now):

| Item | Max | Eligible from drop # | Weight |
| --- | --- | --- | --- |
| New module type for the loadout | 10 (PULSE is free) | 0 | 6 each |
| +1 START LV for one owned module | LV 8 | LV n needs drop ≥ 6·(n−2) | 6 if it's in your loadout, else 3 |
| Shield generator (+1 shield charge, cap 5 total) | 3 | 5, 25, 45 | 5 |
| Hull plating (+1.5 hull each) | 5 | 2, 12, 22, 32, 42 | 4 |
| Bomb rack (+1 bomb at launch) | 2 | 6, 31 | 3 |
| Wingman bay (launch with a wingman) | 2 | 14, 50 | 5 |
| Drone bay (launch with an option drone) | 2 | 20, 60 | 5 |

That's ~95 drops to max everything, roughly 85–90 hours of flying. A "pretty loaded" ship (5 hardpoints, weapons at START LV 3–5, a shield generator or two, a wingman or drone) lands around 11–13 hours.

**Proficiency:** each module earns proficiency from its in-run module XP plus 1 point every 3 s it's equipped. Tier n needs `900·n²` (tier 10 = 90,000). Each tier gives that module **+4% damage, +2% fire rate, +8% module XP** whenever it's mounted. Tier-ups show as a drop toast mid-run.

**Liveries:** 91 built in (36 common, 30 rare, 16 epic, 9 legendary animated), plus any custom ones on the SD card (section 12). Game over rolls 1 + 1 per 20 minutes flown at 35%. Feats roll mid-run: Armada broken 50%, star chart 30%, depth reached 8%, boss kill 6%. Each roll picks a rarity first (60 / 27 / 10 / 3, among rarities you still have locked), then a random livery from it.

**Drop toasts:** a blind drop mid-run (livery, hardpoint, proficiency) gets its own banner: a shimmering lime-to-gold double frame with white text and a sweeping glint. It holds the banner for a moment so routine toasts can't bury it.

![Game over](guide_img/game_over.png)

**Game over** shows salvage earned, the hardpoint signal moving (bright segment = this run), and up to 6 unlock lines: hardpoints in gold, hangar drops in lime, liveries in their rarity colour, proficiency in cyan, then "+N MORE".

## 11. Controls, toasts, tuning knobs

**Controls:** drag to fly; fire is automatic. **A** overdrive · **C** bomb · **B** pause. In pause, **C** abandons the run (salvage and drops still count).

**Toast colours:** lime = good, magenta = danger, cyan = route, **gold = epic** (evolutions, ascensions, portals), **shimmering double frame = a blind drop** (livery, hardpoint, proficiency, a new sub-space layer).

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
| Hardpoint signal | `meta.cpp` `SIGNAL_H` | 3 / 7 / 11.5 / 16.5 / 22 / 28 h |
| Hangar drops | `meta.cpp` `dropCost`, `dropHangar` | `2000 + 80·n`; pool table in section 10 |
| Proficiency | `meta.cpp` `profTierXp`, `gainProf` | `900·n²`; +4% dmg, +2% rate, +8% module XP per tier |
| Livery drops | `meta.cpp` `finishRun`, `featLivery` calls | see section 10 |
| Livery collection | `skins.cpp` `BUILTIN[]` | 91 |
| Shot budget | `weapons.cpp` `VG_SHOT_BUDGET` | 84 player shots on screen (56 in sub-space) |
| Sub-space difficulty | `Game::subK`, used in `world.cpp` `hpScale`/`intensity`, `game.cpp` `enemyShootAt`/`enemyAI`/`spawnEnemy`, `quest.cpp` `bossStart` | see section 9 |
| Sub-space portals | `world.cpp` `planSector` (CK_PORTAL), `quest.cpp` Q_PORTAL, `enterSubspace` | depth 5 every other sector; then every 2 sectors after a 2 + L sector gap |
| Adaptive detail | `vg_app.cpp` `frameTime` | lean above 34 ms, rich below 24 ms |
| SFX | `audio.cpp` VoidGunner `chipv(...)` block | chip voices |

**Hearing the SFX:** `g++ -std=gnu++11 -O2 -I tools/host/stubs tools/host/sfxtest.cpp src/engine/audio.cpp -o /tmp/sfxtest && /tmp/sfxtest` writes every sound to `tools/out/sfx/*.wav` and stress-tests the synth.


## 12. Saves and custom liveries (SD card)

Everything persistent lives in **`/voidgunner`** on the SD card:

| File | Holds |
| --- | --- |
| `profile.sav` | the whole meta profile (drops, unlocks, proficiency, liveries, loadout, records) |
| `settings.sav` | settings and the high score |
| `skins/*.txt` | your custom liveries (up to 24) |

**When it writes** (dirty-flag, light on writes): at game over, when you leave the hangar (BACK or LAUNCH), and every 5 minutes mid-run if anything changed. A power cut costs at most those 5 minutes. Nothing is written while nothing has changed.

**No card:** the game still runs. Saves fall back to flash (NVS) and are written only at game over and when leaving the hangar. If you put a card in later, the flash profile is picked up and moved onto the card at the next save.

**Format and compatibility:** each file is a 16-byte header (`magic "VGS1"`, payload size, FNV-1a checksum, version) and then the raw struct. Loading copies `min(saved size, current size)` bytes over the defaults. So:

- **add new fields only at the end** of `Profile` / `SettingsFile` (marked in `game.h` / `vg_app.h`), with a default value
- never reorder, resize or remove a field
- the array caps (`VG_PROF_MODS` 24, `VG_PROF_SLOTS` 12, `VG_PROF_LIVERIES` 256) leave room for new modules, ships and liveries without moving anything

Old saves load into new builds. A file with a bad checksum is ignored (then flash is tried).

**Writes go through the render core.** The card shares the LCD's SPI bus. The sim packs a save job (a copy of the bytes) and the render loop writes it between frames after `waitDMA()`. Files are written to `name.tmp` and then renamed over the old one.

### Custom liveries

You can paint your own ship. A custom livery is a small text file on the SD card. The game reads it at boot and adds it to the hangar's livery picker after the built-in ones, marked **CUSTOM**. Custom liveries are always unlocked.

**Quick start**

1. On the Core2's SD card (FAT32), open the `voidgunner` folder; the game creates it the first time it boots with a card in. Inside, make a folder called `skins` if it isn't there.
2. Put one `.txt` file per livery in `voidgunner/skins/`. Up to 24 are loaded.
3. Put the card back and power on. In the **HANGAR**, tap the livery arrows: yours come after the built-ins.

Two ready-made examples plus a format cheat sheet: **[voidgunner-custom-liveries.zip](downloads/voidgunner-custom-liveries.zip)**.

**The file**

One `key = value` per line. Case doesn't matter. Lines starting with `#`, and anything after `;`, are comments. Anything you leave out keeps a sensible default. The only required line is `name`: a file without it is skipped.

```
name = TIGER SHARK
hull = #E8EEF4
paint = #3A5070
trim = #1C2A40
glow = #7ADCFF
pattern = tiger
pattern_color = #101820
pattern_on = hull, paint
pattern_scale = 4
anim = none
```

| Key | Value | What it does |
| --- | --- | --- |
| `name` | up to 21 characters | Shown in the hangar, in capitals. Required. |
| `hull` | `#RRGGBB` | The light armour plates. The game shades it in 4 steps. |
| `paint` | `#RRGGBB` | The main colour panels (3 shades). |
| `trim` | `#RRGGBB` | Accents, fins and the stage-3 tendrils (3 shades). |
| `glow` | `#RRGGBB` | Engines and lights. Also tints your thruster plumes, energy wings, drones, halo and beams. |
| `pattern` | see the gallery below | A pattern painted over the parts listed in `pattern_on`. Default `none`. |
| `pattern_color` | `#RRGGBB` | The pattern's main colour. |
| `pattern_color2` | `#RRGGBB` | A second colour for `camo`, `digi`, `flames` and `spots`, and the band colour for `anim = pulse`. Leave it out to reuse `pattern_color`. |
| `pattern_on` | any of `hull, paint, trim, glow` | Which parts get the pattern. Default `hull, paint`. |
| `pattern_scale` | 1 to 16 | Pattern size in pixels. Default 4. |
| `anim` | `none prism pulse twinkle breathe scroll` | `prism` cycles the colours, `pulse` sweeps a band of `pattern_color2` down the hull, `twinkle` makes `stars` blink, `breathe` pulses the glow, `scroll` slides the pattern backwards like you're moving through it. |

**Which colour goes where.** The ship sprites are drawn with four colour groups. Your four colours replace them, shaded automatically:

![Colour groups](guide_img/livery_groups.png)

**Patterns.** Here's every pattern on the stage-3 hull, painted on hull and paint at scale 4, in two colours:

![Patterns](guide_img/livery_patterns.png)

The pattern is anchored to the ship, not the screen, so stripes and spots stay put on the hull as you fly. The pattern colour is shaded with the part it sits on, so it keeps the hull's lighting.

**Tips**

- Keep `glow` in lime, cyan, gold or white. **Plum and magenta mean "enemy"** in VoidGunner, so a magenta glow makes your own ship look hostile.
- Dark liveries are fine: the ship's outline picks up your glow colour, so even an all-black hull stands out against space.
- High contrast between `hull` and `paint` reads best at the Core2's size. Subtle two-tone schemes vanish at 320×240.
- If a livery doesn't show up: check the file ends in `.txt`, sits in `voidgunner/skins/`, and has a `name =` line.

### Livery Studio (for advanced users)

Design liveries with real tools and a live preview, and let the studio write the file for you.

**[Download Livery Studio](downloads/voidgunner_livery_studio.py)** (one Python file, about 50 KB)

- **Needs** Python 3.8 or newer with tkinter. The python.org installers for Windows and macOS include it. On Linux, install your distro's `python3-tk` package.
- **Run** `python3 voidgunner_livery_studio.py` (or double-click it on Windows).
- **Live preview** of all three hull stages, the escort and the drone, painted exactly as the game paints them, with animations running. Zoom 3–5×, switch the backdrop (space, hangar, light) and see the ship at actual pixel size.
- **Colours:** click a part's swatch for a full colour picker, tap one of its quick swatches, or nudge it lighter or darker.
- **Scheme builders:** one click rebuilds the scheme around your paint colour: complementary, analogous, triad, monochrome, pop (high contrast for the small screen), stealth, or a glow that matches your paint. Swap buttons trade colours between parts.
- **Pattern gallery:** every pattern drawn on your ship in your current colours. Click one to use it, then set its colours, which parts it covers, and its size.
- **Animation:** pick one, with a note on what each does.
- **Ideas:** remix any of the 91 built-in liveries, hit **Surprise me** for a fresh scheme, or **Variation** for a new take on the current one. Undo and redo (Ctrl+Z / Ctrl+Y) cover everything.
- **Save to SD card** writes the livery straight into `voidgunner/skins/` on the card (it creates the folders). **Save** and **Open** work with `.txt` files anywhere.
- It warns you if your glow or paint drifts into enemy magenta.
- If you like, tick **Show the livery file** to see the text it writes, and type in it directly; the tools stay in sync.

### Under the hood

The hull, escort and drone are stored as 4-bit indexed sprites (1.8 KB in all). Each pixel names a slot: outline, 4 hull shades, 3 paint, 3 trim, 3 glow and a hot core. A livery is just colours plus a pattern function that runs in the sprite's own pixel coordinates. The game bakes the current livery into about 7 KB of screen-ready pixels once when you pick it; animated ones re-bake 12 times a second. Livery Studio uses the same maths, so its preview matches the game pixel for pixel.

From the source tree: `tools/host/skinsheet` renders any set of liveries to an image, `python3 tools/livery_studio/build_studio.py` rebuilds the studio after the built-ins change, and the PC harness reads the same folder (`VG_SD=path/to/voidgunner`; `VG_NOSD=1` simulates no card).

## 13. Performance: keeping it smooth when the screen is full

**Why you see tearing.** The Core2's panel has no tear-effect line wired, so frames can't sync to the panel's refresh. Each frame goes out as six 40-row strips over SPI. A full frame is 153 KB; at 40 MHz that alone takes ~31 ms, so ~30 fps is the ceiling. While the render stays under that, the tear is a thin seam that stays fairly still. When rendering runs longer, the frame rate drops, and the seam crawls and lingers on fast-moving stuff. The fix is keeping render time under the bus time.

What the build does about it:

1. **Strips in internal RAM.** The two strip buffers used to come from PSRAM. Every blend reads and writes the strip, and the classic ESP32 can't DMA straight out of PSRAM (it bounces through a copy), so rendering and pushing were effectively serialised. They're now allocated in internal DMA-capable RAM (51 KB), with PSRAM only as a fallback. The serial log prints `strips in internal RAM: 2/2` at boot.
2. **Shot fusing.** Past 84 player shots on screen, volleys fuse into fewer, heavier bolts: the skipped shots' damage is banked onto the next bolt, which also gets a 35% bigger hit radius. Total damage is the same. Before this, late-game volleys filled the shared 160-projectile pool, which also stopped *enemy* shots spawning (late game was quietly easier than intended).
3. **Cheaper backdrop.** The nebula gradient was the single biggest cost (57% of render time). It now computes colour once per 4 pixels with fixed-point steps and keeps the per-pixel ordered dither. About 45% less total render time on the PC harness.
4. **No strip clear.** Every scene paints every pixel, so the per-strip `memset` is gone.
5. **Adaptive detail.** The render loop times each frame. If the smoothed render time passes 34 ms, detail steps down: first the hull afterimage and half the sparks, smoke and salvage motes go; then all of those, half the hit flashes, void motes and aurora, and player shots draw opaque. It steps back up below 24 ms. Nothing gameplay-relevant (enemies, enemy fire, pickups, warnings) is ever dropped.
6. **Real frame time.** Animations now use the measured frame time instead of an assumed 1/30 s, so a slow frame no longer slows the world down.

**Measuring:**

- FPS toggle: tap the top-left corner of the hangar.
- PC breakdown: `VG_PERF=1 tools/host/vghost /tmp/pf 2400 5 30 1` prints per-frame render µs, sim step µs every 10 s, and a per-layer breakdown at the end. `VG_LOD=0|1|2` forces a detail level.

Further steps if a scene still drops frames: halve `VG_SHOT_BUDGET`, cache the backdrop per scroll row (it only moves at 8% of scroll speed), or move strips to 30 rows if internal RAM gets tight.
