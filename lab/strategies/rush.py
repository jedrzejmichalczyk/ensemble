"""A lodge first, four hunters, and straight into the neighbours' camp on the first day, before anybody there has a spear.

The plan that won nearly every match when issue #10 was written. The camp lies opposite, as far from the other corner as ours is from this
one: who has played once knows that. hunters: how many go; every: seconds between two orders in the fight. The computer looks after the camp.
"""


def near(a, b):
    return abs(a["at"][0] - b[0]) + abs(a["at"][1] - b[1])


def play(m, hunters=4, every=4):
    home = m.world["home"]
    there = [127 - home[0], 127 - home[1]]
    m.do("build grown lodge")
    while m.on and not m.won:
        spears = [p for p in m.tribe if p["is"] == "hunter"]
        if m.grown("idle"):
            m.do("gather idle wood" if m.stock["wood"] < 60 else "gather idle berries")
        if m.have("lodge"):
            if len(spears) >= hunters:
                break
            if m.stock["wood"] >= 20 and m.stock["flint"] >= 10:
                m.do("hunter")
        m.wait(5)
    beaten, sent = False, set()                 # those on their way need no second order, whatever the computer has told them since
    while m.on and not m.won:
        m.lead(1, "calm")
        fit = [p for p in m.tribe if p["is"] == "hunter" and not p["down"] and p["hp"] * 3 > p["full"]]
        beaten = len(fit) < 2 if not beaten else len(fit) < hunters         # home, until there are enough again
        if fit and not beaten and not m.world["night"]:
            who = ",".join(f"#{p['id']}" for p in fit)
            there = m.world.get("rivals", there)
            foes = [t for t in m.world["seen"] if t.get("rival") and t["is"] in ("hunter", "gatherer") and near(t, there) < 40]
            if foes:
                m.do(f"hunt {who} #{min(foes, key=lambda t: near(t, fit[0]['at']))['id']}")
            else:
                late = [p for p in fit if p["id"] not in sent or p["does"] == "idle"]
                if late:
                    m.do(f"march {','.join('#%d' % p['id'] for p in late)} {there[0]},{there[1] + 3}")
                    sent |= {p["id"] for p in late}
            m.wait(every - 1)
        else:
            sent.clear()
            if beaten and m.have("lodge") and m.stock["wood"] >= 60:
                m.do("hunter")
            m.wait(20)
    while m.on:
        m.lead(5, "calm")
        m.wait(25)
