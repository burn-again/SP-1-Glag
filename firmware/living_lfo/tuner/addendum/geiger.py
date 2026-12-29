#!/usr/bin/env python3
"""Geiger's addendum: the loop side C has on the SP-1 at x1 (quadrants/sidec/notes.json.gz), and six rocker steps made from it at the one tempo -> geiger.json
A step is rules and an eight-bar beat; none of them has notes of its own. In a bar's line a character is a sixteenth: . nothing, 1 to 9 how hard."""
import gzip, json, sys
o = json.loads(gzip.open(sys.argv[1]).read())["0011"]["0"]
r = lambda x, n: float(f"%.{n}g" % x)
n, d, t, ch = [], [], [], []
for e in o["ev"]:
    ms = e[0] * 10 + e[1] / 48; k = e[2]
    if k == 0: n.append([round(ms, 2), e[3], round(e[4], 2), r(e[5], 3), r(e[6], 3), r(e[8], 3)])
    elif k == 2: d.append([round(ms, 2), int(e[4]), r(e[5], 3)])
    elif k == 3: t.append([round(ms, 2), r(e[5], 3), round(e[9])])
    elif k == 4: ch.append([round(ms, 2)] + [round(x, 2) for x in e[4:9]])
S = [round(x, 2) for x in o["start"][0][3:8]] if o["start"] else ch[0][1:]
# K kick, S snare, G ghost (the soft snare), H hats; x: [sixteenth, lane, how hard] between the sixteenths
B = lambda K="", S="", G="", H="", x=(): {"K": K, "S": S, "G": G, "H": H, "x": list(x)}
tri = lambda a, b, n, v0, v1, lane=7: [[round(a + (b - a) * i / n, 3), lane, round(v0 + (v1 - v0) * i / (n - 1), 2)] for i in range(n)]
def rush(a, b, v0, v1):                 # ticks, from eight a second to thirty-two
    out, p, g = [], a, 1.0
    while p < b:
        k = (p - a) / (b - a); out.append([round(p, 3), 3, round(v0 + (v1 - v0) * k, 2)]); p += 1.0 * 0.25 ** k
    return out
UP1 = [
    B("9..6....8....5..", "....8.....7.....", ".......2......2.", "4.2.24.3.2.23.43"),
    B("9..6....8....6..", "....8.....7.....", "......2.......2.", "42.24.3..2.23.2."),
    B("9.....6...9.....", "....8.......7...", ".......2.....2.3", "4.24.2.32.24.3.2"),
    B("9..6....9.......", "....8.....6.....", "",                 "42.24.32........", tri(12, 16, 6, 0.30, 0.62)),
    B("..9..6...8....6.", "....8.....7.....", ".......2........", "..42.24.32.23.4."),
    B("9..6..5..8......", "....8.....7.....", ".......2.....2..", "42.24.3.2.4.23.2"),
    B("9.......6..6....", "....8.......7...", ".......2..2.....", "4.2.24.32.23.4.2"),
    B("9..6............", "....8...........", "",                 "42.2............", tri(13, 16, 3, 0.32, 0.60)),
]
UP2 = [
    B("9..69..6......6.", "........8...8...", "..........2.....", "42.242.232.232.2"),
    B("9..6..9..6..9...", "....8.....8.....", ".............23.", "4.42.4.42.4.42.4"),
    B("....9.....8.....", "",                 "5..4...5.....3..", "4223422342234223"),      # the kit turned round: the snare's rhythm on the kick, the kick's on the ghosts
    B("....9.....8.....", "",                 "5..4...5........", "42234223........", tri(12, 16, 5, 0.28, 0.55)),
    B("", "....8.......8...", "",                               "4.2.4.2.4.2.4.2.", [[0, 0, .9], [2.667, 0, .6], [5.333, 0, .75], [8, 0, .9], [10.667, 0, .6], [13.333, 0, .75]]),
    B("9.....9.....9...", "...8.....8.....8", "",               "2.42.42.42.42.42"),
    B("9......9......9.", "....8.......8...", "..........2.....", "................", rush(8, 16, .16, .36)),
    B("9..6............", "....8...........", "",               "................", rush(5, 12, .16, .44)),
]
DN1 = [B("9...............", "..........6.....", "", "4.......3......."), B("9...............", "", "..........3.....", "4.......3.....2.")] * 4
# (that kit has one voice for kick, snare and ghost: no two of them at once, and the beat's end runs into its beginning)
for name, beat in (("up 1", UP1), ("up 2", UP2), ("down 1", DN1)):
    at = sorted([(16 * i + p, l) for i, b in enumerate(beat) for l in "KSG" for p, c in enumerate(b[l]) if c != "."] + [(16 * i + x[0], x[1]) for i, b in enumerate(beat) for x in b["x"] if x[1] != 3])
    for a, b in zip(at, at[1:]): assert b[0] - a[0] > 0.6, (name, a, b)
    assert all(len(b[l]) in (0, 16) for b in beat for l in "KSGH"), name
# beat: its eight bars, 0 as stored, null none. arp, low, bass: 1 as stored, 0 none, n: the first note of every n-th bar (arp 0.5: every other note); "kick": the bass's last note, on the kicks.
# rest: the bars (of eight) in which the arpeggio rests. ticks: how many of Geiger's own. stop: from where to where (bar, sixteenth) nothing but the counter sounds
STEPS = {
    "0": {},
    "1": {"beat": UP1},
    "2": {"beat": UP2, "bass": "kick", "rest": [0, 1, 2, 3], "ticks": 0.7},
    "-1": {"beat": DN1, "arp": 0.5, "bass": 2, "ticks": 0.35, "echo": 0.08},
    "-2": {"beat": None, "arp": 2, "low": 1, "bass": 0, "ticks": 0.10, "pad": 1, "echo": 0.14, "room": 0.12},
    "-3": {"beat": None, "arp": 0, "low": 0, "bass": 0, "ticks": 0.045, "pad": 1, "keep": 1, "echo": 0.2, "room": 0.24, "move": 0.12},
}
DRONE = {"i": [109, 5], "g": 0.0, "lp": 0, "hp": 0, "oct": 0, "tone": -0.3, "len": 0.3, "echo": 0.1, "verb": 0.4, "n": 0}
json.dump({"ms": o["ticks"] * 10, "at": o["at"] * 10, "bar": 1500, "n": n, "d": d, "t": t, "ch": ch, "ch0": S, "ctl": o["ctl"], "sp": o["sp"], "steps": STEPS, "drone": DRONE}, open(sys.argv[2], "w"), separators=(",", ":"))
print(len(n), "notes", len(d), "hits", len(t), "ticks", len(ch), "chords", ch, S)
