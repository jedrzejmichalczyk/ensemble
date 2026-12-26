# Does the game keep its promises?

What the balance should be is written down in [promises.py](../lab/promises.py), so that it can be measured instead of felt. `lab/lab.py check --write` plays about 300 matches and fills in this table.
*Between* is where the true number lies, 19 times out of 20. *It seems* means that the number is on that side, but the range is not. How to read it, and how to change something: [the laboratory](../lab/README.md).

These are programs playing. A promise kept here says that the rules can keep it, not that a person feels it.

<!-- scores -->
Version 0.2.0, rules `e036f4dd238a`, valleys from number 1 on. Written by `lab.py check --write`; do not change it by hand.

| Promise | Is | Between | Should be | |
|---|---|---|---|---|
| A careful player loses none to three people in the first winter | 95.8 | 79.8 and 99.3 | 85 to 100 % | kept, it seems |
| A careless player loses somebody in the first winter | 100 | 86.2 and 100 | 80 to 100 % | kept |
| ... and may lose the tribe | 25.0 | 12.0 and 44.9 | 20 to 80 % | kept, it seems |
| Without any order a tribe does not live through the first winter | 95.8 | 79.8 and 99.3 | 90 to 100 % | kept, it seems |
| After a year and a half the tribe of somebody who stopped playing on the first morning is gone | 79.2 | 59.5 and 90.8 | 60 to 100 % | kept, it seems, but #8 is open |
| Quick hands are not worth more than a plan: three times the attention gives at most a fifth more people | 1.2 | 1.1 and 1.3 | 0.8 to 1.2 times | kept, it seems |
| Winter is the most dangerous season | 2.6 | 1.3 and 4.2 | 1.2 to 10 times the rest of the year | kept, but #15 is open |
| In the first year the wild and the cold bring people down, not the other tribe | 0.0 | 0.0 and 0.0 | 0 to 20 % | kept |
| Whoever only follows the day has too little wood when winter comes | 11.4 | 8.6 and 14.7 | 0 to 60 % of what it needs | kept |
| A looked-after tribe finds work | 12.9 | 11.3 and 14.4 | 0 to 20 % of the day idle | kept |
| Falling upon the neighbours on the first day, as well as strategies/rush.py can, does not win the game | 8.3 | 2.3 and 25.8 | 0 to 35 % | kept, but #10 is open |
| ... and costs people | 4.6 | 3.2 and 5.7 | 1 to 20 more dead | kept |
| Careful groups arrive one time in three | 26.0 | 18.3 and 35.6 | 20 to 50 % | kept, it seems |
| Who knows the mountain mostly arrives | 75.0 | 63.9 and 83.6 | 60 to 100 % | kept |
| Neither way over the mountains is best by far | 37.5 | 16.0 and 59.0 | 0 to 25 points between them | broken, it seems, known: #21 |
<!-- /scores -->
