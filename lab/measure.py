"""From the facts of a match to numbers one can compare, and from many matches to what may be said about them. Standard library only."""
import math
import random


# --- what one match was like. None: does not apply to it.

def _lost(f, until=9999, cause=None):
    return sum(1 for d in f["deaths"] if d["cause"] != "old age" and d["day"] <= until and (cause is None or d["cause"] == cause))


def _share(f, what, of):
    whole = sum(d[of] for d in f["days"])
    return 100 * sum(d[what] for d in f["days"]) / whole if whole else None


MEASURES = {        # name: (what it is, how to get it, whether it is yes or no)
    "alive": ("the tribe is alive at the end", lambda f: int(f["alive"]), True),
    "people": ("people at the end", lambda f: f["people"], False),
    "lost": ("dead, but not of old age", lambda f: _lost(f), False),
    "lost_first": ("... by the end of the first winter (day 6)", lambda f: _lost(f, 6), False),
    "falls": ("how often somebody was brought down", lambda f: f["downed"], False),
    "born": ("children born", lambda f: f["born"], False),
    "hungry": ("evenings without enough food", lambda f: f["hungry"], False),
    "fires_out": ("how often a fire went out", lambda f: f["fires_out"], False),
    "cold": ("% of their time spent freezing", lambda f: _share(f, "cold", "lived"), False),
    "idle": ("% of the working day without work", lambda f: _share(f, "idle", "awake"), False),
    "wood_first": ("% of the wood it needs, when the first winter comes", lambda f: 100 * f["winters"][0]["wood"] / f["winters"][0]["need"] if f["winters"] and f["winters"][0]["need"] else None, False),
    "tool_age": ("minutes until the Tool Age", lambda f: f["learned"].get("The Tool Age", f["learned"].get("Tool Age")), False),
    "robbed": ("how often the neighbours came to steal", lambda f: f["robbed"], False),
    "won": ("the neighbours have fallen", lambda f: int(f["won"] is not None), True),
    "spoiled": ("food gone bad", lambda f: f["spoiled"], False),
    "orders": ("orders given", lambda f: f["orders"] + f["led"], False),
}


def measure(facts, name):
    return MEASURES[name][1](facts)


# --- what many of them say

def mean(v):
    return sum(v) / len(v)


def wilson(k, n, z=1.96):
    """Between what the true share may lie when k of n said yes. Unlike the simple formula it is right for 0 of n as well."""
    if not n:
        return 0.0, 1.0
    p, q = k / n, 1 + z * z / n
    mid, half = (p + z * z / (2 * n)) / q, z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / q
    return max(0.0, mid - half), min(1.0, mid + half)


def bootstrap(items, stat=mean, rounds=2000):
    """... and for any other number: draw the valleys again and again, and see how much it moves. None if there is nothing to say."""
    luck = random.Random(1)
    got = sorted(x for x in (stat([items[luck.randrange(len(items))] for _ in items]) for _ in range(rounds)) if x is not None) if items else []
    return (got[int(0.025 * len(got))], got[min(int(0.975 * len(got)), len(got) - 1)]) if got else None


def by_chance(diffs, rounds=5000):
    """How likely such a difference would be if the two were the same: then in every valley it could as well have gone the other way round."""
    diffs = [d for d in diffs if d]
    seen = abs(sum(diffs))
    if not diffs:
        return 1.0
    if len(diffs) <= 12:
        every = [abs(sum(d if bits >> i & 1 else -d for i, d in enumerate(diffs))) for bits in range(1 << len(diffs))]
        return sum(x >= seen - 1e-9 for x in every) / len(every)
    luck = random.Random(2)
    return (1 + sum(abs(sum(d if luck.random() < 0.5 else -d for d in diffs)) >= seen - 1e-9 for _ in range(rounds))) / (1 + rounds)


def holm(ps):
    """Who looks at sixteen numbers will find one that stands out by chance. This raises the bar accordingly."""
    out, high = [0.0] * len(ps), 0.0
    for rank, i in enumerate(sorted(range(len(ps)), key=lambda i: ps[i])):
        high = max(high, min(1.0, ps[i] * (len(ps) - rank)))
        out[i] = high
    return out


def compare(before, after):
    """Two lists of facts, valley by valley. One row for each measure: name, before, after, difference, its range, chance, verdict."""
    rows = []
    for name, (_, _, yes) in MEASURES.items():
        pairs = [(a, b) for a, b in ((measure(x, name), measure(y, name)) for x, y in zip(before, after)) if a is not None and b is not None]
        if len(pairs) < 3:
            continue
        diffs = [b - a for a, b in pairs]
        scale = 100 if yes else 1
        low, high = bootstrap(diffs)
        rows.append({"name": name, "n": len(pairs), "before": scale * mean([a for a, _ in pairs]), "after": scale * mean([b for _, b in pairs]),
                     "diff": scale * mean(diffs), "low": scale * low, "high": scale * high, "chance": by_chance(diffs), "same": not any(diffs)})
    for row, p in zip(rows, holm([r["chance"] for r in rows])):
        row["chance"] = p
        row["verdict"] = "the same" if row["same"] else ("more" if row["diff"] > 0 else "less") if p < 0.05 else "cannot tell"
    return rows
