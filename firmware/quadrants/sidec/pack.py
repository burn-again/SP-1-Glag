#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Side C's notes and settings, from notes.json.gz and settings.json (the tuner's; README.md) into what sidec.c plays from flash:
#   notes.bin   every loop, 12 pieces by 6 speeds (the records: sidec.c, "the notes")
#   rows.h      the players of each piece, and where its loops are
# All that can be worked out beforehand is: who plays a note, its key and velocity, how long it is held. trims.json has the few notes
# that would pass full scale: [ms, key] and how much softer, by piece and speed.
import gzip, json, os, struct, sys
D = os.path.dirname(os.path.abspath(__file__))
J = json.loads(gzip.open(D + "/notes.json.gz").read())
G = json.load(open(D + "/settings.json"))
TRIM = json.load(open(D + "/trims.json")) if os.path.exists(D + "/trims.json") and "--untrimmed" not in sys.argv else {}
PAD, LOW, ARP, MEL, ANS, BASS, COMP, MORE, DRUMS, HATS, WIND, SIREN, HAMMER = range(13)
INST, GAIN, LP, HP, OCT, TONE, LEN, ECHO, VERB, CHR, ROT, POLY, REF, MUTE = range(14)
AIR, KIT, WITH, COPY = 100, 200, 300, 400
# echo, reverb, pan, how long; by part (lq.c)
BASE = [(.08, .42, .5, .7), (.16, .24, .46, .55), (.30, .38, .58, .55), (.30, .38, .56, .55), (.34, .42, .36, .55), (.04, .08, .5, .55), (.22, .34, .40, .5),
        (.36, .45, .62, .55), (.08, .14, .5, .5), (.14, .18, .6, .5), (0, .3, .5, .5), (.6, .3, .5, .5), (.3, .8, .5, .5)]
# v23's movements (lt.h's numbers), and from 16 its echo and room
C_PAD, C_OPENP, C_WIND, C_HZ, C_LOW, C_BAND, C_LEAD, C_BASS, C_COMP, C_DRUMS, C_HATS, C_OPEN, SP = 0, 1, 3, 4, 5, 6, 9, 10, 11, 12, 13, 14, 16
MOVES = {PAD: C_PAD, LOW: C_BASS, ARP: C_LEAD, MEL: C_LEAD, ANS: C_LEAD, BASS: C_BASS, COMP: C_COMP, MORE: C_LEAD, DRUMS: C_DRUMS, HATS: C_HATS}
TINY = 45                                       # tune_hits.h's first
SLOW = {0, 5, 7, 9, 13, 14, 16, 19, 20, 29, 31, 34, 36, 37, 44, TINY + 8, TINY + 13, TINY + 14}
ROLE, SOFT, LONG = [0, 1, 1, 2, 2, 2, 1, 1, 1], [0, 0, 0, 0, 0, 0, 1, 1, 1], [0, 0, 0, 0, 1, 1, 0, 0, 0]
# as loud as side A's harbor at the same sliders, dB (README.md)
LEVEL = {"0000": -1.0, "0010": -6.3, "0011": -9.3, "0100": 6.9, "0101": -12.5, "0110": 12.5, "0111": -4.4, "1000": 2.4, "1001": -9.4, "1011": -9.9, "1100": -5.2, "1111": -5.0}
clamp = lambda x: 0.0 if x < 0 else 1.0 if x > 1 else x
F = lambda x: ("%.7g" % x if "." in "%.7g" % x or "e" in "%.7g" % x else "%.7g.0" % x) + "f"

def varint(n):
    o = bytearray()
    while n > 127:
        o.append(n & 127 | 128)
        n >>= 7
    o.append(n)
    return bytes(o)

def piece(code):
    m = G[code]
    T = [p["f"] for p in m["a"]][:13]
    owner = lambda g: int(T[g][INST]) - WITH if WITH <= T[g][INST] < COPY else g
    on = lambda g: T[g][INST] >= 0 and T[g][MUTE] == 0
    # the channels, handed out as the tuner did: Glag's four in turn, and places of their own for the tiny ones
    ch, used, places = {}, 0, 0
    for g in range(13):
        i = int(T[g][INST])
        if TINY <= i < AIR:
            ch[g] = 4 + places
            places += 1
        elif 0 <= i < AIR or KIT <= i < KIT + 30:
            ch[g] = used
            used += 1
    assert used <= 4 and places <= 3, code
    idle = lambda c: c not in ch.values()
    def heard(g, own):
        w = .5 / max(own, 1e-4)
        return min(w, 2.9) if g < 4 and idle(g) else 1.0
    out, who = [], {}
    kit = None
    for g in range(13):
        i, f = int(T[g][INST]), T[g]
        if i < 0 or i >= WITH:
            continue
        shared = [k for k in range(13) if k != g and owner(k) == g]
        assert f[MUTE] == 0 and f[ROT] in (0, 1, 2)
        iskit = i >= KIT
        b = BASE[g]
        ln = .5 if iskit else clamp(b[3] + f[LEN])
        p = dict(part=g, voice=i, ch=ch.get(g, 7), poly=int(f[POLY]) or 8, move=MOVES[g], pad=int(g == PAD), ref=f[REF] or 1.0, gain=f[GAIN], lp=f[LP], hp=f[HP], tone=f[TONE], echo=f[ECHO], verb=f[VERB],
                 c=(.5, ln, b[0], b[1], b[2], f[CHR] if f[CHR] >= 0 else .5), we=1.0, wv=1.0)
        l = f[LEN]
        p["held"] = (.35, 2.0, .85, 1.4) if g == PAD else (.02 + .2 * l * (l > 0), .6, .75, .35 + .8 * clamp(.5 + l))
        if i >= KIT + 30:
            kit = dict(light=1, kit=i - KIT - 30, echo=clamp(.25 + b[0] - .08 + f[ECHO]), verb=clamp(.30 + b[1] - .14 + f[VERB]), move=MOVES[g], ref=1.0, gain=f[GAIN], lp=f[LP], hp=f[HP], rot=int(f[ROT]), part=g)
            continue
        if AIR <= i < KIT:
            p["we"] = p["wv"] = heard(g, f[GAIN])
            p["held"] = (.5 if g == PAD else .06, 0, 0, (1.6 if g == PAD else .7) * 2 ** (2 * l))
        elif p["ch"] >= 4 or p["ch"] < g:
            p["we"], p["wv"] = heard(g, f[GAIN] * clamp(b[0] + f[ECHO])), heard(g, f[GAIN] * clamp(b[1] + f[VERB]))
        if iskit:
            kit = dict(light=0, kit=i - KIT, ch=p["ch"], rot=int(f[ROT]), part=g)
            p["voice"] = 24                 # GV_KIT
        who[g] = len(out)
        out.append(p)
    assert len(out) <= 7
    return dict(code=code, T=T, owner=owner, on=on, players=out, who=who, kit=kit, w=m["w"], room=int(m["x"]["room"]), echo=int(m["x"]["echo"]), h=int(m["h"]))

def need(P):
    n = {C_OPEN, SP + 0, SP + 1, SP + 3} | {p["move"] for p in P["players"]}
    if P["kit"]:
        n.add(MOVES[P["kit"]["part"]])
    if P["T"][PAD][INST] >= 0 and P["owner"](PAD) == PAD:
        n.add(C_OPENP)
    if P["T"][WIND][INST] == COPY:
        n |= {C_WIND, C_HZ, C_LOW, C_BAND}
    return sorted(n)

NOTE, HIT, CHORD, KNOCK, MOVE, SET, MARK, END = 0, 1, 2, 3, 4, 5, 6, 7

def loop(P, k, lohi):
    o, T, owner, on = J[P["code"]][k], P["T"], P["owner"], P["on"]
    trim = {(a, b): c for a, b, c in TRIM.get(P["code"], {}).get(k, [])}
    recs, seen, order = [], {}, 0
    def add(t, prio, b):
        nonlocal order
        recs.append((t, prio, order, b))
        order += 1
    def value(s, v):
        lo, hi = lohi[s]
        return struct.pack("<H", int(round(65535 * (v - lo) / (hi - lo))) if hi > lo else 0)
    curve = lambda s: o["ctl"][s] if s < SP else o["sp"][s - SP]
    for s in need(P):
        c = curve(s)
        add(0, 0, bytes([SET << 5 | s]) + value(s, c[0][1]))
        for a, b in zip(c, c[1:]):
            if b[1] != a[1]:
                add(a[0] * 10, 1, bytes([MOVE << 5 | s]) + varint(b[0] - a[0]) + value(s, b[1]))
    own = lambda g: 1.0 if owner(g) == g else T[g][GAIN]
    shared = lambda g: any(k_ != g and owner(k_) == g for k_ in range(13))
    def vel(g, raw):                        # begin_()
        q = owner(g)
        x = min(1.0, max(.03, raw * own(g))) if shared(q) else min(1.0, max(.04, raw))
        return x
    def key(g, midi):
        q = owner(g)
        n = int(midi + .5) + 12 * int(T[g][OCT]) + (12 * int(T[q][OCT]) if q != g else 0)
        while n > 108:
            n -= 12
        while n < 22:
            n += 12
        return n
    def chord(t, e, first):
        add(t, 2, bytes([MARK << 5]))
        if not on(PAD) or not on(owner(PAD)) or T[owner(PAD)][INST] >= KIT:
            return
        q = owner(PAD)
        n = int(T[PAD][POLY]) or 8
        n = n if n < 5 else 4 if T[q][INST] < AIR else 3
        notes = [x for x in e[3:3 + min(n, 5)] if x > 0]
        add(t, 2, bytes([CHORD << 5 | int(first) << 4 | P["who"][q], len(notes), int(127 * vel(PAD, .7) * trim.get((t, -10), 1.0))]) + bytes(key(PAD, x) for x in notes))
    for e in o["start"]:
        chord(0, e, True)
    notes = {}
    for e in o["ev"]:
        t, x = e[0] * 10 + int(e[1] / 48), e[1:]
        kind, g = int(x[1]), int(x[2])
        ref = T[g][REF] or 1.0
        if kind == 0:                       # a note
            q = owner(g)
            if not on(g) or not on(q) or T[q][INST] >= KIT:
                continue
            ms = int(1000 * x[5])
            least = 220 if int(T[q][INST]) in SLOW or T[q][INST] >= AIR and T[q][INST] != AIR + 6 else 60
            ms = max(25, int(max(ms, least) * 2 ** (2 * T[q][LEN])))
            notes[int(x[6])] = [t + int(x[8] / 48), P["who"][q], key(g, x[3]), .7 * x[4] / ref, ms, g]
        elif kind == 1:                     # let go before its time
            n = notes.get(int(x[6]))
            if n and t <= n[0]:             # (before it has begun)
                del notes[int(x[6])]
            elif n and n[0] + n[4] > t:
                n[4] = t - n[0]
        elif kind == 4:
            chord(t, x, False)
        elif kind in (2, 3):                # a hit
            K = P["kit"]
            q = owner(g)
            if not on(g) or not K or q != K["part"]:
                continue
            if kind == 2:
                d = int(x[3]) % 9
                role, soft, long_, v = ROLE[d], SOFT[d], LONG[d], .75 * x[4] / ref * (.7 if d == 5 else 1.0)
            else:
                role, soft, long_, v = 1 if x[3] == 1 else 2, int(x[3] != 0), 0, .6 * x[4] / ref
            role = (role + K["rot"]) % 3
            v = min(1.0, max(.03, v * own(g))) if shared(q) else min(1.0, max(.03, v))
            v *= trim.get((t, -1 - role), 1.0)
            u = int(round(4095 * v))
            add(t, 3, bytes([HIT << 5 | role | soft << 2 | long_ << 3]) + struct.pack("<H", u))
        elif kind == 5 and T[HAMMER][INST] == COPY and on(HAMMER):
            add(t, 3, bytes([KNOCK << 5]) + struct.pack("<HH", int(round(16 * x[3])), int(round(4095 * x[4] * trim.get((t, -20), 1.0)))))
        else:
            assert kind in (5,), kind
    for t, who, n, raw, ms, g in notes.values():
        v = int(127 * vel(g, raw) * trim.get((t, n), 1.0))
        add(t, 3, bytes([NOTE << 5 | who, n, max(1, v)]) + varint(ms))
    # how long its echo is: in one piece it changes on the way
    DIV = lambda s: 5 if s < 2.5 else 6 if s < 3.5 else 7 if s < 5 else 0 if s < 7 else 1
    div0 = was = DIV(o["sp"][2][0][1]) if P["echo"] < 0 else P["echo"] % 9
    for t, s in o["sp"][2] if P["echo"] < 0 else ():
        if DIV(s) != was:
            was = DIV(s)
            add(10 * t, 2, bytes([MARK << 5 | 16 | was]))
    end = 10 * o["ticks"]
    recs.sort(key=lambda r: r[:3])
    b, now = bytearray(), 0
    for t, _, _, r in recs:
        t = min(t, end - 1)
        b += varint(t - now) + r
        now = t
    b += varint(end - now) + bytes([END << 5])
    bpm = o["sp"][5][-1][1]                 # (full bloom's drifts; it has no echo to follow it)
    assert P["echo"] == 9 or len(set(p[1] for p in o["sp"][5])) == 1
    grid = bpm
    while bpm > 120:
        bpm *= .5
    while bpm < 20:
        bpm *= 2
    return bytes(b), bpm, grid, div0

def main():
    codes = sorted(G)
    data, H = bytearray(), []
    w = H.append
    w("/* made by sidec/pack.py from settings.json and notes.json.gz: not to be changed by hand */")
    pl, rows, st, role = [], [], [], []
    for code in codes:
        P = piece(code)
        lohi = {}
        for s in need(P):
            v = [q[1] for k in J[code] for q in (J[code][k]["ctl"][s] if s < SP else J[code][k]["sp"][s - SP])]
            lohi[s] = (min(v), max(v))
        loops = []
        for k in range(-3, 3):
            b, bpm, grid, div = loop(P, str(k), lohi)
            loops.append("{%d, %s, %s, %d}" % (len(data), F(bpm), F(grid), div))
            data += b
        first = len(pl)
        for p in P["players"]:
            v = p["voice"]
            role.append(p["part"])
            kind = v - AIR if p["ch"] == 7 else v - TINY if p["ch"] >= 4 else v
            pl.append("\t{%d, %d, %d, %d, %d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s}, /* %s: %s */" % (
                kind, p["ch"], p["poly"], p["move"], p["pad"], F(1.0 / p["ref"] if p["pad"] else 1.0), F(p["gain"]), F(p["lp"]), F(p["hp"]), F(p["tone"]), F(p["echo"]), F(p["verb"]),
                ", ".join(F(x) for x in p["c"]), F(p["we"]), F(p["wv"]), ", ".join(F(x) for x in p["held"]), code, "PAD LOW ARP MEL ANS BASS COMP MORE DRUMS HATS".split()[p["part"]]))
        s0 = len(st)
        for s in need(P):
            st.append("\t{%d, %s, %s}," % (s, F(lohi[s][0]), F(lohi[s][1])))
        K, T = P["kit"], P["T"]
        k = "{%d, %d, %d, %d, %s, %s, %s, %s, %s}" % (1 + K["light"], K["kit"], K.get("ch", 7), MOVES[K["part"]], *(F(K.get(x, 0)) for x in ("gain", "lp", "hp", "echo", "verb"))) if K else "{0}"
        wi, ha = T[WIND], T[HAMMER]
        wind = "{%s, %s, %s, %s}" % (F(wi[GAIN]), F(2 ** (2 * wi[TONE])), F(clamp(wi[ECHO])), F(clamp(.3 + wi[VERB]))) if wi[INST] == COPY and P["on"](WIND) else "{0}"
        ham = "{%s, %s, %s, %s}" % (F(ha[GAIN]), F(2 ** ha[OCT]), F(.35 * (1 + 2 * ha[ECHO])), F(.9 * (1 + ha[VERB]))) if ha[INST] == COPY and P["on"](HAMMER) else "{0}"
        w0, w1, w2, w3 = P["w"]
        rows.append("\t{%d, %d, %d, %d, %d, %d, %d, %s, %s, %s, %s, %s,\n\t\t%s,\n\t\t%s, %s,\n\t\t{%s}}, /* %s %s */" % (
            P["h"], first, len(P["players"]), s0, len(st) - s0, P["room"], P["echo"] == 9, F(w0), F(w1), F(w2 or 1), F(w3 or 1), F(10 ** (LEVEL[code] / 20)), k, wind, ham, ", ".join(loops), code, G[code]["name"]))
    w("static const sc_player PLAYER[] = {\n%s\n};" % "\n".join(pl))
    w("#ifdef QD_OPEN\nstatic const uint8_t ROLE[] = {%s};        /* each one's part (pack.py) */\n#endif" % ", ".join(map(str, role)))
    w("static const sc_stream STREAM[] = {\n%s\n};" % "\n".join(st))
    w("static const sc_piece PIECE[] = {\n%s\n};" % "\n".join(rows))
    open(D + "/rows.h", "w").write("\n".join(H) + "\n")
    open(D + "/notes.bin", "wb").write(data)
    print("notes.bin %d bytes" % len(data))
main()
