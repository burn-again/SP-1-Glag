# How the noir and city pieces work

This is a guide to ten Glag pieces, written for anyone trying to rebuild their sound somewhere else.

* **The Late Rooms, side B** (the noir side of the Glag Instruments album, `web/instruments.html`): Rain Window, Elevator, Paris, Pine Lake, Neon Rain and Velvet Doom.
* **City Pop II** (`web/citypop2.html`, and the City to Noir page `web/citynoir.html`): Neon Postcard, Seaside Overpass, Glass Elevator, Harbor at Seven and Afterglow, Last Stop.

Every section says what you hear in plain English first, then how the engine does it, then why. Numbers come from the engine source (`firmware/glag/glag_engine.c`, `glag_new2.h`, `glag_kit.h`, `glag_space.h`). File and function names are given so you can check them. Nothing here was judged by ear: where the doc says something sounds a certain way, it is quoting the code's comments or the pages' liner notes. Section 14 lists the things most likely to go wrong in an emulation.

---

## Contents

1. [The settings this doc assumes](#1-the-settings-this-doc-assumes)
2. [The engine in one page](#2-the-engine-in-one-page)
3. [Chords, scales and which notes a melody may use](#3-chords-scales-and-which-notes-a-melody-may-use)
4. [Dice: what is rolled, when, and how to replay it](#4-dice-what-is-rolled-when-and-how-to-replay-it)
5. [The room: reverb and echo](#5-the-room-reverb-and-echo)
6. [The instruments: envelopes, timbre, filters, vibrato](#6-the-instruments-envelopes-timbre-filters-vibrato)
7. [Shaped envelopes ("Shaped")](#7-shaped-envelopes-shaped)
8. [How the noir melodies are made (phrasing A, B and C)](#8-how-the-noir-melodies-are-made-phrasing-a-b-and-c)
9. [The noir accompaniment: Rhodes, upright, brushes](#9-the-noir-accompaniment-rhodes-upright-brushes)
10. [The five noir pieces](#10-the-five-noir-pieces)
11. [City Pop II, D+: songs as drifts, moments and glue](#11-city-pop-ii-d-songs-as-drifts-moments-and-glue)
12. [City to Noir: the crossing](#12-city-to-noir-the-crossing)
13. [The five city pieces](#13-the-five-city-pieces)
14. [If your emulation sounds wrong](#14-if-your-emulation-sounds-wrong)

Conventions: notes are MIDI numbers (60 is middle C). Chord roots are semitones above the key (0 the key, 7 the fifth). A channel control written as a percentage (ACTIVITY 45) is 0.45 inside the engine. "Beat" is a quarter note.

---

## 1. The settings this doc assumes

**Glag Instruments, side B** (`instruments.html`). This is the noir half of the album The Late Rooms, pieces 138 to 144. Side A, pieces 132 to 137, is ambient. The buttons you named:

| Button | What it sends | What it does |
|---|---|---|
| **C · a conversation** (Noir phrasing) | `lab_phrase_style 2` | The lead follows a four-minute arc of intensity. Near the middle of the arc the Rhodes (or another responder) answers its phrases. See §8.4. It's the page's default. |
| **Shorter** (Room) | `lab_room_noir 0.38 0.62` | Reverb decay ×0.38 and echo feedback ×0.62 for the noir pieces. The page says the long room "rang 10 to 17 s after playing stopped". Shorter dies away in under half that, and the echo's repeats fade in 2 or 3 instead of a dozen. See §5. |
| **Shaped** (Envelopes) | `lab_env_shape 1` | Long notes swell, sag and lean as a player holds them, and instruments give way to each other. See §7. The notes themselves don't change: the shaping has its own dice. |
| **Add the lab pieces** | (page only) | Adds pieces 118 to 131 to the album's play list after the 13 Late Rooms. The noir pieces don't change. |

Each album track starts at power-on state with a new random seed (`gl_fresh`). The key is held for the whole track (`lab_key_hold 1`). Each track fades in over 4 s and plays for 2, 4 or 6 minutes, whichever you chose.

**City to Noir** (`citynoir.html`) plays City Pop II in its **D+** version (`lab_cp2_style 4`) with phrasing C and one of six crossing presets (`lab_cp2_shift 1..6`). Its songs are Neon Postcard, Seaside Overpass, Umbrella Season and Glass Elevator.

**City Pop II** (`citypop2.html`) plays all eight songs, Harbor at Seven and Afterglow, Last Stop among them, in A, B, C, C+ or D+. A is the page's default. This doc describes D+, the version City to Noir uses, and notes where A differs.

---

## 2. The engine in one page

**Four channels.** Each holds one voice (sax, Rhodes, Kit and so on), and each has nine controls, all 0..1:

| Control | Means (for most voices) |
|---|---|
| ACTIVITY | how often it plays |
| TONE | brightness (filter opening, FM index) |
| LENGTH | how long notes ring (decay and release) |
| REGISTER | octave: 0, 25, 50, 75, 100 % are −2, −1, 0, +1, +2 octaves |
| ECHO, VERB | sends to the echo and the reverb |
| PAN | position |
| CHAR | the voice's own "character" knob (breath noise, tremolo, detune, glide…) |
| LEVEL | volume |

**Eight globals:** TEMPO (bpm = 20 + 100 × value), DELAY, REVERB, FILTER (the master low-pass), ROOT (0 to 11, C to B), MODE, DRIFT and MOTION. The modes are 0 Ionian (major), 1 Dorian, 2 Phrygian, 3 Lydian, 4 Mixolydian, 5 Aeolian (natural minor), 6 major pentatonic and 7 minor pentatonic.

**A piece is a recipe:** four voices, the 4×9 channel controls, the 8 globals, a reverb type, an echo time and a few flags (`recipe` in `glag_engine.c`). Section 10 gives each piece's recipe exactly.

**The clock** ticks in sixteenth notes. On every tick each channel's sequencer (`chan_step`) decides whether to play. Sound is made at 24 kHz per voice. Envelopes and pitches are updated every couple of milliseconds (the "control" rate).

---

## 3. Chords, scales and which notes a melody may use

A **progression** is a list of steps (`prog_step` in `glag_new2.h`). Each step holds:

* the root, in semitones above the key;
* the chord's intervals, for example `{0,3,7,10}` for a minor seventh;
* colour bits: 9th, 11th, ♯11, 13th, ♭9;
* how many bars it lasts.

`prog_chord` turns the current step into three sets of pitch classes:

* `chord_pc`: the chord tones.
* `colour_mask`: the added colours (9, 11, ♯11, 13, ♭9).
* `mel_mask`: the notes a melody may use over this chord. This is the scale of the piece's MODE, plus the chord and colour tones, **minus any scale note a semitone away from one of those.**

That last rule is the most useful idea to copy. Over F minor in A minor (Rain Window's ♭vi), the melody gains A♭ (F minor's third) and loses A, the key's own tonic, which would clash a semitone above it. Over a V7(♭9) it gains the ♭9 and the leading tone and loses the scale's ♭7. You never have to write chord-scale rules by hand: the scale bends around each chord.

```c
// pitch classes, 12-bit masks
mel = scale_mask(mode, key);
tones = chord_mask | colour_mask;
for (pc in 0..11) if (tones has pc) {
    mel |= bit(pc);
    if (!(tones has pc+1)) mel &= ~bit(pc+1);   // a semitone above a chord tone goes
    if (!(tones has pc-1)) mel &= ~bit(pc-1);   // and a semitone below
}
```

(That's a sketch of the rule as the code's comment states it, not the code itself.)

The progression moves on by **bar count**, not by beats inside the bar. A chord changes on the downbeat unless a City Pop II "push" moves it earlier (§11.6).

---

## 4. Dice: what is rolled, when, and how to replay it

* **One random generator** drives the music: xorshift32 (`rng ^= rng<<13; rng ^= rng>>17; rng ^= rng<<5`). `rnd()` returns 0..1 and `rndi(n)` returns 0..n−1. Every choice below that says "35%" is a `rnd() < 0.35` at that moment.
* **A play is its seed.** `gl_fresh(seed)` puts the whole engine back to power-on and seeds the dice, so the same seed and settings give the same performance, note for note. The pages draw a new seed for each track (`Math.random() * 2^32`). City to Noir and City Pop II list the seeds they used, so a play can be replayed.
* **Separate dice for separate jobs**, so turning a feature on doesn't change the notes:
  * the shaped envelopes have their own xorshift (`esh_rng`);
  * the Kit has its own LCG for noise and hit variation (`kit_r`), and a second one for fills, the colour's octave moves and interval hits (`kr2`).
* **What is rolled once per play:** in City Pop II, the song's form (which moments, which glues, in what order: §11.2) and the hook (§11.5). The Kit's director rolls its own "home" and arc when a piece starts (§11.8).
* **What is rolled as it goes** (re-rolled each time): each phrase's rhythm, shape, breath and answer; each bass line; each comping pattern (kept two bars); each drum hit's velocity scatter; fills; the director's spice.
* **Phrases are varied, not re-rolled from scratch:** a lead keeps its motif and returns to it changed (§8). That's the main reason the pieces sound like a player rather than a random generator.

---

## 5. The room: reverb and echo

### Reverb types

| Type | Network | Pre-delay | Damping | Input band | Used by |
|---|---|---|---|---|---|
| Hall | 8-line FDN | 40 ms | 4.2 kHz | 5.5 kHz | Rain Window, Elevator, Neon Rain, Velvet Doom |
| Bloom | 4-line FDN, slow two-band build | 30 ms | 1.8 kHz | 2 kHz | Pine Lake |
| Chamber | 4-line FDN | 8 ms | 2.8 kHz | 3.5 kHz | all of City Pop II |

(`RVDEF` and `rv_derive` in `glag_space.h`.)

### Decay

The feedback per pass is `dec = 0.75 + 0.22 × REVERB`. The decay time is:

```
RT60 = 3 × 0.725 / (−4 × log2(dec) × 0.30103) × rt_k × room_x
```

`rt_k` is 1.1 for Hall and 1.0 for Bloom and Chamber. `room_x` is 1 (Long) or 0.38 (Shorter) for the noir pieces. City Pop II has its own: 0.7 in C, C+ and D+, and 0.4 in A and B.

| Piece | REVERB | Long | Shorter |
|---|---|---|---|
| Rain Window | 72 | 14.3 s | 5.4 s |
| Elevator, Paris | 68 | 13.0 s | 4.9 s |
| Pine Lake (Bloom) | 62 | 10.4 s | 3.9 s |
| Neon Rain | 70 | 13.6 s | 5.2 s |
| Velvet Doom | 72 | 14.3 s | 5.4 s |
| City Pop II (Chamber, D+) | 52 to 54 | about 6.0 to 6.2 s | — |

### Echo

A tape-style delay synced to the tempo. Its length in beats is set by the recipe's echo index:

| Index | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Beats | 1.5 | 2 | 3 | 4 (a bar) | 8 | 0.5 | 0.75 (dotted eighth) | 1 |

Echoes longer than 3.9 s are halved.

* Feedback = (0.45 + 0.4 × DELAY) × `echo_x`. `echo_x` is 1 (Long) or 0.62 (Shorter) for the noir pieces, and 0.75 for City Pop II. That gives about 0.57 Long, 0.35 Shorter, and 0.43 in City Pop II.
* Mix = 0.25 + 0.5 × DELAY, about 0.40 for every piece here (DELAY 30 to 35).

Echo times:

| Piece | Echo |
|---|---|
| Rain Window | a bar is 5.7 s at 42 bpm, so halved: 2 beats, 2.86 s |
| Elevator, Paris | 1.5 beats, 1.73 s |
| Pine Lake | 2.14 s |
| Neon Rain | 2.07 s |
| Velvet Doom | 3.0 s |
| City Pop II | a dotted eighth (0.47 s at 96 bpm); the dub glues change it (§11.7) |

**Why Shorter exists.** At 42 bpm a 14 s hall holds about 2.5 bars of every chord under the next one. Rain Window's chords each move to a distant minor (§10.1), so a long tail smears each change into the next. Shorter keeps the sense of a large room while letting each chord arrive clean.

---

## 6. The instruments: envelopes, timbre, filters, vibrato

`kt_dark(note) = 2^(−(note − 48)/24)`, clamped to 0.35..1.3, appears in many filters. It closes the filter as notes go higher, so high notes are darker relative to their pitch, as on a real horn. Without it, a filter that tracks pitch gets shrill at the top.

### 6.1 Tenor sax and trumpet (the horns)

A sawtooth through a 2-pole low-pass, with breath.

* **Attack:** 0.28 s (sax) or 0.22 s (trumpet), plus 0.4 × (1 − TONE). That's about 0.5 to 0.6 s on these pieces: slow, a breath filling the horn. The level follows env², so the start is eased.
* **Decay** toward 0.8 + 0.15 × lean (lean is a swell on emphasised notes, below).
* **Release:** 0.45 + 1.0 × LENGTH seconds (about 1.2 s here), doubled when Shaped is on. A cut note (the next note arriving) lets go in 0.15 s.
* **Scoop:** each note starts a little flat and rises to pitch. The sax starts −0.3 semitones under, the trumpet −0.12, and the gap closes as exp2(−9t), so it's mostly gone in 0.2 s. City Pop II's C and D+ use −0.1 and −0.05 (cleaner).
* **Filter:** cutoff = note frequency × (1.05 + (0.8 + 2.2 × TONE) × brightness) × kt_dark. Brightness opens with the note's loudness. **The cutoff is capped** at 900 + 1200 × TONE Hz for the sax and 950 + 1100 × TONE for the trumpet, about 1.25 kHz at TONE 30. This cap is a large part of why these leads sound dark and close instead of brassy.
* **Sax breath:** noise × 0.36 × CHAR, low-passed around 1.6 kHz, riding the reed's own envelope.
* **Trumpet's Harmon mute:** a band-pass around 900 + 400 × CHAR Hz.
* **Gain:** trumpet 1.6, sax 1.9. Up to 3 voices.

**Vibrato (`own_vib`)** only on emphasised notes (§8.3). It starts halfway through the note, never sooner than 0.9 s in, and grows over about 1.5 s while its rate rises from 4.2 to 5.3 Hz. Depth (as a frequency ratio): sax 0.0028 (about ±5 cents), trumpet 0.0016 (about ±3 cents), cello 0.0026. **Short notes get no vibrato at all.** A vibrato that arrives late and only on long notes is one of the key sounds of these pieces.

### 6.2 Cello

* A bowed saw plus rosin noise (0.015 + 0.03 × CHAR).
* Attack 0.7 + 0.8 × (1 − TONE) s. A held note dips briefly every 5 s (a bow change). No single bow lasts longer than 6 s.
* Release 0.9 + LENGTH s.
* Filter: frequency × (1.6 + (1.5 + 5 × (0.3 + 0.7 × CHAR) × (0.4 + 0.6 × TONE)) × env²) × kt_dark, capped at 1000 + 1500 × CHAR Hz. Plus a body resonance at 450 + 1200 × CHAR Hz.

### 6.3 Vibes (Pine Lake's lead)

* A sine plus its 4th harmonic (the bar's overtone), which dies faster than the fundamental. Soft 5 ms mallet.
* Ring 1.5 to 7 s by LENGTH. Low bars ring longer: ×(1 + (60 − note) × 0.012), clamped 0.6..1.4.
* **Motor tremolo:** off below CHAR 20 %. Above that, its rate is 3 + 4 × (CHAR − 0.2)/0.8 Hz and its depth 0.15 + 0.4 × (CHAR − 0.2)/0.8. Pine Lake's CHAR 60 gives 5 Hz at depth 0.35, applied to the whole channel.
* High bars are played softer.

### 6.4 Rhodes (open in noir, muted in City Pop II)

* **Tone:** a sine with self phase-modulation (the "bark", 1:1). The index is (0.12 + 0.75 × TONE × velocity) × kt_dark and decays over 0.32 s. Plus 0.06 of the octave. Hard hits bark, soft ones are pure.
* **Envelope:** 4 ms attack; a quick fall to two thirds over 0.6 s; then a long decay of 2.5 to 9 s by LENGTH; a 0.3 s damper when released.
* **Suitcase tremolo:** left/right at 4.4 Hz, depth 0.55 × CHAR.
* **Voicing (`rhodes_voicing`):** the chord **without its root**: 3rd, 7th, 5th and one colour. Each note moves to the nearest pitch from the last voicing, so the hand barely moves. The notes are kept between base − 7 and base + 10 and rolled upward 35 to 70 ms apart. Leaving the root to the bass and leading the voices smoothly is why the chord changes sound smooth rather than blocky.
* **Muted e-piano** (City Pop II C and D+ on Seaside Overpass, Midnight Arcade and Afterglow): the same voice with the damper on at 0.13 to 0.2 s, so it plays short and percussive.

### 6.5 Upright bass

* A sine with its octave (0.42 + 0.25 × TONE) and twelfth (weighted by how hard it's plucked), plus a 20 ms finger thump (noise through a 500 Hz low-pass).
* 8 ms attack. The decay runs 1.2 to 5 s by LENGTH.
* The pitch starts +0.12 × velocity semitones sharp and drops fast, like a plucked string settling.
* A new note stops the previous one (a finger), as a real bass does.

### 6.6 Round bass and fretless (City Pop II)

* A sine with a sub-octave (mix 1 − TONE) and a little self-modulation (index 0.05 + 0.6 × TONE) for grit.
* 30 ms attack. The decay runs 1.5 to 30 s by LENGTH, and the note is cut when its written length ends.
* **Fretless** (Harbor at Seven and Afterglow, Last Stop): slides only where the line asks. A held note grows a vibrato after 0.35 s, ±0.3 % in C and D+.
* **Fretted** (Neon Postcard): never slides.

### 6.7 Swell (Neon Rain's CS-80 brass pad)

* 2 or 3 breathing voices (by ACTIVITY). Each breath lasts 6 + 24 × LENGTH seconds: it rises along u² over the first 45 %, holds to 70 %, then falls along a sine.
* FM brass: the index is (0.15 + 2.2 × TONE) × e × (0.4 + 0.6e), so it grows brighter as it gets louder, as brass does.
* A second carrier is detuned by 4 + 14 × CHAR cents. A late vibrato of depth 0.002 + 0.005 × CHAR.
* Shaped turns the second carrier down to 0.4 and lets each breath beat at its own rate.

### 6.8 Pad (Pine Lake)

Sine-squared breaths, each 4 + 26 × LENGTH seconds long. The ratio is 1 or 2 by CHAR, with detune 0.12 × CHAR.

### 6.9 Brushes (the noir drums, and City Pop II's drifts)

* **The sweep:** the brush circling the head. One circle takes 1.6 to 2.1 beats and pans ±0.26 as it goes round. The sound is band-passed noise at (1500 + 1300 × TONE) × (0.85 to 1.15) Hz, with the pressure swelling twice per circle.
* **Taps** on 2 and 4 when ACTIVITY > 0.3: a noise band at 1700 + 1100 × TONE Hz with a 0.18 to 0.33 s drag.
* **A felt kick** (70 → 46 Hz) on the 1, half the time, only when ACTIVITY > 0.7.
* **A stir bed** under it when ACTIVITY > 0.55.
* The ride was removed. The code says it "sang like a kettle".
* **D+ accents** (City Pop II and the City to Noir crossing):
  * the sweep on 1 ×1.1 and on 3 ×0.8;
  * the tap on 4 ×1.06 and on 2 ×0.82;
  * bars in a 4-bar phrase ×1, 0.86, 0.94, 0.9;
  * ghosts on the "and-a" of 2 and 4 at 0.2 to 0.26.
* Whenever the brushes come in, they fade up from nothing over 6 s.

### 6.10 The Kit (City Pop II's drums)

A synthesised kit (`glag_kit.h`) of seven sounds:

* **Canvas kick:** five membrane modes (ratios 1, 1.594, 2.136, 2.296, 2.653), a slack pitch glide and a fingertip click. **Its pitch follows the chord.**
* **Snare:** two falling sines and noise; each hit a little different. **Its pitch also follows the chord.**
* **Hat:** six square waves (808-style), band-passed and frequency-shifted.
* **DX100 clank:** two FM operators with 12-bit grit.
* Tissue strokes, a Nord sync hit and a crunch roll. City Pop II's CHAR 15 % keeps these three out of the groove; they turn up only in a few fills.

The rest:

* **Tuning:** "Glag" (tuning 0). Its colour stage is **2, resonate**: three resonators on the current chord's tones (C5 octave), struck by every hit at mix 0.7. The drums ring faintly with the harmony.
* **The rule of threes:** every third kick pressed (pitch up, damped), every third snare left to ring, every third hat leaned on.
* **The DX100 clank** plays a quiet euclidean ring of 7 sixteenths under any groove: 2 hits per 7 at City Pop II's ACTIVITY 40, velocity 0.6 to 0.9. It's a metallic tick that drifts against the bar.
* **Velocity:** a "beat" groove at depth 0.5. Per sixteenth the weights are 1, 0.55, 0.7, 0.6, 0.9 … (×(0.5 + 0.5 × weight)), on top of the groove's own accents. Then a random scatter of about ±9 %.

The grooves and how D+ plays them are in §11.8.

### 6.11 Guitar (Neon Postcard, Glass Elevator, Harbor at Seven)

* Two saws a hair apart (the pickup's hollow; in C and D+ only 0.05 % apart, nearly in tune), plus the pick's click (noise decaying over 12 ms), through a 2-pole low-pass.
* Cutoff = frequency × (1.4 + (1.5 + 6 × TONE) × brightness × (0.5 + 0.5 × velocity)) × kt_dark, 120 Hz to 4.2 kHz. The brightness falls over 0.3 s (0.05 s muted), so each note is bright, then round.
* 1.5 ms attack. Rings for 0.8 to 4 s by LENGTH; palm-muted, 0.16 s.

### 6.12 Prophet (the drifts' polysynth)

* Three voices. Each is two saws ±0.06 % apart (about a cent each way in C and D+), with a sub "Glow" body underneath.
* A 2-pole low-pass that opens with its own swell.
* **Pad:** attack 0.2 + 1.1 × LENGTH s (×1.4 when coming in from silence in D+), release 0.7 + 1.6 × LENGTH s.
* **Brass** (a chorus's first chord): attack 0.08 + 0.15 × LENGTH s, with a brighter filter swell.
* **Solo voice:** 40 ms attack, answering the lead.
* **Voice-leading:** each new chord's three notes go to the nearest pitches, and a common tone is held, not struck again.

### 6.13 Ribbon as harmonica (Seaside Overpass)

* Method 1, subtractive: two saws ±0.12 % apart through a 24 dB low-pass. The cutoff follows loudness in harmonics of the note: (1.15 + (1 + 1.4 × TONE + 1.6 × CHAR) × env) × frequency, with high notes darker, and never above 3 kHz.
* Attack 0.05 + 0.12 × LENGTH. A long note falls toward 0.2 as the breath runs out. Release 0.25 + 0.8 × LENGTH.
* A throat vibrato comes in after about 0.45 s, depth 0.2 % in C and D+.
* In City Pop II it's played in sixteenth-note phrases, a note now and then waiting just behind the beat. A loud long one is bent up into from a semitone below.

---

## 7. Shaped envelopes ("Shaped")

Off by default on the Instruments page and always on in City Pop II (`ESH_LIVE`). The code's own description: "the long notes breathe the way players hold them, and listen". Shaping only ever **takes level away**, at most about −6 dB on a lead and −7 dB on the rest, and it changes no faster than about 9 dB a second. So no attack or release gets sharper, and nothing clicks.

**Contours** (u runs 0 to 1 through the note; d is the depth, 0.25 to 0.5):

| Name | Shape |
|---|---|
| FLAT | none |
| SAG | down in the middle and back (a raised cosine) |
| BLOOM | starts d down, blooms to full by 60 %, then eases 0.45 d |
| TWIST | two dips, the second at 60 % of the first |
| LEAN | full, then leaning down by d from 10 % to 85 % |
| PUSH | starts 0.55 d down, lifts in the first quarter, eases 0.6 d from 45 % |

**Who gets what:**

* **Leads** (sax, trumpet, cello) get one contour per note, chosen by how the note arrives:

  | The note… | Contour |
  |---|---|
  | comes after a breath | BLOOM 60 % of the time, else PUSH |
  | rises | PUSH, BLOOM or TWIST |
  | falls | LEAN, SAG or FLAT |
  | repeats the last pitch | TWIST or SAG |
  | is a step | SAG, TWIST or BLOOM |

  Notes under 0.6 s stay flat. Loud long notes (held ≥ 1.5 s, velocity ≥ 0.6) reach their peak, then fade by 2 to 4.5 dB through the rest.
* **Drones** (pad, swell, Prophet…) take a new contour at every chord and every note: 2 to 4 bars long, depth 0.3 to 0.55, with a fade after the peak of 0.12 to 0.24.
* **Brushes** (and in City Pop II's C and D+, the Kit too) drift through contours 1 to 2.5 bars long.
* **In City Pop II's C and D+, everything else** (bass, Rhodes, guitar, vibes) takes a contour per chord and per note.

**Making room.** When another instrument enters, the others dip: a lead by 0.18, a drone by 0.3 when a lead enters, the rest by 0.14. The dip goes in over 0.3 s and comes back over about 1.5 s. Nobody dips for the bass or the brushes: they keep time.

**Hand-offs.** A lead note cut off by its next note lets go over 0.6 s instead of snapping off. The old note holds 0.25 s while the new one swells in, a legato cross-fade. Horn releases double. Leads and drones sit 4 dB under their written level, to leave headroom for all this.

---

## 8. How the noir melodies are made (phrasing A, B and C)

Melodic voices (trumpet, sax, cello, vibes) play `phrase_step` when the piece has a progression. Rhythms are in **half-beats**: a 6 is three beats, which at 42 bpm is 4.3 s.

### 8.1 Ranges

| Voice | Notes | Floor |
|---|---|---|
| Trumpet | 53–69 | 52 |
| Sax | 46–65 | 44 |
| Cello | 40–60 | 36 |
| Vibes | 53–74 | — |

The channel's REGISTER can only lower a range. Velvet Doom's sax sits an octave down (REGISTER 25).

### 8.2 Phrasing A (the original)

Six rhythms and three shapes: arch, sigh and turn (vibes go up the chord). A phrase has parts:

1. a statement;
2. the statement again on the next chord (85 %);
3. an answer that falls to the root or fifth (75 %);
4. a breath of 1 to 3 bars × (1.5 − ACTIVITY).

Each part starts on the bar, or an eighth or a beat after it, and lands 20 to 80 ms behind the beat. Its long tone is a "beauty" note: the chord's 3rd, 5th, 7th or a colour.

### 8.3 Phrasing B (after listening notes)

Each piece gets a **manner** (`PH_MANNER`): space (how often a breath falls inside a phrase), glacial (how often that breath is very long), sparse (how often a phrase is only one or two notes), and hook (does a motif come back).

| Piece | Space | Glacial | Sparse | Hook |
|---|---|---|---|---|
| Rain Window | 75 | 25 | 60 | no |
| Elevator, Paris | 65 | 30 | 60 | no |
| Pine Lake | 30 | 10 | 40 | **yes** |
| Neon Rain | 60 | 25 | 85 | no |
| Velvet Doom | 85 | 50 | 70 | no |

**Rhythms** (half-beats):

* one or two notes: `6` | `2 6` | `1 7` | `4 8`
* three or four notes: `3 1 6` | `1 1 6` | `2 2 8` | `1 1 2 6`
* the hook: `2 2 4 8`

**A breath inside the phrase:** with probability *space*, a gap after note 1 (60 %) or a later note. The gap is 2 to 6 half-beats, or 8 to 16 with probability *glacial*.

**Shape**, as steps through the allowed notes (`mel_mask`):

| Shape | Chance | Steps |
|---|---|---|
| question | 25 % | up each note, the last up 2 |
| arch | 25 % | a leap of 3 or 4 steps, then steps down |
| turn | 15 % | up 1, down 2, alternating |
| repeat-then-leap | 20 % | the same note, up 3, then down |
| sigh | 15 % | stepping down |

The vibes go up the chord tones instead of the scale, the last note down.

**The motif returns changed:** whole (30 %); cut short and held; a beat late; landing on another colour; or with a neighbour note leaning into the long tone. `ph_mutate` changes one length or one step each time.

**The answer:** home to the root (20 %), up to the third or a colour (30 %), one long tone, or none (25 %).

**Dynamics:**

* Velocity rises through the phrase: 0.5 + 0.22 × k/n. The last note gets +0.08, and a note after a breath +0.05.
* Notes are held ×1.04 (legato); the last note ×0.92.
* **Emphasis** (the vibrato and lean of §6.1) only on notes lasting **three beats or more**.

**Why.** The first version (A) played every piece alike: a motif of two or three notes over and over. B gives each piece its own manner. Velvet Doom breathes most (space 85, glacial 50); Pine Lake keeps a hook; Neon Rain is the sparsest.

### 8.4 Phrasing C, "a conversation" (Side B's default)

C is "between A and B, on purpose". Two things are added.

**An arc of intensity** over 240 s: keyframes at t = 0, 35, 75, 110, 150, 195 and 240 s, with intensity p = 0.2, 0.45, 0.85, 0.5, 0.95, 0.35 and 0.2, smoothstepped between them. Two climaxes, the second higher. A piece can have a **floor**: Pine Lake 20 %, Velvet Doom 45 %, the others none.

* Near the top (p > 0.62): A's fuller rhythms of four or five notes, and no breaths inside phrases.
* At the bottom (p < 0.35): one- or two-note rhythms, always a breath, and glacial breaths ×1.5 longer.
* In between, the chance of a three- or four-note rhythm grows with p.
* The rest between phrases: 0 to 1 bars near the top, 2 to 4 at the bottom.

**Call and response:**

| Piece | Lead | Responder |
|---|---|---|
| Rain Window | ch 0 sax | ch 1 Rhodes |
| Elevator, Paris | ch 0 trumpet | ch 3 Rhodes |
| Pine Lake | ch 0 vibes | ch 3 Rhodes |
| Neon Rain | ch 1 sax | ch 3 Rhodes |
| Velvet Doom | ch 1 sax | ch 2 Rhodes |

* The lead calls with probability 0.85 in the middle of the arc, 0.25 near the top and 0.3 near the bottom.
* The responder answers at the next bar with **the call's last notes (three at most), an octave or two down**, a beat apart, at velocity 0.42, starting 0.08 s after the bar. The lead waits a bar for it.
* **The brushes follow the arc.** Their ACTIVITY is scaled ×(0.6 + p) and their LEVEL moves toward 0.15 + 0.85 × clamp((p − 0.15) × 2.2). They nearly vanish at the bottom.

**Why.** A lead alone over a vamp for four minutes either repeats or wanders. The arc gives the piece a shape: quiet, building, a first peak, a fall, a higher peak, and a long fade. The answers give the lead something to listen to. Responding with the lead's own last notes, lower, sounds like a second player who heard the first, instead of a second random line.

---

## 9. The noir accompaniment: Rhodes, upright, brushes

**Rhodes comping.** The voicing of §6.4 strikes on each new chord's bar. On later bars of the same chord it strikes again with a 15 % × ACTIVITY chance. On beat 3 a softer touch, at 45 % × ACTIVITY. With phrasing C it also answers the lead (§8.4).

**Upright (`upright_step`)**

* Bar 1: the root (placed nearest base, between base − 5 and base + 7), velocity 0.75 to 0.9, held 3.6 beats. It plays when the chord is new; otherwise only with chance ACTIVITY².
* Beat 3, if ACTIVITY > 0.45 (with chance ACTIVITY): the fifth (chance 0.6 × CHAR), a passing note (0.3 × CHAR) or the root again, held 1.8 beats.
* At the noir pieces' ACTIVITY of 30 to 45 %, that is almost always one long root per chord change, re-plucked about one bar in ten, and no beat 3. The bass is a pedal under the harmony, not a walking line.

**Brushes:** §6.9. Rain Window and Elevator get the sweep plus taps on 2 and 4. Velvet Doom (ACTIVITY 25) gets only the sweeps. Pine Lake and Neon Rain have no drums.

---

## 10. The five noir pieces

Recipe rows read **ACT, TONE, LEN, REG, ECHO, VERB, PAN, CHAR, LEVEL** (%). Phrasing C, Shorter and Shaped as on Side B.

### 10.1 Rain Window

"After Bohren: a breathy tenor in phrases over minor chords turning over like pages (i, the minor ♭VI, iv, the minor v), a warm Rhodes, the double bass, brushes circling."

* **Key and tempo:** A Aeolian, 42 bpm. A bar is 5.7 s.
* **Room:** Hall; reverb 14.3 s Long, 5.4 s Shorter. Echo 2.86 s.

| Ch | Voice | Settings |
|---|---|---|
| 0 | Tenor sax (lead) | 45 30 75 50 25 51 42 65 71 |
| 1 | Rhodes (responder) | 40 30 70 50 20 51 58 35 62 |
| 2 | Upright | 30 30 85 50 0 21 50 10 72 |
| 3 | Brushes | 35 25 55 50 0 30 50 15 53 |

**Chords (`PG_DOOM`)**, four bars each, a 16-bar cycle of 91 s:

| Chord | In A | Bars |
|---|---|---|
| i (add9) | Am(add9) | 4 |
| ♭vi minor (9) | Fm(add9) | 4 |
| iv m7 (9) | Dm9 | 4 |
| v minor (9, 11) | Em(add9, 11) | 4 |

All four are minor, and the ♭vi and v are borrowed minors that aren't in the key. Each change moves to a distant minor, which is what "pages turning" means here. Over Fm the melody's A becomes A♭ (§3).

**The lead.** A breathy sax (CHAR 65: breath noise 0.23), its cutoff capped near 1.26 kHz, a 0.56 s attack and a 0.3-semitone scoop. Manner 75/25/60: three phrases in four break in the middle, and 60 % of phrases are one or two notes. At 42 bpm a `6` is a 4.3 s note, so it nearly always gets the late vibrato.

**Emulation tips.** Keep the chords triads with a 9th, not sevenths. Leave the root out of the Rhodes. Let one note hold for four seconds or more before the next. The brushes should circle rather than tick.

### 10.2 Elevator, Paris

"After Ascenseur: open trumpet, dark, over D minor and C7, four bars each … Rhodes far back."

* **Key and tempo:** D Dorian, 52 bpm. A bar is 4.6 s.
* **Room:** Hall; reverb 13.0 s Long, 4.9 s Shorter. Echo 1.5 beats (1.73 s).

| Ch | Voice | Settings |
|---|---|---|
| 0 | Trumpet (lead) | 45 30 75 50 30 51 45 25 64 |
| 1 | Upright | 45 30 75 50 0 21 50 40 65 |
| 2 | Brushes | 50 30 55 50 0 30 55 55 48 |
| 3 | Rhodes (responder) | 25 25 70 50 20 51 60 20 48 |

**Chords (`PG_LIFT`):** Dm7(9, 11) for 4 bars, then C7(9, 13) for 4. That's i m7 and ♭VII7: the session as Pierre Michelot recalled it, D minor and C7, ad lib. The Dorian mode gives the melody B natural over Dm, the Dorian sixth.

**The lead.** An open trumpet: a dark, sub-1.3 kHz cutoff, a 0.5 s attack, a slight scoop of −0.12 semitones, and a Harmon band around 1 kHz at CHAR 25. Manner 65/30/60. The page calls the lead "dark": it's the filter cap plus TONE 30.

**Rhythm section.** The upright (ACTIVITY 45, just under the 0.45 needed for beat 3) plays mostly one root per bar; the brushes (ACTIVITY 50) sweep with taps on 2 and 4. The Rhodes sits far back (LEVEL 48, ACTIVITY 25).

**Emulation tips.** Two chords and four minutes means everything rests on the lead's variation. Copy the motif-varied-on-return rule (§8.3), not just random phrases.

### 10.3 Pine Lake

"After Badalamenti: vibes in broken chords on a slow motor over Imaj7, vi9, IVmaj7 and a suspended V, a dark pad."

* **Key and tempo:** F Ionian, 56 bpm. A bar is 4.3 s.
* **Room:** Bloom; reverb 10.4 s Long, 3.9 s Shorter. Echo 2.14 s.

| Ch | Voice | Settings |
|---|---|---|
| 0 | Vibes (lead) | 45 30 75 50 30 50 42 60 83 |
| 1 | Pad | 70 20 40 50 15 54 50 30 42 |
| 2 | Upright | 35 30 80 50 0 18 50 15 87 |
| 3 | Rhodes (responder) | 40 30 75 50 20 47 58 30 72 |

**Chords (`PG_PINES`):**

| Chord | In F | Bars |
|---|---|---|
| Imaj7(9) | Fmaj9 | 2 |
| vi m7(9) | Dm9 | 2 |
| IVmaj7(9, ♯11) | B♭maj9(♯11) | 2 |
| V7sus4(9) | C9sus4 | 1 |
| V (add9) | C(add9) | 1 |

An 8-bar cycle of 34 s: the Twin Peaks theme's own chords, coloured and slowed.

**The lead.** The vibes play broken chords up the chord tones, with a motor tremolo at 5 Hz, depth 0.35. Pine Lake is the one piece with **a hook** (manner 30/10/40/hook): the rhythm `2 2 4 8` is kept and comes back, and on the home chord it resolves to the tonic. The phrasing-C floor of 20 % keeps it from emptying out. The pad breathes under it (§6.8); Bloom's two-band build keeps it dark.

**Emulation tips.** The motor tremolo is on the whole channel, not per note. The hook is what makes this piece recognisable: one fixed rhythm, with only its notes following the chord.

### 10.4 Neon Rain

"After Vangelis: brass swell for the CS-80, tenor's phrases, gliding bass, Rhodes for the electric grand; IV and I, then the long turn home."

* **Key and tempo:** D♭ Ionian, 58 bpm. A bar is 4.1 s.
* **Room:** Hall; reverb 13.6 s Long, 5.2 s Shorter. Echo 2.07 s.

| Ch | Voice | Settings |
|---|---|---|
| 0 | Swell | 45 25 70 50 15 60 50 40 35 |
| 1 | Tenor sax (lead) | 45 30 75 50 30 56 42 55 63 |
| 2 | Round bass (glides) | 35 30 85 50 6 22 50 30 31 |
| 3 | Rhodes (responder) | 35 30 70 50 25 52 60 25 50 |

**Chords (`PG_RAIN`)**, a 16-bar cycle of 66 s:

| Chord | In D♭ | Bars |
|---|---|---|
| IVmaj7(9, ♯11) | G♭maj9(♯11) | 2 |
| Imaj7(9, 13) | D♭maj9(13) | 2 |
| IVmaj7(9, ♯11) | G♭maj9(♯11) | 2 |
| Imaj7(9, 13) | D♭maj9(13) | 2 |
| ii m7(9, 11) | E♭m11 | 1 |
| III7(♭9) | F7(♭9) | 1 |
| vi m7(9) | B♭m9 | 1 |
| vi dim7 | B♭dim7 | 1 |
| ♭VIImaj7(9) | C♭maj9 | 1 |
| V7(9, 13) | A♭13 | 1 |
| Imaj7(9, 13) | D♭maj9(13) | 2 |

The love theme, after a transcription's reading. Eight bars rock between IV and I; the last eight are the long road home, one chord a bar.

**Timbre.** The swell is FM brass that brightens as it swells (index up to 0.7 at TONE 25), its two carriers 9.6 cents apart (CHAR 40). The bass glides between roots: glide time (0.02 + 1.5 × CHAR) × 0.3 s, about 0.14 s at CHAR 30.

**The lead.** The sax's manner is the sparsest of all (60/25/**85**): 85 % of its phrases are one or two notes. Over the slow IV–I rocking, it's single long notes.

**Emulation tips.** The ♯11 on IV and the 13 on I are the colour. The vi dim7 in bar 12 is the darkest moment, a step down from vi. Without its diminished seventh the turn home sounds generic.

### 10.5 Velvet Doom

"After Bohren's doom and the noir line cliché: double bass very slow, a low tenor, Rhodes carrying the falling inner line, only the brushes' sweeps."

* **Key and tempo:** E Aeolian, 40 bpm. A bar is 6 s.
* **Room:** Hall; reverb 14.3 s Long, 5.4 s Shorter. Echo 3.0 s.

| Ch | Voice | Settings |
|---|---|---|
| 0 | Upright | 30 25 90 50 0 26 50 10 74 |
| 1 | Tenor sax (lead), **an octave down** | 40 25 80 25 25 55 55 60 69 |
| 2 | Rhodes (responder) | 35 25 80 50 20 55 45 30 61 |
| 3 | Brushes | 25 20 60 50 0 34 50 0 50 |

**Chords.** With phrasing B or C the piece plays `PG_CLICHE2` (A plays `PG_CLICHE`, the first 12 bars only). 24 bars, 144 s:

| Chord | In E | Bars |
|---|---|---|
| i | Em(add9) | 2 |
| i(maj7) | Em(maj7, 9) | 2 |
| i7 | Em9 | 2 |
| i6 | Em6(9) | 2 |
| iv m7 | Am9 | 2 |
| V7(♭9) | B7(♭9) | 2 |
| i m7(9, 11) | Em11 | 4 |
| ♭VImaj7(9) | Cmaj9 | 4 |
| iv m7 | Am9 | 2 |
| V (add9) | B(add9) | 2 |

**The line cliché:** the minor chord's inner voice falls a semitone at a time, E → D♯ → D → C♯, while the root stays. The Rhodes' nearest-note voice-leading (§6.4) carries that falling line for free, because each voicing moves the fewest semitones. V7(♭9) is the harmonic minor's dominant: the scale gains D♯ there through `mel_mask` (§3).

**The lead.** The sax is low (an octave down, notes around 34 to 53) and the heaviest breather: manner **85/50**/70, with a phrasing-C floor of 45 %, so it never empties out completely. The brushes at ACTIVITY 25 play only sweeps (taps need over 30). The upright, at LENGTH 90, rings almost 5 s.

**Emulation tips.** At 40 bpm, nothing should be quantised tight. Keep the 20 to 80 ms behind-the-beat placement and the slow attacks. The doom comes from length and space, not from low notes alone.

---

## 11. City Pop II, D+: songs as drifts, moments and glue

City Pop II is song-form city pop: Japanese late-70s and 80s progressions with a hook, a melodic bass and a live band's groove. Version A plays straight verse–pre–chorus song forms (`F2_SONG`, `F2_BALLAD`). **C, C+ and D+ rebuild each song every play** out of drifts, moments and glue. D+ is what City to Noir uses.

### 11.1 The lineup per moment (`CP2C` recipes)

| Song | Kit | Bass | Comping | Lead | Key | Tempo |
|---|---|---|---|---|---|---|
| Neon Postcard | Kit | round bass (fretted) | guitar | tenor sax | A major | 96 |
| Seaside Overpass | Kit | upright | Rhodes, muted | ribbon (harmonica, CHAR 90) | F major | 98 |
| Glass Elevator | Kit | upright | guitar | vibes | D major | 88 |
| Harbor at Seven | Kit | fretless | guitar | cello | G major | 90 |
| Afterglow, Last Stop | Kit | upright | Rhodes, muted | trumpet (CHAR 70) | A minor | 76 |

* All use the Chamber reverb (about 6 s here) and a dotted-eighth echo.
* The Kit is the soft Kit (`KB2`: 40 40 35 50 0 8 50 15 56). The guitar sits right of centre (`GT2`), the muted Rhodes is `RHM`, the upright `UP2`.
* In the **drifts**, the brushes and the Prophet take over from the Kit and the comping voice (`F2C_SW`).
* Version A uses other lineups and is faster: Neon Postcard with a Rhodes at 104 bpm, Seaside 108, Glass Elevator 96, Harbor 100, Afterglow 84.

### 11.2 The form, drawn every play (`f2_c_make`)

* **Moments** (the song's real music) are shuffled from: the hook chorus (8 bars), "talk" (a conversation), stop-time, and the drums' adventure. Songs get 3 moments, ballads 2. Afterglow is a ballad.
* Before each moment come **a drift** (songs 16, 12, 12 bars; ballads 12, 8) and **a build** (4 bars; a ballad's second 2).
* Between them goes **glue**, drawn without repeats from 17 kinds (§11.7). In D+ the unison is replaced by the echo throw (DUB4). A dub glue is a bar longer half the time.
* Then a lifted last chorus (8), an out-glue (whichever of vamp, wash or arpeggio isn't used yet), an outro drift (16; ballad 12) and a ring (4 bars on the last chord, `PG_HOME` Imaj9(13) or `PG_HOMEM` i m11).

### 11.3 A D+ drift, in four quarters (`f2_d_shape`)

1. **First half:** the moment's players fade out. The Kit drops to its half-time groove; the comping voice plays until the Prophet takes over at 25 %. The reverb's wetness goes 1.25 → 1.0, and the lead's arc sits at 0.12.
2. **Third quarter:** the drift itself: the Prophet's held chords, the bass and the lead. No drums.
3. **Last quarter:** the brushes come back from nothing (gain 0.1 → 0.45), the bass picks up the build's rhythms, wetness falls to 0.65, and the tempo rises 0.93 → 0.99.

Then the build and the moment at full tempo.

**Tempo factors** (`cp2_tkt`):

| Section | Tempo |
|---|---|
| drift | ×0.93 (the last drift ×0.88) |
| ring, wash | ×0.9 |
| ritardando glue | ×0.82, then ×0.66 |
| cascade | ×0.95 |
| accelerating arpeggio | ×0.8 → 1 → 0.8 |

**Wetness** (`cp2_wett`):

| Section | Wetness |
|---|---|
| drift | ×1 |
| build | 0.6 → 0.1 |
| dub, steppers, wash | ×1.8 |
| dub space | ×2.4 |
| echo throw | ×2.1 |
| cascade | ×1.6 |

**Why.** City pop records breathe between sections, but a looped engine can't hold a 4-minute song in memory. Drifts give the ear somewhere to rest, so each moment arrives fresh. Slowing a few percent and going wetter in the drifts makes the tempo feel human.

### 11.4 Section gains and the lead's arc

* `F2_GAIN` sets each channel's level per section. Drifts sit well under the moments (Kit 50, bass 62, comping 72, lead 78 %).
* The lead's intensity moves toward the section's `F2_INT`: verse 50, chorus 88, bridge 95, drift 16, build 45, moments 80, 58 and 45.
* Its register moves by `F2_REG`: verse −3, chorus +3, bridge +2 steps, and +2 more on a lifted chorus.

### 11.5 Lead melody in City Pop II

* **Lines a bar long, "a singer's lines"**, rhythms in thirty-seconds (32 to a bar), picked by the arc:

  | Arc | Rhythms |
  |---|---|
  | low (p < 0.35) | `8 24`, `4 4 24`, `6 10 16`, `4 12 16` |
  | middle | `4 4 4 4 16`, `6 2 4 4 16`, `4 2 2 8 16`, `2 2 4 8 16`, `6 6 4 16`, `4 4 8 16`, `3 1 4 8 16`, `8 4 4 16`, `4 2 2 4 4 16`, `2 2 2 2 8 16` |
  | top (p > 0.75) | `2 2 2 2 24`, `4 2 2 4 20`, `2 2 4 4 20`, `3 1 2 2 24`, `4 4 4 4 16`, `6 2 6 2 16`, `2 2 2 6 20`, `3 1 4 4 20`, `2 2 2 2 4 20`, `3 1 2 2 4 20` |

  Every line ends in a held note. `3 1` is a dotted sixteenth and its thirty-second: the snap.
* **The hook (`f2_hook_make`)**, rolled once per play and kept for the whole song:
  * rhythm, one of `6 6 4 16`, `4 2 2 24`, `3 1 4 24`, `6 2 8 16`, `2 2 4 24`, `4 4 8 16`;
  * shape: question (up, the last a step higher), arch, turn, or repeat-then-up-and-down;
  * a pickup of up to half a bar when the short notes before the long one add up to that.

  The hook plays in the hook chorus and returns in the glues (the kime hits its rhythm; the comping solo opens with it).
* **Behind the beat:** sax 30 ms, trumpet 24, cello 20, others 10 (×0.45 inside fast runs). Notes are slurred unless they follow a breath.
* **Phrase ends thrown into the echo** in sections marked for it (choruses, outros).
* **Chord pushes:** a chord arrives an eighth early 35 % of the time, a sixteenth early 25 %. The bass and comping meet the push, as a band does.

### 11.6 Bass lines

**`mbass_step`, the melodic bass** ("the bass as the melodic engine"):

* A one-bar rhythm from a section-dependent set (`MB_RHY` via `MB_SET`).
* The bar's first note is the root (84 %), else the 3rd or 5th.
* Then a walk up or down the chord tones.
* The last note steps into the next chord's root, approached from a semitone below 60 % of the time.
* At a "drop" the bass is out for half a bar, then comes in with three notes up.
* A fretless slides into notes and a fretted bass doesn't. Disco (Mirrorball) plays octaves.

**The upright** (Seaside, Glass Elevator, Afterglow) plays the same `upright_step` as §9 in its plain sections. In the bass-solo and wash glues it holds the root each bar (`f2_upright_solo`).

### 11.7 Comping and glues

**The Rhodes in D (`rhodes_d`):** sixteenth-note comping patterns by section (`F2_DR`, `F2_DR_M` for the muted e-piano). Each pattern is kept two bars. A chord is struck with a push. Half the time a gap is left before the chord lands.

**The guitar (`guitar_step`):**

* **Verses:** broken chords in quarters, up and down the shape (eighths in a pre-chorus or bridge, halves in the intro or outro), now and then a note left out.
* **Choruses and vamps:** a chord on a new bar's 1 and a muted chop on the "and" of 2 and 4 (85 %).
* **Stop-time:** a chord on each hit.
* **Ring and wash:** a slow strum.
* **Pushed chords** are strummed with the push, 12 ms a string.
* The shape (`hand_shape`) is three notes: 3rd, 7th and a colour (or the 5th), placed near the last shape.

**The Prophet:** a held chord, voice-led (§6.12). A chorus's first chord is a brassy swell.

**The responder.** With phrasing C, the guitar or Prophet answers the lead's last three notes, as the noir Rhodes does.

**The glues** (`f2_comp_glue` and the form code):

| Glue | What happens |
|---|---|
| **Vamp** | the band on one chord, Kit in half time |
| **Bass solo** | the bass to the front, quiet (6 to 8 dB under the old level in D+), the others holding |
| **Drum solo** | a fill every bar |
| **Comping solo** | a phrase a bar on the comping voice: the hook's rhythm and shape, an answer off the beat, a run, two long notes, each ending on a chord tone |
| **Arpeggio** | 3 bars, up and back: eighths into sixteenths, the second bar an octave higher in its second half, then falling; louder to the middle |
| **3/4, 5/4, 7/8** | an odd-meter bar (`d_odd`) |
| **Wash** | a long chord slowly rolled each beat (off-beats softer) into the reverb; the Prophet swells in halfway through the last bar |
| **Trade** | bars traded between lead and others |
| **Ritardando** | slows to ×0.82, then ×0.66 |
| **Dub** | short chords on 2 and 4 thrown into the echo; Kit on the backbeats only |
| **Kime** | the whole band hits the hook's onsets (loud on its own hits), holding or arpeggiating softly between |
| **Key change** | ii–V of the key a tone up (`PG_KEYUP`); in D+ the ones drawn away from the crossing become filter sweeps |
| **Filter sweep** | the master low-pass down to about 650 Hz and back |
| **Cascade** | a descending two-octave arpeggio in triplet quarters over the bass's drone, into the echo |
| **Steppers** (DUB2) | short skanks on every off-beat eighth; Kit on 3 alone; echo a quarter |
| **Dub space** (DUB3) | one long chord a bar; a kick every other bar; echo a half note; wetness ×2.4 |
| **Echo throw** (DUB4) | a stab on 2 every other bar; snare on 4; echo a bar; wetness ×2.1 |

The dub echo feedback runs ×1.0 to 1.08.

### 11.8 Drums: the Kit's grooves and moves

A groove is one bar in 32 half-step slots for the kick, snare and hats:

| Mark | Meaning |
|---|---|
| `x` | strong |
| `X` | accent, rings long |
| `o` | hit |
| `g` | ghost (more of them with ACTIVITY) |
| `s` | squashed snare |
| `O` | open hat |

City Pop II uses two (`chx` 52 and 16):

**City pop D** (groove 13, the moments):

```
kick  x.............x.....x...........   1, the a of 2, the and of 3
snare ........x.....g.........x.....g.   2 and 4, ghosts just before 3 and 1
hats  o.g.o.g.o.g.o.g.o.g.o.g.o.g.O.g.   sixteenths, every other one soft; open on the and of 4
```

Every second sixteenth is 11 % of a sixteenth late (a light sixteenth lilt). **The backbeat drags 3 to 9 ms**, drifting slowly (6 ms + 3 ms × a slow LFO). The code's reason: "a fixed snare delay bothers expert listeners more than a drummer's own". The hats get 1 to 2.5 ms of random looseness.

**Downtempo** (groove 4: the half-time verses and vamps, the drifts' first half, and Afterglow's moments):

```
kick  x...........o...........o.......   1, a soft and of 2, a soft 4
snare ........x...............x.....g.   2 and 4, a ghost on the last sixteenth
hats  o...o...o...o...o...o...o...o.O.   eighths, open at the end
```

**Small changes between bars** (City Pop II only):

* the 4th bar's kick is pushed onto the "and" of 4 (50 %);
* the 2nd bar's "and" of 3 kick is left out (40 %);
* in a chorus the hats open on the "and" of 4, and on the "and" of 2 in a phrase's 4th bar;
* a crash-like open hat marks the downbeat of a chorus or bridge;
* in the drums' adventure (the drum moment), kicks are added on the off sixteenths (16 %), a fill falls on every other bar's last beat (60 %), and hats go into triplets now and then (25 %).

**D+ accents** (multiplying the groove's velocities):

| | Slot | ×Velocity |
|---|---|---|
| Kick | the 1 | 1.08 |
| | the 3 | 0.94 |
| | other beats | 0.84 |
| | between the beats | 0.72 |
| Snare | backbeat on 4 | 1.05 |
| | backbeat on 2 | 0.9 |
| | other beats | 0.76 |
| | between the beats | 0.58 |
| Hats | quarters | 1.1 |
| | eighths | 0.86 |
| | sixteenths | 0.66 |
| All | bars of a 4-bar phrase | ×1, 0.88, 0.95, 0.91 |

On top: the Kit's "beat" velocity groove at depth 0.5, a ±9 % scatter, and the rule of threes (§6.10). The City to Noir page measured the result: the Kit's velocity spread is about 1.5× wider, and ghosts average 45/127, down from 83.

**Fills.** A section's last bar asks for a fill. On the 4th bar of each 4-bar phrase the Kit decides whether to play one there (always if asked; otherwise 5 to 10 % by ACTIVITY), picked from fills 1, 2, 3, 5, 8, 9, 12, 13, 14 and 15. **The toms are tuned to the chord:**

| Fill | What it plays |
|---|---|
| 1 | toms down the chord: the root up high, the fifth, the third, the root |
| 2 | toms up the chord |
| 3 | low-tom triplets landing on the high one |
| 5 | snare and toms |
| 8 | a crunch roll into the low tom |
| 9 | half-time: the third, then the root up high |
| 12, 13, 14 | snare, clank or tissue triplets |
| 15 | the Nord twice, an octave apart |

When drums leave in song mode, they play a fill into the reverb (+0.7 reverb send for 6 steps).

**The director** keeps the Kit alive over a piece. Each 8-bar section gets an intensity from an 8-step arc, and each 4-bar phrase builds a "spice" from nothing to a peak in its 4th bar. The spice drives:

* small wanders across a map of four Kit tunings (City Pop II stays nearest the home tuning, so its sound stays put);
* echo throws on accents, clanks and toms;
* one hit into the reverb on bar 2's last beat;
* now and then a dropout bar (the kick, the hats, or all but the hats);
* rarely a rotation (the kick's part played by the snare, and so on).

### 11.9 Brushes in City Pop II

The brushes play in the drifts' last quarter and the builds, with D+ accents (§6.9), fading in from nothing.

---

## 12. City to Noir: the crossing

Each preset crosses at a seam D+ already has: the glue before the song's third drift (a ballad's only glue). It keeps that glue as a teaser, then plays a **4-bar pivot as dub space** (two chords, two bars each). Then the noir world begins and the drift glides the tempo down.

| # | From → to | Pivot chords | Noir lead | Tempo |
|---|---|---|---|---|
| 1 | Neon Postcard, A major → F♯ minor | F♯m9 (vi m9), C♯7(♭9) (III7♭9 = V of F♯m) | trumpet | ×0.72 (about 69 bpm) |
| 2 | Seaside Overpass, F → F minor | B♭m9 (borrowed iv), C7(♭9) | tenor sax | ×0.72 (about 71) |
| 3 | Umbrella Season, E♭ → C minor | Fm11 (ii in E♭ = iv in Cm), G7(♭9) | cello | ×0.86 (about 67) |
| 4 | Glass Elevator, D → D minor | C♯°7 (vii°7: A7♭9 without its root), A7(♭9) | tenor sax | ×0.80 (about 70) |
| 5 | C minor noir → Umbrella Season, E♭ | A♭maj9 (♭VI = IV), B♭13 (♭VII = V) | trumpet | ×0.86 |
| 6 | A minor noir → Neon Postcard, A major | Dm9 (iv), E13 (13th = C♯, A major's third) | tenor sax | ×0.72 |

The page explains it this way: a pivot is "a chord with a job in the old key and a different job in the new one, so at first the ear hears it as the old key and only afterwards as the new".

**The noir world (`f2_world`):**

* **Key:** the song's relative minor (+9 semitones) or parallel minor (+0), Aeolian, with the harmonic minor's V7(♭9) at cadences.
* **Progressions by section:**

  | Section | Progression |
  |---|---|
  | intro | i m11 and ♭VII13, four bars each (`PG_LIFT`) |
  | verse | the line cliché (`PG_CLICHE` or `PG_CLICHE2`) |
  | pre-chorus | iiø–V7(♭9) (`PG_MINP`), or none |
  | chorus | i–♭vi–iv–v, all minor (`PG_DOOM`) |
  | bridge | the cliché answered by ♭VI or ♭VI–♭VII (`PG_CLICHE2` or `PG_WALL`) |
  | ring | i m11 (`PG_HOMEM`) |

* **Players:** the upright "in two" (root every bar, a note on beat 3 85 % of the time: fifth, passing note or root), the new lead, brushes all through, and an open Rhodes in the moments. The Prophet still holds the drifts.
* **Levels:** the noir players are trimmed 0.5 to 3 dB per preset to match the city side.
* **Room:** the reverb and echo go deeper.

**Why the lead changes voice.** The noir lead is always a different instrument from the city one, so the crossing is heard as a new scene, not the same band in minor.

---

## 13. The five city pieces

Chords are spelled in each song's key. Lengths are in bars. `(2)` means two bars.

### 13.1 Neon Postcard: A major, 96 bpm, Kit, round bass, guitar, tenor sax

| Section | Progression | Chords in A |
|---|---|---|
| Intro and chorus | `PG_JTTOX`, the Just the Two of Us family | Dmaj9, C♯7(♭9), F♯m9, Bm9, E13 (2), Amaj9 (2) |
| Verse | `PG_RECIPE`, the guide's blueprint | Amaj9, C♯7(♭9), F♯m9, B13, Bm9, E13, Amaj9, F♯m7 |
| Pre-chorus | `PG_PRE1`, climbing | Bm9, C♯m11, Dmaj9, E9sus4 |
| Bridge | `PG_BR1`, borrowed | Fmaj9, G9, C♯m11, F♯7(♭9), 2 bars each |
| End | `PG_HOME` | Amaj9(13), 4 bars |

* The fretted round bass plays the melodic lines of §11.6 without slides. The guitar chops on the "and" of 2 and 4 in the choruses.
* The sax is a little brighter than in noir (TONE 30, CHAR 55) and in tune (scoop −0.1).
* City to Noir preset 1 crosses it to F♯ minor; preset 6 lands in it from A minor.

### 13.2 Seaside Overpass: F major, 98 bpm, Kit, upright, muted Rhodes, harmonica

| Section | Progression | Chords in F |
|---|---|---|
| Intro and chorus | `PG_WIST`, wistful | B♭maj9, A7(♭9), Dm9, Gm9 |
| Verse | `PG_TRAVEL`, travelling secondary dominants | Fmaj9 (2), E7(♭9), Am9, D7, Gm9, C13 (2) |
| Pre-chorus | `PG_PRE2`, a chain of dominants | Am11, D7(♭9), Gm9, C7(♭9) |
| Bridge | `PG_BR2` | B♭m9 (the minor iv), E♭13, A♭maj9, C7(♯5♯9), 2 bars each |
| End | `PG_HOME` | Fmaj9(13) |

* The harmonica (ribbon, CHAR 90) is bright and nasal: its cutoff rises with loudness up to about 3 kHz (§6.13), with a throat vibrato after 0.45 s.
* The muted Rhodes keeps the comping short so the harmonica has the air.
* City to Noir preset 2 crosses it to F minor through B♭m9, the borrowed iv the song already sighs on.

### 13.3 Glass Elevator: D major, 88 bpm, Kit, upright, guitar, vibes

| Section | Progression | Chords in D |
|---|---|---|
| Intro and chorus | `PG_ROYAL`, the royal road (ōdō shinkō) | Gmaj9, A13, F♯m11, Bm9, 2 bars each |
| Verse | `PG_TURN`, the turnaround | Dmaj9, B7(♭9), Em11, A13, 2 bars each |
| Pre-chorus | `PG_PRE3`, diminished passing | Gmaj9, G♯°7, A13, A9sus4 |
| Bridge | `PG_BR2` | Gm9, C13, Fmaj9, A7(♯5♯9) |
| End | `PG_HOME` | Dmaj9(13) |

* The vibes lead (motor tremolo by CHAR 50) sits over the quietest band on the album. Its guitar is about 15 dB under the open Rhodes that replaces it on the noir side, so that side measures 2.5 to 3 dB fuller.
* City to Noir preset 4 crosses through C♯°7, the diminished chord the pre-chorus already climbs through.

### 13.4 Harbor at Seven: G major, 90 bpm, Kit, fretless, guitar, cello

| Section | Progression | Chords in G |
|---|---|---|
| Intro and chorus | `PG_COAST`, the coast | Gmaj9(♯11), Fmaj9 (the bright borrowed ♭VII), Cmaj9(13), D9sus, 2 bars each |
| Verse | `PG_WALKDOWN`, the walk down | Cmaj9, Bm11, Am9, Gmaj9(13), 2 bars each |
| Pre-chorus | `PG_PRE1` | Am9, Bm11, Cmaj9, D9sus4 |
| Bridge | `PG_BR1` | E♭maj9, F9, Bm11, E7(♭9), 2 bars each |
| End | `PG_HOME` | Gmaj9(13) |

* The fretless slides and grows vibrato on held notes. The cello lead bows with a slow attack (§6.2), so its phrases come in late and swell.
* Not on the City to Noir page. On City Pop II it plays as written in whichever version you pick.

### 13.5 Afterglow, Last Stop: A minor, 76 bpm, a ballad; Kit, upright, muted Rhodes, trumpet

| Section | Progression | Chords in A minor |
|---|---|---|
| Intro and chorus | `PG_MINC2` | Cmaj9 (♭III), Fmaj9(♯11) (♭VI), Bø7 (ii half-diminished), E7(♭9) |
| Verse (and pre-chorus) | `PG_MINB`, a minor ballad | Am9, Fmaj9, Dm9, E7(♭9) |
| Bridge | `PG_BR2` | Dm9, G13, Cmaj9, E7(♯5♯9), 2 bars each |
| End | `PG_HOMEM` | Am11, 4 bars |

* The ballad form: 2 moments, drifts of 12 and 8 bars.
* The Kit plays the sparser downtempo groove even in its moments (`chx` 16).
* The bass is a fretless by the song's flag, but the lineup puts the upright on channel 1, and the upright doesn't slide.
* The trumpet (CHAR 70: a stronger Harmon band near 1.2 kHz) is the album's most noir lead. With the muted e-piano and the minor ballad changes, this song is the city album leaning into night.
* Not on the City to Noir page.

---

## 14. If your emulation sounds wrong

These are the design choices that most shape the sound. Each is a likely thing to check, not a diagnosis of your project.

1. **The lead is too busy.** In noir, most phrases are one or two notes, with breaths of 2 to 16 half-beats inside them and 1 to 4 bars between them. Rests are part of the line.
2. **Vibrato on every note.** Here it only comes on notes of three beats or more, starts halfway through (never before 0.9 s) and grows over 1.5 s from 4.2 to 5.3 Hz, ±3 to 5 cents.
3. **Leads too bright.** Cap the horn's filter around 1.2 to 1.3 kHz and darken high notes (kt_dark). An attack of half a second and a small flat scoop make a breathy horn.
4. **Chords re-struck in root position.** Leave the root to the bass. Voice 3rd–7th–5th plus a colour, and move each note to the nearest pitch. That's also how the line cliché's falling inner voice appears.
5. **The melody clashes with the chord.** Use the `mel_mask` rule: scale plus chord and colour tones, minus any scale note a semitone from them.
6. **Random instead of varied.** Keep a motif and return to it changed (cut, late, a new landing note, a neighbour note). One change per return.
7. **No arc.** Four minutes needs a shape: phrasing C's two climaxes (0.85 at 75 s, 0.95 at 150 s) and quiet ends. Make the drums follow it.
8. **Drums on a grid at one velocity.** Accent the 1 and the backbeat on 4, set 2 and 3 back, and put quarters over eighths over sixteenths. Drag the backbeat 3 to 9 ms with a slow drift. Add a little velocity scatter.
9. **Brushes that tick.** A brush sweep is filtered noise circling every 1.6 to 2.1 beats with a slow pan, pressure swelling twice a circle. Taps are secondary.
10. **The wrong room.** Noir: a hall of 5 to 6 s with Shorter (14 s Long), and an echo of 1.7 to 3 s at about 0.35 feedback. City: a chamber of about 6 s and a dotted-eighth echo.
11. **Everything always on.** City Pop II's drifts take the drums and comping away, go 7 % slower and wetter, then bring the brushes back from silence over the last quarter.
12. **Instruments fighting.** The shaped envelopes' "make room" rule: when something enters, the others dip 1.5 to 3 dB for about 1.5 s. The bass and drums never dip.

To compare your project against the originals note for note, the City to Noir and City Pop II pages export a 4-track MIDI file of any play (Kit as General MIDI drums, bass, comping, lead), and each play's seed can be replayed.
