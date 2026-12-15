# Changelog: 2026-12-14, evening (Perfect Rogue)

Everything made after `changelog-2026-12-14.md` (which has the earlier work: Achievements menu, retreat/flank/grenade lines, the weapon changes, the earlier bug fixes). All of it built with the job runner and copied to the dev root and PerfectRouge-Beta. None of it has been play-tested. Each item has its own note in `claude/` and a source backup named `_backup-before-<name>-20261214`.

## Voice and sound fixes

- **Female head, male pain cry (cause found from pd.log):** a female body wearing head 10 (the stock shock-trooper head) hit a branch in the pain function that always plays male cries. That branch now needs the voice rule to say male. (ddshock-head-female-body-pain-fix.md)
- **Female body with a Maian head:** the Maian pain cries and the Maian speech bank are no longer used on a female body, which fixes the blue-haired pigtail girl's Maian voice if that is the cause. Real Maians keep theirs. Which head she wears was not confirmed. (female-body-no-maian-voice.md)
- **Ragdoll scream** (thrown or falling guards) now follows the female-head rule too, instead of the body only. (female-head-scream-follows-head.md)
- **Diagnostic:** every pain cry from a human NPC in Perfect Random writes a `pain:` line to pd.log with body, head, gender flags, voice setting and sound id. (pain-voice-diagnostic-log.md)
- **pd.log is written by default** (turn off with `--no-log`). (pd-log-on-by-default.md)

## Guard behaviour

- **Flanking** only happens while a living, spawned friendly NPC (not the player) is within 5 m; checked every half second. (flank-needs-friend-within-5m-kill-taunts.md)
- **Kill taunts:** when an NPC kills an enemy NPC it has a 50% chance to say one of the stock post-kill lines (the "grab a body bag" kind). Knock-outs and player kills do not trigger it.

## Achievements

- **Perfect Aim is now "Green star agent"**, with a green star icon (same rule and saved setting).
- **Act your age** description: "So many animations for such a small target".
- **New: Perfect Gauntlet**: "Play a gauntlet game that sees every map. (Make sure all default maps are active)". Earned the moment a run starts the last fun map it has not seen. Not possible if "Hide unfun maps" is off or any fun map is switched off (checked at the run's start and every mission). Globe icon. (achievements-green-star-perfect-gauntlet.md)
- **Starting Mission 9 earns achievements** (the debug starts still do not). It still gives no high score. (starting-mission-9-earns-achievements.md)
