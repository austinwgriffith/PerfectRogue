# Perfect Rogue: changes since build 26

## Crash fixed
- **Long Gauntlet runs no longer crash when the level's memory fills up.** This mostly hit people on the default settings, late in a run on a big map such as Carrington Villa.
  - The game now sets aside 128 MB for each level (was 16). An older pd.ini that says less is raised for you.
  - If a level still fills that, the game uses more of your PC's memory until the level ends, instead of crashing.
  - NPCs with the same head and body now share one copy of the head, so memory fills more slowly.
  - Textures no longer turn to garbage when level memory is full.

If you are staying on build 26 for now, setting `MemorySize=128` in pd.ini makes the crash much less likely.

## For people who make custom models
- An .obj file can carry its own reduced versions for distance: put their faces on `lf1` (near) and `lf2` (far) lines. Include both. Models without them work as before.

Voice packs and custom models are not included.

Everything else is as in build 26: https://github.com/austinwgriffith/PerfectRogue/releases/tag/build-26
