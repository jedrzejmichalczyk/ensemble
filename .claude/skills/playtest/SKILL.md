---
name: playtest
description: Test or balance Ensemble by playing it. Use when somebody asks whether the game is fair, fun, too easy or too hard, wants a number in the rules changed, reports that something in a match looks wrong, or wants agents to play it before people do.
---

Read `lab/README.md` first. It has the commands and what their answers mean.

**A question about numbers** ("is winter too hard?", "what if fires ate less?"): do not guess and do not play one match. Follow "To change the balance" there. Say what you expect before you measure. Report the range, not only the
number, and say "cannot tell" when that is the answer. Changes of the rules are the owner's to decide: measure them, show them, and ask, unless you were told to go ahead.

**A question about what it is like** ("do people understand it?"): lay a table with `lab.py arena PLAYER VALLEY` and let an agent play that has not seen the source or this conversation. Tell it what `arena` prints, nothing about what you hope to find. You have read the code, so
do not play yourself and call it a test. Each table costs an agent some 200,000 tokens, so agree with the person how many before you start any. Two different players in the same valley tell more than the same one twice.

**Then check what they say.** Read `lab.py review FOLDER`. For every bug and every "unfair", go to the recording and find out what really happened (`playtest replay`, or a few lines of C++ with `Journal::replay` and a watcher). Sort the findings:

1. *The game is wrong, or silent about something that hurts*: mend it, with a test in `tests/` that would have found it.
2. *Only the text version is wrong* (`tools/text.h`): mend it, or the next agent trips over it as well.
3. *A rule that could be better*: write it down with what both players did, measure it if it can be measured, and leave the decision to the owner.
4. *The agent was mistaken*: say so. If two are mistaken in the same way, it belongs under 1.

**Looking for the cheap trick:** write a strategy in `lab/strategies/` that does one thing to excess, and compare it with `plain`. If it wins, that is a finding. Keep the file: from then on it guards against the trick.

After a change of `src/sim` or `tools`: `ctest --test-dir build -j 4`, then `lab.py check --write`, and look at what changed in `docs/BALANCE.md`.
