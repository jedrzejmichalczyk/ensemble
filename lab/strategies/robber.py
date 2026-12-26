"""The computer leads the camp by day and nobody sleeps at night, see sleepless; so there is wood for a lodge. On some winter mornings a few hunters walk over to the neighbours and come home with what is in their stores.

Found by a sceptic in valley 11 (an agent at the table), who met nobody there with a spear. day: when they go for the first time; hunters: how
many, at least; times: how many mornings; go=false: they arm themselves and stay at home. Compare it with sleepless:led=true.
"""


def far(p, there):
    return abs(p["at"][0] - there[0]) + abs(p["at"][1] - there[1])


def play(m, day=5, hunters=3, times=1, go=True):
    been, night = 0, False
    while m.on:
        if m.world["night"]:
            night = True
            up = [p for p in m.grown() if p["is"] == "gatherer" and p["hp"] * 2 > p["full"]]
            if up:
                m.do("gather " + ",".join(f"#{p['id']}" for p in up) + " wood")
            m.watch(20)
            continue
        if night:
            night = False
            m.do("stop grown")
        if m.day >= day - 2 and been < times:
            arm(m, hunters)
        m.lead(10, "calm")
        there = m.world.get("rivals")
        fit = [p for p in m.tribe if p["is"] == "hunter" and not p["down"] and p["hp"] * 2 > p["full"] and p["warm"] > 60]
        if there and been < times and m.day >= day and 6 <= m.hour < 11 and len(fit) >= hunters:
            been += 1
            if go:
                raid(m, {p["id"] for p in fit}, there)


def arm(m, hunters):
    lodge = next((b for b in m.camp if b["is"] == "lodge"), None)
    free = [p for p in m.grown() if p["is"] == "gatherer" and p["does"] not in ("building", "learning")]
    if not free:
        return
    if not lodge:
        if m.stock["wood"] >= 110:
            m.do(f"build #{free[0]['id']} lodge")
    elif not lodge["built"]:
        if not any(p.get("target") == lodge["id"] for p in m.grown()):
            m.do(f"help #{free[0]['id']} #{lodge['id']}")
    elif sum(p["is"] == "hunter" or p["does"] == "learning" for p in m.grown()) < hunters and m.stock["wood"] >= 20 and m.stock["flint"] >= 10:
        m.do("hunter")


def raid(m, who, there):
    begun, sent = m.day, set()
    while m.on and m.day == begun and m.hour < 16:                      # nobody leads the camp meanwhile: the computer would call them home
        band = [p for p in m.tribe if p["id"] in who and not p["down"] and not p["carries"] and p["hp"] * 3 > p["full"]]
        if not band:                            # full arms walk home by themselves
            return
        fire = next((t for t in m.world["seen"] if t.get("rival") and t["is"] == "hearth"), None)
        late = [p for p in band if p["id"] not in sent or p["does"] not in ("walking", "attacking")]
        if fire and min(far(p, there) for p in band) < 14:
            late = [p for p in band if p.get("target") != fire["id"]]
            if late:
                m.do(f"hunt {','.join('#%d' % p['id'] for p in late)} #{fire['id']}")
        elif late:
            m.do(f"march {','.join('#%d' % p['id'] for p in late)} {there[0]},{there[1] + 3}")
            sent |= {p["id"] for p in late}
        m.wait(3)
