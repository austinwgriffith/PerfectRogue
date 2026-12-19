# Perfect Rogue build 19: rebased on Perfect Dark CE v3.0

This build moves Perfect Rogue onto **Perfect Dark CE v3.0** with every Perfect Rogue feature carried over, and adds everything made since build 17.

## Perfect Dark CE v3.0 underneath

- **Vulkan renderer** (OpenGL is the fallback), octree culling, a shader/pipeline cache and an experimental render thread (on by default).
- **Mods folder loader**, ROM-hack (xdelta) mods, the All in One Mod, GoldenEye X weapons, XBLA voices, PAL/JPN languages.
- **Combat Simulator additions:** 32 simulants, lives, presets, kill feed, per-arena music.
- **Saves folder** (`saves/`, your eeprom.bin and mpsetups.bin move into it on first run), 64 profiles, real Controller Pak files.
- **Controls:** per-device key bindings (8 per action), Walk on Shift, a Radial Menu, left-handed mode. Our grenade quick-select and cycle keys moved to free slots; check Controls if they look wrong.
- **Sound Limiter** rework (Strong no longer cuts the music) and a **Decal Limit slider**.
- Old caches are rebuilt on the first start.

## Perfect Rogue on top of it

- **Vulkan is the default** and has everything the OpenGL path had: guard uniform shading, the yellow psychosis blade and screenshots. Pipelines nobody has built yet are built on another thread, which removes the first-use stalls. The texture table holds 20,480 (8,192 ran out on big levels and drew black).
- **Unlimited decals:** the top Decal Limit step has no cap, the pool grows on demand, and no decal is ever removed to make room (paintball decals are permanent too). 16x anisotropic filtering stays on.
- **Blood:** CE's Wound Blood pools ragdolls; our blood pools cover everything else (distant NPCs, bodies past the ragdoll limit). Sentry shots make NPCs bleed, and a hit by an NPC always throws at least one splat.
- Texture cache enlarged to 16,384 entries (fewer evictions when new heads load).
- The weapon menu's blue gadget slots show their names again (Friend Phone "Friend xN", Riot Button with charges, Maian Backup, Skedar Swarm, Tester and Scanner).
- pd.log now notes the swapchain format and slow Vulkan builds.

## Gauntlet

- **Objective bodyguards:** every objective spawns with 2 or 3 armed guards 5 to 9 m away. They stay near her and defend until she is dead.
- **New achievements:** *Gauntlet Enjoyer* (complete mission 18, unlocks starting at mission 15) and *Gauntlet Master* (complete mission 25, unlocks starting at mission 20). The Starting Mission list shows only what you have unlocked.
- **New modifier: Objective akimbo** (every kill target dual wields, except the Farsight).
- **New special event: Sudden cloning.** Every NPC and you get a same-team twin with the same guns. Your twin wears your head and body, has double Friend Phone health, and cloned civilians behave as civilians.
- **Grenadiers modifier is 10%** and the Enemy Intel briefing lists every modifier each mission.
- Objectives may fall off ledges now; only the path-to-you check moves them. Datadyne Investigation and GE Facility no longer plan a turn-around leg.
- Up to 5 hunters and 6 punishment guards attack at once.
- The "club" outfits are gone.
- **Pocket Sentry:** damage halved again, 25% more rounds (every 5th shot is free).

## Combat

- **Explosions throw bodies about 3x as fast** (and much further).
- **NPC melee lands.** Reach is 220 and the facing allowance is wider, so NPCs no longer swing and miss side by side. Co-op partners one-shot the NPCs they hit; normal NPC melee damage is unchanged. Swarm hunters close in, face the target and swing once.
- **Grenades:**
  - live grenades blink red in their last 2 seconds;
  - guards run from any live grenade within 3.6 m (never from their own);
  - the throw call is only said when the throw really starts;
  - a throw cut short drops the live grenade at his feet;
  - akimbo guards can throw grenades;
  - grenade fuse markers no longer truncate (grenades used to explode at once);
  - a debug option makes everyone throw grenades.
- The "Psychosis Knives" quick-select label no longer goes blank. Winner (black male guard face) keeps a male voice.

## Known gaps

Most of this build has not been through a full play-test. Please send your `pd.log` (written by default) with any report.
