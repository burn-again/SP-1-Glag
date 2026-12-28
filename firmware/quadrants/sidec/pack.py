#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Side C's settings, from settings.json (the tuner's) into what sidec.c and sidec_rules.c have in flash:
#   rows.h      each piece, and its players
#   parts.h     which of v23's parts each of them plays, and how: its key, how hard, how long
# tops.json is how hard a part may play at most, by piece and part ("kit0" to "kit2": kick, snare, hat): so that no note passes full scale (../RULES.md).
import json, os
D = os.path.dirname(os.path.abspath(__file__))
G = json.load(open(D + "/settings.json"))
TOP = json.load(open(D + "/tops.json")) if os.path.exists(D + "/tops.json") else {}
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
LEVEL = {"0000": -1.0, "0010": -6.3, "0011": -9.3, "0100": 6.9, "0101": -12.5, "0110": 12.5, "0111": -4.4, "1000": 2.4, "1001": -9.4, "1010": -1.5, "1011": -9.9, "1100": -5.2, "1111": -5.0}
clamp = lambda x: 0.0 if x < 0 else 1.0 if x > 1 else x
F = lambda x: ("%.7g" % x if "." in "%.7g" % x or "e" in "%.7g" % x else "%.7g.0" % x) + "f"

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

def parts(P):
    """v23's parts as the piece has them: who plays each, and how (sidec_rules.c)"""
    T, owner, on, K, top = P["T"], P["owner"], P["on"], P["kit"], TOP.get(P["code"], {})
    own = lambda g: 1.0 if owner(g) == g else T[g][GAIN]
    shared = lambda g: any(k != g and owner(k) == g for k in range(13))
    o = []
    for g in range(10):
        q, f = owner(g), T[g]
        t = str(g)
        if g >= DRUMS:
            who = 0 if on(g) and K and q == K["part"] else -1
            o.append((who, 0, 127, 0, 0, 1.0, (.75 if g == DRUMS else .6) / (f[REF] or 1.0) * (own(g) if who == 0 and shared(q) else 1.0), .03))
            continue
        if not on(g) or not on(q) or T[q][INST] >= KIT:
            o.append((-1, 0, 0, 0, 0, 1.0, 1.0, 0.0))
            continue
        i, oct_ = int(T[q][INST]), 12 * int(f[OCT]) + (12 * int(T[q][OCT]) if q != g else 0)
        soft, low = .7 / (f[REF] or 1.0) * (own(g) if shared(q) else 1.0), .03 if shared(q) else .04
        if g == PAD:                        # (its chord: as many notes as it was given, or as the voice has)
            n = int(f[POLY]) or 8
            n = n if n < 5 else 4 if i < AIR else 3
            o.append((P["who"][q], oct_, int(min(127 * max(low, min(1.0, .7 * (own(g) if shared(q) else 1.0))), top.get(t, 127))), n, 0, 1.0, soft, low))
            continue
        least = 220 if i in SLOW or i >= AIR and i != AIR + 6 else 60
        o.append((P["who"][q], oct_, top.get(t, 127), 0, least, 2 ** (2 * T[q][LEN]), soft, low))
    return o, [top.get("kit%d" % r, 255) for r in range(3)]

def main():
    pl, rows, role, rules, H, R = [], [], [], [], [], []
    w = H.append
    w("/* made by sidec/pack.py from settings.json: not to be changed by hand */")
    for code in sorted(G):
        P = piece(code)
        first = len(pl)
        for p in P["players"]:
            v = p["voice"]
            role.append(p["part"])
            kind = v - AIR if p["ch"] == 7 else v - TINY if p["ch"] >= 4 else v
            pl.append("\t{%d, %d, %d, %d, %d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s}, /* %s: %s */" % (
                kind, p["ch"], p["poly"], p["move"], p["pad"], F(1.0 / p["ref"] if p["pad"] else 1.0), F(p["gain"]), F(p["lp"]), F(p["hp"]), F(p["tone"]), F(p["echo"]), F(p["verb"]),
                ", ".join(F(x) for x in p["c"]), F(p["we"]), F(p["wv"]), ", ".join(F(x) for x in p["held"]), code, "PAD LOW ARP MEL ANS BASS COMP MORE DRUMS HATS".split()[p["part"]]))
        K, T = P["kit"], P["T"]
        k = "{%d, %d, %d, %d, %s, %s, %s, %s, %s}" % (1 + K["light"], K["kit"], K.get("ch", 7), MOVES[K["part"]], *(F(K.get(x, 0)) for x in ("gain", "lp", "hp", "echo", "verb"))) if K else "{0}"
        wi, ha = T[WIND], T[HAMMER]
        wind = "{%s, %s, %s, %s}" % (F(wi[GAIN]), F(2 ** (2 * wi[TONE])), F(clamp(wi[ECHO])), F(clamp(.3 + wi[VERB]))) if wi[INST] == COPY and P["on"](WIND) else "{0}"
        ham = "{%s, %s, %s, %s}" % (F(ha[GAIN]), F(2 ** ha[OCT]), F(.35 * (1 + 2 * ha[ECHO])), F(.9 * (1 + ha[VERB]))) if ha[INST] == COPY and P["on"](HAMMER) else "{0}"
        w0, w1, w2, w3 = P["w"]
        rows.append("\t{%d, %d, %d, %d, %d, %s, %s, %s, %s, %s,\n\t\t%s,\n\t\t%s, %s}, /* %s %s */" % (
            P["h"], first, len(P["players"]), P["room"], P["echo"] == 9, F(w0), F(w1), F(w2 or 1), F(w3 or 1), F(10 ** ((LEVEL[code] + TOP.get(code, {}).get("level", 0)) / 20)), k, wind, ham, code, G[code]["name"]))
        o, hit = parts(P)
        assert G[code]["k"] == 0 and G[code]["at"] == 0
        rules.append("\t{%d, %d, %d, %d, %d, {%s}, 0x%05x, {\n%s}}, /* %s %s */" % (
            P["h"], G[code]["seed"], -1 if P["echo"] < 0 else P["echo"] % 9, K["rot"] if K else 0, ham != "{0}", ", ".join(map(str, hit)), sum(1 << s for s in need(P)),
            ",\n".join("\t\t{%d, %d, %d, %d, %d, %s, %s, %s}" % (*a[:5], *(F(x) for x in a[5:])) for a in o), code, G[code]["name"]))
    w("static const sc_player PLAYER[] = {\n%s\n};" % "\n".join(pl))
    w("#ifdef QD_OPEN\nstatic const uint8_t ROLE[] = {%s};        /* each one's part (pack.py) */\n#endif" % ", ".join(map(str, role)))
    w("static const sc_piece PIECE[] = {\n%s\n};" % "\n".join(rows))
    open(D + "/rows.h", "w").write("\n".join(H) + "\n")
    open(D + "/parts.h", "w").write("/* made by sidec/pack.py from settings.json and tops.json: not to be changed by hand */\nstatic const sc_rules RULES[] = {\n%s\n};\n" % "\n".join(rules))
main()
