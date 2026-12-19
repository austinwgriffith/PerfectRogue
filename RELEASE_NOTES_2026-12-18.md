# Perfect Rogue: rebased on Perfect Dark CE v3.0

This build moves Perfect Rogue onto **Perfect Dark CE v3.0** (the Vulkan renderer, the new mod loader, the saves folder, 64 profiles, rebindable controls and the rest of upstream's changes) with every Perfect Rogue feature carried over.

## What is different when you start it

- **Vulkan is the default renderer** (OpenGL is the fallback). Guard uniforms, the yellow psychosis blade and screenshots work on both. Pipelines nobody has built yet are now built on another thread, which removes the first-use stalls.
- **Decals are unlimited** (the top Decal Limit step has no cap) and none is ever removed to make room. Anisotropic filtering stays at CE's default (16x).
- **Saves move into a `saves/` folder** the first time CE v3 runs. Old caches are rebuilt on first start.
- **Grenade keys** are now `CK_0400` / `CK_0800` (CE took G and B's old slots for Walk and the Radial Menu). Check Controls if your quick-select grenade binds look wrong.
- If the screen ever shows black textures on a very large level, that was the Vulkan texture table running out; it now holds 20,480.

## New in the Gauntlet

- **Objective bodyguards:** every objective spawns with 2 or 3 armed guards 5 to 9 m from her. They stay near her and defend until she is dead.
- **Achievements:** *Gauntlet Enjoyer* (complete mission 18; unlocks starting at mission 15) and *Gauntlet Master* (complete mission 25; unlocks starting at mission 20). The Starting Mission list shows only what you have unlocked.
- **Grenadiers modifier is 10%**, and the Enemy Intel briefing lists every modifier each mission.
- **New modifier: Objective akimbo.** Every kill target dual wields (except the Farsight).
- **New special event: Sudden cloning.** Every NPC and the player gets a same-team twin with the same guns. Your twin wears your own head and body, and cloned civilians behave as civilians.
- Objectives may fall off ledges now; only the path-to-the-player check moves them. Datadyne Investigation and GE Facility no longer plan a turn-around leg.
- Attackers: up to 5 hunters and 6 punishment guards attack at once.
- The "club" outfits are gone.

## Combat

- **Explosions throw bodies about 3x as fast** (and much further).
- **Melee between NPCs finally lands.** Fists reach 220 units and the facing allowance is wider, so NPCs no longer stand side by side swinging and missing. Co-op partners one-shot the NPCs they hit; regular NPC melee damage is unchanged.
- **Grenades:** live grenades blink red in their last 2 seconds; guards run from any live grenade within 3.6 m of landing (never from their own); the grenade call is only said when the throw really starts; a throw cut short drops the live grenade at his feet; akimbo guards can throw grenades; the fuse timer no longer truncates (grenades used to explode at once).
- Winner (black male guard face) keeps a male voice.
- **Blood:** sentry shots now make NPCs bleed, and a hit by an NPC always throws at least one splat.
- **Pocket Sentry:** damage halved again, and 25% more rounds (every 5th shot is free).

## Known gaps

None of the changes in this build have been through a full play-test. Please report anything odd with your `pd.log` (it is written by default).
