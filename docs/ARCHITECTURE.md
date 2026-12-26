# How Ensemble is built

```
 input ──► Hud ──► sim::Command ──► sim::World ──► events + state ──► Scene ──► DrawList ──► Renderer ──► screen
                       ▲            (20 ticks/s)                    (any fps)               (SDL_GPU)
                 Bot ──┘
```

## The simulation (`src/sim`)

All rules live here. No graphics, no libraries, no floating point.

- **Two ways in.** `World::apply(Command)` and `World::tick()`. The player and the computer opponent
  use the same commands, so neither can do anything the other cannot.
- **Deterministic.** Fixed-point numbers (`fixed.h`) and a seeded generator. The same seed and commands
  give the same world on every machine; CI compares GCC, MSVC and Clang down to the last bit. Replays and
  lockstep multiplayer need exactly this and nothing more.
- **Rules are data.** Costs, speeds and timings are one table in `defs.h`.
- **Strokes, not rates.** Gathering is a sequence of strokes. Each has a length and a tick on which it
  lands, so the axe on screen bites at the moment the simulation counts the blow, and a fisher who
  misses has really missed.
- **People are kept, not counted.** A body has health, warmth and illness. At zero health a person
  collapses and can be saved for 45 seconds, less with every further fall. Death leaves a cairn and a grieving tribe.
- **The ground changes** (`ground.cpp`): each tile knows how deep its snow is and how worn its grass. Feet do both. Climbing, snow and
  loads slow people down, trodden ways speed them up, and the path-finder weighs all of it, so trails form by themselves and
  winter paths are dug by walking.
- **People change the land** (`earth.cpp`). `Ground::dug` holds for every corner of the tiles how far it was moved, in hundredths; `Map` keeps the height it had
  before. Every order that moves earth is a building site of some `Type`: `Level` and `Ditch` vanish when they are done and leave only the land behind, everything else
  first levels what it stands on (`progress` below zero). Rock, water and the ground under other buildings stay as they are.
- **Who gets through where** is a `Gait`: herds, each of the two tribes, and the great beasts. Fences, palisades and gates let some of them pass, regions are labelled
  for each, and the path-finder asks for one. Raiders who are cut off look for the weakest piece of the wall (`breach`),
  and the player can ask whether a wall is closed (`wayRound`).
- **Fire and wind** (`ground.cpp`): a burning tile tries to light its eight neighbours once a second. The wind, the slope, the season
  and trees change the odds. Snow, water, worn earth, bare rock and old ash do not burn, so every fire dies by itself. All who
  can step or run away from it do. The wind that drives the fire is the one that bends the smoke in the picture.
- **Path-finding** is A* on tiles with the path pulled taut afterwards. Connected regions are labelled once
  a second, so asking "can I get there?" costs nothing. Whoever is sent somewhere out of reach heads for the nearest
  spot that is not, instead of searching the whole valley first.

### Lands and journeys

- **Every kind of land is a file.** `map.cpp` has what they share, `land_valley.cpp` and `land_crossing.cpp` shape the ground,
  `valley.cpp` and `crossing.cpp` fill it, `setup.h` helps both. A crossing is only accepted once both of its ways have been walked
  with the other one shut.
- **A valley is built around its lake.** `land_valley.cpp` draws a line from a bay below the one camp through the middle to a bay below the other and sinks the ground along it; what lies just under the water is flattened, which makes
  the beaches, and at two places the bottom stays high enough to wade across. Mountains keep away from it. The test *lake* counts trees, water, shallows, fords and the fish within reach of each camp in 24 valleys.
  Saves of version 28 have only a seed in them, so `Map::Shape::Before` still makes the valley with three round lakes.
- **The march** (`march.cpp`). Stores stay one number for the whole tribe, but without a hearth they are limited by what people can
  carry and slow everybody. Weariness, slipping, falling, embers and arriving are here too, and count only while a tribe is
  marching, so life in a valley is unchanged.
- **The north** (`north.cpp`, `kNorth` in `defs.h`). Every land is a valley with a number, `Map::north`, which decides how many trees and beasts there are and whether there is a coast. The sun is
  not a rule but follows from the latitude; the test *sun* works it out. `World::dark()` asks whether the sun is down, `World::night()` whether it is time to sleep: in the far north these are two things.
  When a tribe goes on, `World::further()` makes the next world and carries people, lives, skills and stores over to it, at the end of a tick. The world moves into the same variable, the journal goes with it, and whoever keeps
  pointers into a world notices by `north()`. A replay therefore runs through the move without knowing of it.
- **Lamps and seals** are in `north.cpp` too. A roof has `fuel` like a fire, but only while somebody is inside and it is cold. Seals come up at `Map::holes`, sooner where somebody waits.
- **High places** are colder, keep their snow all year, and have storms that follow the hour (`seasons.cpp`).
- **Burial** (`burial.cpp`): the dead stay in the world as `Type::Grave`, and `Entity::rite` says how far the living have come. A grave takes over the slot of the person, so code that runs after harm was done must ask `isHuman` again.
- **Neighbours** (`neighbours.cpp`): beads, gifts, and `Player::regard`, what one tribe thinks of the other. The computer chieftain reads it before it raids, returns gifts and feeds hungry friends.
- **Kin** (`kin.cpp`): `Player::lives` keeps everybody who ever lived in the tribe, with parents, partner and the moments of their life; `Entity::life` is their place in it.
  Couples, births, ages, mourning and who comes first to help are decided here. `Life::born` may lie before the first tick, and `Life::dies` is drawn at birth. `related` finds a shared grandparent, across both tribes. Stories are made from the same events as the deeds: `World::emit` passes each on to `remember`.
- **The meeting** (`meeting.cpp`): `World::meeting()` is all there is to know about it, so a screen or a loaded game can start from it at any moment. Whoever moves over (`moveOver`) keeps the entity and gets a second `Life` in the other tribe:
  `Life::from` points back to the first one, which is marked `away`. The place is found once, when the valley is made (`raiseLandmark`; a game from before that gets one when it is loaded): both camps can walk to it, about equally far, with room to sit. `Meeting::mark` is the landmark there, `common()` the ground on which
  nobody builds. `Meeting::going` are those who were chosen the day before, `goers` from the morning on how far each of them has come (`followUp` sends off whoever was held up), `pairs` who has found whom; `partyOf` and `outcomeOf` in `words.h` make of that what both screens say, `soonMeeting()` is the day that everybody has in mind. The fire belongs to nobody (owner 0) and warms everybody. The three landmarks are sculpted in `landmarks.cpp`, the falling water is drawn by `spring.glsl`.
- **Taking down** (`Command::TakeDown`, `dismantle` and `salvage` in `work.cpp`) is building the other way round: `progress` falls, so the picture shrinks as it grew. `Entity::paid` is what was given for it and `stood` how far it had come, so nobody gets more back by stopping half way and beginning again. A fire that was only moved has cost nothing and brings nothing.
- **Culture** (`culture.cpp`): every event passes through `World::emit`, and what is worth telling becomes a `Deed` of the tribe. Tales, paintings and the wall are all made from these.
- **Beasts** (`hunt.cpp`): how wolves, lions and bears threaten before they attack, standing together, planted spears, and when a beast gives up. What animals do otherwise is in `animals.cpp`.
- **Courage** (`nerve.cpp`): who notices an enemy, who holds, who runs, picking up spears, and fighting hand to hand.
- **The larder** (`larder.cpp`): what is in season, how each kind of food keeps, what cures it, and what a meal has to contain.

### Things that move by themselves

`physics.cpp` knows bodies, gravity, slopes and knocks, in fixed point like everything else, and nothing of tribes.
It steps 80 times a second and asks a `Scenery` for the height of the land and what stands about. `loose.cpp` is the other
side: it describes the valley to the physics and decides what a knock means.

- **Spears** fly in a true arc from hand to mark, aimed at where the prey will be. They can miss, stick in a trunk or in the
  ground, and strike harder from above. Before throwing, people play the throw through with the same physics; if a trunk
  or a rock is in the way they go closer. They throw past their own.
- **Trees** swing down as a rod on a hinge, so a giant takes longer to fall and lands harder. A trunk hurts whoever it
  meets on its way, breaks huts, and an old giant takes lesser trees with it. The healthy step aside; the sick, the fallen and those
  in a fight do not. `defs.h` works out a tree's girth and height from its seed, for the rules and the picture alike.
- **Boulders** roll, bounce, lose their way in water and pass on their momentum. Harm goes by mass times speed squared.
  Each is an entity (so it can be chosen) that follows a body with the same `tag`.

Whatever has come to rest costs next to nothing until something wakes it.

## The engine (`src/engine`)

- `gpu` wraps SDL3's GPU API, which speaks Vulkan, Metal and, for browsers, WebGPU.
- `host` is what differs between Windows, Mac, Linux and a browser: how fingers on a touchpad arrive, whether Cmd or Ctrl is held.
- `mesh` is a small modelling kit. There are no model files: everything is put together in code. Each vertex knows what `Matter` it is
  made of, and `shaders/matter.glsl` draws the grain of it: bark, hide, bone, flint, fur, plaited grass.
- `sculpt` is the finer kit, for people, beasts, stones and skins stretched over poles. Clay is a distance field: masses melt into each other, others are pressed
  in or cut away. `cover` wraps it in one skin with bone weights, colour and the darkness of creases baked in, and
  can lay cloth over it at any distance. `addLock` and `scatter` grow hair and fur.
- `ui` and `glyphs` draw panels, text and pictographs. The same pictographs serve as icons and as paintings
  on the cave wall. `letters` are strokes of a finger dipped in paint, for the title and the names of great moments.
- `hands` spreads work that does not depend on each other over all cores. In a browser there is only one.
- `audio` is a mixer with positions, fades and echoes. There are no sound files either: `src/game/sounds` makes
  every axe blow, howl and flute note at start-up, and `soundscape` decides when to play them. `score` is the music of the title and of the
  great moments, written out note by note for those instruments.

### In a browser

The same game, compiled by Emscripten into one page (`web/page.html` around it). What is different:

- Shaders take one more step: GLSL, SPIR-V, and by `naga` to WGSL. WebGPU keeps pictures and samplers apart, so shaders name
  them with `PICTURE` and `AT` (`shaders/pictures.glsl`); and it is stricter about shadow maps and coverage (`surface.glsl`, `cover.glsl`).
- SDL is a version of its development, fixed in `cmake/Dependencies.cmake`, because WebGPU only comes with SDL 3.6. Desktops stay on the last release.
- The loop is the ordinary one. `nextFrame` waits for the browser by suspending the program (JSPI).
- A page can vanish at any moment. So the valley is saved every minute and whenever the page is hidden, and closing it asks first.
- `node web/check.cjs build-web/ensemble.html` plays the page in Chromium without a graphics card: it must draw, save and find the save again.

## Saved games

The game keeps the save you asked for, one from when you left, and the last three mornings.

A save is the whole state of the world, not a list of commands, plus what the rival chieftain has in mind. A loaded
world carries on tick for tick like the one that was saved; a test makes sure of it.

**Saves outlive the game that wrote them.** Every file begins with a plain text that names all it holds: each struct with its fields and their
shapes, each enum with its values (`shapes.h`; try `head -c 3200 valley.save`). The names are those in the code, and the compiler writes them. When a file is read
(`archive.h`), what today's game does not know is skipped, and what the file does not have keeps the value it has in a new world. So:

- Add, remove and reorder fields and values as you like. Nothing has to be raised.
- A new field needs a sensible value where it is declared, because that is what it has in every old save.
- Who gives an old thing a **new name** adds a line to `kRenamed` in `save.cpp`, or it is forgotten.
- When a field keeps its name but **means something else** (other units, say), give it another name.
- `World::mend` puts right what no longer fits together after such a reading: beasts without a type, orders to somebody who is gone, a tree on ground that nobody may enter.

The land lies in the save as well, so a change of the land generator leaves old valleys as they were. `tests/saves` keeps at least one game of every version that was released, and `save_tests`
loads them all and plays on. **With every release add one:** `playtest new tests/saves/0.3.0-valley.save 3`, some days of life, done. (`28-*.save` are from before 0.2.0, when files had no names in them; `shapes28.cpp` says what was in those.)

**Recordings stay strict.** `last.match` holds the beginning of a match and all orders, and leads to the same end only with the same rules. It therefore carries the version and a fingerprint of the rules (`version.h`, worked
out at every build from the sources that decide how a match goes), and `playtest replay` says so when they are not today's.

## The picture (`src/game`, `shaders`)

`Scene` reads the world and fills a `DrawList`. Five specialists do the work: `people`, `beasts`, `nature`,
`loose` (spears and boulders) and `camp`. Each owns the models, animation and effects of its subject. They may use floats and randomness
freely, because nothing they do flows back into the simulation.

### People

`figure.cpp` sculpts the anatomy of a man, a woman and a child, seven faces (two of them old), and everything they wear, each at three
levels of detail, on all cores at start-up. The finest is for portraits and for films, and ends at the breast unless a screen can show more of it
or `--fine` asks for it; a browser has one core and makes only the heads that fine. `person.frag` paints skin, wrinkles, lips, hide, eyes, wounds and war paint by the *rest* position, so that paint stays
put when a muscle moves.

A movement goes through five hands:

1. `poses.cpp` strikes a `Pose`: where hands and feet are, how the trunk is held, what the face does. It is nothing but numbers, so two of them can be mixed.
2. `people.cpp` picks the poses, adds what is going on (a load, the cold, a blow, somebody worth looking at) and eases one into the next with springs,
   each part at its own pace: eyes first, then the head, then the shoulders. `Memory` holds what has to last from one picture to the next.
3. `skeleton.cpp` finds the joints between, 41 bones: a spine that bends in three places, shoulder blades that go along, arms that turn as well as swing, fingers,
   toes, a jaw, lids, brows and the corners of the mouth.
4. 28 muscles run from bone to bone (`Sinew`). When their ends come together they grow thick; `person.vert` lifts the skin over them. Breath and belly are muscles as well.
5. `joints.cpp` has bound every spot of the skin to the three bones that matter to it, and to its muscle.

A foot that stands does so in one place of the world until it is lifted (`stand()` in `people.cpp`); the leg has to come to terms with that. `--steps` writes
down where heels and balls are, to see whether they slide.

Hair and fur are flat, tapered locks (`addLock`, and `fur` in `workshop.h`). Every vertex knows which way the hair runs and how far along and across its lock
it is; the shader draws single hairs from that and lets them gleam along the strand. The scalp and the hide below carry the same grain.

Over the locks lies a coat of single hairs, `fuzz.cpp`: Gaussian splats, each a small soft ellipsoid of colour with bones of its own. They come in no
order, so the first so many of them are a thinner coat, and distance costs nothing. Fine ones make the hairline.

People have to be found at a glance. They are a little larger than life and bring some light of their own, more in the shade and at night, and an edge of light
from behind. Who walks behind something solid shows as a shape in chalk (`behind.frag`). A tree in front of somebody thins out to gauze: it paints one of
the four samples of each pixel, so it needs no sorting and makes no pattern (`cover.glsl`). And whoever is away from the fire at night has a torch.

Face, hair and paint are always the same for the same person. Clothes are not: `People::clothes` looks at the season, the height above the snow
line, the storm, and what the tribe has learned to sew. A garment is cut by a `Tailor`, who hangs a hull from the chest and the hips of a body, adds
folds and binds it to the bones below. A new one is an entry in `Wear` (there is room for 64), a function in `figure.cpp` and a line in `People::figure`.

### Portraits and voices

`Likeness` paints whoever is chosen at the bottom of the screen: a second, small picture with a stage, a camera and a light of its own, in the hour and the weather
of the valley, before a view of the land as it is (`canvas.frag`). It draws the same person the valley does, only finer, so wounds, cold, grief and new clothes show by
themselves. Beasts and buildings have portraits too.

Whoever sits, sits still, wherever they walk meanwhile: a `Seat` remembers where they were when they sat down. The small faces of the tribe have a clock each,
and it only runs while a face comes to life for one look or one smile; two at a time do. The others hold still and are painted anew now and then, for the light and for how they are.
So thirty faces cost no more than three, and none of them jerks because its turn comes too seldom.

In a portrait the mouth and the lids are real: teeth and a tongue behind lips that part, and lids that slide down from under the fold (`mouth()` and `eyelids()` in `figure.cpp`).

`tongue.cpp` has what people say when they are chosen or sent somewhere: phrases of invented syllables. The same syllables make the sound (`sounds.cpp`) and move the
lips. A new phrase is a line there.

`pointer.cpp` paints the pointer of the mouse, a flint knife. `Hud::pointing()` says what a click would do: plain over the land, honey-coloured over one's own,
its tip in green over something to gather and in red over somebody to go for, and three arrowheads while one chooses where to march.

### The ground people dug

`soil.cpp` works out the ground that is drawn: finer than the tiles near anything dug, with the holes of pits cut in and the way down into an earth house. The mesh lies in
squares of 16 by 16 tiles, and only those where something changed are made again. `ground.frag` shows bare earth, layers in a cut, and lets the grass come back.
`earthworks.cpp` puts together what stands there: a wall is half pieces, each turned towards its neighbours and sheared along the slope. The shapes are in `works.cpp`.
A covered trap pit of the other tribe is not drawn, on the minimap neither (`World::secret`).

### Beasts and things

`creature.cpp` sculpts the five beasts the way `figure.cpp` does people: masses over a skeleton, a coat of clumps, horns and tusks. `beasts.cpp`
moves their joints, and `person.vert` bends them. Things are made in `dwellings.cpp`, `gear.cpp`, `growth.cpp` (plants and stones) and
`props.cpp`, out of what a camp had: see `carving.h` for bone, poles, lashings and hides. `palette.h` holds the colour script: light for every
hour, and what the year does to the land. `meadow.glsl` decides what grows where, for the ground and for the grass that stands on it.

### Great moments

`Show` decides when one is due, from the events of the simulation, and lets the game wait while the curtain falls: a drawing on rock, then the living
picture. `Theatre` has the pictures themselves. Each is a function that sets out a piece of land, an hour, people and beasts, and moves them by the
seconds since the curtain rose. They go into the same `DrawList` as the game and through the same renderer, with four differences:

A moment waits until the player has touched nothing for two seconds and has no menu open. And no click ends a picture before it is lit: otherwise somebody who is busy giving orders would see
only a game that goes black for two seconds.

- The eye is a real one, with perspective, and stands in the land. `F.eye.w` tells the shaders so.
- `land.cpp` raises the mountains: noise worn by an imitation of ice and water, in rings that grow coarser with distance. `stage.frag` gives them rock, snow, grass, or the wall of a cave.
- `sky.glsl` paints sun, moon, stars, clouds and northern lights behind them.
- Distance is haze that takes the colour of the sky behind it, and mist lies on the plain (`air.frag`).

*North* is four pictures in one, one for each land (`--tableau north --north 4`).

A new one is an entry in `Tableau`, a function and its `Words` in `theatre.cpp`, a cue in `score.cpp` and a line in `Show::onEvents`. Look at it with
`ensemble --tableau hunt --age 12 --shot hunt.png`, and listen with `--wav hunt.wav`. Without `--age` it is a drawing on the rock.

`Exhibit` is the mode for museums: it asks `Show` for one after the other while nobody is there.

One frame, in `renderer.cpp`:

1. shadow map: the land, things and people
2. cave wall, ground, decals, meshes, people behind them in chalk, people with their ink outlines (inverted hulls) and single hairs, water, particles; HDR with 4x MSAA.
   Before it, portraits go through the same passes at their own size
3. glow, a tight one and a wide one
4. air (`air.frag`, half size): mist in the hollows, shafts of light, haze over the far side, the glow round fires
5. shade in crevices, air laid over the picture, grading, paper grain, interface

Things to know when changing shaders:

- The camera is orthographic and never turns, so a point's position on the *picture plane* is stable while
  panning. The grain of surfaces and the cave wall are anchored to it.
- The alpha of the world pass is not opacity. It holds how near a surface is to the eye (`nearness`), and steps 4 and 5
  need it. Whatever draws a solid surface writes it; pipelines that blend leave it alone. Bare rock wall writes `NO_AIR`.
- The sun travels during the day and sets behind the land, so evening shadows fall towards the eye. Where it stands, its
  colour and the thickness of the mist are all decided at the top of `Scene::build`.
- Only what is in the picture is drawn, and into the shadow map only what may throw a shadow into it: `renderer.cpp` keeps a ball round
  every shape and sorts what is left from near to far. Shadows and far trees come from simpler shapes.
- Order matters. Tree crowns go first, because they hide much and are costly behind each other; the ground next; decals on it before anything
  that stands there, or they would be painted over people's feet.
- Varying location 7 is taken in browsers (`cover.glsl`).
- Land too steep to walk is drawn by `crags.cpp`: buttresses, ledges and grain grown over the height map. The rules know
  only the height map, and the rock comes back to it where the walkable ground begins. `GroundVertex::foot` draws that line softer than the tiles are.
- Unexplored land is painted with the cave wall by every world shader. The function is shared, so the seams
  do not show.
- `Frame` in `shaders/common.glsl` mirrors `FrameUniforms` in `src/game/frame.h`. Change both.

- One pixel that is no number (the root of something below nothing, a normal of no length) is spread by the glow and, on some graphics cards, blackens half the screen. So
  use `upright()` for interpolated normals and `max(x, 0.0)` under every `pow` and `sqrt`: with 4x MSAA what is interpolated may lie a little outside its range. Whoever reads a painted
  picture asks `sound()` first, which looks at the bits, because Metal takes it for granted that there are no such numbers.

## What the player has pressed

Whatever is pressed lights up (`Hud::touch`) and is heard (`Hud::takeTap`), red and dull if it cannot be done. Every order is answered at once by `Hud::answer`, even while the game stands
still: who goes about it, and what it has cost, rising from the place it was paid at. An order that names nobody (a gift, a painting, a fire to be moved) tells with `Event::Willing` who was found
for it. **A new kind of `Command` needs a line in `Hud::answer`.** `client_tests answers` presses every button there is and complains about silence.

## Studio mode

`ensemble --shot picture.png` renders without a window or a graphics card, with both tribes played by the
computer. `--focus Mammoth`, `--work --focus Tree --frames 24` and friends point the camera. It is how
animation is reviewed and how CI checks the renderer. See `--help`.

`--north 3` begins at 72 degrees. Unprepared tribes die there, so for a picture of a winter save a game that a prepared one has reached, and `--load` it with `--both`.

`--do` plays keys and mouse first, for pictures of the interface. `@84,20` is a place in tiles, a number lets ticks pass:

```
ensemble --shot fence.png --load game.sav --look 84,26 --do "E D W @84,20 down @84,26 up 200"
```

For people there is a row to choose from, at rest or at every kind of work, and a camera that may go low and close:

```
ensemble --shot row.png  --focus Hearth --ticks 60 --reveal --no-hud --lineup 4 --acts 1 --zoom 9
ensemble --shot cold.png --focus Hearth --ticks 60 --reveal --no-hud --lineup 4 --wardrobe 3 --zoom 9
ensemble --shot load.png --focus Hearth --ticks 1500 --reveal --no-hud --alone --lineup 3 --only 4 --strip Walk --carry Tree --facing 90 --zoom 5
ensemble --shot face.png --focus Hearth --ticks 4300 --reveal --no-hud --lineup 3 --only 1 --zoom 6 --portrait 62,3 --frame 0.86,0.92 --size 1200x1500
```

Portraits can be had by themselves, in any state and saying anything, all voices as one recording, and the pointers of the mouse as one sheet:

```
ensemble --shot hurt.png --focus Hunter --ticks 300 --size 620x700 --likeness 4 --as hurt
ensemble --shot says.png --focus Hunter --ticks 300 --size 300x340 --likeness 5 --say chosen --line 1 --film --frames 40
ensemble --voices voices.wav
ensemble --pointers pointers.png
```

To film something that happens by itself, first ask when and where: `--diary --both --ticks 12000` lists who throws, fights, falls and tells. Then
`--ticks`, `--look` and `--follow` go there.

## Tests

`ctest --test-dir build -j` plays whole matches: determinism, felling, fishing, hunting, cooking, fire and
frost, rescue and mourning, forged commands, raids and loot, the five lands of the north, moving from one to the next, and eight maps on which two tribes must live
through their first year. `physics_tests` checks the laws of motion: throws land where they are aimed, nothing gains
energy or sinks into the ground, two thousand stones thrown about a valley all come to rest. `save_tests` loads the saves of all older versions, and takes
the name of one field after the other out of a save, as if it came from a version that did not have it. `lab_tests.py` checks [the laboratory](../lab/README.md), which plays many
matches to answer questions about the balance: known answers for its statistics, and that a recording tells the same story as the match. `client_tests` looks at what the player
sees, without a window: portraits that hold still, a screen that does not go black under a busy hand, buttons that answer. `playtest` lets people, agents and programs play in text; see [PLAYTESTING.md](PLAYTESTING.md).
