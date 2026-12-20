#!/usr/bin/env python3
"""Fail release builds whose source checkout contains local game content."""

import subprocess
import sys
from pathlib import PurePosixPath


LOCAL_DIRS = {
    "mods", "modsaves", "custommodels", "perfect-random-heads",
    "perfect-random-male-heads", "texture-packs", "cache", "test-results",
}


# Files upstream (Perfect Dark CE) tracks inside port/mods. They are source, not
# local content, and the release packaging never copies them (voice packs, such as
# mods/xbla_voices, are the player's own: they stay on the local computer) (the publish job
# still fails on any mod other than HD Text).
UPSTREAM_MOD_FILES = {
    "port/mods/modding.txt",
    "port/mods/readme.txt",
    "port/mods/pd_clocktown/mod.ini",
}


def is_local_file(filename):
    path = PurePosixPath(filename.casefold())
    if str(path) in UPSTREAM_MOD_FILES:
        return False
    return (
        any(part in LOCAL_DIRS for part in path.parts[:-1])
        or (len(path.parts) > 1 and path.parts[0].startswith(("build-", "build_")))
        or path.name in {"heads.txt", "models.txt", "pd.ini", "eeprom.bin", "mpsetups.bin"}
        or path.suffix in {".obj", ".mtl", ".z64", ".v64", ".n64"}
    )


def main():
    tracked = subprocess.check_output(["git", "ls-files", "-z"]).decode(
        "utf-8", errors="surrogateescape"
    )
    rejected = [name for name in tracked.split("\0") if name and is_local_file(name)]
    if rejected:
        print("Release requires a source-only checkout. Local content includes:", file=sys.stderr)
        for name in rejected[:20]:
            print(f"  {name}", file=sys.stderr)
        print(f"{len(rejected)} excluded paths found in the checkout.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
