"""Does the laboratory itself tell the truth? lab_tests.py PLAYTEST

Known answers for its statistics, the same match twice, every strategy for a day, and one table laid, played at and reviewed.
"""
import argparse
import contextlib
import io
import json
import random
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "lab"))
sys.dont_write_bytecode = True
import lab  # noqa: E402
import measure  # noqa: E402
import promises  # noqa: E402
from ensemble import Match  # noqa: E402

PROGRAM = sys.argv[1]
failures = 0


def check(ok, what):
    global failures
    if not ok:
        failures += 1
        print("FAILED:", what)


def statistics():
    low, high = measure.wilson(8, 24)
    check(abs(low - 0.180) < 0.002 and abs(high - 0.533) < 0.002, f"8 of 24 is 18.0 to 53.3 percent, not {low} to {high}")
    check(measure.by_chance([1] * 8) == 2 / 256, "eight times the same way: 2 of 256")
    check(measure.by_chance([0, 0]) == 1, "no difference is no news")
    check([round(p, 6) for p in measure.holm([0.01, 0.04, 0.03])] == [0.03, 0.06, 0.06], "Holm's correction")
    # Of two hundred comparisons in which nothing is different, about one in twenty may claim a difference, and not many more.
    dice = random.Random(7)
    false = sum(measure.by_chance([dice.gauss(0, 1) for _ in range(12)]) < 0.05 for _ in range(200))
    check(false <= 20, f"{false} of 200 false alarms")
    true = sum(measure.by_chance([dice.gauss(1.5, 1) for _ in range(12)]) < 0.05 for _ in range(50))
    check(true >= 45, f"only {true} of 50 real differences found")


def plain(days):
    """A recording knows the orders, not whether the player gave them or the computer's leader did for them."""
    return [{**{k: v for k, v in d.items() if k != "led"}, "orders": d["orders"] + d["led"]} for d in days]


def matches():
    for file in sorted((ROOT / "lab/strategies").glob("*.py")):
        strategy = lab.Strategy(file.stem)
        land, day = ("crossing", 3) if file.stem == "guide" else ("valley", 1)          # over the mountains one sets out later in the year
        with tempfile.TemporaryDirectory() as folder, Match(3, day + 1, land, program=PROGRAM, note=[day]) as m:
            strategy.module.play(m, **strategy.settings)
            whole, first = m.facts(), m.facts(day)
            m.record(str(Path(folder) / "a.match"))
            again = json.loads(subprocess.run([PROGRAM, "facts", str(Path(folder) / "a.match")], capture_output=True, text=True, check=True).stdout)
            check(plain(whole["days"]) == plain(again["days"]) and all(whole[k] == again[k] for k in ("died", "refused", "couples")), f"{file.stem}: a recording tells the same facts as the match")
            check(len(first["days"]) <= len(whole["days"]), f"{file.stem}: the first day is no longer than two")
        with Match(3, day, land, program=PROGRAM) as m:
            strategy.module.play(m, **strategy.settings)
            check(m.facts()["days"][0] == first["days"][0], f"{file.stem}: whoever plays a day longer has the same day before")


def table():
    for name in sorted(f.stem for f in (ROOT / "lab/players").glob("[a-z]*.md")):
        lab.persona(name)
    with tempfile.TemporaryDirectory() as folder:
        there = lab.lay("planner", 5, 1, False, False, (PROGRAM, "test"), Path(folder) / "planner-5")
        brief = (there / "BRIEF.md").read_text(encoding="utf-8")
        check(not any(x in brief for x in ("{persona}", "{days}", "{handbook}")), "the brief has no gaps")
        book = (there / "HANDBOOK.md").read_text(encoding="utf-8")
        check("Cold kills" in book and "Without a mouse" not in book, "the handbook is the part for players")
        play = [sys.executable, str(there / "play")]
        for words in (["gather all berries; dance; wait 20"], ["note", "What is this bear doing here?"], ["wait! 300"], ["help"]):
            subprocess.run(play + words, capture_output=True, check=True)
        (there / "answers.json").write_text('{"story": "Short.", "clear": 4, "again": 6, "changes": ["more bears"]}', encoding="utf-8")
        with contextlib.redirect_stdout(io.StringIO()) as out:
            lab.review(argparse.Namespace(folders=[str(there)], full=False))
        said = out.getvalue()
        check(all(x in said for x in ("What is this bear doing here?", "more bears", "not obeyed", "planner")), "the review has the notes, the answers and what was not obeyed:\n" + said)


def known():
    names = [p.name for p in promises.PROMISES]
    check(len(set(names)) == len(names), "every promise has a name of its own")
    for p in promises.PROMISES:
        for spec in p.plays:
            lab.Strategy(spec)


for test in (statistics, matches, table, known):
    test()
print(f"{failures} check(s) failed" if failures else "all good")
sys.exit(1 if failures else 0)
