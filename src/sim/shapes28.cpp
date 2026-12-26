// What the games of December 2026 wrote, version 28, the last one that did not say it itself. Never changes again.
#include "sim/shapes.h"

namespace sim {

const char* const kShapes28 =
    "World gentle b1 state u8 now u4 came u4 meeting sMeeting; seals i4 ents *!sEntity; free *u4 generation *u4 occupant *u2 snow *u2 worn *u2 fire *u1 ash *u2 dug *i2 burning "
    "*u2 wind #2:i8 bodies *sBody; serials u4 players #3:sPlayer; sight #3:*u1 region @Gait;4:*u2\n"
    "Meeting day i4 on b1 at #2:i8 fire u4 guests *u4 one u4 two u4 until u4 quiet u4 refused *u4 couples i4\n"
    "Entity type e1Type; id u4 was e1Type; owner u1 pos #2:i8 prev #2:i8 facing #2:i8 hp i4 task e1Task; target u4 goal #2:i8 home #2:i8 lastWork e1Type; aggressive b1 path "
    "*#2:i8 step u4 best i8 stuck i4 repath i4 work e1Work; workTick i4 lastStrikeHit b1 cooldown i4 cargoRes e1Res; cargoFrom e1Type; cargo i4 parts sParts; name u2 life i4 "
    "old b1 missing u4 warmth i4 sick i4 pushed b1 grownAt u4 downedAt u4 tended i4 falls u1 within u4 upTill u4 wary u4 nerve i4 broke u4 darts i4 spell u4 rushing u4 heart "
    "u4 gift e1Gift; rite e1Rite; goods u1 trapped u4 rounds b1 tired i4 harm e1Cause; airborne b1 high i8 rush #3:i8 brink #2:i8 leap #2:i8 amount i4 fell i4 fellAt u4 "
    "landedAt u4 hinge sHinge; burnt b1 fallDir #2:i8 log #2:i8 progress i4 queue *sJob; rally ?#2:i8 fuel i4 born u4 seed u4\n"
    "Parts hide i4 fur i4 bone i4 ivory i4 fat i4\n"
    "Hinge lean i8 swing i8\n"
    "Body kind e1Body::Kind; serial u4 tag u4 at #3:i8 was #3:i8 speed #3:i8 radius i8 mass i8 from u4 target u4 damage i4 struck u4 again i4 still i4 asleep b1 wet b1 kept b1\n"
    "Player lives *sLife; deeds *sDeed; teller u4 tale i4 taleEnds u4 called i4 beads i4 regard i4 friends b1 met b1 owes i4 giftOn i4 food i4 berries i4 roots i4 nuts i4 "
    "dried i4 spoiled i4 lean i4 wood i4 stone i4 parts sParts; raw i4 pop i4 popCap i4 grief i4 unburied i4 fallen *i4 births i4 took i4 owed i4 tech @Tech;17:b1 alive b1 "
    "gathered @Res;3:i4 warned u4 warnedAt #2:i8 hungry i4 dark i4 marching b1 embers i4 bearers i4 farthest i4 there i4 arrived u4 leaving e1Type; saveFat b1\n"
    "Life name u2 day u2 gone u2 end e1Cause; mother i4 father i4 mate i4 since u2 came b1 from i4 away b1 born i4 dies i4 story *sMoment;\n"
    "Moment kind e1Moment::Kind; type e1Type; day u2 who i4 cause e1Cause; times i4\n"
    "Deed kind e1Deed::Kind; type e1Type; day u2 who u2 cause e1Cause; told i4 painted b1\n"
    "= Gait Herd First Second Great Count\n"
    "= Type None Gatherer Hunter Deer Wolf Lion Bear Mammoth Seal Carcass Grave Tree BerryBush Flint Shoal Reeds Hazel Hearth Hut DryingRack Stockpile Lodge Campfire Cave "
    "HideFrame Workshop Smokehouse BoneHouse SpiritPole Snare StoragePit TrapPit RoastPit EarthHouse Fence Palisade Gate Ditch Level Boulder Count\n"
    "= Task Idle Move Gather Return Build Attack Flee Warm Rest Tend Learn Down Push Kindle Supper Paint Beads Visit Bury Mourn Hold Meet Menace\n"
    "= Work None Swing Throw Eat Brace\n"
    "= Res Food Wood Stone Count\n"
    "= Gift None Beads Furs Food\n"
    "= Rite Lying Carried Open Buried Cairn Left\n"
    "= Cause None Spear Claws Cold Hunger Illness Trunk Rock Fire Fall Age\n"
    "= Body::Kind Ball Dart\n"
    "= Tech HaftedAxe Baskets BoneHooks Furs Atlatl ToolAge FurCoats Boots Shields BonePicks Harpoons Flute Figures Grindstone Boiling Palisades Lamps Count\n"
    "= Moment::Kind Grew Spear Kill Spitted Saved Helped Fever Sat Paired Child Lost Buried Thief Painted Gift Ran North Aged Farewell Left\n"
    "= Deed::Kind Kill Spitted Death Robbed Caught Loot Winter Famine ToolAge Cave Joined Born Friends Buried Pit North\n";

}  // namespace sim
