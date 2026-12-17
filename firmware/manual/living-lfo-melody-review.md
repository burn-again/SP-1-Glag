# Living LFO melody study: a review against the Glag noir and City Pop II engines

What came through in the uploaded study is **one harbor**: "sequencer", E♭ Ionian, the royal road (A♭maj7 · B♭7 · Gm7 · Cm7, round again), 30 phrases over four minutes, seed 1. None of the experimental harbors were in the file, so §7 gives general guidance for those rather than flags.

What the export has: each phrase's start time and pitch names, with what each note does against its chord (R, 3, 5, 7, 9, 11, 13).

What it doesn't have: note lengths, octaves, velocities, the bass line, the comping's answers, and the tempo. So nothing below judges rhythm, register, leaps by size, or bass against melody. Section 8 says what to add to the export so those can be checked too. Nothing here was judged by ear.

The Glag numbers quoted come from `noir-and-city-pieces.md` (same folder), which gives the code references.

---

## 1. What the measurements show

| Measure | This harbor | Glag, for comparison |
|---|---|---|
| Notes per minute | **67** (268 in 4 min) | Noir: most phrases one or two notes, long tones of 2 to 4 s. City Pop II: one line a bar, 4 to 6 notes into a held note, then rests by the arc. |
| Notes per phrase | 4 to 13, mostly 8 to 13 | Noir 1 to 4. City Pop II 2 to 6. |
| Time between phrase starts | **6 to 11 s, nearly always 8** | Phrasing C: 0 to 1 bars of rest near a climax, 2 to 4 at the bottom of the arc. |
| Phrase form | "motif, motif again, answer" in **17 of 30**; 28 of 30 have two or three parts | Answer none 25 %; the statement again 85 % in A; B and C vary it. |
| Endings | **24 of 30 "open"**, 4 on the fifth, **2 on the root** | Answers: home to the root 20 %, up to the third or a colour 30 %, one long tone, or none 25 %. |
| Note functions | chord tones 68 %, colours (9, 11, 13) 32 % | Similar. Glag adds borrowed and chromatic notes through the chord (§3 of the explainer). |
| Notes outside E♭ major | **none** | Glag gets ♭9s, leading tones and borrowed thirds from III7(♭9), V7(♭9), ♭VI and the minor iv. |
| Direction | 140 moves down, 75 up (shortest-way reading, since there are no octaves) | Glag's shapes: question 25 %, arch 25 %, turn 15 %, repeat-then-leap 20 %, sigh (down) 15 %. |
| Stepwise runs of 4 notes or more | 17 | — |
| Motif returning across phrases | the most-repeated 4-note figure appears in only 3 phrases (for example B♭ A♭ G F in 3, 20, 24) | Pine Lake and City Pop II keep **one hook for the whole piece**; B returns its motif varied every time. |

**In short.** The harmony is safe and the notes all fit, but the melody is busy, uniform and mostly falling:

* It starts a new phrase every 8 seconds for four minutes. There's no arc and no long rest.
* It runs scales downward.
* It almost never comes home.
* Its "motif again" is often a literal repeat inside the phrase (phrase 2 plays F C F D twice over the same chord), while across phrases the motif hardly returns at all. That's the reverse of what works: vary the repeat inside a phrase, and keep the hook across the piece.

---

## 2. Flags to paste back

In the study's format. Each says what's wrong and what to do.

```
Harbor: sequencer (E♭ ionian, royal road), seed 1, ×1

2 (0:09) — "motif again" is a literal repeat (F C F D, F C F D) over the same chord. Move the repeat onto the next chord (sequence it a step down: E♭ B♭ E♭ C over Cm7) or change one thing (cut its last note and hold, or start it a beat late).
8 (0:59) — B♭ G D B♭ G… arpeggiates the Gm triad instead of making a line. Keep one chord tone as the long note and approach it by a step.
9 (1:07) — 11 notes falling D C B♭ A♭ with no breath. Cut to 4–6 notes into a held note, or put a breath after note 1 or 2.
10 (1:15) — 11 notes, the same falling run as 9 and 18 (D C B♭ A♭ / F D C B♭). Three falling runs in a row: make one of them a question (rising, ending a step or two up).
11 (1:22) — 13 notes, E♭ G E♭ G then F F B♭ F B♭: noodling between two notes. Keep one interval as the idea and hold its top note.
16–19 (2:04–2:30) — four phrases of 11–13 notes back to back with ~8 s between starts. This is the place for the arc's peak, but even a peak needs one rest; and after it the melody should thin out much further than it does (24–30 are still 4–10 notes, about every 7 s).
3, 20, 24 (and 5, cut short) — B♭ A♭ G F over A♭maj7, the same pitches each time. Either make it the hook on purpose (same rhythm every time, notes moved to fit the chord) or vary it each time it returns.
All — only 2 of 30 phrases end on the root. Let about one answer in five come home (on Cm7, landing on C is home for the relative minor and sets up the noir turn).
All — no note outside E♭ major in four minutes. Bring in III7(♭9) for the iii now and then (G7♭9 adds B♮ and A♭) and let the scale bend around it (see §4).
Keepers — 25 (3:15, four notes B♭ G F D) and 28 (3:39, five notes into a held B♭) have the space the others lack.
```

---

## 3. How to correct the melody writer (not just these phrases)

Here's what Glag does that you can copy, roughly in order of how much difference it makes.

1. **Give the piece an arc.** Glag's phrasing C uses keyframes over 240 s: t = 0, 35, 75, 110, 150, 195, 240 → p = 0.2, 0.45, 0.85, 0.5, 0.95, 0.35, 0.2, smoothstepped. Two climaxes, the second higher, and a long fade. The intensity p decides:
   * the rhythm set: one or two notes below 0.35, three or four in the middle, the fullest above 0.62;
   * whether a breath falls inside the phrase (always at the bottom, never at the top);
   * the rest between phrases: 2 to 4 bars at the bottom, 0 to 1 at the top.

   Your harbor's density barely moves (8 to 13 notes from 1:07 to 2:46, 4 to 10 after), and the gap stays at about 8 s throughout.
2. **Choose a manner per harbor.** Four numbers set a piece's character: *space* (the chance of a breath inside a phrase), *glacial* (the chance that breath is very long: 8 to 16 half-beats instead of 2 to 6), *sparse* (the chance a phrase is one or two notes), and *hook* (on or off). Rain Window is 75/25/60/off, Velvet Doom 85/50/70/off, Pine Lake 30/10/40/on. Your sequencer harbor behaves like about 0/0/0/off.
3. **Lines that end in a long note.** City Pop II's singer picks one bar-long line per phrase from a small table, in thirty-seconds (32 to a bar). Every line ends in a held note: `8 24`, `4 4 24`, `4 4 4 4 16`, `6 2 4 4 16`, `3 1 4 8 16`, `2 2 2 2 24`… (all listed in the explainer, §11.5). The held note goes on a "beauty" tone: the 3rd, 5th, 7th or a colour. Your phrases of 11 to 13 notes in sixteenths are a run without a destination.
4. **Keep the motif across the piece and vary it when it returns**, one change at a time:
   * whole (30 %);
   * cut short and held;
   * a beat late;
   * landing on another colour;
   * a neighbour note leaning into the long tone.

   Inside a phrase, "again" should move with the chord (sequence it), not repeat at the same pitches.
5. **Draw shapes, not runs.** Glag draws one shape per phrase in steps through the allowed notes: question (up, the last up 2), arch (a leap of 3 or 4 steps, then down), turn (up 1, down 2), repeat-then-leap (same note, up 3, then down) and sigh (down). Only 15 % fall. Your phrases fall about 2 to 1.
6. **Answers that arrive:** home to the root 20 %, up to the third or a colour 30 %, one long tone, or none 25 %.
7. **Dynamics and time.**
   * Velocity rises through the phrase (0.5 + 0.22 × k/n, +0.08 on the last note, +0.05 after a breath).
   * The lead plays 20 to 30 ms behind the beat, slurred unless after a breath.
   * Vibrato only on notes of three beats or more, starting halfway through and growing over 1.5 s.
8. **Call and response.** Your legend has a "comping's answer". Glag's responder answers at the next bar with the call's last notes (three at most), an octave or two down, a beat apart, softer (0.42). The lead waits a bar for it. That waiting bar is the space your harbor is missing.

---

## 4. Harmony: making the royal road less plain

Four diatonic chords round and round for four minutes gives the melody nothing to lean against. City Pop II never loops one progression through a whole song: it changes it by section (`noir-and-city-pieces.md` §13). Options in E♭, smallest change first:

* **A secondary dominant on iii:** A♭maj7 · B♭7 · **G7(♭9)** · Cm7. That's the royal road with III7 (Glag's `PG_ROYAL` keeps iii7, but its other progressions use III7(♭9), VI7(♭9) and VII7(♭9) often). G7(♭9) brings B♮ and A♭, a leading tone into Cm.
* **Colours from Glag's `PG_ROYAL`:** IVmaj7(9), V7(9, 13), iii7(11), vi7(9), i.e. A♭maj9 · B♭13 · Gm11 · Cm9. Two bars each, not one, so a held melody note has time to be heard against each chord.
* **A turnaround so it can come home:** every few rounds, Cm9 → **A♭m6** (the borrowed minor iv) → B♭9sus4 → E♭maj9(13), and ring it.
* **A bridge on borrowed chords** (`PG_BR1`): C♭maj9 · D♭9 · Gm11 · C7(♭9), two bars each.
* **The pre-chorus climb** (`PG_PRE1`): Fm9 · Gm11 · A♭maj9 · B♭9sus4.

Then let the melody's allowed notes follow the chord: the scale, plus chord and colour tones, minus any scale note a semitone from them. Over G7(♭9) that turns E♭'s D into B♮ automatically, with no hand-written rules.

**City pop to noir from this exact key.** Glag's preset 3 crosses E♭ major into C minor, and your harbor's Cm7 is already that door:

1. **Pivot**, four bars as dub space: Fm11 (ii in E♭, iv in C minor), then G7(♭9) (III7 in E♭, V in C minor). Hold back the resolution until the bar after.
2. **Noir verse**, the line cliché in C: Cm · Cm(maj7) · Cm7 · Cm6 · Fm7 · G7(♭9), two bars each. Leave the root out of the keyboard voicing and move each note to the nearest pitch, so the falling inner line (C, B, B♭, A) appears without being written.
3. **Noir chorus**, i–♭vi–iv–v, all minor: Cm(add9) · A♭m(add9) · Fm9 · Gm(add9, 11), four bars each. The A♭ **minor** is the dark turn.
4. **Glide the tempo down to ×0.86** through a drift, change the lead to a different instrument, and swap any drum kit for brushes.

---

## 5. The bass

The study describes its bass as "disco and city pop: root on the beat, octave off it, a fifth to turn round, walking a semitone into the next chord". The export doesn't include the bass notes, so this is about the rule rather than the line.

* **The octave bass is one style, not city pop's default.** In City Pop II only the disco song (Mirrorball Weekend) plays octaves. The others play a line a bar, kept for two or four bars, with its rhythm chosen by section (sparser in verses, fuller in choruses):
  * the bar's first note the root 84 % of the time, else the 3rd or 5th;
  * a walk up or down the chord tones;
  * the last note stepping into the next chord's root, from a semitone below 60 % of the time (not always);
  * now and then a drop: out for half a bar, then three notes up.
* **A semitone walk into every chord** at one chord a bar becomes a tic. Make it a chance (Glag: 60 %), and leave some changes landing straight on the root.
* **Busy bass under a busy melody.** At 67 melody notes a minute over an octave bass on every off-beat, nothing rests. Pick one of the two to carry the motion in each section.
* **For a noir version:** the upright pedal. One root per chord change, held about 3.6 beats, re-plucked about one bar in ten. A note on beat 3 only when activity is above 0.45, and then the fifth (likelier), a passing note, or the root. In the noir side of a crossing: "in two", root every bar plus a note on beat 3.

---

## 6. Timbre notes for a sine lead

The study's melody plays on a sine. Glag's leads stay dark through a filter cap (the sax at about 1.25 kHz) plus a slow attack (about 0.5 s) and a small scoop from below. A plain sine has no filter to cap. If you want it to sing like the noir leads, these help:

* a slow attack (0.3 to 0.6 s on long notes) and an eased start;
* a scoop of a tenth to a third of a semitone that settles in about 0.2 s;
* the late vibrato above (only on long notes);
* if you add harmonics, roll them off as notes go higher (Glag's `kt_dark`).

---

## 7. The experimental harbors: what still applies

These weren't in the file, so this is guidance, not flags. Much of §1 to §5 doesn't apply to pieces meant to repeat, drone or be strange. Flag different things there.

**Reich-style (phasing, additive process).** Repetition is the point, so don't flag it. Flag instead:
* changes that come too often, or at random, so the process can't be followed;
* patterns too long to hear shift (phasing is clearest with short cells of about 8 to 12 notes);
* harmony moving every bar. Process music usually holds one chord or a pair for a long time.

What makes it interesting:
* one gradual process at a time: a second player drifting slowly ahead, or one note added or removed per several cycles;
* the patterns that arise between the two players (resultant patterns) brought out;
* a clear moment when the two players line up again.

**Nyman-style (grounds, ostinato).** Flag:
* a melody that isn't anchored to a repeating bass or chord sequence;
* a weak or varying ground;
* textures that change gradually where this style changes them suddenly (it switches dynamics and textures abruptly, a block at a time).

The noir harmony rules mostly don't apply. A strong ground and a melody in long notes or parallel thirds over it do.

**Drones and soundscapes.** Phrase rules don't apply. Flag:
* pitches a semitone against the drone, unless that's the colour you want;
* changes faster than the piece breathes.

One Glag principle carries over directly: The Late Rooms' ambient side plays its loops at **unequal lengths** (19, 23, 29 and 31 beats by channel), so they drift against each other and the texture never repeats exactly. Shaped envelopes also suit drones: a new slow contour at each chord, 2 to 4 bars long, depth 0.3 to 0.55.

---

## 8. What to add to the study export

These would let the next pass check rhythm, register and the bass, as Glag's own checks do:

* **each note's length** (in sixteenths or seconds) and its **MIDI number** (octave), so leaps, range and held notes can be measured;
* **velocity**, to check the rise through a phrase and the accents;
* **the bass line**, with times, to check root share, approach notes, space, and bass against melody (parallel octaves, both running at once);
* **the comping's answers**, to check they come after the call and leave room;
* **the tempo and chord lengths in bars**, so "every 8 seconds" can be read as bars.
