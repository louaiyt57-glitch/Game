# Changelog

Newest first. The commit hash is a safe rollback point (`git checkout <hash>`).

- Orb bosses: the five boss models you sent (blue AEGIS, green THORN, orange FORGE, red TYRANT, purple ORACLE) replace the old procedural bosses on stages 5, 10, 15, 20, 25, then return as MK2, MK3 ... with a tougher hull. Each model is split into moving "bones" (spinning rings, swinging arms and pods, a glowing heart) so it flies freely, spins, opens and charges; destroyed bosses fly apart. Every boss has 6 own abilities plus a shared LASER (wind-up telegraph, then 1 / 2 / 3 sweeping beams in the boss colour) and its own personality and 3 movement styles: AEGIS calm guardian, THORN darting trickster, FORGE brute that rams, TYRANT far sniper that blinks, ORACLE mystic that phases and drags you into black holes. Higher stages unlock more abilities at the start (up to all 6), faster fire, faster flight, a wider roaming range and more movement styles; each phase change unlocks another ability. Hit zones: weak point x1.8, heart x1, wing pods x0.55, outer armour x0.3. HUD shows ABILITIES n/6 and the current ability name. Models are converted by `tools/make_orbs.py` into `orbdata.inc`; desktop checks in `tools/shot_boss.cpp` (shots / abil / move / fire / kill).
- Staged campaign: stages 1, 2, 3 ... each harder than the last (enemy hull, fire rate, speed, damage, wave size grow per stage); every 5th stage ends with a very strong boss (about 1.9x the old hull, faster fire) that cycles through the five orb bosses and then returns as MK2; beating a boss saves a checkpoint and the menu START selector lets you begin at any unlocked stage (6, 11, 16 ...); stage 5k is always a strike mission. Desktop check: `tools/shot_stage.cpp`.
- Metallic aircraft: silver, gunmetal, olive steel, black chrome and brass airframes, enemy jets in steel with muted accents, workshop paints in metallic tones, realistic exhaust colours, stronger metal sheen in the shader.
- Sound and AI: richer engine, deep explosion thump, ping/win/fail tones, chiptune music (Settings: MUSIC), soft clipping; jets flank from opposite sides and break away from your missile; night maps get natural ground colours and thinner fog; warmer explosions with lingering smoke.
- Missions and menus: only Campaign and Free flight remain; difficulty Easy/Normal/Hard; campaign sectors rotate strike / defend the base / escort the transport / ring run, each ending with a boss; clearer main menu and settings (Game / Graphics columns).
- `0c0107a` Radar zoom (tap) and rim arrows for far objectives; far mountains out to ~8 km.
- `a73277d` Removed the tall light pillars above targets and tanks.
- `1446e4a` AAA pass: new trees and rocks, sun shadow map (Settings: SHADOWS), depth-aware water, radar minimap (Settings: RADAR).
- `2c5bca9` Terrain world: cities replaced by open land (hills, mountains, lakes, slopes).
- `a1b9f2d` Graphics pass: edge anti-aliasing, higher default resolution, ground detail, metal reflections.
- `70ea9f2` Aim assist: wider sticky lock, nose drift toward the lead point, soft homing, more forgiving hit radii.
- `76c8e67` Bosses at the end of every campaign sector.
- `3e21af0` Enemies: hostile jets, kamikaze drones, shooting tanks, homing missiles.
- `21bc256` Fighter-jet flight model (roll, loop, inverted flight).
- `5e1fc8d` Aircraft workshop with 292 parts; five distinct airframes.
- `eabb4b6` Native C++ port of the original HTML game.
