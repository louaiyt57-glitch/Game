# Changelog

Newest first. The commit hash is a safe rollback point (`git checkout <hash>`).

- Staged campaign: stages 1, 2, 3 ... each harder than the last (enemy hull, fire rate, speed, damage, wave size grow per stage); every 5th stage ends with a very strong boss (about 1.9x the old hull, faster fire) that cycles Hornet to Overlord and then returns as MK2; beating a boss saves a checkpoint and the menu START selector lets you begin at any unlocked stage (6, 11, 16 ...); stage 5k is always a strike mission. Desktop check: `tools/shot_stage.cpp`.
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
