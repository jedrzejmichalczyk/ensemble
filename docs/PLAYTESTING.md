# Playtesting without a mouse

`playtest` is the real game in text: the same rules, the same rival, the same fog of war. Each call loads a saved
game, carries out orders, lets time pass and saves again, so an agent (or a patient person) can play a whole match
from a shell and say what it was like.

```
playtest new game.sav 3
playtest game.sav "gather Ash,Isha berries; build Vek hut; wait 30"
playtest game.sav "help Tamsin Ash; wait 10; look"
ensemble --load game.sav --shot now.png        what that moment looks like
playtest balance 8 7                           8 valleys, 7 days, computer against computer
playtest new trek.sav 3 crossing               a journey over the mountains; then "pack wood; move all 45,80; wait 20"
playtest cross 12                              twelve groups under each of twelve leaders: who arrives, who dies, of what
atlas crossing 3 land.png                      a whole land in one picture, with both ways and the caves
```

`playtest --help` lists every order. `wait` stops early when something bad happens, so a player can react.
Everything typed is kept in `game.sav.log`.

## What a playtest should tell us

Play as a newcomer who has read only the README, never the source. Then report:

1. **Story.** What happened, day by day, with numbers. Who died, of what, and whether it could have been prevented.
2. **Decisions.** When was there a real choice? When was there nothing to do but wait?
3. **Fairness.** Which losses felt deserved, which arbitrary?
4. **Rules nobody told you.** What had to be guessed?
5. **Bugs.** With the save, the order and the expected result.
6. **The three changes** that would improve the game most.

## What the crossing should be like

The leaders are in `tools/leader.h`. They give the orders a player could give, but know the way perfectly, so people will do worse.
With 12 worlds each (December 2026):

| Leader | Arrive |
|---|---|
| careless: marches at once or in winter, never stops | 4 of 36, usually with one or two left alive |
| careful over the pass, but at the wrong hour | 5 of 24 |
| sleeps below the pass, crosses at first light | 27 of 36, mostly with everybody alive |
| careful through the gorge | 18 of 24 |

The aim was that careful groups arrive one time in three. How far a person falls short of the script has to be seen.

## What we are aiming for

From the owner's two issues:

- Losing one person is a tragedy. A careful player should lose none to three people in the first winter.
- A careless player should lose people, and may lose the tribe, in the first winter.
- The wild and the cold are the enemy for the first days. The other tribe comes later and is not the main killer.
- Bringing up a child is a commitment, not a production line.
- Fire, cooked food and warmth decide who lives.
