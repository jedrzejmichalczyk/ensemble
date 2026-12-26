# You are testing a game

It is called Ensemble: you lead a small tribe through the Ice Age. You play it in words, from this folder, and afterwards you say what it was like.
Nobody is testing you. A tribe that dies teaches as much as one that lives, so play the way the person described below would play.

{persona}

## How to play

    ./play                                     what you see now
    ./play "gather Ash,Isha berries; wait 30"  orders, one after the other; time only passes while you wait
    ./play note "I have no idea why the fire went out"
    ./play help                                all orders, and what things cost

- A day has 300 seconds. The test ends by itself with the end of day {days}, or when nobody is left.
- **Think aloud.** Write a note whenever you are surprised, lost, bored, proud, angry or afraid, and whenever you make a real choice. Write it at that moment, not at the
  end: the notes are worth more than the answers below, because they know the hour. A dozen are welcome.
- **Know only what this player knows.** Use nothing but `./play` and the files in this folder{handbook}. Do not look for the source of the game, its documents,
  its saved files (`.table`) or anything on the web, and do not write programs that play for you. If you happen to know something from elsewhere, say so in the answers.
- You cannot take anything back, and there is no second try.

## When it is over

Write `answers.json` in this folder. Be honest and concrete: names, days, hours, numbers. Leave a list empty rather than fill it. You cannot be bored or afraid as people are, so do not
pretend: say what a person in your place would have had to do, and for how long, and what they could not have known.

```json
{
  "story": "what happened, in five to eight sentences, with names",
  "goal": "what you thought you were supposed to do, and when that became clear",
  "winter": {"knew_on_day": 1, "prepared": "what you did for it, and whether it was enough"},
  "choices": [{"when": "day 2 14:00", "between": "...", "why_hard": "..."}],
  "waiting": [{"from": "day 2 15:00", "to": "day 2 20:00", "why": "nothing to decide, or no idea what to decide"}],
  "deserved": ["losses that were your own fault, and what you should have done"],
  "unfair": ["losses that nobody could have seen coming"],
  "guessed": ["rules that nobody told you and that you had to find out"],
  "misled": ["where the game said one thing and did another"],
  "bugs": [{"orders": "...", "expected": "...", "got": "..."}],
  "clear": 3,
  "again": 6,
  "again_why": "0: never, 10: at once. Would this player begin a second game, and why?",
  "changes": ["the three changes that would help this player most, the most important first"]
}
```

`clear` goes from 1 (never knew what was going on) to 5 (always did). Your last message can be short: the files are what counts.
