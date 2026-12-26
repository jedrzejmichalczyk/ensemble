# Does the game keep its promises?

What the balance should be is written down in [promises.py](../lab/promises.py), so that it can be measured instead of felt. `lab/lab.py check --write` plays about 300 matches and fills in this table.
*Between* is where the true number lies, 19 times out of 20. *It seems* means that the number is on that side, but the range is not. How to read it, and how to change something: [the laboratory](../lab/README.md).

These are programs playing. A promise kept here says that the rules can keep it, not that a person feels it.

<!-- scores -->
Version 0.2.0, rules `09dac3ddd5ac`, valleys from number 1 on. Written by `lab.py check --write`; do not change it by hand.

| Promise | Is | Between | Should be | |
|---|---|---|---|---|
| A careful player loses none to three people in the first winter | 100 | 86.2 and 100 | 85 to 100 % | kept |
| A careless player loses somebody in the first winter | 37.5 | 21.2 and 57.3 | 80 to 100 % | BROKEN |
| ... and may lose the tribe | 37.5 | 21.2 and 57.3 | 20 to 80 % | kept |
| Without any order a tribe does not live through the first winter | 100 | 86.2 and 100 | 90 to 100 % | kept, it seems |
| After a year and a half the tribe of somebody who stopped playing on the first morning is gone | 66.7 | 46.7 and 82.0 | 60 to 100 % | kept, it seems, but #8 is open |
| Quick hands are not worth more than a plan: three times the attention gives at most a fifth more people | 1.2 | 1.2 and 1.3 | 0.8 to 1.2 times | broken, it seems |
| Winter is the most dangerous season | 0.6 | 0.1 and 1.5 | 1.2 to 10 times the rest of the year | broken, it seems, known: #15 |
| In the first year the wild and the cold bring people down, not the other tribe | 0.0 | 0.0 and 0.0 | 0 to 20 % | kept |
| Whoever only follows the day has too little wood when winter comes | 64.8 | 57.3 and 72.8 | 0 to 60 % of what it needs | broken, it seems |
| A looked-after tribe finds work | 15.5 | 14.0 and 17.1 | 0 to 20 % of the day idle | kept |
| Falling upon the neighbours on the first day, as well as strategies/rush.py can, does not win the game | 0.0 | 0.0 and 13.8 | 0 to 35 % | kept, but #10 is open |
| ... and costs people | 5.2 | 4.4 and 5.9 | 1 to 20 more dead | kept |
| Careful groups arrive one time in three | 24.0 | 16.5 and 33.4 | 20 to 50 % | kept, it seems |
| Who knows the mountain mostly arrives | 84.7 | 74.7 and 91.2 | 60 to 100 % | kept |
| Neither way over the mountains is best by far | 55.6 | 41.0 and 69.4 | 0 to 25 points between them | BROKEN, known: #21 |
<!-- /scores -->
