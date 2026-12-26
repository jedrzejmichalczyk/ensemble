# The laboratory

It answers two kinds of question about the game, and keeps them apart:

- **What happens?** Programs play many matches by the real rules, and the laboratory says what may be concluded from them, and what may not.
- **What is it like?** Agents play one match as somebody in particular, think aloud, and answer questions. What they say is put beside what really happened.

Neither replaces people. Programs feel nothing, and agents are patient, read everything and have never been bored. They find what is broken, unclear or unfair before a person has to.

It needs Python 3.9, CMake and a compiler, and nothing else. It builds the game by itself.

```
lab/lab.py run plain leads rush                  strategies side by side
lab/lab.py compare leads leads:every=150         two of them, valley by valley
lab/lab.py compare leads --rules HEAD            the same player, under the rules of a commit and under those in your folder
lab/lab.py check                                 does the game keep its promises?
lab/lab.py arena newcomer 7                      a table for an agent; then lab.py review FOLDER
lab/lab.py facts last.match                      what happened in a match that somebody played with the mouse
```

## To change the balance

1. **Say what is wrong in numbers**, before you change anything. If there is no promise about it in [promises.py](promises.py), write one.
2. **Change one thing.** Two changes at once cannot be told apart.
3. `lab.py compare plain --rules HEAD`, and the same with a strategy that lives from what you changed. Both sides play the same valleys, so luck largely cancels out.
4. **Try it in valleys you have not looked at**: `--first 1001`. Whoever tunes a number until 24 valleys look right has tuned it to those 24.
5. `lab.py check`: has anything else broken?
6. Keep it or throw it away, and write down which, with the numbers. What did not work is worth knowing as well.
7. If it changes what people see or have to decide, let an agent play at a table, and then a person.

## What it says, and what it does not

- `5/12 (19-68%)` means: five of twelve, and the truth is most likely between 19 and 68 percent. With twelve valleys one knows very little.
- **`cannot tell` does not mean `the same`.** Look at the range beside it, and take more valleys (`--seeds 48`) if it is too wide for your question.
- `chance` is already corrected for looking at sixteen numbers at once.
- `kept, it seems` and `broken, it seems`: the number lies on that side, but its range does not.
- A strategy that loses proves nothing. Perhaps it is played badly. One that wins too easily proves a lot.
- A match is remembered in `lab/.cache` and played again only when the rules, the strategy or `ensemble.py` change. That folder can be deleted at any time.

Two tests keep the laboratory honest: the same strategy against itself has to come out as `the same`, and a change made on purpose has to be found.
Both have been tried: with winter fires that eat five armfuls instead of three, 16 valleys showed four times as many fires going out, more cold and more people falling, and nothing about the measures that should not change.
`tests/lab_tests.py` runs with all other tests.

One lesson is worth passing on. A leader who gave orders every 60 seconds and one who did so every 61 came out quite different. The computer player looked at some things only at certain seconds
of the clock, and one of the two always missed them. If a number changes when nothing that matters has, look for something like this first.

## Strategies

A file in `strategies/` with a function `play(m, ...)`; what comes after `m` can be set from outside: `leads:every=150,how=calm`. `m` is a [Match](ensemble.py): it takes the same orders as
`playtest`, knows what the screen would show and nothing else, and lets time pass only with `m.wait`.

| | |
|---|---|
| `asleep` | does nothing at all |
| `plain` | a sensible newcomer with the handbook and no tricks |
| `leads` | the computer's own player, asked for orders every so many seconds |
| `rush` | hunters into the neighbours' camp on the first day |
| `guide` | twelve ways to lead a group over the mountains |
| `sleepless` | nobody sleeps in the winter nights, all cut wood; by day it plays like `plain`, or with `led=true` the computer leads |
| `robber` | ... and in the middle of the winter three hunters rob the neighbours |

The most useful one is always the next one: the cheap trick that nobody has tried yet. If it beats `plain` by far, the game has a problem.

Give a trick a fair opponent, one that differs in nothing but the trick. `sleepless:led=true` looks twice as good against `leads`, which looks up once a minute, as against `leads:every=10,lead=10`, which looks all day. And if a trick needs preparation,
play the preparation alone as well: `robber:go=false` trains the hunters and stays at home.

## Players

A file in `players/`: whether they have read the handbook, what the test is for, and who they are. `_brief.md` is what all of them are told: how to play, to think aloud, and what to answer at the end.

| | |
|---|---|
| `newcomer` | knows nothing but what the game says. Does it explain itself? |
| `planner` | reads everything, reckons ahead. Can somebody who does everything right bring all through? |
| `impatient` | looks up every two minutes. Do they learn why they die? |
| `keeper` | plays for the people. Do they become somebody? |
| `sceptic` | believes nothing. Where can the rules be got round? |

`arena` lays a table in a folder outside of the repository, so that the source is not within reach, and says what to tell the agent. Any agent that can run a program in that folder will do. `lab.py agents newcomer:7 sceptic:7` lets `claude -p` play instead;
that uses your account.

A test costs an agent about 80 calls and six days of the game take it five to ten minutes. When you read the answers:

- **Believe the notes more than the answers, and the facts more than both.** Every claim can be looked at: `playtest replay TABLE/.table/game.match TICK FILE` brings the moment back, and `ensemble --load FILE` shows it.
- What two different players trip over by themselves is worth more than ten good ideas of one.
- An agent does not know what is fun. It does know where it waited, what it had to guess, and where the game said something else than it did.

In a recording, orders that the computer's leader gave for a strategy (`m.lead`) count as orders of the player: it does not know the difference.
