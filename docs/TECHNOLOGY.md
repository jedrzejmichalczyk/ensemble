# What the game should be built with

The question was: a scripting language as at Klei, a language of our own, a compiler of our own, or even assembly? Measured in December 2026, on four ordinary cores without a graphics card.

**In short:** the computer has time to spare, people do not. So nothing that makes the rules faster is worth much, and everything that makes a change quicker to try, safer to ship and
easier to understand is worth a lot.

| Idea | Decision |
|---|---|
| Assembly | no |
| A compiler of our own | no, but a better choice of compiler is free |
| Numbers and texts in files, read again while the game runs | **yes, first** |
| Saved games that outlive an update | **done** |
| A small language of our own for events | yes, with the first events, not before |
| Lua | not now; only if players shall write mods |
| "The day it was lost": the game finds the mistake | **yes, this one is ours** |

## 1. Speed: assembly and compilers

The rules are worked out 20 times a second, so each step may take 50 ms. A typical step takes **0.07 ms**, the slowest in a hundred 0.4 ms, the very worst 6 ms, with both tribes led by the computer.
One core could play 500 valleys at once.

The same three valleys, nine days each, all with the same result to the last bit:

| Compiler | Steps a second |
|---|---|
| GCC, usual settings (`-O2`) | 9,900 |
| GCC, everything it can (`-O3`, whole program) | 10,100 |
| GCC, for processors of the last ten years | 10,100 |
| GCC, after watching the game run (profile guided) | 10,400 |
| **Clang** | **15,100** |

RollerCoaster Tycoon was written almost entirely in assembly, [by one person](https://www.pcgamesn.com/rollercoaster-tycoon/code-chris-sawyer), for computers of 1999. It ran beautifully, and was tied to them: to bring it to other machines and to add to it,
[OpenRCT2](https://github.com/openrct2/OpenRCT2) wrote it again in C and C++, function by function. We run on Windows, Linux, Mac and in a browser from one text, and all four agree on every bit. Assembly would end that.
A compiler of our own would be years of work for less than what choosing Clang gives for nothing.

What can be slow is the picture. There the work is done by the graphics card, in shaders, and no compiler of ours would help. It has to be measured on real computers first ([roadmap](ROADMAP.md#from-here-to-a-real-game)).

*To do: try Clang for the Windows and Linux packages; keep GCC and MSVC in the tests, because four compilers that agree find mistakes that one hides.*

## 2. Numbers and texts in files

Today a hut costs 40 wood in `defs.h`, and 950 texts sit between the lines of code. Who changes that 40 waits 23 seconds for the compiler, begins a new game and plays until somebody builds a hut.
(A change in a single place of the code takes 3 to 5 seconds, which is quick. Nothing to repair there.)

- **Texts** go into one file per language. That is what translators need, and it lets somebody who is not a programmer make them better.
- **Numbers** (costs, times, strengths, the lands, the seasons) go into one file that the game reads again when it changes. Whoever tunes the winter sees it at once.
- The file is checked when it is read: an unknown name, a missing number, a hut without a roof is a mistake with a line number, not a strange game.
- Its fingerprint is written into every saved game and every recording, so a match is never replayed with other rules without a word.

Rules stay in C++. Mods that change numbers and texts come for free with this.

## 3. Saved games that outlive an update

A saved game was a picture of the memory with a number on it, and every change of the rules raised the number: 27 times, and each time all old games were lost. Now everything is saved
with its name, so that a new game can read an old file: what is unknown is skipped, what is missing gets its usual value. The recordings stay strict: they only fit the rules they were made with, and say which those were.
[How it works](ARCHITECTURE.md#saved-games). The names cost 3 KB in a file of 1.5 MB, and nothing in speed: a save takes 7 ms, loading one 30 to 90.

## 4. A language of our own, but a small one

Two neighbours with characters, years that differ, wolves at the fire: these are hundreds of small stories of the same shape. *When* something happens, *if* something is so, *then* somebody has to choose. In C++ each
is twenty lines in five files. In a language of its own it could be:

```
event a guest in the snow
  when   evening in winter, once in two years
  if     regard of neighbours > 20 and our fire burns
  say    "{guest} stands at the edge of the light. Their fire has gone out."
  choose "Come in"         -> guest stays until spring; regard + 30; food - 60
  choose "We have nothing" -> regard - 40; every {elder} remembers it
```

It can do little, and that is its strength. It has whole numbers only and no loops, so it can neither hang the game nor make two computers disagree. Every name is checked when it is read.
And because it is so simple, the computer can answer what no writer can: *does this ever happen? does anybody survive the second answer?* by playing a thousand valleys with it.
That is some hundred lines of code, not a compiler. It is only worth it once there are ten events that want to be written; the first three are written in C++, to learn what the language must be able to say.

## 5. Lua, as at Klei

Don't Starve is an engine in C++ with [the game itself in Lua](https://dontstarve.wiki.gg/wiki/LUA). It gave Klei two things: designers could change the game without programmers, and players could write mods, which keep it alive to this day.

One small rule for 200 people, the same in both languages, with the same result: 0.3 to 0.5 millionths of a second in C++, 22 to 29 in Lua, so **50 to 100 times slower**. That sounds worse than it is: a hundred such rules in each step
would still fit. What speaks against it now:

- We have the first of Klei's reasons only when more than one person makes this game. For numbers, texts and events, files do it more simply.
- All computers have to agree on every bit. Lua can do that with whole numbers, but it goes through a table in an order nobody promises. One careless line, and recordings, tests and later multiplayer break.
- 8,800 lines of tested rules would have to be written again, for the same game.

If players ask for mods that numbers and events cannot do, Lua can be added beside the event language, at the same few doors. The doors are what matters, and section 4 builds them.

## 6. The day it was lost

This is the invention that only this game can have cheaply. Every match is recorded and the same orders always lead to the same end, so every morning can be brought back, and the computer plays 500 times faster than life.

So when a tribe has died, the game can go back to each of its mornings, let the computer play on from there, and find **the last morning on which the tribe could still have been saved**. The elders then say it:

> *On the fourth morning you could still have been saved. On the fifth nobody could.*

It has been tried, with a tribe that gets orders only in its first 20 seconds. In 8 of 12 valleys it died, on day 5 to 8. In each of the eight there was one clear last chance: five times the morning of day 4, three times that of day 5.
Before it the computer always saved the tribe, after it never. To find out takes 13 to 23 seconds of one core, so about five on four, while the player looks at the names of the dead. (It is the day the first winter begins. The
winter itself is not where a tribe is lost, but where it notices.) A hard game is fair when one knows what one did wrong.
Don't Starve says how long you lived. We can say when you died.

The same machine works for us:

- **Overnight balance.** A thousand valleys a night, with leaders of different characters: is there one best way? which building does nobody need? which change made the north impossible? That last one happened while people learned to grow old, and
  only the measuring showed it ([the north](PLAYTESTING.md#what-the-north-should-be-like)).
- **Testers send a file, not a story.** The recording of an hour is one or two megabytes, and we can stop at the minute where they got lost.

## The order

1. Saved games that outlive an update, and a way for testers to send a recording.
2. Texts, then numbers, into files.
3. "The day it was lost."
4. Three events in C++, then the event language, together with the neighbour's character.
5. Lua only when somebody asks for it who would use it.
