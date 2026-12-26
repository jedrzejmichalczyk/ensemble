"""Play Ensemble from a program: the real rules, the same fog of war, the same orders a person can type.

    from ensemble import Match
    with Match(seed=7, days=6) as m:
        m.do("gather Ash,Isha berries", "build Vek hut")
        m.wait(30)
        print(m.stock["wood"], [p["name"] for p in m.tribe if p["does"] == "idle"])
        print(m.facts()["people"])

Everything is as deterministic as the game: the same strategy in the same valley gives the same match. Who needs chance takes `m.random`.
"""
import json
import random
import subprocess


class Match:
    def __init__(self, seed, days=9, land="valley", gentle=False, north=0, program="playtest", note=()):
        self.seed, self.days, self.land, self.north = seed, days, land, north
        self.random = random.Random(seed)
        self.news = []                 # what has been heard since the last order
        self._look = None
        self._pipe = subprocess.Popen([str(program), "serve"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
        words = [str(seed)] + (["crossing"] if land == "crossing" else []) + (["gentle"] if gentle else []) + (["north", str(north)] if north else [])
        self._hear(" ".join(["new", *words, "until", str(days), *(f"note {day}" for day in note)]))

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self._pipe.stdin.close()
        self._pipe.stdout.close()
        self._pipe.wait()

    # --- time and orders

    @property
    def on(self):
        """The tribe lives, and the last day of the test has not passed."""
        return not self._now["over"]

    @property
    def day(self):
        return self._now["day"]

    @property
    def hour(self):
        return self._now["minute"] / 60

    @property
    def won(self):
        return self._now["won"]

    def do(self, *orders):
        """Orders, as `playtest --help` lists them. Returns what was heard; a line with '? ' or 'refused:' in it was not obeyed."""
        return self._hear("; ".join(orders)) if orders else []

    def wait(self, seconds):
        """A day has 300 seconds."""
        return self._hear(f"wait! {int(seconds)}")

    def watch(self, seconds):
        """Waits, but not beyond an alarm. Returns what was heard; `self.cut` says whether there was one."""
        return self._hear(f"wait {int(seconds)}")

    @property
    def cut(self):
        return self._now["cut"]

    def lead(self, seconds, *how):
        """The computer gives the orders for so long. how: calm, generous, north, rash; in a crossing the number of a leader in tools/leader.h."""
        return self._hear(" ".join(["lead", str(int(seconds)), *map(str, how)]))

    # --- what the tribe knows. Asked for when it is wanted, and again after time has passed or orders were given.

    @property
    def world(self):
        if self._look is None:
            self._look = self._ask("look")
        return self._look

    @property
    def tribe(self):
        return self.world["tribe"]

    @property
    def camp(self):
        return self.world["camp"]

    @property
    def stock(self):
        return self.world["stock"]

    def grown(self, *does):
        """The grown people on their feet; with words only those who do that: grown("idle")."""
        return [p for p in self.tribe if p["is"] != "child" and not p["down"] and (not does or p["does"] in does)]

    def have(self, thing, built=True):
        return sum(1 for b in self.camp if b["is"] == thing and (b["built"] or not built))

    def seen(self, thing, within=999):
        """Nearest to the hearth first."""
        return sorted((t for t in self.world["seen"] if t["is"] == thing and t["far"] <= within and not t.get("rival") and t.get("left", 1) > 0), key=lambda t: t["far"])

    def costs(self):
        return self._ask("costs")

    # --- what has happened

    def facts(self, day=None):
        """Until now; or as they were when that day was over, for the days in `note`."""
        return self._ask("facts" if day is None else f"facts {day}")

    def save(self, file):
        """To look at it: ensemble --load FILE"""
        return self._ask(f"save {file}")

    def record(self, file):
        return self._ask(f"record {file}")

    def _ask(self, line):
        self._pipe.stdin.write(line + "\n")
        self._pipe.stdin.flush()
        answer = self._pipe.stdout.readline()
        if not answer:
            raise RuntimeError(f"the game has stopped in valley {self.seed} after: {line}")
        return json.loads(answer)

    def _hear(self, line):
        self._now = self._ask(line)
        self._look = None
        self.news = self._now["news"]
        return self.news
