# VoidGunner field guide (dev notes)

Private working notes, not the public guide. Screenshots come from the PC harness: `sh tools/host/make_shots.sh` regenerates them, and `python3 tools/host/make_guide.py` rebuilds `docs/dev-guide.html` from this file.

![Title](guide_img/title.png)

## 1. Friend or foe: the colour rule

**Lime and teal are yours. Plum and magenta hurt you. Grey is solid.** Every sprite follows this rule, and the slicer enforces it, so new art drops in on-language.

![Friend/foe legend](guide_img/friend_foe.png)

| Colour | Means | Examples |
| --- | --- | --- |
| Lime / teal | Yours: collect it, protect it, fly it | Your hull and modules, your shots (white + lime), escorts, every pickup, relays, energy cores, cargo pods |
| Plum / magenta | Hostile: dodge it or kill it | Every enemy's lights and engines, **all enemy fire**, armed mines, turret barrels, boss cores |
| Grey | Solid | Rocks and unarmed mines block shots and hurt on contact |

Two extra signals on top of the colours:
- **Pickups wear a pulsing lime halo.** If it has a ring, fly into it.
- **Enemy fire is drawn above everything else**, so it's never hidden under explosions or your own shots.

![Hostile fire in the Plum Reach](guide_img/hostile_fire.png)

How it's enforced: `tools/atlas/slice_sheets.py` has a `PAL` table. Enemy art gets `pal="hostile"` (lime/green lights turn magenta, the teal hull stays), enemy shots get `pal="fire"` (every colour goes magenta), and pickups and your hulls get `pal="friendly"` (purple turns teal). Tag any new sprite with the right one.

## 2. Your ship is the HUD

The score is the only number on screen. Everything else shows on the hull.

| Close-up | What you're seeing |
| --- | --- |
| ![Modules](guide_img/ship_modules.png) | **Mounted modules.** Guns and pods sit on the wing, nose and core sockets. A lime glow under a module means tier II; a bigger glow means tier III. |
| ![Shield](guide_img/ship_shield.png) | **Shield bubble.** The hex sphere's opacity is the charge (AEGIS pods only). It flickers while recharging. |
| ![Damaged](guide_img/ship_damaged.png) | **Hull damage.** Smoke trails below 60% hull; sparks and a red flicker below 30%. |

- **Overdrive:** the core glow grows as the meter fills and the thruster plume lengthens. A **pulsing white core means it's ready**: press **A**. You get 6 s of double fire with a long plume.
- **Bombs:** small lime lights on the belly, up to 3. **C** clears all enemy fire and hits everything on screen.
- **Evolution:** XP crystals grow the hull through 3 stages (2, then 3, then 4 sockets; more hull). Evolving fires a shockwave that clears the air.

## 3. Pickups and modules

| Pickup | Does |
| --- | --- |
| WPN-A card: **PULSE** | Fast bolts. Each tier adds a bolt. |
| WPN-B card: **RAIL** | Piercing lance through a whole line of enemies. |
| WPN-C card: **SCATTER** | Fan of plasma, 3/5/7 wide. |
| H-MOD card: **HUNTER** | Homing missiles. |
| S-MOD card (gold): **AEGIS** | Shield charges (the bubble). |
| Magnet: **TRACTOR** | Bigger pickup magnet and longer tow beam. |
| Crystals | XP (evolution) and overdrive charge. |
| Green cell | +2 hull. |
| Bomb | +1 bomb (max 3). |
| Coin / scrap | Score. |

**Mount rule:**
- The same module again raises its tier (up to III).
- A new module with every socket full ejects your **oldest** module. It blinks for 5 s and you can catch it again.
- Wing sockets toe out slightly, so where a gun sits changes its spread.

A short toast names what you just got.

![Module toast](guide_img/module_toast.png)

## 4. Quests

Each quest is a small spatial puzzle in the playfield. Progress shows as rings, conduits, sirens and rising chimes. **Failing never ends the run**: it changes what the next sectors throw at you. The first two times each quest appears, a toast says what to do.

| Quest | What to do | How to read it | Win → | Lose → |
| --- | --- | --- | --- | --- |
| **Relay chain** | Shoot the relays in conduit order | The cued relay pulses cyan; an amber ring is the time window; a wrong hit flashes red and resets | Cache opens, vault next sector | Alarm: more Plum hostility |
| **Gate run** | Fly between the bracket pairs | The next gate shows a lime dashed line; brackets are solid | XP shower, more gate runs | Nothing |
| **Freighter defense** | Kill raiders until the siren ring fills | Freighter sprite: damaged, then on fire; ring = time held | Escort wingmen join later | Bounty hunters later |
| **Salvage escort** | Cover the drone while it welds 3 points | Amber ring = current weld; lime seams = done | 2 modules, better loot | More Hive spawns |
| **Dead warp gate** | Tow 3 energy cores into the receptacles | Conduits light per core; the gate ignites | Optional warp shortcut: fly in | Gate collapses, mines |
| **Volatile tow** | Tow the pod to the hauler, slowly | An orange glow means it's overheating; fast towing hurts it | Credits + module | Pod explodes |
| **Fork** | Fly into a vortex | Glow colour = biome: cyan Drift, plum Plum Reach, lime Hive | Picks the next sector | (auto-picks your side) |

![Relay chain](guide_img/relay.png)
![Gate run](guide_img/gates.png)
![Freighter defense](guide_img/defend.png)
![Salvage escort](guide_img/salvage.png)
![Dead warp gate](guide_img/jumpstart.png)
![Volatile tow](guide_img/tow.png)
![Fork](guide_img/fork.png)
![Warp](guide_img/warp.png)

Towing basics: fly close to a core or pod and the tractor beam grabs it. Cargo is heavy: cores slow you, pods slow you a lot. Any hit snaps the tether.

## 5. Bosses

Both bosses hide a magenta core behind a hex shield. Tear off the clamps to expose it ("CORE EXPOSED"). **Every clamp drops loot**: a repair if you're hurt, a bomb if you're out, otherwise big XP. The first clamp also drops a module. The fight is built to snowball in your favour.

**Rhythm:** about 4.5 s of fire, then a 1.8 s breather while the guns cycle. Push during the breathers.

| Boss | Clamps | Core opens at | Variant |
| --- | --- | --- | --- |
| Mantis Leviathan | 6 gun-arms | 3 arms left | High Bio Mutation: arms regrow once |
| Plum Citadel | 4 turret pods | 1 pod left | High Plum Hostility: launches interceptors |

![Plum Citadel](guide_img/citadel.png)
![Mantis Leviathan](guide_img/leviathan.png)

## 6. Lifelines and the power curve

The goal is to feel steadily overpowered, with an ebb and flow. You start to slip just as new power arrives, then you're overpowered again. The run should produce comebacks, not attrition. None of these mechanics announce themselves as safety nets:

- **CORE OVERLOAD:** once per sector, a hit that would kill you sets hull to 1 instead. It also gives 2.6 s of invulnerability, a free shockwave and full overdrive. Recharges at the next sector.
- **Supply courier:** when hull drops to about a third, a friendly ship streaks across and drops a repair cell over you (and a bomb if you have none). 32 s cooldown.
- **No power droughts:** if no module has dropped for 38 s, the next decent kill drops one. Drops favour stacking what you already fly.
- **Not bullet hell:** enemy fire on screen is capped (16 + 2 per sector, max 34). Enemy aggression ramps gently with depth.
- **Bosses scale gently** with your firepower (+30% HP per power point), so you still out-scale them.

![Core overload](guide_img/core_overload.png)

## 7. Toasts and tuning knobs

**Toasts** are a small pill under the top edge, coloured by meaning (lime good, magenta danger, cyan route). Quest instructions show only the first 2 times per power-on (`firstTimes(key, n)` in `game.cpp`). Always shown: module names, boss names, quest outcomes and biome changes.

**Controls:** drag to fly (the ship sits above your finger). Firing is automatic. **A** overdrive · **C** bomb · **B** pause.

| Knob | File | Now |
| --- | --- | --- |
| XP to evolve | `game.cpp` `XP_STAGE` | 26, 85 |
| Hull per stage | `game.cpp` `HULL_BY_STAGE` | 8, 11, 14 |
| Shield regen | `game.cpp` `stepShip`: `need = 9 - 1.5×tier` | 7.5 / 6 / 4.5 s per charge |
| Enemy fire cap | `game.cpp` `enemyShootAt`: `cap` | 16 + 2/sector, max 34 |
| Enemy aggression | `game.cpp` `enemyAI`: `aggr` | +6%/sector to 10 |
| Courier | `game.cpp` `lifelines` | ≤34% hull, 32 s cooldown |
| Module drought | `game.cpp` `dropLoot` | 38 s |
| Boss HP scaling | `quest.cpp` `bossStart`: `scale` | 1 + 0.3 × power |
| Boss rhythm | `quest.cpp` `bossStep`: `fmodf(b.t, 6.3f) > 4.5f` | 4.5 s fire / 1.8 s breather |
| Core opens | `quest.cpp` `bossPartDestroyed`: `need` | Leviathan 3 / Citadel 1 |
| Tow heat | `quest.cpp` `Q_TOW`: `spd > 38` | Safe tow speed 38 px/s |
| Sector plan weights | `world.cpp` `planSector` | Per biome + world tags |
| SFX | `audio.cpp` VoidGunner `chipv(...)` block | Pulse / triangle / noise sweeps |

**Hearing the SFX:** `g++ -std=gnu++11 -O2 -I tools/host/stubs tools/host/sfxtest.cpp src/engine/audio.cpp -o /tmp/sfxtest && /tmp/sfxtest` writes every sound to `tools/out/sfx/*.wav` and stress-tests the synth.
