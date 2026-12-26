"""Over the mountains behind one of the leaders in tools/leader.h. who: 0 to 11, how well and which way they lead."""


def play(m, who=5):
    while m.on:
        m.lead(60, who)
