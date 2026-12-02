# Vehicle z-level groundwork

This branch starts work on vehicles with stacked decks. It does not yet support
building, moving, or saving stacked decks.

## Existing behavior to preserve

A vehicle part's `mount` is a two-dimensional coordinate. `mount_z` stores a
permanent deck offset, defaulting to zero in existing saves. It is not yet used
for positioning or mounting. The part's `precalc` z value
is a transient displacement used when a vehicle spans a ramp, and is saved as
`z_offset`. This is not a permanent deck coordinate. The regression test in
`tests/vehicle_z_level_test.cpp` checks that old zero-offset saves and positive
and negative ramp offsets round-trip.

## Implementation direction

1. Use the new permanent vehicle-relative z coordinate, which defaults to zero for
   existing saves and prototypes, separate from the ramp displacement.
2. Convert mount-indexed lookups, installation, connectivity and structural
   splitting to use three-dimensional keys. Parts with the same x and y on
   different decks must remain distinct.
3. Update position calculation, rotation and ramp transitions to combine deck
   position with terrain displacement without flattening either. Preserve
   existing behavior for single-level vehicles.
4. Extend map vehicle caches, collisions, passengers, boarding, visibility,
   interaction and save/load to handle all occupied z-levels. Audit vehicle
   racks, towing, zones, fakes, damage, lighting and vehicle prototypes.
5. Add construction and vertical passage between decks only after structural
   and movement behavior is correct. Add gameplay tests for persistence,
   rotation, ramps, collisions and riders across multiple decks.

Each step requires compatibility and regression tests; storing another z value
alone is not sufficient to make stacked vehicles safe or usable.
