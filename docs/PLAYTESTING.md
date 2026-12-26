# Playtesting without a mouse

There are two ways to learn something about the game before people play it, and [the laboratory](../lab/README.md) does both. Programs play hundreds of matches, and it says what follows from them: whether the game keeps
[its promises](BALANCE.md). Agents play one match as somebody in particular, and it puts what they say beside what really happened. Both use the game in text, which is what this page begins with.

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
playtest north 16 0                            sixteen tribes go north, each when it is ready; with "rash" at the end they go after every winter, ready or not
atlas crossing 3 land.png                      a whole land in one picture, with both ways and the caves
```

`playtest --help` lists every order. `wait` stops early when something bad happens, so a player can react.
Everything typed, and everything answered, is kept in `game.sav.log`. The match itself is recorded in `game.sav.match`: `playtest facts game.sav.match` tells what happened in numbers, and does the same with `last.match` of the real game.
A program can play over a pipe with `playtest serve`; `lab/ensemble.py` does it from Python.

## What a playtest should tell us

`lab.py arena` lays a table for an agent: the game, what this player may know, who they are, and what to answer. It asks for:

1. **Story.** What happened, day by day, with numbers. Who died, of what, and whether it could have been prevented.
2. **Decisions.** When was there a real choice? When was there nothing to do but wait?
3. **Fairness.** Which losses felt deserved, which arbitrary?
4. **Rules nobody told you.** What had to be guessed?
5. **Bugs.** With the save, the order and the expected result.
6. **The three changes** that would improve the game most.

### What the first two said

December 2026, valley 7, hard winter, six days. The *newcomer* knew only what the game says at the beginning, the *planner* had read the handbook. Both brought everybody through the winter and lost only Horn, who died of old age. Two matches prove
nothing about the balance. But both players tripped over the same things. What they said about faults has been looked up in the recordings and in the rules.

Mended since:

- A falling tree took 390 of the hearth's 700 without a word, and later broke a stockpile. Neither player ever learned what it was. Now both screens say so.
- A shoal nine steps from the camp lay behind trees. Three times somebody was sent there and came back with "no more fish nearby"; the player even learned to make hooks for it. In 31 of 200 valleys a shoal near the camp is cut off like that. Now they say that they cannot get there.
- "Campfires are cheap", said the handbook. One campfire raised the wood for a winter day from 642 to 936 (272 to 395 since the fires eat less, see [below](#what-the-owner-found)). Handbook and button now say what it eats.
- The text version did not say who is old, which the screen does. It called people at the meeting fire "threatening", and said that a winter day burns 0 wood whenever no time had passed.

To be decided, for these are questions of rules:

- **A campfire cannot be put out.** Both wanted to, before the winter. The planner sent somebody to tear it down.
- **Winter nights are spent sending the same people back to the trees** every half minute, because they sit down at the fire by themselves. The newcomer counted two waits of two minutes like that, and named it as one of two things that would keep them from playing again.
- **Rest is for wounds, not for the cold.** The planner sent seven freezing people to rest, and after 16 seconds they were at the trees again, colder than before: by day, whoever is not hurt or ill gets up at once. The button says "until healed", so it keeps its word, but
  nobody expects it. It is not enough to let them lie until they are warm, or a tribe whose hearth is out would stay in bed and freeze instead of fetching wood.
- **Going north comes as a shock**: no word about how little people can carry before it is too late. All the food and two thirds of the wood were gone.

What stayed with both, without having been asked for it, was Horn's last evening, with everybody at the fire. "It is the best moment of the game and the only loss."

### What the next three said

The same month, valley 11, on the same game. The *impatient* looked up seldom, the *keeper* played for the people, the *sceptic* looked for holes. All three had eleven people alive at the end. Two lost only old Tavi, to age; the sceptic lost nobody.
How clear the game was: 3, 4 and 4 of 5. Whether they would play again: 7, 8 and 7 of 10. What has been mended since stands [further down](#mended-after-these-five).

**One thing all five players ran into: the winter nights.** An order keeps people up for 45 seconds. Whoever gives it again and again has a second working day, and has to click all night for it. The sceptic called it the trick that carried the whole game. So it became a strategy
and was played in 24 valleys, seven days, against the same player who lets them sleep (all differences beyond chance unless it says otherwise):

| | simple player sleeps | works at night | strong player sleeps | works at night |
|---|---|---|---|---|
| wood when the winter comes, % of what it needs | 17 | 53 | 12 | 31 |
| times a fire went out | 6.2 | 0 | 7.2 | 0.5 |
| times somebody was brought down | 15.7 | 2.9 | 6.9 | 4.5 (cannot tell) |
| people at the end | 10.8 | 10.2 (cannot tell) | 12.0 | 11.8 (cannot tell) |

It does not save more people, but it makes the winter tame, and it is the dullest part of the game. The rule rewards what nobody enjoys.

**The other trick does not hold.** The sceptic robbed the neighbours in the middle of the winter, brought home 716 goods in two raids, and called one of them worth more than three days of berries. The neighbours do have at most one spear among some fourteen people until day 7, in all of 24
valleys. But when a program does the same, it sets off in 21 of 24 valleys and brings something home in 4 (374 at best); 18 people die by the spear, and a tribe loses 3.5 people instead of 0.9 (1.8 if the hunters are only trained and stay at home). A person who picks the moment will do better than
the program. It is a gamble all the same, not a hole. One match could not show that.

Faults that were looked up and are real. They can be mended without touching the rules:

- A second *call to the fire* takes the first one back. The button on the screen says so by its name, the text version said "ok: call" both times. It cost the keeper Tavi's last evening.
- Asked whether two people may live together, one can be offered three answers of which only "no" is open. The screen greys the others out, the text version does not.
- Told to do what a child cannot do, a child does nothing, and nobody says so.
- The text version does not say who goes to learn hunting or carries a gift (once it was the oldest, 69 steps through the snow), when a beast in sight has died, or that the first hearth in the north costs only what one has. It says the neighbours are known on day 4; it is day 3.
- When the hearth of the neighbours falls, nobody says a word. They live on without it, so the game is not won, but it looks like a fault.
- The handbook: a bear in its cave has to be killed also when it sleeps; fewer than ten people are spared only if they are also the smaller tribe; after a raid some do come to the meeting, if they have many young people without a partner.

Questions of rules, besides those above:

- Going north: the impatient was as surprised as the newcomer. The three children the sceptic had paid for were never born; the food is given back, but then there is more of it than they can carry.
- Those who carry something and are told to do something else drop it, and it is gone.
- A gift is welcome even while one's own people tear down the hearth of those who get it.
- Children gather from the hour they are born, at half the speed. To the sceptic that made a child "a trade, not a commitment"; the aim says "a commitment, not a production line". Not measured yet.
- *Meet* sends everybody who has nobody. One cannot choose, and never hears what became of the one who was not allowed to stay.

Where the players were wrong: loaded thieves *are* slower, by 15 in 100. The lost sleep in summer was no trick, for in the short nights people work on by themselves.

### The first who played on

Valley 23, twelve days, on the same game: a *planner* with the handbook and a *newcomer* without. Nobody had played beyond day 7 before. The planner ended with 30 people in the valley, the newcomer with 22 in the last trees, 66 degrees north. Each lost only old Esk. Clear: 4 and 3 of 5;
again: 7 of 10 from both. Both had been started by an agent whose notes mention the marriage meeting, so what they say about discovering it counts for less.

**The second year is easier than the first.** The newcomer "never felt in danger" in the new land, the planner had more than enough from noon of day 10 on: 2071 wood where the first winter had begun with 549. More hands, coats and what is known all add up, and nothing grows against them.

**People can be shut in.** The newcomer's lodge closed the last way out for two people on the morning of day 10, and nobody noticed. After the knapping floor there were four in the afternoon, and seven a day later, until the tribe went north. Nothing checked for it, and nothing that stands can be taken down.
Where the computer builds it does not happen (24 valleys, nine days, both camps), because it leaves gaps.

**Meetings come to nothing, and nobody says why.** Three of the seven in these two games. Played by the computer on both sides, 24 valleys, twelve days:

| Day | 3 | 6 | 9 | 12 | together |
|---|---|---|---|---|---|
| meetings where nobody found anybody | 4 | 4 | 16 | 2 | 26 of 96 |

In 11 of the 26 only daughters or only sons had come from both sides, in 7 one tribe had nobody to send. In the other 8 there were two who would have suited, but they never sat at the fire together: a beast had scared one of them off, or they had got stuck on the way (see below). Two small tribes are too few to find somebody every time, which is what larger gatherings were for. And the place is chosen anew each time: in 8 of 24 valleys it
moves by more than ten tiles, once by 56. The autumn meeting, the ripe nuts and the herds all fall on the last morning before winter; four players name that among their hardest choices, and the sceptic called it the best in the game.

**Going north is still decided blind.** Both newcomers and the impatient say so. 627 food became 310, 106 flint became 10. The price list says a hearth costs 300 wood and 100 flint, the first one there takes 60 wood; the newcomer stayed three hours to gather flint for it. And one arrives at 7:12 whenever
one leaves, so leaving just after midnight costs a day.

**Campfires that cannot be put out** cost the planner some 1,200 wood in the first winter. That is the third player who wanted to and could not.

### Mended after these five

Two faults that no player had named were found while looking up what they did say:

- **People leaned against each other for ever.** Whoever works could not be moved, and pushed everybody else back. Two or three at work around a bush were a wall, and who came between them stood there until they gave up. In 24 valleys and six days somebody stood still for two seconds and more 1,386 times on the way to
  work or home, and 120 times the way home was given up; now it is 254 and 26. It turned up because a guest never arrived at a meeting. Nobody lives better or worse for it that could be measured (24 valleys, nine days). Of the 96 meetings 24 instead of 26 come to nothing, 19 of them because too few had come.
- **A tribe that the computer led north could freeze beside two hearths.** When a wolf called everybody away from the first one, it paid for a second, until there was no wood for either. Found because it became 2 of 12 when the walking changed; now it goes back to what it has begun, 0 of 36.

And what they had named:

- A building that would close the last way out for people or for a house is refused, on the screen it is drawn in red. Of the 64 building orders in four recorded games it would have refused two, both of the newcomer and both rightly.
- A campfire can be moved. It costs nothing but the way, and the old one burns until the new one does. It still cannot be put out.
- When a meeting ends with nobody, everybody reads why. When somebody sees the neighbours' hearth fall, it is told. Children who are told to do what they may not do say so. At thirty people nobody is told to build another hut any more.
- Before going north, screen and text say how much can be carried, how much there is, when one arrives and what the first hearth takes. On the screen the page about the north also covered the reason why one cannot leave yet.
- The text version tells a call from taking it back, which answers to a marriage are open and why, who goes to learn the spear or carries a gift, when a beast is dead, and which shoals nobody can get to. The nearest deer is now the nearest to the hunters, wood can be fetched from a place one names, and what it builds without being told where leaves a way round.
- The handbook, in the three places where it was wrong.

Not touched then, because these are questions of rules: work at night in winter, putting fires out and taking buildings down, what a new order does to a load, how easy the second year is, and the meeting itself. Two of them have been answered since:

- **Fires can be put out and buildings taken down.** Three players had wanted to. It is work, a third of the time that building takes, and the material comes back: hides, bones and flint whole, wood by two thirds, and what a fire has not burnt. Tried with 2,160 orders at random (build, move, take down, stop, again) in six valleys: no wood was ever made
  out of nothing. The first version could be cheated in three ways, all found by rereading: stopping just before the end and beginning anew, taking down a fire that was being moved, and taking down later what had been cheap on the march.
- **The meeting has a place.** It was chosen anew each time; now every valley has one, with a landmark, marked on the map from the first day. On the morning of the day before both screens remind you and ask who goes, and the chosen set out by themselves. While measuring that, more than half of the chosen had found a partner at home on the very evening before.
  Now those who are to go wait (12 of 12 valleys set out, before it was 4).

Still open: night work, loads, the second year, and whether other groups should come to the meeting as well.

### What the owner found

After the first evening with the game (December 2026) came three remarks. All three were right, and together they turned the winter round.

**"It is really hard to build up a wood reserve in winter. Is the wood wet?"** No: wood is never wet in this game, and it does not run out either, with about twenty trees within twelve steps of a hearth. The fire simply ate twice what five people can bring.
Twelve valleys, five grown people who do nothing but fetch wood by day and sleep at night, armfuls in the first winter day:

| | brought | the hearth burned then | burns now |
|---|---|---|---|
| bare hands | 280 | 643 | 272 |
| axe and baskets | 372 | 643 | 272 |

Two fifths of the day they sleep, a tenth they eat, three tenths they chop and a sixth they walk. Now a hard winter burns a quarter more than a gentle one instead of three times as much. Five people keep the hearth going with bare hands, and with axe and baskets they put a hundred armfuls by
each day. What sets the two kinds of winter apart now is the cold: in a gentle one people get cold half as fast.

**"It is not that easy to die without wood."** It was not. Without a stick of wood through two winter nights 11 to 12 of 13 people lived, if they wore furs or coats. They fell some sixty times, and were picked up again sixty times; besides, sleep healed as well in the snow as in a warm hut. So:

- People get cold half again as fast in the open, and a hut without a fire keeps off a fifth of the cold. Before it was more than half.
- Who freezes loses health up to twice as fast as before, and who has fallen from the cold dies within 30 seconds. Nobody can help where they lie. A friend carries them to a fire, and there they come round.
- Sleep heals as before in a warm hut, less by the fire, and hardly at all in a cold one.
- Who gets cold goes home while the warmth still lasts for the way.

Without wood now all twelve tribes die, whatever they wear, and nearly everybody already in the first night. The first person dies after half a day to a day.

**"People vanish into the hearth to sleep."** Who finds no bed in a hut now lies down round the fire under a fur, in plain sight.

The computer had to learn it as well. Under the new rules 5 of 48 tribes that it looked after all the time died in the first winter; not one had under the old. It cut its wood with bare hands, and in the snow half its people looked for food although there was enough until the thaw.
Now it learns the axe first, puts wood by from the second day of summer, cuts wood in winter instead of looking for food it does not need, and sends nobody back to a wood where wolves are about. All 48 live.
So the winter has become easier for whoever thinks of wood, and stays deadly for whoever does not (24 valleys, until the first winter is over):

| The computer looks after the tribe | Tribes lost | People at the end, on average |
|---|---|---|
| once a minute | 0 of 24 | 12.0 |
| every two and a half minutes | 0 of 24 | 10.0 |
| only in the first 20 seconds | 11 of 24 | 2.5 |

A tribe that is told on the first morning who gathers what, and then never again, needs two woodcutters: with one it dies in 12 of 12 valleys, with two in none. In a gentle winter one is enough in 11 of 12.

**For the owner to decide.** The danger has changed its nature: with wood everybody lives, without it everybody dies. That breaks two promises on [the scorecard](BALANCE.md). A careless player loses somebody in 38 of 100 valleys, where 80 or more were wanted, and then loses all of them; and for whoever looks
after the tribe winter is no longer the most dangerous season. A hungrier fire does not mend it: with 140 or 155 in 100 of the gentle one instead of 125, 12 and 13 of 24 abandoned tribes die instead of 11, but the reserve of the five woodcutters shrinks from a hundred armfuls a day to 60 and 40. If winter is to be more dangerous
for those who have wood, the danger has to come from somewhere else: from work outside in the frost, from storms, from hungry beasts.

Two things followed from the cold: nobody sets out cold for the meeting in the frost of the morning, and on a march people wear everything they have and walk themselves warm, or no group would come over the mountains.

After the second evening it was not about the rules but about what one sees. Each time there was something to measure:

| The owner said | What it was | Before | Now |
|---|---|---|---|
| "Walking backwards sometimes looks strange" | Whoever had to go right about did not turn: looking one way and going the other cancelled out. Whoever had somebody in the way was shoved backwards. And the legs always went forward | 3.9 % of all steps, up to 3.6 seconds on end | 0.5 %, under a second. Who really gives ground has steps for it, and for going aside |
| "The small portraits sometimes shake" | A portrait was painted where the person was just then, and the picture ran after them. The small ones were painted by turns, a few times a second | the head jerks by 10 pixels, 45 % of the time it is out of the picture | by 0.003 pixels; never |
| "Sometimes there is a black screen" | Two things, both in the pictures of the great moments, and we do not know yet which of them it was. Clicked away before it was lit, such a picture was nothing but black. And the fires in them could give a pixel that is no number, which the glow then spreads: broken on purpose, on a graphics card that lets it through | 2 seconds of black; 44 % of the picture black | it waits for a quiet moment, and cannot be skipped unseen; 0 % |
| "The gift for 60 food says nothing, every button should" | Only the arrival of a gift was told. More than a dozen kinds of order were carried out without a word | | every button lights up, is heard and is answered at once |

Only the first of them touches the rules, and it did not move the balance. On [the scorecard](BALANCE.md) the promise about quick hands went from *kept* to *broken, it seems*, so it was measured again in 96 valleys instead of 24: 1.2 times as many people, between 1.2 and 1.3, under
the old rules as well as under the new. It had always stood right on the limit.

## What the crossing should be like

The leaders are in `tools/leader.h`. They give the orders a player could give, but know the way perfectly, so people will do worse.
With 12 worlds each (December 2026):

| Leader | Arrive |
|---|---|
| careless: marches at once or in winter, never stops | 10 of 36, usually with one or two left alive |
| careful over the pass, but at the wrong hour | 1 of 24 |
| sleeps below the pass, crosses at first light | 31 of 36, with four of five people alive |
| careful through the gorge | 10 of 24 |

The aim was that careful groups arrive one time in three. How far a person falls short of the script has to be seen.

## What the winter should be like

The tables of this section were measured before there was a laboratory, by a computer player that was asked for orders at fixed intervals. It looked at some things only at certain seconds of the clock, and an interval could hit or miss all of them. So the
rows say less about the number of orders than they seem to. [What holds today](BALANCE.md) is measured without that mistake.

In hard winters a fire ate three times the wood of a gentle one then; [today it is a quarter more](#what-the-owner-found). Bots played the first seven days, some of them slower than any person (December 2026):

| Player | Tribes lost, gentle | Tribes lost, hard |
|---|---|---|
| gives everybody work on the first morning, then nothing | 1 of 12 | 23 of 24 |
| gives orders every two and a half minutes | 4 of 12 | 12 of 24 |
| gives orders once a minute | 0 of 12 | 8 of 24 |
| ... and saves wood from the second day of summer on | not tried | 1 of 24 |
| gives orders all the time | 0 of 12 | 0 of 12 |

So it is not quick hands that save a tribe, but thinking of winter in time. Four times the wood was tried and thrown out: even those who saved wood sat by a
cold hearth for a third of the winter. The price is time: the bots reach the Tool Age after 31 minutes instead of 22. Bots know neither fear nor
boredom, so people have to say whether it is fair.

When a tribe dies in its first winter, it is lost earlier than one thinks: [the last morning on which the computer could still save it](TECHNOLOGY.md#6-the-day-it-was-lost) is that of day 4 or 5.

Families changed births, not the odds. A mother has her hands full for a while, so a tribe has about 15 children in nine days instead of 18, and 20 people instead of 21. Asked for
orders once a minute, today's bot (which saves half of the winter's wood) lost 3 of 24 tribes with families and 2 of 24 without; left alone after the first 20 seconds, 12 and 11.

Then the winter nights became as long as they are at 50 degrees north: fifteen and a half hours out of 24. Hours of work are lost, wood is not, because the fires were already counted by the
winter day. The same bot, 24 tribes, seven days:

| Orders | Tribes lost | People at the end, on average |
|---|---|---|
| every 20 seconds | 1 of 24 | 11.5 |
| once a minute | 4 of 24 | 6.8 |
| every two and a half minutes | 9 of 24 | 3.9 |
| only in the first 20 seconds | 13 of 24 | 2.3 |

And with people who grow old and marry the neighbours (five seconds of orders each time):

| Orders | Tribes lost | People at the end, on average |
|---|---|---|
| every 20 seconds | 0 of 24 | 12.8 |
| once a minute | 0 of 24 | 11.4 |
| every two and a half minutes | 3 of 24 | 8.0 |
| only in the first 20 seconds | 16 of 24 | 1.2 |

Measured in the same way, the rules from before lost 0 of 24 with orders once a minute and 13 of 24 with none. The computer has learned to put its idle grown people to work in winter, so who plays is a little safer, and who does not play dies more often.

## What the north should be like

Each land has to ask more than the last, and preparation has to decide, not luck. Sixteen tribes went north, led by the computer, for ten years at the most (December 2026, with people who grow old). *Prepared* means: sewn clothes before
leaving the valley, stone lamps and fur coats before going beyond the thin woods, at least 14 people of whom no more than a third are old, something to burn, and an early start in the year. *Rash* means: on after every winter, ready or not.

| Land | Prepared: came | lived through the first winter there | Rash: came | lived through the first winter there |
|---|---|---|---|---|
| The valley, 50° | 16 | 16 | 16 | 16 |
| The thin woods, 58° | 16 | 16 | 16 | 14 |
| The last trees, 66° | 12 | 12 | 14 | 11 |
| The bare land, 72° | 11 | 10 | 8 | **none** |
| The end of the land, 78° | 2 | 2 | none | |

So whoever is prepared lives through nearly every winter, and whoever is not dies at 72 degrees at the latest. But the way has become long: a tribe waits three or four years in the thin woods until the children of its many old people have grown up,
and only two of sixteen had seen the last land after ten years, which is five hours of play. People may find a quicker way. If they do not, it is too long.

**When people began to grow old, the north became impossible at first,** and only these numbers showed it. Before that, eight of sixteen tribes had seen the last land; now it was one, for four reasons that had nothing to do with old age itself:

- *The people who lived in the thin woods knew nothing of the cold.* They began there as if on their first day, one day before winter, and died of it. So nobody was left to marry. Now they have coats, lamps, warm roofs and their wood cut, and there are twelve of them.
- *No beds, no children.* A tribe came with 19 people and built roofs for 8, because the computer kept all its wood for the fire.
- *Hunters grow old as well.* In the bare land nobody taught new ones, so there was no fat, and no warmth.
- *They came in autumn.* Whoever arrives in summer has time for roofs; whoever comes in autumn dies. The page about the way north now says so, and how many of the tribe are old.

Three things had to be changed before it was so. Fat was so good a fuel that 78 degrees was the safest place of all; now a fire of fat burns low and warms little. Tribes without a stick of wood could not
found a camp at all; now a first fire can be made of bones. And a seal hunt has to be rewarded for patience, or nobody would sit there: seals come sooner to a hole where somebody waits.

**Since the cold kills faster** (see [what the owner found](#what-the-owner-found)) nobody sits out the last night of the winter without a fire any more, and at first only 3 of 8 prepared tribes came to the last land instead of 6. They froze when wood, bones and fat were all used up. Two things mended it: fires eat less,
and the computer goes north with an axe and never late in the year with few hands. Now all 8 of 8 come to every one of the five lands, and 8, 8, 8, 8 and 6 live through the first winter there. In the bare land four trees stand within reach, and a tribe needs some 120 pieces of fat a day for the fire and the lamps, while
the evening meal wants fat as well. Whoever goes there has to think of fuel first.

## What walls and pits are worth

Measured with two bots in the same valleys (December 2026). On day 6 the first tribe was given a square palisade with four gates round its hearth, or a
palisade and a ditch, or only a ditch, all of it finished; then three more days were played. In 17 of 24 valleys there was room for a closed ring, and only these count:

| Days 7 to 9, 17 valleys together | nothing | palisade | palisade and ditch | ditch alone |
|---|---|---|---|---|
| robbed | 9 times | never | never | 19 times |
| own people dead | 23 | 24 | 15 | 15 |
| food brought home, per valley | 2450 | 2040 | 2130 | 2440 |

So a closed palisade keeps raiders out, though they hack at it for up to 100 seconds before they give up and were through once. It costs the wood, and then a sixth
of the food, because everybody has to go round by the gates. It saves the stores, not lives: most people die outside, of beasts.
A ring with holes in it, left where trees and rocks stood, was worth nothing: raiders walked through the holes. That is why a selected wall shows them.
A ditch alone does not keep anybody out. The numbers are too small to tell 15 dead from 24.

The bots dig pits as well, but build no walls. In nine days a tribe digs 1.3 storage pits and 2.5 trap pits, and 2.5 deer fall into them. Over 128 matches
deaths and births per tribe (2.5 and 19.1) are what they were before there was any digging. They dig a roasting pit only after the Tool Age: earlier it ties up meat and
flint, and of 48 tribes 34 instead of 41 got there within 32 minutes.

## The owner plays: who goes to the meeting?

"When I mark that somebody may go to the meeting it is not clear whether I have to do anything else. They should go by themselves. Afterwards there should be a notice of what happened." And: a mark for the season is missing.

- The question could be closed with Escape, and then **nobody went**, whatever was lit, and nothing said so. Now whoever is lit goes, however it is closed.
- Of 190 people who had been told to go in 24 valleys, 6 never set out: at the very moment of leaving they were tending somebody, or ill, and were struck off for the whole day. Now they follow when they can. All 6 of 6 who had a fever that morning did so in the test. Whoever ran from a
  wolf on the way goes on.
- People who were hunting at the moment of the question were not even among the faces. Now everybody without a partner is there.
- From the choice until the evening the top of the screen says who goes and where they are, and a hand stands beside their faces.
- When it is over a picture tells what became of every one of them: who moved where, and of whoever comes home alone why ("Only men came from the neighbours").

## The owner plays: the valley is too rich

"The valley looks super rich in resources. We need more space and fewer resources. The lake should be larger, with better access. So far I did not die the first time, so it is easy."

It was. A valley held the wood of 350 winters. Now, on average over 24 valleys:

| | Before | Now |
|---|---|---|
| Trees | 2617 | 730 |
| ... within 25 steps of the camp | 312 | 78 |
| Berry bushes | 27 | 15 |
| Outcrops of flint | 72 | 27 |
| Hazels | 18 | 10 |
| Deer | 32 | 22 |
| Water, in tiles | 787 | 1269 |
| ... where one can wade | 126 | 472 |
| Shoals within 25 steps of the camp | 2 | 4 |

People arrive with food for one evening and a bit instead of three, and with 115 wood instead of 200. In a gentle game they still have what they had, and more trees by the camp.

**Thinning the land out did nothing by itself.** With a quarter of the trees the computer that looks once a minute lost as few as before: 12 tribes of 12 lived. What counts is how far the wood is and how much of it there is on the first evening. 48 valleys, the first year:

| Player | Alive before | Alive now | People before | People now |
|---|---|---|---|---|
| gives orders once a minute | 48 of 48 | 48 of 48 | 11.5 | 9.5 |
| gives orders every two and a half minutes | 48 of 48 | 42 of 48 | 9.9 | 7.0 |
| gives everybody work on the first morning, then nothing | 29 of 48 | 7 of 48 | 3.5 | 0.8 |

So the first year is now lost by whoever does not look after the tribe, and whoever does has a smaller one. It is still not dangerous for somebody who pays attention all the time; that would have to come from the winter itself.

- With trees only far away five people with an axe and baskets could no longer feed the fires in winter, which was [the first thing the owner had asked for](#what-the-owner-found). Hence the grove near each camp.
- The large lake lay between the camps and some meetings became a long walk. The place is now chosen by how far one has to walk, not by how far it is for a bird.
- The neighbours, led by the computer, live on as they did (none of 80 tribes died in twelve days), but there are 16 of them instead of 21.
- Whoever gives orders on the first morning only now loses the tribe in 41 of 48 valleys. That is a little more than [promised](BALANCE.md) (20 to 80 %); with five pieces of wood more it is half of them, and then too few of them lose anybody. Such a tribe loses everybody or
  nobody, so the two promises about it hardly go together. Which of them counts is for the owner to say.
- For somebody who pays attention winter is even less the most dangerous season than before: people walk further in summer, and there the beasts are.
- The land is as large as before, 128 by 128 steps. What is new is how much of it is open.

## What we are aiming for

From the owner's two issues:

- Losing one person is a tragedy. A careful player should lose none to three people in the first winter.
- A careless player should lose people, and may lose the tribe, in the first winter.
- The wild and the cold are the enemy for the first days. The other tribe comes later and is not the main killer.
- Bringing up a child is a commitment, not a production line.
- Fire, cooked food and warmth decide who lives.
