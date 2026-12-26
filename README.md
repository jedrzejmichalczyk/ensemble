# Ensemble

**Keep the fire burning and your people alive through the Ice Age winters.**

A real-time strategy game about the first people, written in C++20 with its own engine.

![The title: a family by the fire in the mouth of a cave, mammoths passing below the mountains](docs/title.jpg)

It plays like the Age of Empires you remember: the same fixed camera, the same clicks, villagers who chop and
forage. But a tribe is not an army. Everyone has a name, the night is cold, the fire has to be fed, and when
somebody dies there is a cairn on the hill and the axes swing slower for a while.

![A camp by a lake in autumn, with people fishing, mending and carrying](docs/valley.jpg)

## Great moments

Some things happen only once: the first look at the valley, the first mammoth, the first night of the long winter, strangers on the
ridge, the hand on the wall, the day they leave. Then the game grows dark, somebody holds a light to a drawing on the rock, and
the drawing comes alive.

![Eight great moments, as the game shows them](docs/moments.jpg)

Under each stands a line about what is really known of that time; [the sources](docs/HISTORY.md) are listed. Any key ends a
picture, none is shown while somebody bleeds, and the menu turns them off. When it is over, for better or worse, the names of the
dead are painted over the last one:

![The end of a crossing: a cold hearth, wolves, and the names of seven people](docs/remember.jpg)

There is not one photograph, model or recording in the game. Mountains, skies, beasts, faces, letters and the music of bone
flutes, drums, voices and ringing stone are all made by the program when it starts.

## The people

Whoever you choose sits down at the bottom of the screen: breathing, blinking, and looking the way they feel. They answer in a tongue
of their own, and their lips go with it.

![The bar at the bottom of the screen: Ulla's portrait, what she is doing, what she can do, and the map](docs/chosen.jpg)

What they have been through shows. The wounded carry claw marks until these have healed, the cold shiver, mourners close their eyes, and
sleepers nod by the fire:

![Eight portraits: two hunters in wolf hoods, an old woman with claw marks across the cheek, a child, a sleeper by the fire, somebody freezing, somebody grieving, somebody talking](docs/portraits.jpg)

And they belong to somebody. A tribe begins as two families; every child after that has a mother and a father, the grown find each other
by the fire in the evening, and never among their own kin. When somebody is struck down it is mostly a daughter or a brother who comes
running, and when somebody dies it is their own people who mourn. They grow old, tell the best stories, and die one evening by the fire. The young
find somebody at the meeting with the neighbours, and move over there, or bring them home. All of it is remembered, line by line, for as long as the game lasts:

![Who we are: a tree of four generations, and the life of Varg, whom his daughter Pia saved from the beasts](docs/family.jpg)

They meet at a place that everybody has always known, half way between the camps. Every valley has its own:

![Three meeting places: a tall painted stone with a fire before it, an old tree hung with gifts, and a spring falling white over painted rocks](docs/meeting.jpg)

Under the skin is a skeleton with muscles on it. Feet stand where they are put, backs bend under a load, a throw begins in the legs, and hair
and fur lie in thousands of single strands. At night whoever leaves the fire takes a torch.

Nobody in the tribe is a copy. Faces, hair, furs and war paint differ, and some have grown old:

![Four people of the tribe: an old woman in a shirt sewn with ivory, a hunter in a wolf hood, somebody in a hooded coat, and a hunter with half the face blackened](docs/people.jpg)

They dress for the season, for the ice, and as well as the tribe has learned to sew: hides in summer, capes and leggings when the wind
turns, then shirts with sleeves and ivory beads, and at last coats with a hood.

![The same six people in summer hides, capes and leggings, sewn shirts and coats of fur](docs/clothes.jpg)

## The valley

Land you have not explored is bare cave wall, covered in paintings. Scouting paints the valley onto the rock.

It is open land with stands of trees in it, and in the middle lies one long lake that winds from camp to camp. Its shore is flat, so you can wade in almost anywhere,
every camp has fish on its own side, and mostly there is a ford where you can wade across. There is not much of anything: a grove near the camp is your wood for the
winter, and the rest is a walk away.

| Night | Winter |
|---|---|
| ![Night](docs/night.jpg) | ![Winter](docs/winter.jpg) |

Every hour and every season has its own few colours. In autumn the dwarf birch burns red and the birches turn, and in winter ice
creeps out from the shores of the lake.

Work is something you watch. A tree is notched, sheds its low boughs, leans, creaks and falls, and only then gives
wood. A fisher wades in, stands dead still, strikes, and sometimes misses:

![Spear fishing, frame by frame](docs/fishing.jpg)

The land itself can be changed. People dig pits to keep meat cold and to catch what runs, sink houses into the earth, cut slopes level,
and throw up banks, fences and palisades. Which of it people of the Ice Age really did, and which nobody did before it was over, is in
[the sources](docs/HISTORY.md#digging-fences-and-walls-pits-well-supported-houses-argued-over-defences-not-found).

![A camp behind a palisade and a ditch: an earth house, a hut, storage pits and people digging](docs/digging.jpg)

## Further north

Once you have lived through a winter, you need not stay. In the thaw or in summer the tribe can take what it can carry and go on to the next land,
eight degrees or so further north. It is the same people, with all they know and all they have been through, and everything else begins again.

![The chart of the way north: five lands from 50 to 78 degrees, with their midwinter sun, their cold and their trees](docs/way.jpg)

There are fewer trees each time, and in the end none. But there are the great herds, mammoths and ivory, and at the end of the land the sea with its seals.
The winter days grow shorter as they really do at that latitude. From 72 degrees on the sun does not rise all winter, and in summer it does not set. On the last coast
one night lasts from autumn to the thaw. Four camps at noon on the first day of winter, each further north than the last:

![Four winter camps at noon: long shadows among spruces at 58 degrees, a red low sun and a few trees at 66, blue twilight at 72, night at 78](docs/north.jpg)

What burns there, when there is no wood? Bones, and fat in hollow stones. You decide how hard the game is by how far you dare to go.

## Get it

Every push builds the game for Windows, macOS and Linux: open the latest
[build](https://github.com/jedrzejmichalczyk/ensemble/actions/workflows/build.yml), scroll to *Artifacts*, download
`ensemble-<your system>` (GitHub asks you to sign in first), unpack it and run `ensemble`. You need a graphics card with Vulkan (Windows, Linux) or
Metal (macOS). The builds are not signed, so Windows and macOS will ask whether you trust them.

Or build it yourself, with CMake 3.24+ and a C++20 compiler:

```
cmake -S . -B build
cmake --build build --config Release --parallel
ctest --test-dir build -C Release -j 4
```

The first build downloads SDL3, glm, stb and glslang. On Linux, see the package list in
[build.yml](.github/workflows/build.yml).

### In a browser

An experiment, not yet as good as the real thing. `ensemble-web` among the same artifacts is a single page, `ensemble.html`: open it in
a current Chrome or Edge on Windows or a Mac. Other browsers and Linux may work, phones do not. Saves stay in that browser on that
computer. Options go behind the address: `ensemble.html?--seed=7&--no-sound`.

To build it you need [Emscripten](https://emscripten.org) 7.0.5, `glslang-tools` and `cargo install naga-cli`:

```
emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
```

### In a museum

`ensemble --exhibit 40` fills the screen and keeps no saved games. When nobody has touched it for 40 seconds, the title gives way to the great moments, one after the
other, and comes back at the end or as soon as somebody touches a key or the mouse. A valley that a visitor has walked away from is given up
for the title after five times as long. Captions are in English only so far.

## The crossing

Choose *The crossing* on the title screen. Your land is dying, and there is a better one beyond the mountains. All who still
live must reach it. Most groups do not.

![Under the high pass](docs/crossing.jpg)

- **Pack up.** Choose the hearth and say what matters: food, firewood, or to travel light. What does not fit stays behind. From
  then on everything you own is on people's backs. Loads slow everybody and tire them, and whoever dies takes a share along.
- **Two ways.** The high pass is short, but nothing burns or grows there. The gorge by the water is warmer and longer, and wolves,
  bears and lions live in it.
- **Mind the hour.** Storms sit on the heights from about noon until late evening, and in winter nearly always. Sleep below the
  pass and leave at first light.

  ![A storm on the pass, and hardly anybody still on their feet](docs/storm.jpg)
- **Camp in time.** Anyone can light a campfire on the march for 20 wood. Embers live for most of a day; once they are cold, a new
  fire takes five times as long. Rest until the legs are fresh.
- **Watch your feet.** Tired people slip, above all on snow, in the dark, in a storm and under heavy loads. A long slide breaks bones.
- **You can go back** to any of the last three mornings. The newest may already have been too late.

## How to survive

- **Fire first.** The hearth burns wood, twice as fast in the dark. Without wood it dies, and the cold comes in. People carry wood
  to it by themselves as long as the tribe has some.
- **Winter eats wood.** Its two days burn about 550 for a single hearth, two and a half times as much as two days in summer. Five people who do nothing else
  bring just as much as it burns with their bare hands, and a third more with axe and baskets. So cut wood in time, think twice what you build
  in autumn, and learn the axe before the snow. The bar at the top counts how many winter nights your wood will last. A second fire eats nearly half as much
  again. A hearth close to a cave of yours burns a third less. The menu has gentle winters too: they burn a fifth less, and people get cold half as fast.
- **The cold kills quickly.** Hardly anybody lives through a winter night without a fire, whatever they wear; furs and coats buy hours, not days. A hut without
  a fire near by keeps the wind off and little more. Who gets cold goes home by themselves while they still can, if there is a fire to go to.
- **Every evening the tribe eats:** 10 food a head, 14 in winter. The counter at the top shows how many evenings your food lasts.
  If there is not enough, people are weak; from the second hungry evening on they waste away.
- **The year has six days, and each has its food.** The strip at the top shows where in the year you are, how long it is until winter, and with a hand on which days the tribes meet. Thaw: fish run up the shallows, cattail roots can be dug, everything else is
  thin. Summer, two days: berries. Autumn, one day: hazelnuts, and great herds of fat deer pass by. Winter, two days: only the
  hunt, fishing through the ice, and what you have put by.
- **Food goes bad.** Raw meat rots by the hour, half of the cooked meat and a quarter of the berries are stale by morning. Roots,
  nuts, fat, dried and smoked meat keep. The frost keeps everything; a cave slows the rot by half.
- **Dry it or smoke it.** Every drying rack turns raw meat into dried meat, by day and not in winter. A smokehouse is faster and
  works day and night all year, but burns a little wood. Both are places to bring food to. Dried food weighs half on a march.
- **Nobody lives on lean meat.** A third of every meal has to be plants, nuts or fat. If there is none, bones are cracked for their
  marrow. Two evenings without, and people fall ill with full stomachs.
- **Dig and fence** (`D`). Work with sticks is slow, with antler picks from the knapping floor half again as fast, and in frozen ground it takes
  four times as long: dig before winter, or light a fire beside it.
  - *Storage pit:* sixty pieces of raw meat or fish spoil four times slower in it, the fires leave them alone overnight, thieves do not find them, and people bring their catch there.
  - *Roasting pit:* a fire heats its stones in the morning (6 wood), at noon the meat for the evening goes in under the earth, and before the meal it is opened: a quarter more food than from the spit. It wants raw meat at noon, so dig a storage pit as well.
  - *Trap pit:* a running deer falls in, a grazing one mostly steps round it. Send a hunt or two fences towards it. Somebody has to go round
    the pits as they do round the snares, kill what is in there and cover them again. Raiders fall in as well. A mammoth is hurt, and the pit is gone.
  - *Earth house* (after antler picks): sleeps six, as warm as a cave, and grass fires pass over it.
  - *Brush fence:* drag it out. Deer run along it, wolves stay outside, a lion jumps over, a bear walks through.
  - *Palisade and gate* (after the Tool Age, at the lodge): no beast gets in, and raiders have to break it down while you throw spears at them. It can stand in shallow water, so a wall can end in the lake. Your own
    people climb over slowly, so leave them a gate. A wall with a hole in it is no wall: select a piece, and dots show the way round it, if there is one.
  - *Ditch and bank* (after antler picks): the bank rises on the side of your hearth. Ditches slow everybody, stop stones and grass fires, and fill with water by a shore.
  - *Level the ground:* drag over a slope. Huts on uneven ground are levelled by themselves, which takes longer.
- **Set snares** (`V`) six steps or more from any building and four from each other. They catch hares while nobody looks; one person, or a child,
  goes round them all.
- **Winter comes on day four and lasts two days.** The bushes are bare then. Hunt, fish and live from what you stored.
- **Hunt.** Hunters carry home what they kill, thirty pieces at a time, and meat keeps in the frost. The elders tell you
  where mammoths and bears live.
- **Cook.** Meat and fish arrive raw. Fires cook as much as the evening will take; a campfire by the water cooks too.
- **Tread your paths.** Deep snow and steep slopes slow everybody, most of all with a load. Ways that many feet have trodden are
  quicker, in winter as well.
- **Cold kills.** A person far from any fire in deep winter has about a minute and a half. A hut is only warm with a
  fire burning not far off. A campfire where you work is quickly built, but as long as it stands it eats nearly half as much
  wood as the hearth. In winter that is a lot. It does not have to stay where it is: select it, press `C` and choose another place. Whoever is
  nearest lays the fire there, it costs no wood, and the old one burns until the new one does. When nobody needs it any more, put it out (`D`): the wood
  that has not burnt goes back to the store.
- **Take down what is in the way.** Select a building of yours and press `D`. Whoever is nearest takes it apart, three times as fast as it was built, and more hands are
  quicker (right click it). Hides, furs, bones and flint come back as good as they were, of the wood two thirds; from a damaged building less, and from one that nobody has begun yet everything, at once.
  From the first blow on nobody lives in it. `D` again, and what is left stays. `L` takes a whole fence or palisade. Your only hearth stays where it is, and so do caves.
- **Stay in the light.** Wolves, cave lions and bears avoid fires. One hunter is no match for a lion; go in threes.
- **Go to the fallen.** Someone at zero health has collapsed, not died. Reach them within 45 seconds. A person who
  falls again before they are healed has only half as long, so let them rest by a fire or in a hut.
- **Carry the frozen to a fire.** Who has fallen from the cold dies within 30 seconds, and kind hands do not help where they lie. Whoever you send picks them up
  and carries them to the nearest fire that burns; there they come round. If no fire burns, nobody can do anything: light one.
- **Nothing of a kill is wasted.** The hunt brings home hides (deer, mammoth), furs (wolf, lion, bear), bones and the ivory
  of mammoths. Hides go into huts, and at the tanning frame into sewn clothes, boots and fur coats. Bones become hooks,
  picks, harpoons and flutes at the knapping floor. After the Tool Age, mammoth bones make a house for ten. When the wood
  runs out, fires burn the bones.
- **Going north** (`W` at the hearth shows the way). You can leave once you have lived through a winter where you are, in the thaw or in summer,
  if nobody has collapsed, no child is ill, and there is something to light the first fire with. You arrive the next morning with as much as people can carry, so plan it like a march. Sewn clothes, fur
  coats and stone lamps decide whether you live. Of the tribes that the computer led there unprepared, not one lived through a winter at 72 degrees.
- **Burn fat.** With stone lamps (learned at the knapping floor) whoever is under a roof without a fire burns a little fat and stays warm, and the hearth burns low on fat when
  wood and bones are gone. It warms little and cooks slowly, and fat is food as well. `L` at the hearth or a hut saves it. The bar counts how many nights it lasts.
- **Where nothing grows, bones build.** From 72 degrees on, what you build takes half the wood and some bones. By the sea the waves bring driftwood.
- **Wait for seals.** They lie on the beach in summer, and in winter they breathe where the ice is open. Right click a seal or a hole in the ice, and whoever you send sits
  down and does not stir. A seal that sees anybody move is gone. Each gives 45 pieces of fat. Barbed harpoons (learned at the knapping floor) hold one that tries to get away.
- **Caves are found, not built.** Most have a bear or lions in them. Kill them or drive them out; a bear that sleeps in winter has to be killed as well,
  but the first spears hit it three times as hard. Then right click the cave with a gatherer to move in. They open at the foot of the cliffs. It sleeps six, keeps food fresh twice as long and, with a campfire at its mouth,
  is the warmest place in the valley.
- **Children catch fevers.** One in three does. By the fire with a grown-up at their side they get well; alone they go
  down. Mother or father go by themselves if they are near. If not, right click the child with an adult.
- **A child is a commitment.** It costs 100 food, needs a burning hearth and a fed tribe, and is grown after a day and a half. It also needs a
  couple whose youngest is out of arms, after half a day; point at the button and you see whose it would be.
  A hunter is a grown gatherer whom you teach. Hunters can cut wood too, at half the speed.
- **Beasts weigh you up before they strike.** `!` over a beast means it is thinking about it, `!!` that it comes.
  Wolves circle and look for whoever is alone, hurt or running. A cave lion creeps up, and the first blow out of hiding is the worst.
  A bear rears up and warns: back away and it lets go. Many of its charges are only meant to frighten.
- **Stand together (`G`).** Back to back, spears planted: beasts think twice, and a charging one runs onto the points.
  People near by do this without being told when they are too few to attack; children who stand by a fire stay there. Four foragers who go for a bear are mostly lost,
  four who stand together mostly walk away.
- **To kill a big beast, go in threes or more.** While it is busy with one, the others go round to its flank, where a spear bites
  half as deep again. A wounded lion or bear runs for its den, limping, and fights to the end there. One dead wolf sends off the pack.
- **Evenings by the fire.** After the meal somebody tells what has really happened to your tribe, and its figure stands in the
  smoke. Whoever listened is braver until the next evening, children learn from it, and grief grows lighter. In autumn and winter
  people come by themselves; in summer call them from the hearth (`J`), at the price of the last daylight. The hungry tell no stories.
- **The wall that remembers.** In a cave of your own, or on a spirit pole, somebody can paint the greatest deeds with ochre and fat.
  A tribe knows about fourteen stories by heart and forgets the least of them; what is painted stays. `Y` shows the wall, and so does the end of the game.
- **Know whom you send.** `U` shows who belongs to whom, and what each of them has been through; so does a click on the line under a name. Whoever loses
  one of their own works half as fast for a day, or a quarter of that if they could say goodbye at the grave. Send the last grown-up of a family after a bear, and think of who
  stays behind.
- **People grow old.** After about fifteen days somebody is old: slower on the way, too old for children, and the best of all tellers, from whom children learn twice as much. After
  nineteen to twenty-three days they die, in the evening. You hear of it a day before: call everybody to the fire that evening (`J`). Whoever sat with them gets over it three times as fast.
- **The meeting.** Close relatives do not marry, cousins included, so your young people need somebody from another fire. In every valley there is a place for that, half way between the camps, and everybody has always known it: a tall
  stone with old paintings, a great old tree hung with gifts, or a spring that falls white over the rocks. A hand marks it on the small map, and nobody may build there. In spring and in autumn both tribes sit there at one fire, from
  morning until the afternoon. On the morning of the day before you are reminded, and choose who goes: everybody without a partner, some of them, or nobody. The faces show how many over there would suit each of them. Whoever is lit goes, and there is nothing
  more to do: they set out by themselves in the morning, and whoever is ill then, or beside somebody who is hurt, follows when they can. At the top it says who goes and where they are; a click there lets you change your mind, or takes you to them. An order for
  something else calls them back. When it is over you are told who has found whom, and of the others why they come home alone. When two have found each other you say where they will live: with you, over there, or not at all. One for one: whoever has taken somebody gives
  somebody next, friends count less closely, and a tribe of fewer than ten does not have to spare anybody if it is also the smaller of the two. As long as one of theirs lives with you, or one of yours with them, nobody comes to steal. After a raid they stay away from the fire
  until the anger has cooled, unless many of their young people have nobody. A tribe that stays alone has nobody left who can have children after three years.
- **Leave a way between the houses.** A building that would close the last way out for somebody, or for a house, is refused.
- **Thirty people** are the most that one fire holds together. More roofs do not change that.
- **Gifts to the neighbours.** From the morning of day 3 you know where the others live. At the knapping floor you order strands of
  beads (4 bones, strung by the fire); from the hearth somebody carries beads (`Z`), furs (`U`) or food (`I`) over to them. The way is long
  and beasts live along it. Several gifts make friends: friends do not raid, and send food when you starve. They give something back and expect
  the same of you, friendship fades without gifts, and a spear ends it. Strands that you keep are worn.
- **The dead are buried.** By daylight somebody carries them to a grave near the fire, digs, strews ochre and closes it, and whoever is near
  stands by. Click the dead before the grave is closed to give them a strand of beads (`Z`) or a spear (`U`): grief passes sooner, and the
  mourners are braver for a day. Until then grief does not fade. For those who lie far away or beside a beast select people and right click the body; after a
  day and a half nobody can be buried any more, and that weighs on everybody. On the march there is only time for a few stones.
- **Winter nights are for sleeping.** At the end of the day all come to the fire and eat; what the meal took rises from the hearth.
  Then they go into the huts, and whoever finds no bed there lies down round the hearth under a fur. Once everybody sleeps the night flies past.
  An order keeps somebody up for a while, Stop (`S`) puts them on watch all night. Right click a hut to send people in at any time: with a fire
  near by the hurt mend twice as fast in there as beside the fire. In a cold hut they hardly mend at all.
- **People have courage, and it runs out.** Friends near by, a fire and home give it; wounds, the dark, empty hands and seeing
  somebody fall take it. `!` over a head means they give ground, `!!` that they run, and then they obey only move and rest.
- **Who strikes first out of hiding strikes twice as hard.** People at work, in the dark or with their backs turned see little.
  One hunter on watch sees far, and one shout warns the camp.
- **Spears for people are counted.** A hunter carries three (four with the spear-thrower), a gatherer one. Thrown ones lie about
  for anybody to pick up, one in three that hits breaks, and new ones are cut at home for a wood each. After that it is hand to hand.
- **Raiding pays.** From the first day you may attack the other tribe. March hunters into their camp (A, then click a
  store): they fight whoever resists, fill their arms, up to 120 each, and run home. It is yours once it is home. Racks
  hold food, stockpiles hold wood and flint, the hearth holds everything. Hearths and
  racks also have a winter store that fills up again day by day, so a tribe you leave standing can be robbed again. People
  who do not fight are left alone, and a raider who is badly hurt runs home. Right-click a building to tear it down instead: that takes long, but
  nothing stays hidden in the ruins.
- **Use the mountain.** Boulders lie on the brinks. Right click one with grown people and they heave it over; many hands are
  quicker. It crushes beasts, raiders, huts and trees, and yours as well. In the thaw some come down by themselves.
- **Mind the trees.** A falling trunk kills. People at work know where to stand; the wounded and the sick cannot jump aside.
- **Fire is a hunter too.** F, then a click, and somebody lays an ember in the dry grass. The wind drives the flames, uphill faster;
  herds run before them, onto your spears if you planned it well. Trees burn black and give less wood, huts suffer, and nobody
  can call the fire back. Snow, water, worn earth and old ash stop it. In late summer lightning does the same.
- **Fight from above.** Spears fly further and strike harder downhill, and trunks and rocks stop them.
- **Stop the thieves.** They do the same to you. A loaded raider is slow; bring them down and you get everything back.
- **The neighbours** leave you in peace for the first year. After that, watch for smoke: they camp near you before they
  attack. Hunters who stand together near the hearth are your best defence.

| | |
|---|---|
| Left click, drag, double click | choose people |
| Right click (Ctrl + click on a Mac) | go, gather, hunt, help, build: the tip of the pointer turns green where there is something to gather, red where there is somebody to go for |
| B | build |
| D | dig and fence; drag along a fence, a palisade or a ditch, or click at both ends. With Shift it goes on from there |
| A, F, S, R | attack-move, set fire, stop, rest |
| Arrows, screen edge, middle drag, wheel | camera |
| Touchpad: two fingers, pinch | slide the land, zoom (if it guesses wrongly, choose in the menu what scrolling does) |
| Two fingers, pinch (Mac trackpad) | slide the land, zoom |
| Ctrl or Cmd + 1..9, then 1..9 | groups |
| H, full stop, comma, backspace | hearth, idle person, idle hunter, last alarm |
| P, +, −, M, Esc or F10 | pause, speed, sound, menu |
| F5, F9, F11 (Cmd + S, O, F) | save, load, full screen (the game is also saved every morning, the last three are kept, and when you quit) |

### Without a mouse

Everything can be done from the keyboard. Touch an arrow key and a ring appears in the middle of the picture; it points
at whatever lies under it. Press `/` in the game to see this list.

| | |
|---|---|
| Arrows, with Shift | carry the ring over the land, faster |
| [ and ] | further away, closer |
| Q, W, E | choose all gatherers, all hunters, everyone |
| Tab, V | next person, next building |
| Space, twice, with Shift | choose what the ring is on, all of that kind in view, add or remove |
| N, Shift + N | point to berries, cattails, hazels, snares, trap pits, wood, stone, fish, carcasses, deer, caves, mammoths, boulders in turn; the next one of that kind |
| Return | send the chosen people there: go, gather, hunt, help, attack |
| B or D, a letter, Return | build, or dig and fence: the plan slides to the nearest ground that will take it. For a fence or a ditch Return where it begins, and again where it ends |
| Shift + a command's letter | read what it does and costs |
| Arrows and Return | choose in the menus |

So `Q`, `N`, `Return` sends all gatherers to the nearest berries.

## Under the hood

[Architecture](docs/ARCHITECTURE.md) · [Playtesting](docs/PLAYTESTING.md) · [Balance](docs/BALANCE.md) · [Laboratory](lab/README.md) · [History behind the rules](docs/HISTORY.md) · [Roadmap](docs/ROADMAP.md) · [What to build it with](docs/TECHNOLOGY.md)

Fonts: Alegreya and Almendra, SIL Open Font License (`assets/fonts`).
