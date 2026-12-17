# Perfect Rogue Map Studio

Double-click Map Studio.cmd in the game folder. Leave its console open while editing. The editor runs locally at http://127.0.0.1:43883. Press Enter in the console when finished.

## Elevation and clearance

Choose a room and enter **Floor Y** and **Clearance** in metres, to two decimal places. Negative elevations are supported. Clearance is measured above the highest landing. Ramps, stairs, lift shafts and glass decks also have an absolute **Upper Y**. Keep at least 2 m of headroom. The three plan layers control selection and connectivity. Use **Align level to selected Y** to set every landing on the displayed layer, including the corresponding ends of ramps and lifts. Do this once on each layer you want to change. Touching openings need matching landing heights. A wall can separate different elevations.

## Native maps

1. Open **Native maps**. Select an installed map and **Load installed**, choose a Studio ZIP, or add matching bg_NAME.seg, bg_NAME_tilesZ, bg_NAME_padsZ and Ump_setupNAMEZ. The picker accepts selections in multiple folders. Only preview trusted maps.
2. **Open Studio source** restores the room project for new Studio exports. **Export current draft ZIP** includes the four game files, the project and mission data. The BG also carries compressed source tied to the four game files. Direct native edits invalidate that source. Keep the original ZIP if you want both versions.
3. For older Perfect Rogue layouts, use the native record selector or **Convert to rooms**. Conversion rebuilds an approximation on the Studio grid. Check geometry, lights, props, materials and gameplay before publishing. Conversion is limited to 48 rooms and three layers. Native editing keeps the existing record counts and can handle larger maps.
4. Choose a room and record type. Drag points in plan, front or side view or enter centimetres. Linked points update matching mesh, collision, light and portal vertices. Use **Move plane across map** to shift a horizontal plane. Check room bounds, pads, door boxes and triggers after structural edits. Setup words are advanced fields. Changing a model or flags can invalidate a map.
5. Use **Engine Walk** or **Engine Play** to test. **Export edited ZIP** saves native edits separately. Back to editor keeps the current native session in memory until the page closes or another map loads. Native edits are separate from Save draft.

The native reader supports the Perfect Rogue layout writer's uncompressed BG, integer collision tiles, RZIP pads and generated setup types. It does not extract ROM stages or interpret arbitrary scripts. ZIP import accepts stored entries from Studio. Extract other ZIPs first.

## Publishing a map

Open **Load three-story workshop** for a working example or **Load Relay** to edit Relay. Both open in memory. Choose **Jump to tool → Studio maps**, enter a unique name and choose an available slot. Close the game and click **Publish to game menu**. Start **PerfectRogue-Studio.exe** in the main game folder. The Studio edition uses all 96 custom IDs for your own maps. The standard game and its pre-existing map files remain available. Use separate map selections in runs, since the same numeric custom stage ID can refer to different maps in the two editions.

Each slot stores a full editable project and its native files. Use **Open map** to edit a published version. Replacing or archiving a slot keeps its previous files in mods/mod_ravine2/files/studio-history. **Open archived version** loads the chosen project without publishing it. The legacy Grid 5 export is only for the standard game and omits Studio-specific mission and environment metadata.

## Test a map in Perfect Rogue

Both buttons build the current layout, including unsaved edits, and open an interactive game window. They work from either the floor plan or Walk 3D. The game chooses the player start from map data. Close the game window before launching the same mode again.

- Engine Walk opens the map with its interactive objects and no NPCs or mission objectives.
- Engine Play starts a regular Perfect Rogue arena mission on the draft, including randomized guards and objectives.

Each mode uses its own local directory and saves under preview. Your controls and settings are copied from pd.ini at launch, with a 1280 by 720 window selected for testing. Grid 5 is used only in the private test copies. Install Grid 5 remains a separate action.

Play uses PerfectRogue-Studio.exe. Walk uses the private Studio build. From Walk 3D choose Engine Walk here to test from the current position. Fly back into Walk 3D first if you are outside the map. Restart previews on save closes and relaunches editor-started test sessions and resets their progress.

## Geometry workshop

Choose **Load three-story workshop** in Layout for a ten-room example. It opens in memory. Undo returns to the previous layout. Enter **Engine Walk** to try the bridge. Facing the bridge from the start, take the incline on the left to get on top. The east foyer connects to the stairs.

1. Select an ordinary room or an open sky area on the floor plan and press **Geometry**. Room edges still snap to metres. Solids can snap to 5, 10, 25, 50 or 100 cm. Zoom in with the wheel for precision.
2. Set Base and Top relative to the room floor. For a bridge in a 7 m room, use Base 2.65 and Top 3.00. Use Top 0 for ceiling height. A directional top starts at Base along the low edge and reaches Top along the high edge.
3. Choose **Box** or **Ellipse** and click two opposite corners. For **Polygon**, click 3 to 32 corners, then click the first point or Finish. Avoid crossing edges or redundant straight vertices. Ellipses have 16 editable corners.
4. In **Edit**, drag the body or a corner. Shift-click just off an edge to bend it with a new corner. Shift-click a corner to remove it. Use the solid list to reach overlapping shapes. To change an existing profile, press **Apply heights & slope**. Duplicate, rotate, delete, undo and redo work on the plan.
5. In **Fly 3D**, move with WASD and Q/E for down/up. Drag empty space to look, drag a solid vertically to adjust its top, or click it to return to its plan handles. Escape goes back to the plan. **Walk 3D** follows walkable surfaces and checks headroom. Verify actual movement with **Engine Walk**.
6. For stairs between storeys, select a ramp room and set **Flight** to Stairs. The steps use the native stair renderer over smooth ramp collision. Smooth ramp forces an incline. Automatic retains the engine's original style selection.

Room boundaries, inter-room visibility and three storeys still use the existing room graph. Solids are additive and stay in one room. They cannot cut holes in a room boundary. Place an opening with the room tools first. Walkable elevated surfaces get navigation samples. The game determines the final connections. Leave clear floor paths and test a populated run. The editor does not check every overlapping face, player clearance or blocked passage.

For JSON editing, each room can hold a solids array. Each solid uses room-local points in metres at centimetre precision, base and cm (top) in centimetres, and slope 0 flat, 1 east, 2 west, 3 south or 4 north. Omitted values default to 0. A ramp's flight is 0 automatic, 1 smooth or 2 stairs. Run node engine.test.js --workshop to smoke-test both engine modes with this example.

## Surfaces, lights and mission markers

- Use Surface painter to search 160 local materials. Apply to individual room walls, floor, ceiling or a solid's top, sides or underside. Adjust repeat size in centimetres, rotation and offsets. In Fly 3D turn on painting to click a face or Shift-click to sample a painted finish. The editor approximates shading. Verify with Engine Walk.
- Set fixture color, power and radius before placing lights. Radius zero uses the room defaults. Use Apply to all lights for existing fixtures. The room tint multiplies these colors. Sky & fog offers six environment presets.
- A box can have one climbable ladder. Choose a whole-metre face and leave at least 1.9 m of space above the box and a clear approach. Test climbing in Engine Walk. The browser has no climbing physics.
- Ctrl-click rooms to group, move and copy them. Copy rooms works across project loads. Named prefabs persist in the current browser's local storage. Keep JSON backups when switching machines.
- Use placed mission markers enables authored spawn rules for guards, objective locations, reinforcement positions and starts. Supply enough guard and objective positions for the intended run. A configured pool can reduce guard counts. For a sliding door, choose Locked for a permanent barrier or Switch 1–4 for a linked door. Place a Door switch with rotation 0°, 90°, 180° or 270° to match groups 1–4. Walking into the switch zone releases its linked doors. Shield and ammo zones are single-use proximity triggers in Engine Play. They have plan markers and HUD feedback but no pickup model. Test locked paths for softlocks.
- Checkpoints are visited in room order and then marker order within each room. An extraction marker activates after the regular objectives and checkpoints. Use only reachable markers and test in Engine Play. The rules apply to regular missions, not Endless or Gauntlet.
- Inspection shows portal connections, collision outlines, navigation markers and estimated geometry density. Density is a complexity estimate. Check exported walls & openings samples collision at ordinary walls and looks for obstructions at doorways. Capture engine views takes two pictures per ordinary room, reports the engine navigation group count, and flags blank or misplaced views in orange. Inspect these views for rendering defects.
- Native maps > Recover tiles only estimates room shells from one collision file.

## Collaboration

Save draft, select a room, type a change and click Prepare request. Tell Codex in this PerfectRogue workspace "Apply my Map Studio request". Alternatively ask for a change directly in chat. This workflow uses the current conversation. The separate Preview AI edit button can submit the map and request to the OpenAI Responses API, after confirmation, using the server's OPENAI_API_KEY and optional STUDIO_MODEL. API charges can apply. The proposed project must pass a native build before it opens as an unsaved edit. Undo discards it. No API key is required for the normal editor or chat workflow.

For Claude or Codex, read source/tools/mapstudio/draft.json and request.json if relevant. Check that the request snapshot still matches the saved draft. Apply changes to the latest draft, preserving manual edits. Keep a copy in history before replacing it. Validate with ./node.exe server.js --check from this folder. Leave installation to the user unless requested. The editor polls for changes and protects unsaved local edits. Download a conflicted draft before reloading.

### Claude workflow

Claude edits draft.json and request.json straight from the PerfectRogue folder, validates with layout.js (the same rules the editor uses, so no Windows tools are needed) and keeps a copy in history first. Two job-runner requests let Claude run the Windows-only steps: `studiocheck` runs node.exe server.js --check on the saved draft (full native build) and `studiorebuild` relinks PerfectRogue-Studio.exe from the current game build (close the Studio game first). The runner is started with Start Claude Job Runner.cmd.

## Building a two-storey map

Load two-storey arena opens an example without saving it over the current draft. Undo returns to the previous design. It includes two loops around a glass crossing, a west ramp, an east lift, a glazed observation area and an outdoor terrace. Use the level button to switch plans. The faint outlines show the other floor.

- Drag a room or its lower right handle. One grid square is one metre. Touching edges of at least two metres get centered openings. Select the adjacent room pair in the inspector to change a passage to a sliding door or wall and adjust its width or offset.
- Stack copy makes a second room on the opposite level. Use Lift beside stacked rooms to find a clear exterior wall. Manual lift shafts are 4 by 4 metres and need a full-width landing on the same side at both levels. Up to four lifts are supported.
- For a ramp, leave at least eight metres between a ground landing and an upper landing. Add a room filling the gap and change Structure to the ramp direction going uphill. A ramp south enters from the north at ground level and exits south upstairs. Ramps, lifts and glass decks occupy both levels and need clear footprints.
- A glass deck is a two-storey space with a glass floor across the upper storey. Create a separate route between levels. For a window, leave a one-metre gap between two rooms and add a Window N/S or E/W strip across it. Both rooms must cover its full span. Provide another walking route.
- Select a model and rotation, then click a grid cell to place it. Click its center again to remove it. Both floors support furniture, cover and vehicles. A manually placed player spawn replaces automatic player starts. Guard pads work the same way for guards. With no manual spawns, the first room is the player start.
- Walk 3D starts in the selected room. Use WASD, drag to look around, press E inside a lift and Esc to return. WebGL is required. Colored boxes show prop bounds. Doors are translucent markers and can be walked through. The preview approximates materials and lighting and does not simulate glass destruction, AI or game physics.

## Project format

The JSON contains style (0 Grid, 1 Pipes, 2 Facility, 3 Chicago, 4 Meridian, 5 Labs, 6 Villa, 7 Bunker), width (1 to 6 metres) and rooms (1 to 48). Each room has name, x, z, w, d, h and pillars. Use unique names. Bounds run from 1 through 111. The minimum ordinary footprint is 3 by 3. Optional elevation, upper and clearance override legacy defaults. Legacy h of 4 includes 20 cm for the slab. Default layer elevations are 0, 4 and 8 m. Rooms may not intersect and open sky areas cannot have rooms above.

Optional level is 0, 1 or 2. Spanning features connect their base level to the next one. Kind numbers follow the kinds array in layout.js. Theme is a material variant from 0 through 5, or up to 8 for Meridian. Type is 0 office, 1 hall, 2 storage or 3 lab. Side is the lift entrance, 0 west, 1 east, 2 north or 3 south. Pillars are room-relative [column,row] cells. Props are [column,row,model,quarterTurns]. Native models run from 3 to 38. Markers -2 through -12 mean player, guard, objective, reinforcement, guaranteed guard, navigation, checkpoint, extraction, shield, ammunition and switch. Horizontal coordinates are whole metres. The object limit is 400.

The west or north room owns each edge override in its edges object. The key joins both room identifiers and the level with slashes. Identifiers default to names unless uid is set. Mode 0 is open, 1 is a door and 2 is a wall. Optional width and offset use metres. See arena.js for an example.


## Export

Build & verify creates four native files under preview. With the game closed, Install Grid 5 rebuilds and installs to mods/mod_ravine2/files. The menu entry remains Grid 5. Restore copies back the first installation backup in original. Keep that directory. Download separate JSON files for additional projects and use Open to switch. Saving replaces the shared draft and stores its previous contents under history.

Run compile.cmd to rebuild the native writer with MinGW. Node 20+ runs the local editor. Run node test.js for an isolated install and restore test and node controls.test.js for simulated editor input. Optional node test.js --browser requires Playwright and Edge.




## Rebuilding

Run compile.cmd, node build-studio.cjs --clean and node build-walk.cjs in order with the Windows build tree in place. Close the Studio game before rebuilding. Run node controls.test.js, node test.js, node studio.test.js and node engine.test.js --workshop --camera --restart. The tests use temporary directories or preview. The optional browser test needs Edge, WebGL and Playwright.

## Relay

Open Map Studio.cmd and choose Load Relay under Layout. This opens a fresh copy in memory. Save draft when you want to replace the shared draft. Alternatively use Open and choose Relay.json in source/tools/mapstudio. The starting room is South gate.

The east lift has green lighting. In Walk 3D approach the doors and press E to call the car if it is away. Walk inside, turn toward the opening and press E to travel. In Perfect Rogue use your bound Activate control at the doors and again from inside. Step clear of the threshold so the doors can shut. Amber incline runs from the northwest lower landing to the southwest upper landing. Blue incline runs from southwest downstairs to southeast upstairs. The central glass square is a shortcut with exposed approaches. Each floor has a continuous outside loop.
