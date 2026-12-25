# Architecture review, 23 December 2026

Reviewed at `bb5548a`, with physics, spreading fire, more tribes and multiplayer in mind. The simulation, the scene,
the renderer and the main loop were read; the interface, the sound and the individual animals and buildings only
skimmed. Numbers come from a 4-core cloud machine without a graphics card.

## Verdict

The foundation is right and needs no rewrite. Rules, picture and input are properly separated, and the simulation is
exact and quick. Five things should be put in order **before** physics, because physics would lean on all of them.

## What is good and should stay

- **One-way flow.** Commands go in, events and state come out. The simulation includes no graphics and no floats.
- **Player and computer use the same commands**, so new rules work for both at once.
- **Speed to spare.** A tick takes 0.08-0.20 ms on average out of 50 ms; building a frame's draw list 0.1-0.3 ms.
- **Saves are compact** (about 0.8 MB, 3 ms to write), checked for damage and written safely.
- **Studio and playtest tools.** Pictures and balance can be checked without a window.
- **Entity references are handled with care.** In a test build every birth and new building moved all entities in memory.
  The address sanitizer found no stale reference in three matches of ten days each, raids and winter included.

## What to fix first

### 1. Path-finding wastes its time on hopeless searches
`World::findPath` gives up only after 7000 steps. In 30 000-tick matches failed searches were 3-30 % of all searches
but took 81-99 % of the time. They cause the worst ticks: up to 12 ms, most of a 60 fps frame, on the drawing thread.
The region labels that could rule out some of them exist, but `findPath` does not consult them, and `ARCHITECTURE.md`
claims otherwise. But half to four fifths of the failures are for goals in or beside the *same* region, so labels alone are not enough.
**Do:** find out why those fail (blocked goal tile, crowding, budget), check regions first, remember recent failures,
and cap the search work per tick. Slopes, snow and fire will make people search more often, not less.

### 2. The land cannot change
`Map` is fixed once generated and is not saved; only the seed is. Ice, snow depth, burnt grass and rockfalls have
nowhere to live. A save also does not notice that the generator has changed: unless somebody raises `kVersion`, it
would load into a different valley.
**Do:** add a saved per-tile layer (`Ground`: snow, ice, fuel, burning) that walking, path cost and the renderer all
read, and store a hash of the terrain in the save.

### 3. There is no place for moving objects
A position is flat, a `Projectile` is a timer with a chosen victim, and each rule searches for neighbours by itself:
there are about thirty loops over all actors. Only `separate()` has a spatial grid, and it throws it away.
**Do:** one shared grid, rebuilt each tick, with `near(pos, radius)`; and `sim/physics.cpp` with bodies that have
height, velocity, radius and mass, for spears, boulders and trunks.

### 4. `hurt()` does not know what did it
It takes an attacker or nobody. Nobody already means cold, illness or hunger, so somebody crushed by a boulder during a
famine would be reported as starved, and people would not run from fire.
**Do:** pass a cause (spear, bite, cold, hunger, illness, trunk, rock, fire) and split the 127-line function into damage, collapse,
death and reaction.

### 5. Nothing records a match
The comments promise replays, but commands are not stored and have no tick. Bugs found while playing cannot be repeated.
**Do:** write seed plus `(tick, command)` to a log and play it back in `playtest`. It is small, helps every later step
and is the first half of multiplayer.

## Fix along the way

- **`World` does everything**: about 50 private functions in two files of 772 and 1258 lines. Split by subject while
  touching it: movement, body, work, combat, animals, seasons. Keep one `World`; a full entity-component system would cost
  much and gain nothing at 3000 entities.
- **Tasks are changed by hand** (`path.clear(); step = 0; stuck = 0; ...`) in about a dozen places. One
  `begin(entity, task, target)` prevents half-reset people.
- **The entity list is safe only up to 4096 slots.** 3300 are used on the busiest map tried. Many boulders or logs could pass
  the mark, and references would then rely on every author's care. Reserve more and refuse to grow beyond it.
- **Commands are not range-checked.** Absurd coordinates overflow the arithmetic, which is undefined behaviour. Harmless
  from our own interface, not from a network.
- **`checksum()` skips fields**, among them hides, knowledge, raw meat, grief and queues. Hash the saved bytes in tests.
- **Two tribes are baked in** in places: `3 - owner`, the bot's single foe, players 1 and 2 in `main.cpp`.
- **The rival sees too much**: raids aim at your hearth without having found it.
- **`main.cpp` runs the game twice**, in `play` and in `studio`. A shared `Session` (world, bots, scene, events) would
  serve both, and later replays and network play.
- **`hud.cpp`** has 1593 lines: input, layout and drawing. Split those three before adding screens.

## Graphics

- People cost about 35 000 triangles each at normal zoom, drawn three times (shadow, body, outline). At 13-15 people that
  is about two thirds of all triangles, roughly 2 million a frame. Two full tribes are 60. Add a fourth, coarser level.
- Sculpting takes about 3 s at every start and grows with every new garment. Cache the result on disk.
- The ground mesh is built once per valley. Snow and burnt grass can be painted from the new `Ground` layer; moving the
  land itself would need the mesh in chunks. **Done:** `soil.cpp`.
- **Not known: the frame rate on a real graphics card.** Add a small frame-time display and measure on a Mac.

## Tests

- The address sanitizer is run by hand only. Give it a job in CI.
- The cross-platform check plays one valley for 6000 ticks, before raids and winter. Use several, and longer.
- macOS builds often find no free runner at GitHub, and a failed Mac picture does not fail the build.
- The picture side has no automatic tests. A few reference pictures compared with tolerance would catch gross mistakes.

## Order of work

1. **Safety net:** match log and replay, stronger checksum, sanitizer in CI, range checks.
2. **Paths:** fix the failed searches, per-tick limit.
3. **Groundwork:** shared grid, causes of harm, `begin()`, split `units.cpp`. The checksums of old matches must not change.
4. **Physics:** real spears, falling trunks, boulders. Then the `Ground` layer with slopes, snow and loads. Then fire and wind. **Done.**
5. **When needed:** coarser people, sculpture cache, `Session`, `hud.cpp`; more tribes and multiplayer after that.

Step 4 changes the balance: run the playtests again after each part.
