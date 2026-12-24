#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Is every “quote” in notes.js word for word in its source?

usage: python3 quotes.py [requests.txt brief.txt ...]

Glag's and the Living LFO's come from this repository. The requests and the brief are not in it: give their text files
(a request file has a line with the UTC time, 2026-12-16T23:18, before each message, and ===== after it). Without
them those quotes are counted as not checked. A request for a version has to be older than that version's commit and
younger than the one before it."""
import re, subprocess, sys
from pathlib import Path

here = Path(__file__).resolve().parent
lfo = here.parent.parent / "living_lfo"
flat = lambda t: re.sub(r"\s+", " ", re.sub(r"\n\s*\*(?!/)", "\n", t)).replace("’", "'")
glag = flat("\n".join(p.read_text(errors="replace") for p in sorted((lfo / "glag").glob("*.[ch]"))))
readme = flat((lfo / "README.md").read_text())
given = [Path(a).read_text(errors="replace") for a in sys.argv[1:]]
COMMITS = {"v1": "4b9a3b8", "v2": "af5ff5b", "v3": "507afec", "v4": "1f71f06", "v5": "bca81e9", "v6": "7ea3dcb", "v7": "0b90bd5", "v8": "41674d9",
           "v9": "2ef9fa6", "v10": "2c700cd", "v11": "6b63064", "v12": "9f2b5ab", "v12b": "e1f4b00", "v13": "2f15669", "v14": "ccee88b",
           "v15": "25e8775", "v16": "4bbe717", "v17": "ad9b92b", "v18": "03407ff"}
ORDER = list(COMMITS)


def when(v):
    env = {"TZ": "UTC", "PATH": "/usr/bin:/bin"}
    return subprocess.run(["git", "log", "-1", "--date=format-local:%Y-%m-%dT%H:%M", "--format=%ad", COMMITS[v]], cwd=here, env=env,
                          capture_output=True, text=True, check=True).stdout.strip()


def requests(tag):
    """the texts a request with this tag may be in"""
    if not given:
        return None
    if tag == "The first brief":
        return [flat(t) for t in given]
    messages = [m for t in given for m in re.findall(r"^(2026-\d\d-\d\dT\d\d:\d\d)\n(.*?)(?=^=====|\Z)", t, re.S | re.M)]
    if tag == "Request for Quadrants":      # (the design's own transcript has no such lines: taken whole)
        return [flat(m) for t, m in messages if t >= "2026-12-23"] + [flat(t) for t in given if not re.search(r"^=====", t, re.M)]
    if tag == "Request for Quadrants 0.7":
        return [flat(m) for t, m in messages if t >= "2026-12-23T19"]
    if tag == "Request for Quadrants 0.9.1":
        return [flat(m) for t, m in messages if t >= "2026-12-24T05"]
    if tag == "Request for Quadrants 0.9":
        return [flat(m) for t, m in messages if t >= "2026-12-24"]
    v = tag.split()[-1]
    a, z = when(ORDER[ORDER.index(v) - 1]), when(v)
    return [flat(m) for t, m in messages if a < t < z]


bad = unknown = good = 0
notes = (here / "notes.js").read_text()
for tag, text in re.findall(r'\["([^"]+)", "((?:[^"\\]|\\.)*)"\]', notes):
    for q in re.findall(r"“([^”]+)”", text):
        if tag == "The first brief" or tag.startswith("Request"):
            where = requests(tag)
        else:
            where = [glag, readme]
            if tag == "Likeness" and not any(q in w for w in where):        # (to the brief)
                where = [flat(t) for t in given] or None
        if where is None:
            unknown += 1
        elif any(q in w for w in where):
            good += 1
        else:
            bad += 1
            print(f"not found: [{tag}] {q}")
print(f"{good} quotes word for word, {bad} not, {unknown} not checked (no request files given)")
sys.exit(bad > 0)
