#!/usr/bin/env python3
"""The laboratory: plays Ensemble many times and says what may be said about it. See lab/README.md.

  lab.py run leads leads:every=150 asleep        some strategies, side by side
  lab.py compare leads leads:every=150           two of them, valley by valley
  lab.py compare leads --rules HEAD              one of them, under the rules of a commit and under those in the working folder
  lab.py check                                   does the game keep its promises? (promises.py)
  lab.py arena newcomer 7                        a table for an agent who plays as a person (lab/players); then: lab.py review FOLDER
  lab.py agents newcomer:7 planner:7             the same with `claude -p`, all by itself
  lab.py facts last.match                        what happened in a recorded match, of anybody

A strategy is a file in lab/strategies with play(m, ...); NAME:key=value,key=value sets what it takes.
"""
import argparse
import hashlib
import importlib.util
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import traceback
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

LAB = Path(__file__).resolve().parent
ROOT = LAB.parent
CACHE = Path(os.environ.get("ENSEMBLE_LAB", LAB / ".cache"))
sys.path.insert(0, str(LAB))
from ensemble import Match  # noqa: E402
import measure  # noqa: E402


# --- the game to be measured

def sources(tree):
    """A fingerprint of all that decides how a match goes, the computer players included."""
    h = hashlib.sha256()
    for f in sorted([*(tree / "src/sim").glob("*.*"), *(tree / "tools").glob("*.*")]):
        h.update(f.name.encode() + b"\0" + f.read_bytes().replace(b"\r", b""))
    return h.hexdigest()[:16]


def build(ref=None):
    """Builds the text version of the game: of the working folder, or of a commit. Returns (program, fingerprint)."""
    if ref is None:
        tree, name = ROOT, "now"
    else:
        name = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short=12", f"{ref}^{{commit}}"], capture_output=True, text=True).stdout.strip()
        if not name:
            sys.exit(f"there is no commit {ref}")
        tree = CACHE / "trees" / name
        if not (tree / "CMakeLists.txt").exists():
            tree.mkdir(parents=True, exist_ok=True)
            pack = subprocess.run(["git", "-C", ROOT, "archive", name], capture_output=True, check=True).stdout
            subprocess.run(["tar", "-x", "-C", tree], input=pack, check=True)
        if not (tree / "tools/serve.h").exists():
            sys.exit(f"{ref} is older than the laboratory. Take a later commit, or put its src/sim into a copy of today's folder")
    out = CACHE / "builds" / name
    say(f"building {'the working folder' if ref is None else ref} ...", end="")
    quiet = {"stdout": subprocess.PIPE, "stderr": subprocess.STDOUT, "text": True}
    for command in (["cmake", "-S", tree, "-B", out, "-DCMAKE_BUILD_TYPE=Release", "-DENSEMBLE_GAME=OFF"], ["cmake", "--build", out, "--config", "Release", "--target", "playtest", "--parallel", str(os.cpu_count() or 2)]):
        done = subprocess.run(command, **quiet)
        if done.returncode:
            sys.exit(f"\n{done.stdout[-3000:]}\nit does not build")
    say(" done")
    program = next((p for p in (out / "playtest", out / "playtest.exe", out / "Release/playtest.exe") if p.exists()), None)
    return program or sys.exit("built, but there is no playtest"), sources(tree)


def say(text, end="\n"):
    print(text, end=end, file=sys.stderr, flush=True)


# --- strategies

class Strategy:
    def __init__(self, spec):
        self.spec = spec
        name, _, words = spec.partition(":")
        self.file = LAB / "strategies" / f"{name}.py"
        if not self.file.exists():
            sys.exit(f"there is no strategy {name}. There are: {', '.join(sorted(f.stem for f in self.file.parent.glob('*.py')))}")
        self.settings = {}
        for pair in filter(None, words.split(",")):
            key, _, value = pair.partition("=")
            try:
                self.settings[key] = json.loads(value)
            except ValueError:
                self.settings[key] = value
        text = self.file.read_bytes()
        borrowed = [f.read_bytes() for f in sorted(self.file.parent.glob("*.py")) if f != self.file and f'"{f.name}"'.encode() in text]       # sleepless plays like plain by day
        self.code = hashlib.sha256(b"".join([text, *borrowed, (LAB / "ensemble.py").read_bytes()])).hexdigest()[:16]
        module = importlib.util.spec_from_file_location(name, self.file)
        self.module = importlib.util.module_from_spec(module)
        module.loader.exec_module(self.module)


def play_all(jobs, game, workers=None):
    """jobs: (strategy, seed, days, land, gentle, north). Every match is played once and remembered, for it would go the same way again."""
    program, rules = game
    store = CACHE / "matches"
    store.mkdir(parents=True, exist_ok=True)

    def key(job):
        strategy, seed, days, land, gentle, north = job
        return store / (hashlib.sha256(json.dumps([rules, strategy.spec, strategy.code, seed, days, land, gentle, north]).encode()).hexdigest()[:24] + ".json")

    # Who has played nine days has played six as well: one match for all that differ in nothing but their length.
    lengths = {}
    for strategy, seed, days, *rest in dict.fromkeys(jobs):
        if not key((strategy, seed, days, *rest)).exists():
            lengths.setdefault((strategy, seed, *rest), []).append(days)

    def one(match):
        (strategy, seed, *rest), days = match
        with Match(seed, max(days), *rest, program, sorted(days)) as m:
            strategy.module.play(m, **strategy.settings)
            for day in days:
                kept = key((strategy, seed, day, *rest))
                part = kept.with_suffix(f".{os.getpid()}.part")
                part.write_text(json.dumps(m.facts(day)))
                part.replace(kept)

    began = time.time()
    with ThreadPoolExecutor(workers or os.cpu_count() or 2) as crew:
        matches = sorted(lengths.items(), key=lambda x: -max(x[1]))            # the long ones first, so that nobody waits for one at the end
        hands = [crew.submit(one, match) for match in matches]
        for n, (hand, ((strategy, seed, *_), _)) in enumerate(zip(hands, matches)):
            try:
                hand.result()
            except Exception:
                crew.shutdown(cancel_futures=True)
                traceback.print_exc()
                sys.exit(f"{strategy.spec} came to grief in valley {seed}")
            if sys.stderr.isatty():
                say(f"\r{n + 1} of {len(matches)} matches", end="")
    say(f"{chr(13) if sys.stderr.isatty() else ''}{len(matches)} matches played in {time.time() - began:.0f} s, {len(set(jobs)) - sum(map(len, lengths.values()))} results known from before")
    return [json.loads(key(job).read_text()) for job in jobs]


def valleys(args):
    return range(args.first, args.first + args.seeds)


def many(specs, args, game):
    """For each strategy the facts of all valleys."""
    strategies = [Strategy(s) for s in specs]
    facts = play_all([(s, seed, args.days, args.land, args.gentle, args.north) for s in strategies for seed in valleys(args)], game, args.workers)
    return {s.spec: facts[i * args.seeds:(i + 1) * args.seeds] for i, s in enumerate(strategies)}


# --- what one can ask for

def number(x):
    return "-" if x is None else f"{x:.0f}" if abs(x) >= 100 else f"{x:.1f}"


def table(rows):
    wide = [max(len(r[i]) for r in rows) for i in range(len(rows[0]))]
    for r in rows:
        print("  ".join(c.ljust(w) if i == 0 else c.rjust(w) for i, (c, w) in enumerate(zip(r, wide))).rstrip())


def run(args):
    results = many(args.strategies, args, build(args.rules))
    names = args.show.split(",") if args.show else list(measure.MEASURES)
    rows = [["", *results]]
    for name in names:
        row = [name]
        for facts in results.values():
            values = [v for v in (measure.measure(f, name) for f in facts) if v is not None]
            if not values:
                row.append("-")
            elif measure.MEASURES[name][2]:
                low, high = measure.wilson(sum(values), len(values))
                row.append(f"{sum(values)}/{len(values)} ({100 * low:.0f}-{100 * high:.0f}%)")
            else:
                low, high = measure.bootstrap(values)
                row.append(f"{number(measure.mean(values))} ({number(low)}-{number(high)})" + (f" n={len(values)}" if len(values) < len(facts) else ""))
        rows.append(row)
    table(rows)
    causes = {spec: {} for spec in results}
    for spec, facts in results.items():
        for f in facts:
            for d in f["deaths"]:
                causes[spec][d["by"] or d["cause"]] = causes[spec].get(d["by"] or d["cause"], 0) + 1
    for spec, c in causes.items():
        print(f"\n{spec} lost people to: " + (", ".join(f"{k} {n}" for k, n in sorted(c.items(), key=lambda x: -x[1])) or "nothing"))
    print(f"\n{args.seeds} valleys from number {args.first} on, {args.days} days. In brackets: where the true number lies, 19 times out of 20.")


def compare(args):
    if len(args.strategies) == 1 and args.rules:
        spec = args.strategies[0]
        before, after = many([spec], args, build(args.rules))[spec], many([spec], args, build())[spec]
        names = f"rules of {args.rules}", "rules now"
    elif len(args.strategies) == 2:
        results = many(args.strategies, args, build(args.rules))
        names = tuple(args.strategies)
        before, after = results[names[0]], results[names[1]]
    else:
        sys.exit("compare two strategies, or one with --rules COMMIT")
    rows = [["", names[0], names[1], "difference", "between", "chance", ""]]
    for r in measure.compare(before, after):
        rows.append([r["name"], number(r["before"]), number(r["after"]), f"{r['diff']:+.1f}", f"{number(r['low'])} and {number(r['high'])}", f"{100 * r['chance']:.0f}%", r["verdict"] + (f" (n={r['n']})" if r["n"] < args.seeds else "")])
    table(rows)
    print(f"\n{args.seeds} valleys from number {args.first} on, {args.days} days, each played both ways. chance: how likely it is that this is luck. 'cannot tell' does not mean"
          "\n'the same': look at 'between', and take more valleys (--seeds) if that is too wide. Before you believe it, try it in fresh valleys: --first 1001")
    if args.json:
        Path(args.json).write_text(json.dumps(measure.compare(before, after), indent=1))


def facts(args):
    done = subprocess.run([build()[0], "facts", args.match], capture_output=True, text=True)
    sys.stderr.write(done.stderr)
    if done.returncode == 1:
        sys.exit(done.stdout)
    print(json.dumps(json.loads(done.stdout), indent=1) if args.json else story(json.loads(done.stdout)))


def story(f):
    """The facts of one match, to be read."""
    out = [f"{f['minutes']:.0f} minutes, until day {f['day']}. " + (f"{f['people']} people alive" if f["alive"] else f"The tribe fell after {f['fell']:.0f} minutes") + (f", the neighbours fell after {f['won']:.0f} minutes" if f["won"] is not None else "") + ".",
           f"{f['orders']} orders, {f['refused']} of them refused. {f['born']} born, {f['died']} died, {f['downed']} times somebody was brought down and {f['saved']} times saved. {f['hungry']} hungry evenings, {f['fires_out']} fires out, robbed {f['robbed']} times.", ""]
    rows = [["day", "season", "people", "food", "wood", "orders", "idle", "freezing", "down", "died", "born"]]
    for d in f["days"]:
        rows.append([str(d["day"]), d["season"], str(d["people"]), str(d["food"]), str(d["wood"]), str(d["orders"] + d["led"]), f"{100 * d['idle'] // max(d['awake'], 1)}%", f"{100 * d['cold'] // max(d['lived'], 1)}%", str(d["downed"]), str(d["died"]), str(d["born"])])
    wide = [max(len(r[i]) for r in rows) for i in range(len(rows[0]))]
    out += ["  ".join(c.rjust(w) for c, w in zip(r, wide)) for r in rows] + [""]
    out += [f"winter of day {w['day']}: {w['wood']} wood where {w['need']} were needed, {w['food']} food; {w['people']} people went in, {w['left']} came out" for w in f["winters"]]
    out += [f"minute {d['minute']:.0f}, day {d['day']} ({d['season']}): {d['name']}, {d['age']} days old, dies of {d['cause']}" + (f" ({d['by']})" if d["by"] else "") for d in f["deaths"]]
    first = sorted([*((t, f"{x} built") for x, t in f["built"].items()), *((t, f"{x} learned") for x, t in f["learned"].items())])
    return "\n".join(out + ["first: " + ", ".join(f"{x} {t:.0f}'" for t, x in first)])


def check(args):
    from promises import PROMISES, judge
    game = build(args.rules)
    chosen = [p for p in PROMISES if (args.long or not p.long) and (not args.only or any(w in p.name for w in args.only.split(",")))]
    # All matches of all promises at once, so that no core waits. The same one is played only once.
    jobs, places = [], {}
    strategies = {spec: Strategy(spec) for p in chosen for spec in p.plays}
    seeds = lambda p: args.seeds or p.seeds                                         # noqa: E731
    for p in chosen:
        for spec in p.plays:
            for seed in range(args.first, args.first + seeds(p)):
                key = (spec, seed, p.days, p.land)
                if key not in places:
                    places[key] = len(jobs)
                    jobs.append((strategies[spec], seed, p.days, p.land, False, 0))
    facts = play_all(jobs, game, args.workers)
    rows, broken = [["promise", "is", "between", "should be", "", ""]], 0
    out = []
    for p in chosen:
        got = [[facts[places[(spec, seed, p.days, p.land)]] for seed in range(args.first, args.first + seeds(p))] for spec in p.plays]
        value, low, high, verdict = judge(p, got)
        surprise = "BROKEN" in verdict and not p.issue
        broken += surprise
        rows.append([p.name, number(value), f"{number(low)} and {number(high)}", f"{p.want[0]} to {p.want[1]} {p.unit}", verdict, (f"known: #{p.issue}" if p.issue and "roken" in verdict.lower() else f"but #{p.issue} is open" if p.issue else "")])
        out.append((p, rows[-1]))
    table(rows)
    print()
    for p, _ in out:
        print(f"{p.name}: {p.says}. ({p.source}; {' and '.join(p.plays)}, {seeds(p)} valleys, {p.days} days)")
    if args.write:
        version = facts[0]["version"], facts[0]["rules"]
        lines = [f"Version {version[0]}, rules `{version[1]}`, valleys from number {args.first} on. Written by `lab.py check --write`; do not change it by hand.", "",
                 "| Promise | Is | Between | Should be | |", "|---|---|---|---|---|"]
        lines += [f"| {p.says} | {r[1]} | {r[2]} | {r[3]} | {r[4]}{', ' + r[5] if r[5] else ''} |" for p, r in out]
        file = ROOT / "docs/BALANCE.md"
        text = file.read_text() if file.exists() else "<!-- scores -->\n<!-- /scores -->\n"
        head, rest = text.split("<!-- scores -->", 1)
        file.write_text(head + "<!-- scores -->\n" + "\n".join(lines) + "\n<!-- /scores -->" + rest.split("<!-- /scores -->", 1)[1])
        say(f"written into {file.relative_to(ROOT)}")
    sys.exit(1 if broken else 0)


# --- agents who play as people

PLAY = """#!/usr/bin/env python3
# The table at which one agent plays. It keeps everything that is said on both sides, with the hour in the game and on the wall.
import json, pathlib, subprocess, sys, time
table = pathlib.Path(__file__).resolve().parent / ".table"
words = " ".join(sys.argv[1:]).strip()
if words in ("help", "--help", "-h"):
    sys.exit(subprocess.run([table / "PROGRAM", "orders"]).returncode)
note = words.split(" ", 1)[1] if words.lower().startswith("note ") else None
if note is None:
    done = subprocess.run([table / "PROGRAM", table / "game", words or "look"], capture_output=True, text=True, encoding="utf-8")
    said = done.stdout + done.stderr
    print(said)
else:
    said = ""
    print("noted")
with open(table / "transcript.jsonl", "a", encoding="utf-8") as f:
    f.write(json.dumps({"wall": round(time.time()), "note": note} if note is not None else {"wall": round(time.time()), "orders": words or "look", "said": said}) + "\\n")
"""


def persona(name):
    file = LAB / "players" / f"{name}.md"
    if name.startswith("_") or not file.exists():
        sys.exit(f"there is no player {name}. There are: {', '.join(sorted(f.stem for f in file.parent.glob('[a-z]*.md')))}")
    head, text = file.read_text(encoding="utf-8").split("\n\n", 1)
    return dict(line.split(": ", 1) for line in head.splitlines()), text.strip()


def handbook():
    """The part of the README for players, without the keys of the keyboard."""
    text = (ROOT / "README.md").read_text(encoding="utf-8")
    parts = ["## " + p for p in text.split("\n## ") if p.startswith(("The crossing", "How to survive"))]
    if len(parts) != 2:
        sys.exit("the README has no parts 'The crossing' and 'How to survive' any more: handbook() in lab.py takes the handbook from there")
    lines = [line for line in "\n".join(parts).split("\n### Without a mouse")[0].splitlines() if not line.startswith(("|", "![", "  ![", "Touch an arrow"))]
    return "# Handbook\n\nIt is written for people with a mouse and a keyboard. `./play help` says how to give the same orders in words.\n\n" + "\n".join(lines).strip() + "\n"


def lay(name, seed, days, crossing, gentle, game, into=None):
    """A folder with a table for one agent. Outside of the repository, or the answers would lie within reach."""
    about, text = persona(name)
    folder = Path(into) if into else Path(tempfile.gettempdir()) / "ensemble-tables" / time.strftime("%m%d-%H%M%S") / f"{name}-{seed}"
    table_ = folder / ".table"
    table_.mkdir(parents=True)
    program = Path(game[0])
    shutil.copy(program, table_ / program.name)
    full = about["handbook"] == "full"
    if full:
        (folder / "HANDBOOK.md").write_text(handbook(), encoding="utf-8")
    brief = (LAB / "players/_brief.md").read_text(encoding="utf-8")
    (folder / "BRIEF.md").write_text(brief.replace("{persona}", text).replace("{days}", str(days)).replace("{handbook}", "; read `HANDBOOK.md` first" if full else ""), encoding="utf-8")
    (folder / "play").write_text(PLAY.replace("PROGRAM", program.name), encoding="utf-8")
    (folder / "play").chmod(0o755)
    words = [str(seed)] + (["crossing"] if crossing else []) + (["gentle"] if gentle else []) + ["until", str(days)]
    began = subprocess.run([table_ / program.name, "new", table_ / "game", *words], capture_output=True, text=True, encoding="utf-8")
    (table_ / "test.json").write_text(json.dumps({"player": name, "seed": seed, "days": days, "land": "crossing" if crossing else "valley", "gentle": gentle, "seeks": about["seeks"], "sources": game[1]}))
    (folder / "BEGIN.txt").write_text(began.stdout, encoding="utf-8")
    return folder


FIRST = "Read BRIEF.md in this folder" + ", then BEGIN.txt, which is what the game says when it begins, and play the test it describes to the end. Then write answers.json."


def arena(args):
    folder = lay(args.player, args.seed, args.days, args.crossing, args.gentle, build(args.rules), args.into)
    print(folder)
    say(f"Tell an agent that may work in there and nowhere else:\n  {FIRST}\nafterwards: lab.py review {folder}")


def agents(args):
    """Lets the command-line agent play, some tables at a time. It may run ./play, read the folder and write its answers, nothing else."""
    if not shutil.which("claude"):
        sys.exit("there is no `claude` here. Use `lab.py arena` and tell an agent of your own to play")
    game = build(args.rules)
    tables = []
    for spec in args.players:
        name, _, seed = spec.partition(":")
        tables.append(lay(name, int(seed or 1), args.days, args.crossing, args.gentle, game))

    def one(folder):
        command = ["claude", "-p", FIRST, "--allowedTools", "Bash(./play:*)", "Read(./**)", "Write(./answers.json)"] + (["--model", args.model] if args.model else [])
        with open(folder / ".table/agent.txt", "w") as out:
            subprocess.run(command, cwd=folder, stdout=out, stderr=subprocess.STDOUT, timeout=args.minutes * 60)
        say(f"{folder.name} has finished")

    with ThreadPoolExecutor(args.at_once) as crew:
        for hand in [crew.submit(one, t) for t in tables]:
            try:
                hand.result()
            except subprocess.TimeoutExpired:
                say(f"one of them took longer than {args.minutes} minutes and was stopped")
    review(argparse.Namespace(folders=[str(t) for t in tables], full=False))


def sat_at(folder):
    """What happened at one table: the test, the facts, the transcript, the answers."""
    table_ = Path(folder) / ".table"
    test = json.loads((table_ / "test.json").read_text())
    program = next(p for p in (table_ / "playtest", table_ / "playtest.exe") if p.exists())
    facts_ = json.loads(subprocess.run([program, "facts", table_ / "game.match"], capture_output=True, text=True).stdout)
    file = table_ / "transcript.jsonl"
    lines = [json.loads(x) for x in file.read_text(encoding="utf-8").splitlines()] if file.exists() else []
    answers = Path(folder) / "answers.json"
    try:
        said = json.loads(answers.read_text(encoding="utf-8")) if answers.exists() else {}
    except ValueError as e:
        said = {"story": f"(answers.json cannot be read: {e})"}
    return test, facts_, lines, said


REFUSED = re.compile(r"^\s*(?:\[[^\]]*\]\s*)?(?:\?\s|refused:)")
HOUR = re.compile(r"day \d+ \d\d:\d\d")


def review(args):
    """What one or more tests have to say: first what is certain, then what the players think."""
    rows = [["", "valley", "alive", "people", "lost", "first winter", "orders", "not obeyed", "calls", "notes", "clear", "again"]]
    pages = []
    for folder in args.folders:
        test, f, lines, said = sat_at(folder)
        calls = [x for x in lines if "orders" in x]
        no = [line.strip() for x in calls for line in x["said"].splitlines() if REFUSED.match(line)]
        rows.append([test["player"], str(test["seed"]), "yes" if f["alive"] else f"no, day {f['day']}", str(f["people"]), str(measure.measure(f, "lost")), str(measure.measure(f, "lost_first")), str(f["orders"]), str(len(no)), str(len(calls)),
                     str(sum(x.get("note") is not None for x in lines)), str(said.get("clear", "-")), str(said.get("again", "-"))])
        page = [f"\n=== {test['player']}, valley {test['seed']} ({test['seeks']})", str(folder), "", story(f), ""]
        why = {}
        for line in no:
            reason = re.sub(r"^\s*(\[[^\]]*\]\s*)?(\? .*?: |refused: |\? )", "", line)
            why[reason] = why.get(reason, 0) + 1
        if why:
            page.append("not obeyed: " + "; ".join(f"{k} ({n})" for k, n in sorted(why.items(), key=lambda x: -x[1])[:8]))
        hour = "at the start"
        page.append("\nthinking aloud:")
        for x in lines:
            if x.get("note") is not None:
                page.append(f"  {hour}: {x['note']}")
            elif found := HOUR.findall(x["said"]):
                hour = found[-1]
        page.append("\nanswers:")
        for k, v in said.items():
            page.append(f"  {k}: " + (v if isinstance(v, str) else json.dumps(v, ensure_ascii=False)) if not isinstance(v, list) else f"  {k}:" + "".join("\n    - " + (x if isinstance(x, str) else "; ".join(f"{a}: {b}" for a, b in x.items())) for x in v))
        if args.full:
            page += ["\neverything that was said:"] + [f"\n> {x['orders']}\n{x['said']}" for x in calls]
        pages.append("\n".join(page))
    print("\n".join(pages) + "\n")
    table(rows)
    print("\nThe numbers are from the recording, not from the players. `playtest replay TABLE/.table/game.match TICK FILE` brings back any moment, and `ensemble --load FILE` shows it.")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="what", required=True)

    def common(q, days=9):
        q.add_argument("--seeds", type=int, default=24, help="how many valleys")
        q.add_argument("--first", type=int, default=1, help="number of the first one")
        q.add_argument("--days", type=int, default=days)
        q.add_argument("--land", choices=["valley", "crossing"], default="valley")
        q.add_argument("--north", type=int, default=0, help="1 to 4")
        q.add_argument("--gentle", action="store_true")
        q.add_argument("--workers", type=int)

    q = sub.add_parser("run"); q.add_argument("strategies", nargs="+"); common(q); q.add_argument("--show", help="only these measures, with commas"); q.add_argument("--rules", metavar="COMMIT"); q.set_defaults(do=run)
    q = sub.add_parser("compare"); q.add_argument("strategies", nargs="+"); common(q); q.add_argument("--rules", metavar="COMMIT"); q.add_argument("--json", metavar="FILE"); q.set_defaults(do=compare)
    q = sub.add_parser("check"); q.add_argument("--long", action="store_true", help="also what takes many years"); q.add_argument("--only", help="names, with commas"); q.add_argument("--seeds", type=int, default=0); q.add_argument("--first", type=int, default=1); q.add_argument("--workers", type=int); q.add_argument("--rules", metavar="COMMIT"); q.add_argument("--write", action="store_true", help="into docs/BALANCE.md"); q.set_defaults(do=check)
    for name, do in (("arena", arena), ("agents", agents)):
        q = sub.add_parser(name)
        if do is arena:
            q.add_argument("player"); q.add_argument("seed", type=int, nargs="?", default=1); q.add_argument("--into", metavar="FOLDER")
        else:
            q.add_argument("players", nargs="+", metavar="PLAYER:VALLEY"); q.add_argument("--at-once", type=int, default=2); q.add_argument("--minutes", type=int, default=60); q.add_argument("--model")
        q.add_argument("--days", type=int, default=6); q.add_argument("--crossing", action="store_true"); q.add_argument("--gentle", action="store_true"); q.add_argument("--rules", metavar="COMMIT"); q.set_defaults(do=do)
    q = sub.add_parser("review"); q.add_argument("folders", nargs="+"); q.add_argument("--full", action="store_true", help="also every word that was said"); q.set_defaults(do=review)
    q = sub.add_parser("facts"); q.add_argument("match"); q.add_argument("--json", action="store_true"); q.set_defaults(do=facts)
    args = p.parse_args()
    if hasattr(signal, "SIGPIPE"):
        signal.signal(signal.SIGPIPE, signal.SIG_DFL)       # `| head` is no reason to complain
    args.do(args)


if __name__ == "__main__":
    main()
