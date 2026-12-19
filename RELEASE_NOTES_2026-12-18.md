# Perfect Rogue: changes since build 18

## Performance
- **Decals:** only decals that are still changing (growing, fading) are ticked now, and one comes off its room's list in O(1), so a level holding hundreds of thousands of decals no longer walks every slot each frame. Decals on props are tracked the same way.
- **Decal draw limit:** at most 10,000 decals are drawn in a view each frame. The frame's display-list and vertex memory is sized for that (it fixes the "Unknown GBI opcode" crash with a million decals), and decals stop before they starve the characters, effects and HUD drawn after them.
- **Decal cutting** to the level is bounded by time (a few ms a tick) instead of 256 a tick, so a crowd of new decals no longer leaves thousands in view uncut and undrawn.
- **No 30-character cap:** every character in the pool is updated and drawn (the old cap made big crowds flicker out at random).
- Ragdoll bookkeeping: bodies are counted as moving / asleep / stiff for the perf log; the perf log has a decal line (drawn, left out, build time).

## Gore
- Sentry shots make NPCs bleed, and a hit by an NPC always throws at least one blood splat.
- **Blood pools under explosion kills** (a blast leaves a torso wound to pool under), and solid bodies keep pooling after they settle.
- Flying decapitated heads and every severed part, and the body of a wounded flying ragdoll, now cast blood rays onto walls and floor.
- **Explosions throw bodies 2.1x** as fast as the original (build 18 had 3x; cut by 30%).

## Pocket Sentry
- Damage halved again, and 25% more rounds (every 5th shot is free).

## Testing tools
- **Stress Test** entry in the Perfect Rogue menu: pick a level and a decal limit, then play with the decal and ragdoll counters on screen. Command line: `--selftest-decals [COUNT]`, `--decals-play`, `--decals-stage`, `--decals-limit`.

## Alternate guards
- Alternate female guard hems and uniform slots adjusted.

Everything else is as in build 18: https://github.com/austinwgriffith/PerfectRogue/releases/tag/build-18
