# Ensemble

A real-time strategy game about the first people, written in C++20 with its own engine.

It plays like the Age of Empires you remember: the same fixed camera, the same clicks, villagers who chop and
forage. But a tribe is not an army. Everyone has a name, the night is cold, the fire has to be fed, and when
somebody dies there is a cairn on the hill and the axes swing slower for a while.

![The known world is a small painted patch on a cave wall](docs/valley.png)

Land you have not explored is bare cave wall, covered in paintings. Scouting paints the valley onto the rock.

| Night | Winter |
|---|---|
| ![Night](docs/night.png) | ![Winter](docs/winter.png) |

Work is something you watch. A tree is notched, sheds its low boughs, leans, creaks and falls, and only then gives
wood. A fisher wades in, stands dead still, strikes, and sometimes misses:

![Spear fishing, frame by frame](docs/fishing.png)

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

## How to survive

- **Fire first.** The hearth burns wood, faster at night. Without wood it dies, and the cold comes in.
- **Cook.** Meat and fish arrive raw. A fire turns them into food. Eaten raw, they make people ill.
- **At dusk everyone eats.** If there is not enough, the tribe is weak until the debt is paid.
- **Stay in the light.** Wolves, cave lions and bears avoid fires. Campfires are cheap; put one where you work.
- **Go to the fallen.** Someone at zero health has collapsed, not died. Whoever reaches them within 45 seconds can
  save them. Then they need rest, by a fire or a hut.
- **Children take time.** They pick berries until they are grown. A hunter is a grown gatherer whom you teach.
- **Winter comes on day four.** Have hides, huts and wood by then.

| | |
|---|---|
| Left click, drag, double click | choose people |
| Right click | go, gather, hunt, help, build |
| B | build |
| A, S, R | attack-move, stop, rest |
| Arrows, screen edge, middle drag, wheel | camera |
| Ctrl+1..9, then 1..9 | groups |
| H, full stop, comma, space | hearth, idle gatherer, idle hunter, last alarm |
| P, +, −, F11, Esc | pause, speed, full screen, menu |

## Under the hood

[Architecture](docs/ARCHITECTURE.md) · [Roadmap](docs/ROADMAP.md)

Fonts: Alegreya and Almendra, SIL Open Font License (`assets/fonts`).
