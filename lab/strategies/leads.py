"""The computer leads, but looks only now and then: a stand-in for people with slow or quick hands.

every: seconds between two looks, give or take a quarter, for people are no clocks (0: never again after the first), lead: how long each look
lasts, first: how long the very first one, how: words for it, joined by +: calm (never raids), generous (gives first), north, rash
"""


def play(m, every=60, lead=5, first=20, how=""):
    words = [w for w in str(how).split("+") if w]
    m.lead(first, *words)
    while m.on:
        if every:
            m.wait(max(m.random.uniform(0.75, 1.25) * every - lead, 0))
            m.lead(lead, *words)
        else:
            m.wait(60)
