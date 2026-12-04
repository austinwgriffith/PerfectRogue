# Meridian Tower

An authored nighttime headquarters mission. The entrance leads to reception,
staff offices and Accounts, then a stairwell to executive offices, a planted
roof terrace, an antechamber and the director's office. Records provides the
single loop; the boardroom is the optional dead-end branch. Upper offices have
glazed views of non-playable city scenery.

The native assets are installed as `meridian` in `mods/mod_ravine2/files`.
The custom-stage table names it **Meridian Tower** (currently 0xe9).
`meridian.c` specifies every room, connection and furniture placement. It uses
the existing native serializers and navigation builder, without random layout
generation. Materials are `LG_AESTH_MERIDIAN` in `modlevelgenfile.c`.

From the project root, with MinGW GCC in PATH:

```powershell
gcc -O1 -Isource/src/include source/tools/levelgen/meridian.c source/src/game/modlevelgenfile.c -o source/build-win/meridian-author.exe
Push-Location mods/mod_ravine2/files
../../../source/build-win/meridian-author.exe
Pop-Location
cmake --build source/build-win -j16 --target pd
Copy-Item source/build-win/pd.x86_64.exe pd.x86_64.exe -Force
```

The builder validates the serialized native assets. Its optional `plan` argument
prints room coordinates. `meridian-plan.ps1 -Output <absolute PNG path>` draws
the playable floor plan; backdrop volumes are omitted.

Pad contract: 0 is the entrance, 1 the director target, 2–15 the fourteen guard
sites. The stage-specific mission handling in `modrandom.c` preserves the
entrance, sets one target in the director's office, and uses those guard sites
unless a user spawn configuration is selected. Other maps retain their existing
placement policies. `levelgenGetEnv` selects the fixed moonlit environment.

Validation: native asset checks; release build; runtime floor/spawn audit;
in-game confirmation of entrance pad 0, objective pad 1 in room 13, and no
guard placements rejected by collision. Full combat balance is not established.
