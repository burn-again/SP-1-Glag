# Living LFO score sheet: a track-by-track review against the Glag rules

This review is based on the score sheet (ten harbors, six-minute renders at x1 seeds 1 and 2, x4 and ÷4). I parsed every note event into data and measured it. **Nothing here was judged by ear.** Every claim comes from the notes as written. Where I quote a bar, it is the sheet's own excerpt letter and bar number.

The companion explainer is [noir-and-city-pieces.md](noir-and-city-pieces.md). It describes how Glag's noir and City Pop II pieces are built, and the rules below come from it.

---

## The short answer: you were right about the seeds

Three problems account for most of what you are hearing. All three are in the setup, not in the individual songs.

1. **The seed chooses the chord progression.** Each time you "visit again" (a new seed), the sheet says *"a different home dealt"* and a different progression comes up:

   | Track | Seed 1 | Seed 2 |
   |---|---|---|
   | embers | Neapolitan | doom |
   | umbrella | Berlin i–♭III–♭VII (**plain G and D major triads**) | i–iv–v |
   | full bloom's noir world | (draws from six progressions) | can draw **lament**, i–♭VI–♭VII with plain F♯ and A♭ major triads |

   That is where your "happy chords in doom jazz" come from. Glag never lets the seed touch the progression. The seed varies only the performance: phrases, fills and bass lines.
2. **The leads sit in the bass register.** The embers sax goes down to B1, the fog melody to A♭1 and the umbrella lead to B1. Full bloom's noir melody reaches C♯2 while the bass plays the same C♯2. A melody down there sounds like a second bass line and makes the whole track feel muddy and directionless. The ranges are about an octave below Glag's, which looks like an octave-numbering mistake (MIDI 60 = C4 vs C3) rather than a choice.
3. **The bass has no destination.** In lamplight, 60% of bars play "root on beat 1, the note a semitone *below the root* on beat 3, held half a bar". The full bloom city bass plays eight root eighth notes in 26% of bars. Both repeat and resolve nowhere. In Glag, the bass's chromatic note always leads into **the next chord's root**, and it is short.

If you only have one evening, fix those three. Rules 1–3 below say exactly how, and the checks at the end tell you whether the fixes worked.

---

## The rules, in priority order

### Rule 1: Fix the progression per track; the seed varies only the performance

- Each track has **one** progression (or one per section, such as verse, chorus and bridge), written into the track's definition. The seed must never pick it.
- The seed may choose: which phrase shapes the melody uses, the bass line's rhythm and passing notes, fills, drum variations, and the Rhodes voicing inversion.
- City-pop tracks may roll their *form and hook* once per play, as Glag's City Pop II does. Even then, the progression pool is fixed per section.
- **The "boldest" round (x4) must not change key by accident.** sequencer is in E♭, but its x4 round (excerpt E) plays Dm9 → B♭maj9 → C9 → Am7, which is F major. If a key change is wanted, write it as one deliberate move, approached through its own V7. Don't let a "bolder" setting wander off.

### Rule 2: Noir and doom harmony stays in the minor family

Allowed in noir and doom:

| Chord type | Examples |
|---|---|
| minor chords with colour | i m9, i(maj7), i6, iv m9, v m7 |
| major chords, only as colours | ♭VI maj9, ♭VII 9/13, ♭III maj7, ♭II maj7♯11 (Neapolitan) |
| the dominant | V7♭9, which may be a plain V7 |
| doom | i–♭vi–iv–v, all minor (embers' Cm–A♭m–Fm9–Gm seed-2 progression is correct) |

Not allowed in noir and doom: **plain major triads** on I, ♭III, ♭VI or ♭VII. Without the 7th or 9th these sound like a rock or pop chorus. They are "the happy chords".

| Found in the sheet | Change to |
|---|---|
| umbrella: G, D | G maj7 and D 6/9, or replace with Am9 and Bm7. Plain triads are fine for a Berlin-school track, but don't use that pool for anything called noir. |
| full bloom lament: F♯, A♭ | F♯maj9 and A♭9 (or A♭13) |
| fog: F (plain triad, as V) | F7 or F7♭9. The V is right, but it needs its 7th to sound like noir. |

### Rule 3: Lead ranges (and one mono lane per lead)

Clamp every lead to its instrument's range. These are Glag's ranges, in MIDI with 60 = middle C:

| Lead | Range |
|---|---|
| tenor sax | 46–65 (one piece, Velvet Doom, goes an octave lower on purpose) |
| muted trumpet | 53–69 |
| cello | 40–60 |
| vibes | 53–74 |
| synth lead | about 55–79 |

- **The response** (the instrument that answers the melody) sits an octave or two below the lead's last notes, and still above the bass.
- **Hard floor:** no melody note lower than *the bass note under it + 10 semitones*. If a phrase would cross that line, move the whole phrase up an octave. Don't move single notes, or the phrase breaks up.
- **A lead lane plays one note at a time.** The sheet shows simultaneous semitone pairs in lead lanes:
  - embers: B♭2+B2 over Cm9 (excerpt A bar 2; excerpt F bar 6, where B2 is held 60 sixteenths);
  - fog: A♭1+B♭1 and F♯2+A♭2.

  These look like an ornament (a grace note or trill) being written as a chord. Play the grace note *before* the main note (a 32nd, or 1/16 at most), never on top of it.

### Rule 4: Bass chromatic notes lead into the next root, and they are short

This is the "bass goes nowhere" fix.

- A note outside the chord in the bass is an **approach note**. It goes on the **last eighth note before the chord changes** and resolves to the **new chord's root**. It comes from a semitone below about 60% of the time, otherwise from a semitone above or a whole step below. It lasts an eighth note at most.
- **Never hold a chromatic note for half a bar on beat 3.** Beat 3 is a strong beat. Take the fifth (chance ≈ 0.6), a scale passing tone toward the next root (≈ 0.3), or the root again.
- Never put the bass a semitone above a chord tone for longer than a sixteenth. See lamplight's C♯ under D7 below.
- The bass's first note in each new chord is the root about 84% of the time; the rest of the time it is the 3rd or 5th.

### Rule 5: City-pop bass is a *line*, not a pulse

Glag's City Pop II bass works like this:

- It picks **one bar-length line** from a small rhythm set for the section, and **keeps it 2–4 bars** before changing.
- It walks chord tones (root → 3rd/5th → 7th, or root → 5th → octave → passing note).
- Its last note **steps into the next root** (Rule 4).
- Every so often it **drops out** for half a bar, then comes back with a three-note pickup.
- Octave-bouncing eighth notes are only for disco sections.
- Eight identical root eighth notes for a whole bar should be rare (under 10% of bars). Full bloom's city world does it in 26% of bars, which is why it "goes nowhere".

### Rule 6: Noir bass is patient

The noir upright plays like this:

- one root per new chord, on beat 1, held ~3.6 beats;
- re-plucked within the bar only sometimes (chance = activity²);
- a beat-3 note only when activity is above ~0.45, using Rule 4's choices;
- in a slow noir verse, "in two" (beats 1 and 3) at most.

Silence is allowed, but the bass must play on **every chord change**. Empty bars should mean the same chord is still sounding, never a chord change with no bass. embers has 50% empty bars and fog 45%; check that none of those bars is a chord change.

### Rule 7: Every lane uses the chord-aware scale (Glag's mel_mask)

For each chord, the usable notes are:

- the key's scale,
- plus the chord's tones and colours (9, 11, 13),
- **minus any scale note a semitone above a chord tone**, apart from the ♭9 of a dominant, which is the point of V7♭9.

Apply it to melody, response, arps and counter-lines, not only the lead. This removes most of the long sour notes listed per track below. Experimental tracks may skip it on purpose. If they do, make the clash short or deliberately long, not accidental.

### Rule 8: Comping is rootless and moves to the nearest notes

The bass has the root. The Rhodes or keys play 3rd, 7th, 5th plus a colour (9th or 13th), and each voice moves to the **nearest** note of the next chord. Don't strike the identical voicing over and over on every chord. If the chord hasn't changed, hold it or re-voice it.

### Rule 9: Noir melody is long tones and breathing

- **Phrases are short:** 1–5 notes, often just one or two.
- **The phrase ends on a long tone**, on a beauty note (3rd, 5th, 7th or 9th), not the root.
- **There is a breath after each phrase:** 1–4 bars of rest, longer when the arc is low.
- **The arc:** over ~4 minutes the density rises and falls: quiet → building → peak → settling → second peak → fading.
- **Call and response:** the response (Rhodes, vibes or flute) answers with the lead's **last ≤3 notes**, an octave or two lower, in the next bar, then stops.
- **Vibrato only on notes of three beats or longer.**
- **Notes are mostly a quarter note or longer.** Runs of 16ths are the exception, not the rule.

---

## Track by track

The "noir" and "city to noir" tracks get the most detail. For the experimental tracks (monolith, aurora, submerged and the Reich layer in sequencer) I flag only the long clashes, because you said those are meant to be weird.

### 0001 embers: C harmonic minor, Neapolitan or doom

**Good**
- The Neapolitan progression (Cm9, C♯maj7 as ♭II, G7♭9, Cm(maj9), A♭maj9) is exactly the right noir colour.
- The doom progression (Cm, A♭m, Fm9, Gm) is also correct: all minor, like Glag's doom.
- The comping's A♭ over G7 is the intended ♭9.
- About 1 melody note per bar, with long holds. That is the right density.

**Fix**
1. **Pick one progression.** Seed 1 plays the Neapolitan and seed 2 plays doom. Choose one for the track (I'd keep the Neapolitan, because that's what makes embers *embers*) and let seeds vary only the performance.
2. **The sax is an octave too low.** It ranges over MIDI 35–53 (B1–F3); Glag's tenor range is 46–65. It goes below the bass: B1 under the bass's D2 at bar 9. Its main figure, B♭2 held 20 sixteenths over Cm9, should be B♭3. Move the lane up 12 and clamp it to 46–65.
3. **The ornament cluster.** B♭2 and B2 sound together over Cm9 (excerpt A bar 2, 15/16 long; excerpt F bar 6, 60/16 long). B natural over Cm9 is the major 7th against the chord's B♭ 7th, held for bars. Make the lead mono (Rule 3) and play the grace note before the main note, short.
4. **The bass F♯2 under C♯maj7** (excerpt A bar 6, beat 3, 7/16) is a semitone above the chord's F, while the comping plays F. Use G♯ (the fifth) or C♯ instead. If you want an approach note, put it on the last eighth before G7, as F♯ or A♭ leading to G.
5. **The comping includes the root two octaves up (R+24)** in its most common voicing (13 bars: E♭4, C5, D5 over Cm), and repeats it identically. Drop the root and voice-lead (Rule 8).

### 1100 lamplight: G aeolian, i–iv–V7 (lesnoto)

**Good**
- The muted trumpet's range (55–72) is almost right; Glag's is 53–69.
- Its main figures are long beauty notes: B♭3 (the 3rd) held 22 sixteenths over Gm, A3 (the 5th) over D7. That is textbook noir phrasing.

**Fix: this is your "predictable bassline"**
1. **60% of bass bars are the same figure:** root on beat 1, then the **note a major 7th below the root** on beat 3, held half a bar. That gives F♯ under Gm, B under Cm and C♯ under D7. Another 20% of bars start on the ♭7. The bass plays the root only 37% of the time.

   The chromatic note is a lower neighbour of the *current* root, so it leads back to where the bass already is. Repeated every bar, it sounds like a loop that never arrives.

   **C♯2 under D7 clashes with the chord's C** nine times (for example excerpt A bars 4 and 8, B bars 56 and 60, C bar 36). Each time it is held 8 sixteenths on beat 3.

   **Fix:** use Rule 4. Beat 3 takes D (under Gm), G (under Cm) or A (under D7). The chromatic note moves to the last eighth of the bar *before a chord change* and aims at the next root:
   - F♯ → G (D7 → Gm), which is the one place F♯ belongs;
   - B → C (Gm → Cm);
   - C♯ → D (Cm → D7).
2. With a three-chord progression, the bass has to supply the motion. Vary the bar lines from a set of 4–6 patterns, and keep each for 2 bars (Rule 5's "keep it 2–4 bars").

### 1001 fog: B♭ aeolian, line cliché or minor chorus

**Good**
- Both progressions are good noir: B♭m → B♭m(maj9) → B♭m9 → B♭m6 is the line cliché, and F♯maj9 → A♭9 → Fm7 → B♭m9 is the minor chorus.
- The upright is mostly correct: 43% of bars are root-only and 45% are empty.
- The Rhodes C5 over B♭m chords is a 9th, which is fine.

**Fix**
1. **The melody is an octave too low and too busy.** It ranges over MIDI 32–53 (A♭1–F3). It plays 1.3 notes per bar with a **median length of 2 sixteenths**, so it is mostly eighth and 16th notes. Over a line cliché the melody should be long tones that let the chromatic inner line be heard. Move it up an octave, then follow Rule 9: notes a quarter or longer, phrases of 1–3 notes, and breaths.
2. **Ornament clusters:** A♭1+B♭1 and F♯2+A♭2 sound together in the melody lane. Make it mono (Rule 3).
3. **The bass A1 under Fm7** (excerpt C bar 31, beat 3, 7/16) is a semitone above the chord's A♭. Play C (the fifth) or F.
4. **The response F♯3 over B♭m9** (excerpt B bar 62, one note 11/16 long) is a semitone above the chord's F. Apply mel_mask: use F or A♭.
5. **The plain F triad** (the V chord in the line cliché) should be F7 or F7♭9 (Rule 2).
6. **Pick one progression per section.** The line cliché is the verse; the minor chorus is the chorus. Don't let seed 2 swap the verse for the chorus.

### 0101 dripping: dub, Am7 to Dsus4 7

**OK as it is.**
- The dub riff has 13 patterns, and the bass is the lead voice in dub. Its variety is good.
- I found no clashes.
- Leave it alone for tomorrow.

### 1000 monolith: C♯ Phrygian dominant (experimental)

**Probably intentional.** The doom line plays the root only 20% of the time.

**Check:**
- **Bass downbeats a semitone above a chord tone, held 14 sixteenths:**
  - A1 under C♯7 (bar 10);
  - D2 under F♯m(maj7) (bars 38 and 22);
  - F♯2 under A+(maj7) (bar 43) and under C♯7 (bar 18).

  Combined with arps holding F♯ over C♯7 for 16–32 sixteenths, the track clashes on most downbeats. If the aim is "heavy and dark", I'd make at least the **first bass note of each chord** a chord tone, and save the ♭6 and 4th for beats 3–4. Then the ear knows where the floor is before the strangeness starts.
- If it is meant to be oppressive, keep it.

### 0111 aurora: A♭7, F♯7, C♯m(maj7) (experimental)

**Probably intentional.** The arps play the key's notes over chords outside the key.

**Check:**
- C♯ (the 11th) and E (the ♭6) over A♭7, against the chord's C and E♭.
- These are held up to 12 sixteenths, on all four arp voices at once, and the response joins in (bar 18).

If you want "shimmering" rather than "sour", apply mel_mask to the arps only, so C♯ becomes C or E♭ and E becomes E♭ or F while A♭7 sounds. One line of code makes the change, and it keeps the track's character on the other chords.

### 1101 submerged: Em(maj7), Cmaj7, E♭m6 (experimental)

**Probably intentional.**
- The bass's root/fifth ostinato is good.
- The counter-line, "between the steps", plays **13 notes per bar of 16ths**, which suits a Reich-style texture.

**Check:**
- Over E♭m6 it plays E and G (a semitone above E♭ and F♯) 28 times. They are 16ths, so they flicker past rather than sit.
- The arps hold G over E♭m6 and C over Em(maj7) for 4–7 sixteenths.

The quick fix if you want it: re-map the counter-line's pitch set when the chord is E♭m6. Shift its notes into E♭ minor and leave its rhythm untouched.

### 1110 sequencer: E♭ major, royal road or "the fall"

**Good**
- The royal road progression (A♭maj9, B♭9, Gm7, Cm9) and "the fall" are both good city-pop progressions.
- The melody's range (55–76) is right.
- The Reich phasing layer (27 notes per bar) is a legitimate texture.

**Fix**
1. **The bass pumps roots:** 6.7 notes per bar, root 84% of the time. That is a disco or sequencer pulse, not a city-pop line. If that's the style you want ("sequencer" may mean exactly that), keep it, but add Rule 4 approach notes into each chord change and a drop every 4–8 bars.
2. **The x4 "boldest" round leaves the key.** Excerpt E plays Dm9 → B♭maj9 → C9 → Am7, which is F major in an E♭ track. Rule 1: either remove it, or make it a written modulation approached by C7 and returned from by B♭7.
3. **The response sits at bass level.** Rule 3: an octave or two under the lead and above the bass.
4. **Pick one progression.** Royal road and "the fall" swap with the seed. Use one for the verse and the other for the chorus, if you like, but fixed.

### 1111 full bloom: the city-to-noir track

This is the one that matters most, and it has the most to fix.

**Good**
- The city world's progressions are the right family: marusa, two of us, blueprint, turnaround, and the pre-chorus with ♯iv dim → V.
- The bright world's **pines** and **coast** progressions are good.
- The melody's recurring figure is a hook: E♭5 C♯5 B♭4 A♭4 over F♯maj9 (the 13th–♯11–9–maj7 descending), heard 9+9 bars at several tempos. A hook that returns is correct in city pop.

**Fix**
1. **The city bass goes nowhere.** It plays 5.2 notes per bar. 26% of bars are eight root eighth notes, and another 20% are the same with a fifth. Rule 5: one line per bar from a small set, kept 2–4 bars, walking chord tones, stepping into the next root, with a drop now and then. Of all the changes, this one will improve the city world the most.
2. **The noir world draws from six progressions** (line cliché, doom, minor ballad, Neapolitan, lament, embers), chosen by seed. Choose **one**. I suggest the minor ballad (B♭m9 → F♯maj9 → E♭m9 → F7♭9), because it shares F♯maj9 with the city world and that makes the crossing smooth. Remove lament from the pool: its plain F♯ and A♭ triads are the happy chords.
3. **The noir melody is in the bass register.** The ÷4 noir verse melody runs E♭2 F2 F♯2 A♭2 B♭2: a low scale run, repeated. At bar 33 it plays C♯2 against the bass's C♯2. Move it up an octave (or two, for sax), then apply Rule 9: long tones and breaths. A five-note scale run once a bar is a city figure, not a noir one.
4. **The noir bass repeats F♯1 every bar** (plus E1 at bar 76). Rule 6: one root per chord change.

   **E1/E2 under E♭m9 and F♯maj9**, held 9 sixteenths on beat 3, is a semitone above E♭ and a semitone below F. It appears in excerpt I bar 78 and excerpt K bar 99. Use B♭ or the root.
5. **The noir response sits in the melody's register.** It should answer an octave lower, with the lead's last 2–3 notes, in the next bar.
6. **The bright world's "two of us" is in D**, a semitone above the track's C♯. That's fine **if** it's a deliberate last-chorus lift: approach it with A7 and stay there to the end. If the seed or the x4 setting triggers it at random, remove it (Rule 1).
7. **The crossing:** in Glag, city → noir goes through the shared chord (F♯maj9 is ♭VI in B♭ minor and IV in C♯ major). It passes through a ii–V into the new key (E♭m11 → F7♭9 → B♭m9), with the bass taking the approach note into the new tonic. Check that full bloom's crossings use a shared chord or a ii–V and don't simply cut.

### 0100 umbrella: E aeolian, Berlin school

**Good**
- The long low root bass (87% root on beat 1) is right for a Berlin drone.
- The three sequencer loops (5, 7 and 16 notes) phasing against each other are a good Berlin texture.

**Fix**
1. **The happy chords:** seed 1 plays Em → **G → D** → Am9 as plain triads. In Berlin school (Tangerine-Dream-style sequencer music) that's allowed and even typical. **If umbrella is supposed to be noir, it's wrong.** Either
   - keep it Berlin and don't call it noir, or
   - change the progression to Em9 → Cmaj7 → Am9 → B7♭9 (i–♭VI–iv–V7♭9).

   Again, fix it per track; seed 2's i–iv–v shouldn't be a different song.
2. **The lead goes down to MIDI 35** and collides with the bass's D2. Clamp it to about 55–79 (Rule 3).
3. **The response G2 over Bm** (excerpt C bar 29) is a semitone above F♯. It's short (2/16), so it's minor; mel_mask fixes it.

---

## Checks to run before you ship

You can run all of these on the same data the score sheet was made from. Each is a pass/fail per track.

| # | Check | Pass when |
|---|---|---|
| 1 | Progression per section is identical across seeds 1 and 2 | same chord list |
| 2 | Noir/doom tracks contain no plain major triad on I, ♭III, ♭VI or ♭VII | zero |
| 3 | No key change unless it's written into the track | x4 round's chords all in the track's key |
| 4 | Lead's lowest note ≥ the instrument's floor (sax 46, trumpet 53, cello 40, vibes 53) | true |
| 5 | Lead note ≥ bass note under it + 10 semitones | zero violations |
| 6 | Lead and response lanes never sound two notes at once | zero |
| 7 | Bass notes outside the chord last ≤ 2 sixteenths and fall in the last eighth before a chord change | zero exceptions |
| 8 | Any lane: a note a semitone above a chord tone (not the ♭9 of a dominant), ≥ 4 sixteenths long | zero in noir/city tracks; experimental tracks only where intended |
| 9 | City bass: share of bars that are all-root eighths | < 10% (except disco sections) |
| 10 | Noir melody: median note length | ≥ 4 sixteenths (a quarter note) |
| 11 | Every chord change has a bass note on its downbeat | true |

The current score fails check 1 on embers, fog, sequencer, full bloom and umbrella, check 4 on embers, fog, umbrella and full bloom, check 6 on embers and fog, and check 7 on lamplight, embers, fog and full bloom. Those four checks are the ship-tomorrow list.

### Measured, for reference

| Track | Lead range (MIDI) | Bass notes/bar | Bass root share | Long avoid-notes |
|---|---|---|---|---|
| embers | 35–53 | 0.6 | 29% root on 1, 50% empty bars | bass F♯ under C♯maj7; sax B over Cm9 |
| lamplight | 55–72 | 1.7 | 37% | bass C♯ under D7 ×9 |
| fog | 32–53 | 0.6 | 43% root-only, 45% empty | bass A under Fm7; response F♯ over B♭m9 |
| dripping | (no lead) | 2.5 | dub riff | none |
| monolith | (arps) | 0.5 | 20% | many, probably intended |
| aurora | (arps) | n/a | n/a | C♯ and E over A♭7, probably intended |
| submerged | (arps) | 1.6 | root/fifth | E and G over E♭m6, probably intended |
| sequencer | 55–76 | 6.7 | 84% | none |
| full bloom | down to C2 in noir | 5.2 | 26% all-root bars (city) | bass E under E♭m9 |
| umbrella | 35–54 | 0.9 | 87% | short only |

Good luck with the present. The bones are good: the progressions it picks are mostly the right ones, and the trumpet and sax figures in lamplight and embers already phrase like noir. It needs fences more than a rewrite.
