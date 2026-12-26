#!/usr/bin/env python3
"""The laboratory: plays Ensemble many times and says what may be said about it. See lab/README.md.

  lab.py run leads leads:every=150 asleep        some strategies, side by side
  lab.py compare leads leads:every=150           two of them, valley by valley
  lab.py compare leads --rules HEAD              one of them, under the rules of a commit and under those in the working folder
  lab.py check                                   does the game keep its promises? (promises.py)
  lab.py arena newcomer 7                        a table for an agent who plays as a person; then: lab.py review FOLDER
  lab.py facts last.match                        what happened in a recorded match, of anybody

A strategy is a file in lab/strategies with play(m, ...); NAME:key=value,key=value sets what it takes.
"""
import argparse
import hashlib
import importlib.util
import json
import os
import signal
import subprocess
import sys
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
        self.code = hashlib.sha256(self.file.read_bytes() + (LAB / "ensemble.py").read_bytes()).hexdigest()[:16]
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
    q = sub.add_parser("facts"); q.add_argument("match"); q.add_argument("--json", action="store_true"); q.set_defaults(do=facts)
    args = p.parse_args()
    if hasattr(signal, "SIGPIPE"):
        signal.signal(signal.SIGPIPE, signal.SIG_DFL)       # `| head` is no reason to complain
    args.do(args)


if __name__ == "__main__":
    main()
