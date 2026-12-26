"""What the balance of the game should be, written so that it can be measured. `lab.py check` plays all of it and says which promises hold.

A promise that does not hold is not an error in the code: it is a task, or a decision. Who changes the rules looks here before and after.
Where a promise comes from is written beside it. Only the owner of the game changes what is promised.
"""
from dataclasses import dataclass, field
from typing import Callable

import measure

CAREFUL = "leads:every=60"                  # looks at the tribe once a minute
QUICK = "leads:every=20"
CARELESS = "leads:every=0"                  # gives everybody work on the first morning, then nothing
NOBODY = "asleep"
WISE, GORGE = [f"guide:who={n}" for n in (5, 6, 7)], [f"guide:who={n}" for n in (8, 9)]       # over the pass, with three kinds of load; through the gorge, with two


@dataclass
class Promise:
    name: str
    says: str
    plays: list                             # the strategies it needs
    value: Callable                         # from their facts (one list for each) to a number; for a share: to a list of yes and no
    want: tuple                             # from, to
    days: int = 6                           # 6: until the first winter is over
    share: bool = True                      # of matches, in percent; else any number
    source: str = "PLAYTESTING.md, what we are aiming for"
    issue: int = 0                          # known not to hold, and written down there
    unit: str = "%"
    land: str = "valley"
    seeds: int = 24
    long: bool = False                      # only with --long


def lost(f, until=6):
    return sum(1 for d in f["deaths"] if d["cause"] != "old age" and d["day"] <= until)


def rate(matches, winter):
    """How often somebody is brought down, for each hundred person-days, in winter or in the rest of the year."""
    days = [d for f in matches for d in f["days"] if (d["season"] == "winter") == winter]
    lived = sum(d["lived"] for d in days) / 300
    return 100 * sum(d["downed"] for d in days) / lived if lived else None


def ratio(a, b):
    return a / b if a is not None and b else None


def arrived(*groups):
    return [f["arrived"] is not None for group in groups for f in group]


def percent(yes):
    return 100 * sum(yes) / len(yes)


def average(matches, name):
    values = [v for v in (measure.measure(f, name) for f in matches) if v is not None]
    return measure.mean(values) if values else None


def by_rivals(matches):
    falls = [x for f in matches for x in f["falls"]]
    return 100 * sum(x["by"] == "rival" or x["cause"] == "a spear" for x in falls) / len(falls) if falls else None


PROMISES = [
    Promise("careful", "A careful player loses none to three people in the first winter", [CAREFUL], lambda a: [f["alive"] and lost(f) <= 3 for f in a], (85, 100)),
    Promise("careless, one", "A careless player loses somebody in the first winter", [CARELESS], lambda a: [lost(f) > 0 for f in a], (80, 100)),
    Promise("careless, all", "... and may lose the tribe", [CARELESS], lambda a: [not f["alive"] for f in a], (20, 80)),
    Promise("nobody", "Without any order a tribe does not live through the first winter", [NOBODY], lambda a: [not f["alive"] for f in a], (90, 100), source="issue #8"),
    Promise("the player", "After a year and a half the tribe of somebody who stopped playing on the first morning is gone", [CARELESS], lambda a: [not f["alive"] for f in a], (60, 100), days=9, source="issue #8", issue=8),
    Promise("hands", "Quick hands are not worth more than a plan: three times the attention gives at most a fifth more people", [CAREFUL, QUICK],
            lambda a, b: ratio(average(b, "people"), average(a, "people")), (0.8, 1.2), days=9, share=False, unit="times", source="PLAYTESTING.md, what the winter should be like"),
    Promise("winter", "Winter is the most dangerous season", [CAREFUL], lambda a: ratio(rate(a, True), rate(a, False)), (1.2, 10), days=12, share=False, unit="times the rest of the year", source="PLAYTESTING.md; issue #15", issue=15),
    Promise("the wild", "In the first year the wild and the cold bring people down, not the other tribe", [CAREFUL], by_rivals, (0, 20), share=False),
    Promise("wood", "Whoever only follows the day has too little wood when winter comes", [CAREFUL], lambda a: average(a, "wood_first"), (0, 60), share=False, unit="% of what it needs", source="PLAYTESTING.md, what the winter should be like"),
    Promise("work", "A looked-after tribe finds work", [CAREFUL], lambda a: average(a, "idle"), (0, 20), days=9, share=False, unit="% of the day idle", source="issue #26"),
    Promise("rush", "Falling upon the neighbours on the first day, as well as strategies/rush.py can, does not win the game", ["rush"], lambda a: [f["won"] is not None for f in a], (0, 35), days=9, source="issue #10", issue=10),
    Promise("rush, price", "... and costs people", ["rush", CAREFUL], lambda a, b: (average(a, "lost") or 0) - (average(b, "lost") or 0), (1, 20), days=9, share=False, unit="more dead", source="issue #10"),
    Promise("mountains", "Careful groups arrive one time in three", ["guide:who=3", "guide:who=4"] + GORGE, lambda *a: arrived(*a), (20, 50), land="crossing", source="PLAYTESTING.md, what the crossing should be like"),
    Promise("mountains, wise", "Who knows the mountain mostly arrives", WISE, lambda *a: arrived(*a), (60, 100), land="crossing", source="PLAYTESTING.md, what the crossing should be like"),
    Promise("two ways", "Neither way over the mountains is best by far", WISE + GORGE, lambda *a: abs(percent(arrived(*a[:3])) - percent(arrived(*a[3:]))), (0, 25), land="crossing", share=False, unit="points between them", source="issue #21", issue=21),
    Promise("villages", "Valleys end in different villages", [CAREFUL], lambda a: spread([f["people"] for f in a if f["alive"]]), (15, 100), days=30, share=False, unit="% spread in people", source="issue #11", issue=11, seeds=12, long=True),
    Promise("the end of a line", "A tribe that is looked after lives for years", [CAREFUL], lambda a: [f["alive"] for f in a], (80, 100), days=30, source="ROADMAP.md, people grow old", seeds=12, long=True),
]


def spread(v):
    m = measure.mean(v) if v else 0
    return 100 * (measure.mean([(x - m) ** 2 for x in v]) ** 0.5) / m if m else None


def judge(p, facts):
    """(value, from, to, verdict): where the number lies, and whether that is where it was promised to be."""
    if p.share:
        yes = p.value(*facts)
        low, high = measure.wilson(sum(yes), len(yes))
        value, low, high = 100 * sum(yes) / len(yes), 100 * low, 100 * high
    else:
        value = p.value(*facts)
        between = measure.bootstrap(list(zip(*facts)), lambda drawn: p.value(*map(list, zip(*drawn))), 1000)
        if value is None or not between:
            return None, None, None, "nothing to see"
        low, high = between
    a, b = p.want
    inside = a <= value <= b
    sure = (a <= low and high <= b) if inside else (high < a or low > b)
    return value, low, high, ("kept" if inside else "BROKEN") if sure else ("kept, it seems" if inside else "broken, it seems")
