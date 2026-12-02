# Vehicle decks (development branch)

Open the vehicle editor and use **Select deck up** (equal sign) or **Select deck down** (minus sign). Install a frame directly over or under an existing frame, then install other parts on that deck. For passage between two decks, install a deck ladder on both frames at the same horizontal position. A boarded passenger uses the usual ascend and descend commands on the ladder.

Vehicle saves record a permanent deck in `mount_dz` and the displacement caused by terrain in `z_offset`. Omitting either field means zero. The current and projected part positions used by movement include both offsets.

The branch is under development. The editor, ramp support, collision, passenger, and save paths need runtime validation. Racks, fake parts, zones, and additional vehicle interactions still have horizontal-only callers.
