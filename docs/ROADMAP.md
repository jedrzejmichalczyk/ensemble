# Where this is going

**Keep the fire burning and your people alive through the Ice Age winters.**

That is the game in one sentence. The fire is what you do, the people are what you can lose. Every idea has to answer: does it make
it harder, or more interesting, to keep the fire or somebody alive? If not, it stays out.

> Your land is dying. Lead your people to a safer one: over the mountains, around them or across the sea.
> You see only what is near and choose your way by signs. Most groups never arrive. Those who do must hold the new land,
> until no other tribe can destroy them.

**Decided** marks what is settled. Everything else is a proposal, to be tried and changed. All times and sizes are guesses
until somebody has played them.

## What is decided

- **The journey is what you do when the valley can no longer keep you alive.** It leads through hardship to a safer region.
- **There is more than one way:** the mountains, a much longer way around them, or the sea, with boats.
- **Crossing the Alps overwhelms.** It takes about 20 minutes of play.
- **You never see the whole land.** The camera stays close. It has to feel as if something more interesting may lie further on;
  the map itself need not be huge, and paths are only searched nearby.
- **Groups often die, all of them.** Only a well-chosen way through the land saves them.
- **Winter is hard** unless one asks for gentle winters: who does not lay in wood loses people, and often all of them.
- **People grow old and die, and their children go on.** Partners come from other fires.
- **When the last one dies, the game is over.** Start again or load a saved game.
- **You win when you are safe:** no other tribe can destroy you.

## Today

**The valley:** 128 x 128 tiles with a rival tribe. Forage, hunt, fish, build, move into caves, keep the fire, survive the winter,
reach the Tool Age. Spears, trunks, boulders, snow, fire and wind follow real physics. People dig: storage and trap pits, earth houses,
level ground, ditches; and they put up fences and palisades.

**The small crossing** (step 1) can be played: pack up, march, choose between a high pass and a gorge, and arrive or die. People tire,
slip and fall; beasts in panic run over cliffs. A straight march takes about four minutes, one with nights seven to thirteen. Scripted
leaders show that the plan decides ([numbers](PLAYTESTING.md)). Whether it is tense has to be found out by people.

Missing: people cannot climb steep rock; there are no rivers and no sea; nobody lives beyond the mountains yet, so arriving is the
end; the rival uses neither boulders nor fire.

**The north** can be played: after every winter a tribe may go on to the next of five lands, from 50 to 78 degrees, each with fewer trees, longer winter nights and more to hunt.
At the end is a coast with seals. Stone lamps burn fat, bones build and burn. Reaching the last land and living through its winter is an ending, and one can go on playing after it.
The computer shows that preparation decides ([numbers](PLAYTESTING.md#what-the-north-should-be-like)). Beyond the last trees there is no second camp, only now and then a hunter who stays.

**People grow old.** After about fifteen days somebody is old, after nineteen to twenty-three they die by the fire. Children come only to couples, nobody marries a cousin, and twice a year the unmarried of both tribes sit
at one fire. A tribe without neighbours dies out in the third or fourth generation.

**The web version** is an experiment. It becomes official, for Chrome and Edge on Windows and Mac, once SDL 3.6 is released and the game
runs at about 60 pictures a second on an ordinary computer and 30 on a laptop without a graphics card of its own. The desktop
stays the main version. The game has become much richer to look at since it was last measured, and so more costly: about twice the triangles of before, and heavier
shaders. How fast it runs on real graphics cards, and in a browser at all, has to be measured again. If it is too slow, the first things to give up are the size of the
air pass, the length of the grass and the four samples of anti-aliasing.

## From here to a real game

The rules are ahead of everything else. What is missing is not code but people: nobody but the computer has tested what is in here, and it feels neither fear nor boredom.
So each step ends with a question that only people can answer, and the next step waits for the answer.

**1. People play it.** Five to eight people who have never seen the game, an hour each, somebody watching who says nothing. The game already records every order, so an hour can be played
back afterwards. On the way: how many pictures a second on five ordinary computers. Before that only two things: saved games that outlive an update, and whatever would spoil the hour.
*Question: after ten minutes, do four of five know that winter is coming and what to do about it? Does more than half of them begin a second game without being asked?*

**2. The first evening.** The player must have something to do and somebody to fear for.
- The wild comes to the fire ([#28](https://github.com/jedrzejmichalczyk/ensemble/issues/28), [#16](https://github.com/jedrzejmichalczyk/ensemble/issues/16)): thieves in the night, wolves around the camp when the fire is low. This makes the sentence at the top true every night, not only
  in winter, and gives fences and night watches a job ([#19](https://github.com/jedrzejmichalczyk/ensemble/issues/19)).
- People who become somebody ([#32](https://github.com/jedrzejmichalczyk/ensemble/issues/32), [#13](https://github.com/jedrzejmichalczyk/ensemble/issues/13)): one strength and one weakness, and old people who teach.
- The day it was lost ([#52](https://github.com/jedrzejmichalczyk/ensemble/issues/52)): when a tribe dies, the elders say [on which morning it could still have been saved](TECHNOLOGY.md#6-the-day-it-was-lost). It works already, outside the game.
- What every bought game has: volumes, keys of one's own, larger letters, a choice between beauty and speed.

*Question: does somebody tell a friend about one of their people, by name?*

**3. A hundred evenings.** No two games alike.
- A neighbour with a character ([#29](https://github.com/jedrzejmichalczyk/ensemble/issues/29), [#12](https://github.com/jedrzejmichalczyk/ensemble/issues/12), [#40](https://github.com/jedrzejmichalczyk/ensemble/issues/40)): proud, needy, sly; marriages are the beginning.
- More than two ways to win ([#27](https://github.com/jedrzejmichalczyk/ensemble/issues/27), [#10](https://github.com/jedrzejmichalczyk/ensemble/issues/10), [#37](https://github.com/jedrzejmichalczyk/ensemble/issues/37)), each asking for another kind of tribe.
- Valleys and years that differ ([#30](https://github.com/jedrzejmichalczyk/ensemble/issues/30), [#31](https://github.com/jedrzejmichalczyk/ensemble/issues/31), [#11](https://github.com/jedrzejmichalczyk/ensemble/issues/11)). Here rules and events move from code into [files](TECHNOLOGY.md#2-numbers-and-texts-in-files).
- Fights that are planned, not clicked ([#36](https://github.com/jedrzejmichalczyk/ensemble/issues/36), [#17](https://github.com/jedrzejmichalczyk/ensemble/issues/17)).

*Question: do the testers of step 1 still play after two weeks?*

**4. The shop window.** A page on Steam, a film of one minute, and a free demo: the valley until the end of the first winter. The page comes first, because people can only wait for a game they have
seen. A game may take part in Steam Next Fest [only once](https://partner.steamgames.com/doc/marketing/upcoming_events/nextfest/feb_2027), so not before the demo is good; June 2027 is a better aim than February.
*Question: do strangers who play the demo put the game on their list?*

**5. Out.** Early access if step 3 still has holes, a finished game if not. Then the crossing in full, the sea and the rest of the journey below, together with those who play it.

## What it takes

| What | Why | What it costs |
|---|---|---|
| **Testers**, 5 to 8 now, 30 later | the only answer to "is it fun, is it fair" | an hour each, and somebody's evenings to find and watch them. The most important line of this table |
| **Five computers** to measure on: a cheap laptop, an old one, a Mac, a Steam Deck, a good one | the picture has only been measured without a graphics card | mostly borrowed |
| **One person with a trained eye and one with a trained ear**, for some days | all pictures and sounds are made by code. They hold together, but no artist has ever judged them | the largest sum of money, if it is paid work |
| **Translations** | about 950 texts, 6,800 words | a price per word and language, after the texts have moved into files |
| **Steam** | the shop | [100 dollars](https://partner.steamgames.com/doc/gettingstarted/appfee), returned after sales of 1,000; the page has to stand for two weeks before the game is sold |
| **Apple** | without a signature a Mac refuses to start the game | [99 dollars a year](https://developer.apple.com/support/compare-memberships), and a Mac to build on: GitHub often has none free for us |
| **A licence** | the repository is public and has none. So nobody may use it, but everybody can read the whole game | one decision of the owner: closed, open, or open code with a game that is sold |
| **An honest word about AI** | Steam asks for it where [players see or hear](https://www.pcgamer.com/software/ai/steam-updates-ai-disclosure-form-to-specify-that-its-focused-on-ai-generated-content-that-is-consumed-by-players-not-efficiency-tools-used-behind-the-scenes/) what AI made | nothing, but it should be decided what to say |

Code is not on the list. All of the game so far was written in four days; steps 2 and 3 are days of writing and weeks of finding out whether it is any good.

## The review, point by point

| Issue | Today |
|---|---|
| [#1](https://github.com/jedrzejmichalczyk/ensemble/issues/1), [#2](https://github.com/jedrzejmichalczyk/ensemble/issues/2) loss, sickness, cold, food | done; stay open until people have played |
| [#8](https://github.com/jedrzejmichalczyk/ensemble/issues/8) the tribe survives alone, [#15](https://github.com/jedrzejmichalczyk/ensemble/issues/15) winter is safe, [#23](https://github.com/jedrzejmichalczyk/ensemble/issues/23) no choice of difficulty | answered: winter eats wood, and one can ask for a gentle one ([numbers](PLAYTESTING.md#what-the-winter-should-be-like)) |
| [#9](https://github.com/jedrzejmichalczyk/ensemble/issues/9) no goal, [#24](https://github.com/jedrzejmichalczyk/ensemble/issues/24), [#25](https://github.com/jedrzejmichalczyk/ensemble/issues/25), [#26](https://github.com/jedrzejmichalczyk/ensemble/issues/26) small things | answered, except that children still stand idle until somebody gives them work |
| [#40](https://github.com/jedrzejmichalczyk/ensemble/issues/40) marrying out | first step done; cousins who warn and help are open |
| [#10](https://github.com/jedrzejmichalczyk/ensemble/issues/10) one way to win, [#13](https://github.com/jedrzejmichalczyk/ensemble/issues/13) people are interchangeable | half answered, by the north and by families |
| [#16](https://github.com/jedrzejmichalczyk/ensemble/issues/16), [#19](https://github.com/jedrzejmichalczyk/ensemble/issues/19), [#28](https://github.com/jedrzejmichalczyk/ensemble/issues/28), [#32](https://github.com/jedrzejmichalczyk/ensemble/issues/32) | step 2 |
| [#11](https://github.com/jedrzejmichalczyk/ensemble/issues/11), [#12](https://github.com/jedrzejmichalczyk/ensemble/issues/12), [#17](https://github.com/jedrzejmichalczyk/ensemble/issues/17), [#18](https://github.com/jedrzejmichalczyk/ensemble/issues/18), [#20](https://github.com/jedrzejmichalczyk/ensemble/issues/20), [#22](https://github.com/jedrzejmichalczyk/ensemble/issues/22), [#27](https://github.com/jedrzejmichalczyk/ensemble/issues/27), [#29](https://github.com/jedrzejmichalczyk/ensemble/issues/29), [#30](https://github.com/jedrzejmichalczyk/ensemble/issues/30), [#31](https://github.com/jedrzejmichalczyk/ensemble/issues/31), [#35](https://github.com/jedrzejmichalczyk/ensemble/issues/35), [#36](https://github.com/jedrzejmichalczyk/ensemble/issues/36), [#37](https://github.com/jedrzejmichalczyk/ensemble/issues/37), [#38](https://github.com/jedrzejmichalczyk/ensemble/issues/38) | step 3 |
| [#21](https://github.com/jedrzejmichalczyk/ensemble/issues/21), [#33](https://github.com/jedrzejmichalczyk/ensemble/issues/33), [#34](https://github.com/jedrzejmichalczyk/ensemble/issues/34), [#41](https://github.com/jedrzejmichalczyk/ensemble/issues/41) crossing, water, the journey, turning the view | later |

**Missing until now, found after the review:**

1. [#42](https://github.com/jedrzejmichalczyk/ensemble/issues/42): Nobody has played it. No list of testers, no questions for them, no place where they can send a recorded game. Agents play it by now and [say what is unclear](PLAYTESTING.md#what-the-first-two-said), which spares the first people the obvious.
2. ~~[#43](https://github.com/jedrzejmichalczyk/ensemble/issues/43): Every change of the rules makes all saved games worthless.~~ Done: [saves outlive the game that wrote them](ARCHITECTURE.md#saved-games).
3. [#44](https://github.com/jedrzejmichalczyk/ensemble/issues/44): Sound is on or off. No separate volumes for music, voices and work.
4. [#45](https://github.com/jedrzejmichalczyk/ensemble/issues/45): Keys cannot be changed, and there is no gamepad, which a Steam Deck needs.
5. [#46](https://github.com/jedrzejmichalczyk/ensemble/issues/46): No choice of quality for weak computers, and no idea how weak a computer may be.
6. [#47](https://github.com/jedrzejmichalczyk/ensemble/issues/47): Letters cannot be made larger; red and green messages differ by colour alone.
7. [#48](https://github.com/jedrzejmichalczyk/ensemble/issues/48): All texts sit in the code, in English.
8. [#49](https://github.com/jedrzejmichalczyk/ensemble/issues/49): When the game breaks on somebody's computer, we never hear of it.
9. [#50](https://github.com/jedrzejmichalczyk/ensemble/issues/50): No licence, no signature on Windows and Mac, no version number that players see.
10. [#51](https://github.com/jedrzejmichalczyk/ensemble/issues/51): The game explains keys, but does not teach: the first wood pile, the first cold night, the first patient.

## Three acts

**1. Leave.** Winters grow longer, herds fewer, and a stronger tribe presses. When do you go, and what do you carry?

**2. Cross.** No way is best every time.

| Way | Time | What kills | What it takes |
|---|---|---|---|
| Over the mountains | 20 min | cold, storms, falls, no firewood | furs, boots, carried wood, the right season |
| Around, by land | 40 min | hunger, wolves, other tribes, a winter on the way | good hunters, stores, several camps |
| Across the sea | 10 min, after long preparation | storms, drowning, all lost at once | wood, hides, new skills, calm weather |

Signs instead of a map: smoke on the horizon, birds over water, a herd that knows where it is going, a painting in a cave.
Turning back is possible and costs days and food.

**3. Hold.** Safe means that the land feeds you through a winter, that there are enough grown people and children for one bad day
not to end the tribe, and that no tribe can destroy you. The proof is one whole winter like that, with the strongest attack the
others can make. Safety comes from strength, from distance (a pass that snow closes, a sea) or from friendship. The way you came
matters here: others can follow a trail over land.

## The journey in full, for later

1. **A small crossing**, about five minutes: one valley, one pass, two ways, winter coming. If this is not tense, a bigger
   mountain will not help. It needs:
   - moving as a group: packing up the camp, sharing out the loads, carrying embers
   - exhaustion, and people and animals that can fall
   - a place to leave and a place to reach
   - an ending that says how far they came, how long they lasted and what killed them
   - the last few mornings kept as saved games, not only one, so that a doomed morning is not the only way back
2. **The mountains in full**, about 20 minutes: long land that is alive only around the people (roughly 700 tiles, five or six of
   today's maps end to end), ranges with valleys and passes, storms, avalanches, passes that close.
3. **A rival worth fearing.** It grows, follows, attacks with a plan, and uses boulders, fire and high ground. With it comes act
   three and the real victory.
4. **The way around:** rivers with fords and log bridges, steppe, coast.
5. **The sea:** first a raft across a strait, sailing later.
6. **Friendship:** gifts and marriages (done), trade.

The north and the marriages came in between, because the sentence at the top asked for them.

The computer plays each step many times before people do. A first target: careless groups nearly always die, careful ones arrive
about one time in three. A death must be fair: afterwards one should know which decision it was.

## Still open

- A choice between beauty and speed in the menu, once it is known what costs most on real computers.
- Captions of the great moments in other languages.
- Is reaching the Tool Age still an ending, or only a step on the way?
- The same mountains every time, or new ones?
- Can several ways be mixed, a raft over a lake in the middle of the mountains?

## Ideas kept for later

- **Bonds** are begun: families, couples, a life story for everybody, and grief for those whose dead they are. Still open: one real strength and one weakness each, elders who teach.
- **Marrying out** is done in the valley and in the northern lands that have people. Still open: cousins who warn, take people in and make a raid cost both sides; friends who come along to the north.
- **Burial and memory** are done: a cave wall, graves with ochre, beads and spears. Still open: scavengers that come for the unburied, giving the fallen back to the neighbours.
- **A ring of mammoth bones**, as at Kostenki: the great work of a tribe, raised over several winters, where neighbours meet.
- **Ornaments and gifts** are done. Still open: trade, neighbours who come to help against beasts or strangers.
- **Seasons that move animals.** Done in part: plants have their seasons and herds pass in autumn. Still open: rivers that
  freeze over, and herds that one can follow.
- **People who learn by doing.** Nobody is born a gatherer or a hunter: whoever tracks, digs or knaps gets better at it.
- **More of the north:** dogs and sledges, houses of snow, clothes that get wet and have to be dried over a lamp, northern lights, whales on the beach.
- Ice that carries people and breaks under a mammoth; climbing with ropes.
- **More from the earth:** good flint from shafts, clay and ochre dug from a bank, a cave mouth closed with a wall. A rival who drives
  deer along fences, and one that comes with ladders.
- A map of Ice Age Europe, with regions shaped after real places.
- Multiplayer in lockstep, on top of the deterministic simulation.
- The Tool Age itself: farming, pottery, dogs.
- Map editor and scenarios.
