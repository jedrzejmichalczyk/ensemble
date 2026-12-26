"""Plays like plain, but nobody sleeps: all night everybody is told again and again to cut wood, and in the morning goes back to other work.

Found by a sceptic in valley 11 (an agent at the table): an order keeps people up for a while, so whoever orders often enough has a second
working day. every: seconds between two orders at night; led: by day the computer leads instead. Compare it with plain, or led with leads.
"""
import importlib.util
from pathlib import Path

_spec = importlib.util.spec_from_file_location("plain", Path(__file__).with_name("plain.py"))
plain = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(plain)


def play(m, every=20, wood_from=3, hunt=True, led=False):
    night = False
    while m.on:
        if m.world["night"]:
            night = True
            up = [p for p in m.grown() if p["is"] == "gatherer" and p["hp"] * 2 > p["full"]]
            if up:
                m.do("gather " + ",".join(f"#{p['id']}" for p in up) + " wood")
            m.watch(every)
            continue
        if night:                               # what plain does by day it does with those who are free
            night = False
            m.do("stop grown")
        if led:
            m.lead(10, "calm")
            continue
        plain.look(m, wood_from, hunt)
        for _ in range(3):
            m.watch(30)
            for lost in [p for p in m.tribe if p["down"]]:
                near = sorted(m.grown(), key=lambda p: abs(p["at"][0] - lost["at"][0]) + abs(p["at"][1] - lost["at"][1]))
                if near:
                    m.do(f"help {plain.someone(near)} #{lost['id']}")
            if not m.cut or not m.on:
                break
