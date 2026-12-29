# Testing the auto travel without a screen

`sim.cpp` includes the real `AutoHunt.cpp` and `Caminho.cpp`, loads the real maps, and moves one character as `smCHAR::MoveAngle2` does (a copy of it, of the portals and of the loading of neighbours: change them here when they change there).

    ./build.sh <lower-case copy of [project]/src, already built with web/bw.py --release> <emsdk>

- `node legs.mjs 0 1 2` : from the places of every map to each neighbour. With `0 4 2` ... `3 4 2` in four processes it takes about a minute. The known failures are Bellatra (9-30) and Ancient Weapon to Secret Laboratory (71-74), which have no ground between them, and one closed place of 51.
- `node trips.mjs 60 1 250 9 42 0 1 0` : random long trips for 60 seconds (seed, speed, width and height of the body, real step when out of breath, frames per decision, 1 for points in the same map).
- `node one.mjs 6 5832 23751 17 1000` : one trip, from a place of map 6 to map 17, with a line a second.
- `node diff.mjs 0 1` : `Caminho.cpp`'s fast movement test against the game's `CheckNextMove`, 40,000 steps on each map. It has to say `bad=0`.
