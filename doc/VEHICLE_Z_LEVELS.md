# Building a multi-deck vehicle

1. Start a vehicle with a frame as usual. Open its vehicle editor and place the cursor over the frame.
2. Press `=` for **Select deck up** or `-` for **Select deck down**. The editor title shows the selected deck relative to the vehicle origin. Install a frame at the cursor. A new frame needs a supporting frame directly above, below, or beside it. The destination must be clear.
3. Extend the new deck sideways with more frames. Install aisles for walking, seats for passengers, or cargo parts for storage. Different decks can use the same horizontal square.
4. Install a **deck ladder** on each of two vertically adjacent frames in one column. Each ladder uses an aluminum stepladder and the installation tools and materials shown in the editor. Stand on a ladder and use the normal ascend or descend action. The destination ladder must be intact and clear. Release the vehicle controls before climbing.

## Movement and saves

All decks share the vehicle’s movement and heading. A part’s permanent deck is stored in `mount_dz`. Terrain can temporarily raise or lower the part’s column on a ramp. That displacement is stored in `z_offset`. Both values default to zero when absent, including when loading a vehicle saved before deck support.

## Current limits

- Ladders connect adjacent decks in the same column. A three-deck route needs a ladder on all three levels. NPC route planning across deck ladders is outside this implementation.
- Vehicle labels, vehicle loot zones, and some external cable endpoints still identify mounts by horizontal coordinates. Use deck zero for these features when mounts overlap vertically.
- Bike racks use their existing side-by-side loading rule. Every tile of the carried vehicle must fit beside a rack on the same level.
- This branch adds player-built decks. Zeppelin lift and propulsion are future work.

## Regression tests

`tests/vehicle_z_level_test.cpp` exercises stacked frames, construction with materials, walking between upper-deck tiles, ladder passage, save/load, rotation, impact clearance on level ground and ramps, structural separation, stacked cargo, and upper-deck racks. `tests/vehicle_ramp_test.cpp` drives a powered vehicle both uphill and downhill with an upper-deck passenger. Run `cata_test "[vehicle],[active_item]" --rng-seed 12345` from the repository root to include the single-level vehicle, ramp, racking, and active cargo regressions.

On Windows with MSVC, both Release CMake targets (`cataclysm` and `cata_test`, curses configuration) built successfully. The command above passed 143 cases and 436,738 assertions. The test executable loaded the core game and testing data. A separate `cataclysm --check-mods dda` invocation stalled during curses startup after reporting duplicate option groups.
