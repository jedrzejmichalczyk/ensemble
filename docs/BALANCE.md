# Does the game keep its promises?

What the balance should be is written down in [promises.py](../lab/promises.py), so that it can be measured instead of felt. `lab/lab.py check --write` plays about 300 matches and fills in this table.
*Between* is where the true number lies, 19 times out of 20. *It seems* means that the number is on that side, but the range is not. How to read it, and how to change something: [the laboratory](../lab/README.md).

These are programs playing. A promise kept here says that the rules can keep it, not that a person feels it.

<!-- scores -->
Version 0.2.0, rules `85e1298c5edf`, valleys from number 1 on. Written by `lab.py check --write`; do not change it by hand.

| Promise | Is | Between | Should be | |
|---|---|---|---|---|
| A careful player loses none to three people in the first winter | 100 | 86.2 and 100 | 85 to 100 % | kept |
| A careless player loses somebody in the first winter | 87.5 | 69.0 and 95.7 | 80 to 100 % | kept, it seems |
| ... and may lose the tribe | 41.7 | 24.5 and 61.2 | 20 to 80 % | kept |
| Without any order a tribe does not live through the first winter | 100 | 86.2 and 100 | 90 to 100 % | kept, it seems |
| After a year and a half the tribe of somebody who stopped playing on the first morning is gone | 75.0 | 55.1 and 88.0 | 60 to 100 % | kept, it seems, but #8 is open |
| Quick hands are not worth more than a plan: three times the attention gives at most a fifth more people | 1.1 | 1.0 and 1.2 | 0.8 to 1.2 times | kept |
| Winter is the most dangerous season | 1.5 | 0.7 and 3.1 | 1.2 to 10 times the rest of the year | kept, it seems, but #15 is open |
| In the first year the wild and the cold bring people down, not the other tribe | 0.0 | 0.0 and 0.0 | 0 to 20 % | kept |
| Whoever only follows the day has too little wood when winter comes | 13.2 | 10.5 and 16.2 | 0 to 60 % of what it needs | kept |
| A looked-after tribe finds work | 12.4 | 11.1 and 13.8 | 0 to 20 % of the day idle | kept |
| Falling upon the neighbours on the first day, as well as strategies/rush.py can, does not win the game | 4.2 | 0.7 and 20.2 | 0 to 35 % | kept, but #10 is open |
| ... and costs people | 5.5 | 4.9 and 6.0 | 1 to 20 more dead | kept |
| Careful groups arrive one time in three | 20.8 | 13.9 and 30.0 | 20 to 50 % | kept, it seems |
| Who knows the mountain mostly arrives | 81.9 | 71.5 and 89.1 | 60 to 100 % | kept |
| Neither way over the mountains is best by far | 44.4 | 27.8 and 61.1 | 0 to 25 points between them | BROKEN, known: #21 |
<!-- /scores -->
