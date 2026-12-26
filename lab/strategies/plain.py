"""What a sensible newcomer might do, with the handbook and no tricks. It uses only what the screen shows, never the computer's own leader.

Food for tomorrow first, then roofs, then wood for the winter from the day it was told to. every: seconds between two looks;
wood_from: the day from which most of them cut wood; hunt: whether hunters go after deer.
"""

PLANTS = {"summer": ["berries", "roots"], "autumn": ["nuts", "berries", "roots"], "thaw": ["roots", "fish"], "winter": ["fish"]}


def someone(people):
    return "#%d" % people[0]["id"]


def play(m, every=30, wood_from=3, hunt=True):
    while m.on:
        look(m, wood_from, hunt)
        for _ in range(3):                      # an alarm ends the waiting: help whoever lies there, then go on
            m.watch(every)
            for lost in [p for p in m.tribe if p["down"]]:
                near = sorted(m.grown(), key=lambda p: abs(p["at"][0] - lost["at"][0]) + abs(p["at"][1] - lost["at"][1]))
                if near:
                    m.do(f"help {someone(near)} #{lost['id']}")
            if not m.cut or not m.on:
                break


def look(m, wood_from, hunt):
    w, stock = m.world, m.stock
    if w["night"]:
        return
    year = m.day % 6                            # 4 and 5 are winter
    free = [p for p in m.grown("idle") if p["is"] == "gatherer"]
    building = any(not b["built"] for b in m.camp)
    if free and not building:
        if w["people"] + 2 > w["beds"] and stock["wood"] >= 60 and stock["hides"] >= 4:
            m.do(f"build {someone(free)} hut"), free.pop(0)
        elif not m.have("rack") and stock["wood"] >= 90 and year < 3:
            m.do(f"build {someone(free)} rack"), free.pop(0)
        elif not m.have("snare") and stock["wood"] >= 40:
            home = w["home"]
            for dx, dy in ((11, 0), (0, 11), (-11, 0), (0, -11), (8, 8), (-8, -8)):
                if not any(line.startswith("?") or "refused" in line for line in m.do(f"build {someone(free)} snare {home[0] + dx},{home[1] + dy}")):
                    free.pop(0)
                    break
    if w["people"] < w["beds"] and stock["food"] >= 100 + 2 * w["meal"] and year != 4:
        m.do("child")
    need = w["burns"] * w["winter_days"]
    saving = m.day >= wood_from and stock["wood"] < need
    for n, person in enumerate(free):
        hungry = stock["food"] < w["meal"] * 2
        want_wood = stock["wood"] < 60 or (saving and n % 3 != 2) or (not hungry and n % 3 == 2)
        for thing in (["wood"] if want_wood else []) + PLANTS[w["season"]] + ["snares", "wood"]:
            if thing == "snares" and not m.have("snare"):
                continue
            if any("->" in line for line in m.do(f"gather #{person['id']} {thing}")):
                break
    if hunt:
        for person in m.grown("idle"):
            if person["is"] == "hunter" and person["hp"] * 2 > person["full"]:
                m.do(f"hunt #{person['id']} deer")
