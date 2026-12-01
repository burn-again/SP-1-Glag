# Glag

An easy-mode generative ambient firmware for the Teenage Engineering SP-1, inspired by Charles
Vestal's [AMB-1](https://github.com/charlesvestal/fm1-amb) for the M-VAVE FM-1 and Brian Eno's
*Music for Airports*. It plays itself from the moment it is switched on: four channels, each holding
one of sixteen voices, drawing on one scale and one slowly drifting chord, through a long tape echo
and one of four reverbs. You don't perform it, you tend it.

It runs on [Wakes](https://github.com/Worldwave/Wakes)' SP-1 base (power, watchdog, standby,
battery, controls, LEDs, audio bring-up), used unchanged except where marked `CONFIG_SP1_GLAG`.

**Status: 0.5.0, not yet run on an SP-1.** It builds, passes Wakes' image safety checks, its
controls pass 87 tests on a computer, and the browser emulator runs the same engine and controls.
The first hardware session decides the rest; see [Testing on the device](#testing-on-the-device).

## The voices

| Voice | What it does | Character (channel page F1) |
|---|---|---|
| Pad | 2 or 3 voices breathing in and out on unequal cycles, each taking its note of the chord | warm (1:1) to hollow (2:1), detune |
| Bells | four loops of 13, 17, 23 and 29 beats, up to five notes each (as AMB-1's), soft FM bells, each up to 60 ms late like a human hand; a soft strike when dark, low bells ringing longer | lower half: harmonic, bell or glass ratios, on the beat; upper half: the same in sixteenths, busier |
| Bass | sine, sub-octave and a little of the octave above on the chord's root, gliding (after AMB-1's bass, which carries on small speakers) | glide time and how often it takes the fifth |
| Piano | sparse 2-op FM electric piano | tine: 1:1, 2:1, 3:1 |
| Marimba | short inharmonic FM | ratio 2.5 to 5 |
| Drone | two FM pairs on the root and an interval, the index swelling over tens of seconds | interval: fifth, fourth, octave, ninth |
| Kalimba | Karplus-Strong plucks | brightness |
| Flute | one feedback-FM operator, slow attack, vibrato | vibrato |
| Arp | glassy FM walking the chord, or looping a sequence | pattern: up, up-down, random, pedal, loops of 16, 7, 5 steps |
| Swell | brass chord swells: two detuned carriers, brightness rising with the swell, vibrato arriving late | detune and vibrato depth |
| EP | 1980s FM electric piano: a body modulator and a 14:1 tine that rings only on the attack; TONE is dull to bright, and harder notes are brighter | tine amount |
| Gong | low inharmonic gongs, struck on each new chord: a pitch dip on the strike, the index blooming for 0.6 s and fading over seconds | metal: ratio 1.4, 1.73, 2.76, 3.14 |
| Pizz | pizzicato arp: very short FM plucks up and down the chord, accents on the beat | octaves: none, alternating, random jumps |
| Shimmer | buzzy feedback FM that swoops up into each note, fast vibrato and tremolo, echoed an octave up a dotted eighth later | buzz (modulator feedback) |
| Tails | FM modulation tails: each note a random ratio, its index falling, blooming or rising over seconds; some an octave up | tail: falls, blooms, rises |
| Pulse | a light pulse: soft kick, shaker (its noise made at the full 48 kHz from its own generator, its body at 3-12 kHz) and wood click on euclidean rings of 16, 12 and 7 sixteenths; or a 4/4 grid with a snare on 2 and 4. Activity is the hits (on the grid: kick on 1 and 3, boom-bap, then four on the floor; hats in eighths, sixteenths, then with open hats), tone the brightness, length the decays, register the kick's pitch | lower half: the rings, swung up to half a step; upper half: the 4/4 grid, swung likewise |
| Strings | a string machine played as Air plays one: whole chords held, each new chord voice-led (shared notes held on, the rest moving as little as they can), Activity re-bowing on the bar, half bar or beat, and never the same voicing twice running or any of its last four (a re-bow moves to another voicing, sometimes with a ninth or sixth; even held, it moves on every two bars); a Juno-style pulse whose width sways, through a 24 dB low-pass (keyboard by half) with a filter envelope (open for 100 ms, then closing to a third over ~1.5 s), a ~150 Hz high-pass and a modelled Juno chorus | chorus I toward II, and the pulse's sway |
| Glow | warm: the note, its octave and a little third; from C3 up nothing above 800 Hz (each overtone fades out between 600 and 800 Hz) and notes above G5 fold down an octave; quieter as it climbs. Its macro, in the upper half of its glide, blends in up to 30 % breath; at full, it spends a bar each at 0, -1, -2, -1 octaves | the octave and third |
| Seq | a polysynth arp: saw and square through a gently opening low-pass, across three octaves of the chord | pattern: octave bounce (two octaves), broken thirds, gallop, walk |
| Super | a supersaw: five saws spread on each chord note, through two poles; sits 4 dB under the pad | spread |
| Ribbon | a muted brass: phrases of two to four notes on the beat, by step, ending on a chord tone; two saws through a 24 dB low-pass whose cutoff follows the loudness; each note starts a touch sharp, and a held note falls away (to a fifth over 1-3.5 s, Length), darkening as it does | the mute lifted |
| Funk | a funk bassist: a bar of sixteenths written afresh on each chord, always on the one, ghost notes, octave pops, slides up into the root; saw and square through a resonant low-pass with an envelope filter (its macro pushes the line off the beat) | fingers toward slap (the envelope filter's quack) |
| Harp | Karplus-Strong strings (eight per channel, tuned by an all-pass): single plucks, rolled chords, glissandi, each strum slow, middling or fast, rolls easing out, glissandi slower at their ends; its macro moves the pluck from a noise burst toward a finger's pull | plucks, rolled chords, glissandi |
| Harpsichord | quill-plucked strings running Nyman's figures through each chord (Alberti, up and down, rising threes, a ground), a bass note on each bar, dampers falling after the note's length | stops: lute (buff), 8', 8' and 4' |
| Kit | seven drum sounds after the 1997 recipes (Chiastic Slide era): a canvas kick (five membrane modes, a slack glide, a fingertip), an R-8 snare with Feel (every hit a little off) and ghosts, an 808 metal hat through a frequency shifter (sliding as it rings; long when LENGTH is up, open on the off-beat), a DX100 2-op clank, tissue paper over a mic, a Nord sync/FM hit, an EPS crunch roll into each phrase; lanes of 16, 16, 12, 7, 10 and 13 steps drifting against each other. REGISTER the pitch, TONE the brightness, LENGTH the decays, ACTIVITY the hits. Short by default; the long decays are accents (the four-bar downbeat, the phrase's last snare, one tissue stroke in seven, a hard MIDI hit), and the longer a hat rings the darker and quieter. The clank plays the chord's root (C2 octave); the Nord a note of the key an octave below that, mostly the root or fifth. Each hat hit differs (phases scattered, the band placed anew and swept down from above); a long hat starts bright and darkens while its shift slides onto a note of the key. Tissue strokes fade as their band falls; over MIDI a stroke lasts while the key is held. The roll is tuned to the scale and comes four ways (a fall, a build into the beat, one split by a pause, a harp glissando). Accented snares are sometimes squashed (pitched down, driven); euclidean mode adds ghosts and triplet bars. Grooves (•• + FFWD on its channel, the interval on other voices): euclidean, two-step, drill, jungle, downtempo, house, thrash, reggaeton, cumbia, jazz, IDM (ratchets and skipped slots), each in 32 half-step slots with swing. At full macro, now and then, it rotates at a phrase's start: the kick's hits on the snare, the snare's on the hat, the hat's on the kick, a turn each bar, half bar or third, three turns back home. The Nord sits in the C1 octave with a slow (160 ms) sweep; one roll in four is at half speed. After the seven sounds, its colour (a tuning's choice): by default three two-pole resonators on the chord's tones (C5 octave, set when the chord changes); the Soggy tuning's is a soggy low-pass that opens on each hit and shuts in 30 ms with the pitch sagging as the hit dies, then a Chebyshev shaper (second and third harmonics); combs and through-zero FM are there too. A rule of threes: every third kick pressed (pitch rising into it, damped, muffled, the filter shutting in 10 ms), every third snare left to ring (the filter closing over 120 ms), every third hat leaned on, and in the euclidean pattern the fourth bar's kick on every third step. It runs at 16 kHz (KIT_KSUB: 12, 16 or 24), raised to 24 kHz with a gentle low-pass; its numbers (160 of them: levels, each sound's pitch, decay and character, an envelope on each, the feel rules, the colour) sit in one table, and a piece carries one of fifteen tunings (patch space[GL_SP_KIT]: Glag, the default, made from what the others share; Cumbia Bell, Brush Boom, Brush Comb, Brush Comb Wet, Drill Shimmer, tuned by ear on the tuning page, tune/; and Soggy, the old default; then the Lich suite's six: Chip Vespers, String Drum Mass, Rungler Rain, Bead Machine, 1-bit Funeral, Rule of Three; and Lich Canvas and Brush Ring), •• + RWD on its channel stepping through them. The Lich models (after TINY) can stand in for six of its sounds, each a switch (LICH_*): an NES 4-bit triangle kick falling in pitch, a Karplus-Strong drum for the snare (a noise burst round a delay line, its sign flipped at random), the NES noise register for the hats (15-bit or the metallic 7-bit loop), two 1-bit pulses XORed for the clank, a PhISEM shaker for the tissue, a rungler for the Nord; all cheaper than what they replace. It evolves: the phrase has a form (three bars restrained and one weird; or three beats and one; six sixteenths and two; or a build over four bars, then quiet), picked by the macro each phrase, and the macro (and EV_AMT) sets how weird its windows get: hits swap now and then to the Lich models, the hats shift further, ring longer and open, the roll crushes, the clank's FM and the resonance rise, ghosts and ratchets come in, a crushed roll closes a 3 + 1 window; the kick stays itself. Velocity has a groove (the beat, push, lilt) and scatter, deeper in the weird windows; the resonators ring at 0.7 of what they did. Its macro is one movement: the channel's activity, tone, length, register and character glide together toward the tuning's far end (for Glag and Drill Shimmer: busy, dark, long, an octave up, full character; otherwise busier, darker, longer, fuller), and the kick's, hats', clank's and Nord's decays, the ghosts, the tom fills, the hats' darkness and swell move with them; three slow LFOs move the soggy filter's rest, reach and ring. The kick plays the chord's root, the snare's body its third or fifth, and toms (the roll's snare, tuned) fill down the chord into a phrase now and then. The macro, as it deepens, turns the euclidean rings each phrase, rotates the kit (from 0.4 up), swings the LFOs wider and spreads velocity into level, brightness and length. Its pieces keep it dry (no reverb; the echo only for throws). A director keeps it alive over a piece. Each section (8 bars) reads an intensity off the piece's arc (ARC_AMT; the arc's order turned each piece, so no two pieces walk it alike). Each phrase (4 bars) builds a spice from nothing at its downbeat to a peak at the fourth bar's start, held through that bar: its own shape (straight, late, a step a bar, held off then a sweep) and its own peak (from the section and the macro), and now and then a plain phrase. Riding on the spice: a glide on a map between four kits away from the piece's home near the trad corner (Glag; Drill Shimmer; Lich Canvas; Brush Ring, the brush kit through a ring mod on the chord's root and fifth: the tone numbers blended, the switches from the nearest corner, the level matched; only on the Glag tuning, the tuned kits stay themselves; MAP_FIX holds it at MAP_X, MAP_Y), the weird windows, hits thrown into the echo, the band pumping on the kick or swelling against it (anti-pumping), the euclidean rings gaining or losing hits, and most of the macro's morph (SPICE_MAC). A dropout (a few lanes muted), the rings' turns and the rotations fall late in the phrase. Colour 8 is the ring mod (RING_MIX, RING_SEMI): the drums multiplied by a sine on the chord's root, then its fifth (every 2 s), mixed under the dry hit. Restraint (WET_AMT, WET_OCT, WET_LP; the Glag tuning at 0.6, an octave down, 4 kHz; the tuned kits at 1, as they were, open) sets how loud the chord resonators, the metal and the ring mod ring, an octave or two down, and a low-pass on the ringing alone. The colour moves: now and then a bar takes it an octave further down or back up (OCT_MOVE), and a hit (not the kick or a closed hat) moves it up the chord's 3rd, 5th, 7th or 9th until the next one (IV_HITS; each phrase picks the 3rd and 5th, IV_P35, all four, IV_PALL, or none); throws lean a little toward those hits and the tuned toms, and bar 2's last beat can throw one hit into the reverb (VTHROW, off). A shifting chorus (two taps around 9 and 14 ms, swaying in opposite phase; CHO_MIX 0.5, CHO_RATE, CHO_DEPTH) sits at the very start of the kit's chain, before the colour; its taps' difference spreads the kit left and right (CHO_WIDE 0.8, widening to 1.0 as a phrase builds, CHO_SWELL 0.25, the kit dipping a little as it spreads, CHO_DUCK; the Kit is a stereo voice now, its colour on the middle). A phrase now and then closes in a fill, picked from FILL_SET (by default: snare and toms, a roll into a tom, half-time up, low triplets, toms up the chord, toms down it, triplets of the snare, clank or tissue, the Nord twice on one note (its place then an octave down, the next time the other way round, ringing NORD_FILLX longer), and two that take the whole fourth bar, holding the groove's hats for slow ones: quarter-note triplets or slowing down; in the house groove the triplets sit out; a phrase with a fill skips its dropout); FILL_TYPE fixes one of the eighteen, FILL_RATE sets how often. The tuned kits have all of these off. The kick fits its ring to the time since the last kick (K_FIT, 0.7 on the Glag tuning, off on the tuned kits): four on the floor rings short, a lone kick booms. The groove and the kick hold, so the piece keeps its thread. Under the load governor its colour lanes sit out and the core plays on | the split: the core (kick, snare, hat, clank), then tissue (from 0.33), the Nord (0.4), open hats (0.55), rolls (0.6); each sound's own controls move with it (Feel and crunch, the shift's sweep (clean to a 180 Hz shift), the clank's ratio, the crackle, the sync sweep and FM, the roll's bits and rate) |

Every channel page reads the same four faders: **character, tone, length, register**. The extended
page: **echo send, reverb send, pan, activity**. A fader means the same thing on every voice, except
character, which is each voice's own.

**The channel macro.** On a channel or extended page the rocker drives that channel's macro (on Seq, Glow and Funk it also syncopates their rhythm; on Glow it brings breath in, on Harp it moves the pluck toward a finger, on Bells it mutes the high bells at times): a slow
random glide that pushes the voice's own controls around (tone, character, length, activity) and
adds tremolo and octave leaps, each weighted to suit the voice (EP gets suitcase tremolo, Pizz and Arp
leap octaves, Bells change their metal, Shimmer's buzz wanders). Four steps; at full it is twice as
wide as at half, with two-octave leaps. A piece loads with its own macros (most: off) and hides a
macro scene: on Home, •• + FFWD held 3 s brings it in on all four channels, and saving the piece
(•• + RWD held 3 s) makes the macros as they are its new scene, until power-off. The eight after AMB-1 each
have one, from a little life in Garden to everything at full in Tides. Randomizing leaves the macros.
The Pulse's macro stays within its rings or its 4/4 beat, and its swing only gets wild at full.

Boots on piece 1, *Garden*. Sixteen pieces. The first eight follow the stock pieces of
[AMB-1](https://github.com/charlesvestal/fm1-amb) (Charles Vestal, MPL-2.0), in Glag's voices: its
pad, bells, bass and pulse as channels 1 to 4, its settings mapped onto Glag's controls (the numbers
only; no AMB-1 code), each with a reverb chosen for it: Garden, Departures, Voices, Afternoon, Night
Bus, Shoreline, Glass and Tides. A layer AMB-1 leaves out sits at level zero, ready to bring in. Then
eight of Glag's own: Gate Seven, Long Wait, Night Flight, Lounge, Rain City (Swell, EP, Gong,
Shimmer), Deep Water (Shimmer, Tails, Gong, Pad), Lobby 84 (EP, Pizz, Bass, Swell) and Long Haul
(Pizz, Tails, Swell, Gong).

## Controls

| Where | Control | Does |
|---|---|---|
| Home (at boot) | F1 F2 F3 F4 | tempo (20-120 BPM), delay, reverb, DJ filter (left low-pass, centre off, right high-pass) |
| | T1-T4 | open that channel's page |
| | •• + T1-T4 | the next voice on that channel (all twenty-five, any channel, duplicates allowed; 17-20 show as a double flash, 21-24 a triple, 25 (the Kit) four flashes) |
| Playworld (PLAY held 2 s; again, or •• twice, to leave) | T1 | song mode: on (page 1), pages 2-4, off (an outro: two bars down to the held voice, then the piece back over four bars). Page 1: each channel's stagger; 2: each channel's loop (x1/4 to x4 of the song); 3: arrangement (breakdown and build, waves, slow build), length (a cycle of 4x 4 to 32 bars), fills and builds, how full; 4: randomness (settings, the macros' pace, key travel, straying). Changes land on the next bar and glide |
| | T2 | arp mode: on, off (taken on the next bar). Every channel but the drums played by one arp in its own voice, at its shortest decay and sustain (pads, strings, swell, super and drone struck short). F1 octaves (1-4), F2 pattern (up, down, up-down, random), F3 division (16ths, 8ths, dotted 8ths, quarters), F4 spread (0: every channel on the same note at once; up: each further along; past two thirds the odd channels at half speed) |
| | T3 | the pump: on (page 1), page 2, off. Page 1: depth, release, bend, drums (down to none: the pump goes on without them; with no Pulse it pumps on the beat). Page 2: master compressor, rhythm (the kick, beats, eighths, half bars), how much the space ducks, how much bass and held voices are spared |
| | T4 | texture: rain, tape hiss, surf, off; F1 level, F2-F4 its own (rain: wander, drops, brightness; tape: breath depth, pace, brightness; surf: pace, wash, brightness). (The vinyl is gone: it took ~20 % of the CPU on hardware.) |
| | lights | bright: on; a dim pulse: the page the faders are on (they follow the last T pressed, with pickup); each press shown for a second. What is on stays on when you leave |
| Album (PLAY held 10 s, then let go; the play row fills to 2 s, then again, blinking, then flashes) | | the album: the AMB-1 pieces in order, two minutes each, fading one into the next, round and round: the instruments fade, the echo and the reverb ring on across the change, and four seconds into the next piece its own room takes over; each starts afresh (its own key, its home chord, the seed the clips were rendered with, so its notes are its clip's; the first seconds carry the last piece's tail) and held in its key (key travel and song mode's key travel are off while the album plays) (song mode only if already on); the track row shows the piece's number. FFWD: the next; RWD: the one before; any other press ends it, on the piece playing |
| Shuffle (PLAY held 20 s, then let go; after 10 s the row fills again, blinking fast, then a light runs round) | | every piece in a random order, no repeats until all have played, two minutes each, the room carried across each change as in the album, each started afresh with its own dice and random settings: song mode with its own arrangement, and by chance distortion (mostly gentle), the pump (a quarter of the time without drums), a texture, another reverb, reverse, ping-pong, an echo time, the auto filter, macros. Controls as the album's; ending it keeps the settings |
| Channel page | F1 F2 F3 F4 | character, tone, length, register (5 octave steps) |
| | FFWD tap | one step more of this channel's macro (4 steps) |
| | RWD held | the macro's glide slows: twice as long every 1.5 s, from 8 s to 64 s |
| | RWD double tap | the macro off, its glide back to 8 s |
| | •• + FFWD | its interval: none, a third, fifth, seventh or ninth above, in the scale (Register keeps the octave); on the Kit, its groove: euclidean, two-step, drill, jungle, downtempo, house, thrash, reggaeton, cumbia, jazz, IDM |
| | •• + RWD | its time division: 1, 1/2, 1/3, 1/4 of the steps; on the Kit, its tuning (Glag, Cumbia Bell, Brush Boom, Brush Comb, Brush Comb Wet, Drill Shimmer, Soggy, then the Lich suite's six, then Lich Canvas and Brush Ring) |
| | •• + its own T | extended page (its LED blinks); again to come back |
| | another T | that channel's page |
| Extended page | F1 F2 F3 F4 | echo send, reverb send, pan (centre detent), activity |
| | FFWD / RWD | the macro, as on the channel page |
| Harmony page | •• + PLAY once | F1 root, F2 mode (8), F3 drift (10 s to 4 min per chord), F4 motion |
| | •• + T1-T4 | the reverb: Hall, Chamber, Shimmer, Bloom (saved with the piece) |
| | •• + T3 again (on Shimmer) | Shimmer's interval: an octave, a fifth, a minor seventh |
| | •• + T1, T2 or T4 again | reverse swells on that reverb, on / off (saved with the piece) |
| | FFWD / RWD | the echo time longer / shorter: the string, 1/8, 1/8., 1/4, 1/4., 1/2, 1/2., 1 bar, 2 bars (the tape glides there). The string: the loop one cycle of the chord's root, fed back hard, ringing like a plucked string |
| | •• + FFWD | key travel: off, up a fifth, lifts, relative, drops (a move every 3 minutes) |
| | •• + RWD | the macros' shape: glide, steps on each bar, a long rise |
| Anywhere | •• held + F1-F4 | the four channel levels |
| | •• twice | Home |
| | PLAY | grow / rest (resting stops new notes; the tails ring on) |
| | •• + PLAY twice | next piece (16, then back to 1) |
| Home | FFWD tap | freeze, latched; tap again to let go. Freeze holds the space, not the notes: no new notes, the ones sounding ring out, the reverb rings forever and the echo's tape loop goes round as it is (no new input, no loss) |
| | FFWD held | freeze until you let go |
| | RWD held | the record slows to 10 BPM over 10 s, pitch with it; let go and it springs back |
| | RWD tap, resting or frozen | the crank: on to the next step where something plays (a bar ahead at most; the drums left out), played now: a music box turned by hand (the chords move on as the bars pass). Frozen, the echo and reverb open to that note for half a second, take it in, and hold again: the frozen wash grows a note a tap |
| Home | •• + FFWD | randomize the piece (voices kept, filter left open) |
| | •• + FFWD held 3 s | the piece's macro scene: every channel takes its macro step from it |
| | •• + RWD | undo the last randomize or piece change (again = redo) |
| | •• + RWD held 3 s | save the piece to its slot; the macros as they are become its scene |
| Anywhere | VOL+ / VOL- | output level (Wakes' 3 dB steps) |
| | •• + VOL- tap | distortion amount: off, 1, 2, 3, 4, off |
| | •• + VOL+ tap | distortion type: Chebyshev, Overdrive, Fuzz, XOR |
| | •• + VOL- held 3 s | distortion off, and the stack back to default (Chebyshev, off, before the effects) |
| | •• + VOL+ held 3 s | distortion before the delay and reverb (default), after them, on the reverb only, or on the drums only (the Pulse, and so its echo and reverb), in turn |
| | •• held 3 s | power off (Wakes', unchanged; so is the 30 s backstop) |

**Faders pick up.** After a page change a fader does nothing until it reaches the value it would
change; the play row blinks that value while you look for it.

**LEDs.** The track LEDs say where you are: all four breathing on Home, one lit on a channel page,
one blinking on its extended page, a slow chase on Harmony. The play row shows each channel's
notes, a fader's value for a second while you move it, the voice or piece number when it changes
(the LED gives 1-4; steady = 1-4, slow blink = 5-8, fast blink = 9-12, breathing = 13-15), a still glow while frozen, three flashes on a
save, and the battery when •• goes down (Wakes').

**Saves** are kept until power-off for now. Keeping them on the eMMC across power cycles is the
next step (it will reuse Wakes' storage thread rather than write the nRF's flash, whose last page
the bootloader may own).

## The space

**Tape echo** (DELAY on Home): a loop of up to 4 s, as in Discreet Music. Its length is the piece's
echo time (a dotted quarter, a half, a dotted half, a bar, or two bars; a bar in most pieces),
halved until it fits. Two heads, the loop on the left and three quarters of it on the right; each
repeat comes back darker and thinner, with a little wow. Its output also feeds the reverb.

The reverb takes its input at full scale in its 16-bit memory (a guard turns it down only if the memory runs hot), and the tape stores at three times its level: their grain sits near -81 dBFS.

Both run below 48 kHz, so each sits between steep filters: elliptic low-passes either side of the tape (flat to 2.4 kHz, -55 dB from 5), and into the reverbs an elliptic low-pass (flat to 4.5 kHz, -60 dB from 6) and a half-band filter back up. Without them a note's upper harmonics fold back as faint off-pitch tones, a hiss on every hit above about C4 (until 0.6.2 they were simple averages). Shimmer's shifter is fed through its own low-pass at 2.7 kHz, so an octave up nothing passes 6 kHz and folds. The reverbs keep the tone they were voiced with: one pole and a zero at 12 kHz rebuild the old roll-off.

**Four reverbs** (REVERB on Home sets how long they ring; •• + T1-T4 on Harmony picks one):

| | Reverb | Character |
|---|---|---|
| T1 | Hall | an eight-line FDN: 40 ms predelay, the brightest, barely any wobble, lows outlasting highs |
| T2 | Chamber | a four-line FDN: 8 ms predelay, mid-dark, a little wobble, the closest |
| T3 | Shimmer | a pitch shifter in the loop: the tail climbs by an octave (open, after Eventide and Strymon), a fifth or a minor seventh; •• + T3 again steps it |
| T4 | Bloom | six long allpasses in front: notes swell in late, the darkest, the most movement |

Plucked and struck voices go into the reverb bright; held voices (Pad, Bass, Drone, Flute, Swell,
Gong, Shimmer, Tails, Pulse) go in through a 12 dB/octave low-pass at 1.5 kHz, and 3 dB less per
octave above C4, so drones never turn shrill (AMB-1 darkens its pad the same way). Freeze holds any
of them as long as you like: a slow servo keeps the tail's level, and Shimmer keeps climbing.

## Distortion

Four cheap waveshapers, outside the pieces (randomize and piece changes leave them alone):

| Type | What it does |
|---|---|
| Chebyshev | a harmonic exciter: the signal is normalised by its own level, Chebyshev T2 adds the octave and T3 the twelfth, and the level is put back, so it colours without crushing |
| Overdrive | soft saturation, warmer and denser with each amount |
| Fuzz | a biased hard clip: uneven halves, a buzz |
| XOR | the signal crushed to fewer bits (11 down to 5) and XORed with its own last sample: digital grit |

Each amount is driven harder and brought back down, so a step changes the colour more than the
loudness (within about 1 dB of clean at amount 1, +0.75 dB per step). **Before the effects**, the
middle of the stereo image and the echo and reverb sends are distorted, so the delay and reverb
carry it; **after**, the whole mix is, ahead of the DJ filter (which can tame a fuzz). Every click
shows both positions: the type on the track row (the number picture) and the amount as a bar on
the play row, filling from the •• end before the effects and from the PLAY end after (off: one dim
LED at that end). While •• + VOL is held, the play row fills toward the 3 s mark.

Distortion costs about 6-10 % of the CPU in the model, so while it is on the voice budget gives up
two voices.

## The manual

`manual/glag-manual.html` is the visual manual: an interactive control map (choose a page and the
faders, buttons and lights change), how the pages connect, every gesture, distortion, the light
language, the voices, the pieces and power. Open it in any browser.

## The emulator

**MIDI in (emulator first).** In Chrome or Edge, *Connect MIDI* listens to every MIDI input: channels 1-4 play Glag's channels 1-4, each in its own voice (the same note player arp mode uses, `gl_midi_note`); while a channel has notes held, and for 4 s after its last, its own sequencer rests. Pads, strings, swell, super and drone hold while the key is held (an attack, a sustain, a release when it lets go); plucks ring their own length. On the Pulse's channel notes are drums by name in any octave (C kick, D snare, F# hat, A# open hat, C# click). CCs (`glui_midi_cc`): 1 the macro, 7 level, 10 pan, 16 register, 71 character, 72 length, 73 activity, 74 tone, 91 reverb send, 93 echo send; the faders pick the new values up as after a page change. Program change picks the piece; MIDI clock sets the tempo. On-screen keys (two octaves, a channel picker) play the same way without a keyboard. On the device the same calls will be fed by the BSP's USB-MIDI class over the USB-C port (the SP-1 is a USB device: it is played from a computer, phone or a USB MIDI host box, not a keyboard plugged straight in).

The emulator carries every audition piece (all 62, plus the four labs) so shuffle and the pieces can be tried; `PIECES=stock sh web/build.sh` builds the firmware's sixteen only.

`web/` builds the engine and the controls to WebAssembly and runs them in a page with the SP-1's
controls and the screen it doesn't have: what each fader does now and where to pick it up, each
channel's voice, and an estimated worst-case CPU load for the chosen voices.

```bash
sh firmware/web/build.sh
```

Open `firmware/web/build/glag-emulator.html`. Keyboard: 1-4 = T1-T4, Shift = ••, Space = PLAY,
`[` = RWD, `]` = FFWD, `-` `=` = VOL.

## On a computer

```bash
sh firmware/host/run_tests.sh
```

Runs the 87 control tests and renders all sixteen pieces to WAVs in `firmware/host/build/`.
`firmware/host/cpu/` runs the engine, cross-compiled for the Cortex-M4F, under an emulator and
counts cycles (see [CPU](#cpu)).

## Building the firmware

Zephyr v4.3.1 and Zephyr SDK 0.17.4, pinned (Wakes' combination). The workspace path must not
contain spaces.

```bash
mkdir sp1-ws && cd sp1-ws && git clone https://github.com/burn-again/SP-1-Glag
```

```bash
west init -l --mf firmware/west.yml SP-1-Glag && west update
```

```bash
cd zephyr && git apply ../SP-1-Glag/firmware/zephyr-patches/*.patch && cd ..
```

```bash
pip install -r zephyr/scripts/requirements.txt
```

```bash
west build -p always -b stem_player SP-1-Glag/firmware/app -- -DBOARD_ROOT=$PWD/SP-1-Glag/firmware
```

```bash
python3 SP-1-Glag/firmware/tools/ci/check_image.py build
```

Output: `build/zephyr/glag-sp1.bin` (about 130 KB of the 892 KB slot; 189 KB of RAM). Both Zephyr
patches are required and are lost on every `west update`. `check_image.py` refuses an image that
could write below 0x20000 or into the reserved page, or that drops the watchdog.

## Flashing

At your own risk: the SP-1 has no manufacturer support.

1. Open <https://solderless.engineering> in Chrome or Edge.
2. Hold **T1 + T4** and keep them held while you plug in USB-C.
3. Select `glag-sp1.bin` in the firmware utility and flash it.

T1 + T4 lives in Teenage Engineering's bootloader, below 0x20000, which Glag never writes, so it
always works: a bad build can be replaced by flashing another (Wakes, or Glag again).

## Testing on the device

Open the USB console (any serial terminal) while it runs. Every 5 s Wakes' `AUD` line reports the
audio thread's load: `cyc avg=` and `max=` are percent of the 2 ms block. Glag logs `GLAG page`,
`GLAG piece` and `GLAG channel` lines as you use it. For the first session:

1. Boot, listen, and read `AUD ... cyc avg / max` with the default voices.
2. Set all four channels to the same voice (•• + T on Home), turn activity and length up, and read
   `max` again for each voice. `fail=0` and `max` under ~90 % is the target.
3. Try every gesture in the table above, and the power-off hold while the music plays.

If a combination runs over, `FM_CAP` in `glag/glag_engine.c` (18 half-voices, i.e. 9 voices) is the knob.

### The hardware test build

`release/test/glag-sp1-cputest-*.bin` (or build with `-DEXTRA_CONF_FILE=cputest.conf`) plays a
script of 15 scenarios by itself, through the controls as a hand would (`glag/glag_test.h`), about
16 minutes a round, round after round:

| # | Scenario | What it does |
|---|---|---|
| 1 | idle | Garden as it is, 20 s: the reference |
| 2 | voices | every voice on all four channels at once, busiest and longest, 6 s each |
| 3 | space | each reverb (and Shimmer's three intervals) all the way up from every channel, then with its reverse swells |
| 4 | echo | the echo and reverb all the way up, at each echo time (the string's too), ping-pong every other |
| 5 | hold | freeze, three cranks and the slow record, by FFWD and RWD |
| 6 | dist | every distortion at every amount in every place, 2 s each, on Shifted Metal |
| 7 | textures | rain, tape hiss and surf at full, their controls swept |
| 8 | playworld | song mode at its most random, the arp through its patterns, the pump and compressor at full, tape hiss |
| 9 | macros | every channel's macro at its deepest, quick then slow |
| 10 | faders | the four faders swept on every page (Home, each channel, extended, Harmony, every Playworld page) |
| 11 | midi | ~750 controllers a second, then a program every 1.5 s, then the tempo every 200 ms |
| 12 | spikes | the piece, reverb, voice, distortion and echo time changed in quick succession |
| 13 | album | 20 s tracks, one skipped by FFWD |
| 14 | shuffle | 16 s tracks, some skipped: a fuzz test, every deal logged with the seeds that replay it |
| 15 | light | the light Strings and Super against the full, 10 s each: each four at a time (busy, long), full then light; Shifted Metal, Warehouse and String Drum Mass full, light by the budget, and all light (`lite` on each line: the channels playing light). The governor's ducks are cleared at each step; the build's own mode back at the end |

Every line starts `GLAG T3`: `>` a scenario starts, `-` one of its steps (a voice, a reverb, a page)
with its load and counts, and four `=` lines at its end:

- the load: average and worst block, how many blocks ran past 90, 100, 150 and 200 % of their time,
  and the governor (`lean`, `cap`, `duck`: its leanest step, lowest voice cap, and the channels it faded out and the most out at once);
- what came out, before VOL: peak, level, DC, samples at the rail, clicks (a lone step much bigger than
  the steps either side of it: a bright tone takes big steps too, but each like the last), the longest
  silence, NaN, and the sample rate against the clock;
- the engine: steps played against the steps the tempo asked for, notes, the most in one step, steals,
  how far the reverb's input guard stepped in, and what the checks themselves cost;
- the device: stream failures and restarts, every thread's free stack, the TX blocks left free.

The load leaves the checks' own cost out (about 2 % of a block, shown on its own), so the governor
sees what the release would. After every `AUD` line a `GLAG` line still gives the last 5 s by part,
and a `GLAG win` line what came out of those 5 s, script running or not: blocks past 90, 100 and
150 %, the governor's lowest voice cap and leanest step, notes, notes taken away (steals), clicks,
the longest silence, NaN and the peak, so a hiccup heard can be matched to its 5 s.
The script presses only FFWD and RWD, never ••, VOL or PLAY, so never a power gesture or a save. Any
real button (VOL aside) or a fader moved by a hand stops it at once (`GLAG T3 paused: buttons 0x...
faders 0x...` says which), and it carries on 30 s after the last touch with the next scenario. The
faders are read raw, so a fader counts only when its ~30 ms average sits more than 8 % from where it
rested for three ticks running: noise never does, a hand always does. The output is capped 6 dB under what VOL gives. It writes nothing anywhere.

`host/build/hwtest` is its twin: the same script through the same controls and engine on a computer
(`hwtest [ROUNDS] [OUT.wav] [SEED]`, `ONLY=name` for one scenario), the same lines with the load left
at 0. What the twin shows too is the music; what only the device shows is the device. `run_tests.sh`
runs one round of it (no NaN, 48 kHz throughout).

### The noir and city test builds

Two more test builds play an album by themselves from power-on, with the hardware test's logging
and checks (`GLAG sc=...` by part, `AUD`, `CPU`) but no script. They carry the audition pieces and
write nothing anywhere.

- `-DEXTRA_CONF_FILE=noirtest.conf`: the seven noir songs (2:30 each, the C phrasing), a space piece
  of 1:15 between each two, round and round. Each track logged as `GLAG noir track ...`.
- `-DEXTRA_CONF_FILE=citytest.conf`: City Pop II on the device beside the noir songs. Twenty-one
  tracks, about 1 h 28 min a round: the seven noir songs (2:30 each), City Pop II's eight songs in D+
  and its six city-to-noir presets, mixed, each City Pop song played to its last chord. Each track
  logged as `GLAG city track <piece> <name> (noir song | City Pop II D+ | city pop to noir, preset N |
  noir to city pop, preset N)`.

In both the room carries across each change: the instruments fade, the echo and the reverb are held
as the next piece starts in the same room, and four seconds into its fade-in it takes its own. City
Pop rewrites its own patch as it plays, so the city build fades the instruments in the engine
(`gl_inst_fade`) and holds the last room's type there (`gl_room_lock`) instead of posting the patch
again. Neither carries the reverse reverb (no piece in either album uses it), which leaves its 32 KB
of RAM free. `host` can play the city album first: `citysim` (built from `glag_ui.c` and the engine
with `-DGL_DEMO_PIECES -DGL_NO_HAZE_RAM -DGL_NOIR_TEST -DGL_CITY_TEST`) prints each track's start,
its level every 10 s, silences, NaN and the largest jump.

## CPU

From `host/cpu`: the engine cross-compiled with the SP-1's compiler and run under an emulated
Cortex-M4F, cycles weighted per instruction. Calibrated against Plaits, which Wakes measured on
real SP-1s: hardware cost was 1.25 to 1.65 times this model (about 1.4 typically).

| Four channels of (with the Hall, the heaviest reverb) | Model, normal settings | Model, worst block, everything at maximum | Hardware estimate (x1.4) |
|---|---|---|---|
| Pad, Bells, Bass, Flute | 54 % | 64 % | 76-90 % |
| Pad x 4 | 59 % | 70 % | 83-98 % |
| Bells x 4 | 57 % | 74 % | 80-103 % |
| Bass x 4 | 56 % | 59 % | 78-82 % |
| Piano x 4 | 46 % | 66 % | 64-92 % |
| Marimba x 4 | 46 % | 66 % | 64-92 % |
| Drone x 4 | 63 % | 64 % | 89 % |
| Kalimba x 4 | 45 % | 64 % | 63-90 % |
| Flute x 4 | 48 % | 61 % | 67-85 % |
| Arp x 4 | 55 % | 73 % | 77-102 % |
| Swell x 4 | 60 % | 69 % | 84-96 % |
| EP x 4 | 46 % | 67 % | 64-94 % |
| Gong x 4 | 56 % | 62 % | 78-86 % |
| Pizz x 4 | 51 % | 70 % | 72-98 % |
| Tails x 4 | 47 % | 70 % | 66-97 % |
| Pulse x 4 | 57 % | 79 % | 80-111 % |
| Arp, Swell, EP, Gong | 54 % | 69 % | 76-96 % |
| Bells x 4 + distortion at 4 | 62 % | 77 % | 87-108 % |
| Ribbon x 4 | 65 % | 69 % | 91-97 % |
| Funk x 4 | 58 % | 64 % | 81-90 % |
| Harp x 4 | 73 % | 77 % | 102-108 % |
| Harpsichord x 4 | 71 % | 82 % | 99-115 % |
| Strings, Ribbon, Harp, Harpsichord | 66 % | 72 % | 92-101 % |
| Kit x 4 | 78 % | 139 % | 109-194 % |
| Pad, Bells, Bass, Kit | 67 % | 89 % | 94-125 % |
| Pad, Bells, Bass, Pulse (the same settings) | 65 % | 83 % | 91-116 % |

Numbers from 0.6.2 (the filters around the tape and reverbs, and the Pulse's noise at 48 kHz, cost about 3 points; the table had last been measured before 0.6.0). Worst blocks past about 70 % on the model lean on the governor below. The Pulse has no notes to give way, so it has its own rule: only the first Pulse in a piece makes its hats at 48 kHz; a second, third or fourth makes them at 24 kHz, at half the cost (with distortion before the effects, all of them do).

The Kit costs about what the Pulse does in a mix (the first build ran at 136 %: now recursive sines for the kick and snare, a two-stage-per-side Hilbert pair fitted to the hat's band, integer phase for the hat's six squares, decays that stop at -60 dB, and the Nord oversampled only while its sync sweeps). Four Kits at once is the outlier; when the governor steps in, each Kit drops its clank, tissue, Nord, rolls and ghosts and keeps the kick, snare and hats.

Harp and Harpsichord rows are the stress case (every channel at full activity and length); their strings, eight to a channel, each count half a voice in the budget, so under the governor they thin out before anything overruns.

**A master compressor** (Playworld's `GW_COMP`, render with `WORLD=comp=0.5`; not yet on a control) glues the mix: a stereo-linked peak detector (10 ms in, 250 ms out) read once a millisecond, a threshold of -10 to -22 dBFS, a ratio of 1.5:1 to 6:1, a soft knee, a quarter of the reduction made up. It costs about 1 % of the CPU in the model and 12 bytes.

A load governor sits under all of it: the audio thread reports each block's load, and past 88 % the engine sounds fewer notes at once (the quietest decaying ones give way) until it cools. Still over with the cap down, it leans (control every 2 ms and the space at 24 kHz; then the four-line Hall and the cheaper Kit). Still past 97 % with all that, the last resort: the heaviest channel sounding fades out over 0.15 s (a silent channel's voices are not rendered at all), then another if needed, one always playing on. A channel comes back, fading in over 2 s, after 3 calm seconds and only if the load has room for it; each time the same channel has to go again it waits twice as long (6, 12, 24 s), so a piece just past the line loses a channel for good rather than in and out. A new voice on a channel starts it afresh. So no setting can run the stream dry: the worst a player hears is a channel ducking out.

What each voice costs, over the 49.5 % the space and output take on the model (one channel of it, at Garden's settings; the device runs about 1.3 times the model): Strings 15, Kit 14.5 (spikes to 29), Super 11, Harpsichord 5.5, Pad, Swell and Harp 5, Bells 4.5, Drone, Arp and Seq 4, Bass 3, Gong 2.5, Pulse 2 (spikes to 9), Ribbon 2, the rest 0.5 to 1.5. The extras: the surf texture 9, distortion 6 (any type or place), reverse 5, rain or tape hiss 5, the pump 2, the compressor 1; song mode 4 less, arp 2 less; Chamber 7 less than the Hall, Bloom 2.5, Shimmer 1.5. `gl_cost_est` sums these (the sixteen pieces come within 4 points of what they measure), and **shuffle keeps to 68** (about 88 % of the device, room left for the faders and macros): past it, what it dealt goes again, the texture first, then the distortion, the reverse swell, the pump, and a reverb heavier than the piece's own. On the sixteen that leaves distortion on about one track in five and a texture on one in six (from one in three each).

**The light Strings and Super** (on by default; `gl_lite`, `GL_LITE_DEFAULT`): Strings run their whole channel (notes, filter and chorus) at 12 kHz, each filter pole taking the step two of its 24 kHz steps would, then a four-point interpolation back to 24 (4.6 points of their 15.3 saved; the same level; about 69 dB of image left above 9 kHz). The Super's outer pair of saws go plain, their steps not smoothed (2.2 of 13.4; exactly the same level). Four at once: Strings 110 → 91.5 %, Super 86 → 80.5 % (model). **The full ones are kept**: build with `-DGLAG_DEFS=GL_LITE_DEFAULT=1` (or call `gl_lite(1)`) to have them back; `gl_lite(0)` uses the light ones only for a patch past the CPU budget. The fingerprints (`host/golden.sha1`) are the default build's. A light Kit (as it plays under the governor: its colour lanes, ghosts, fills and chorus out) was tried and dropped by ear; so was caching its morph table (the macro moves it every millisecond, so it saved nothing). **The Hall**, the heaviest room, is kept for the pieces written with it (the AMB-1 presets) and otherwise only for a light patch: on HARMONY, •• + T1 gives it only where the patch with the Hall estimates at 62 model points or less (about 80 % of the device), and leaves any other on its own room; shuffle deals it the same way, the Chamber instead (about 9 % of the device less). `host/hall_test.c` checks it.

The other reverbs cost 2 to 6 points less (Chamber, the lightest, about 6). Among the FM voices, the heaviest case is four
Bells channels at full activity with distortion on, under the Hall. If it
overruns on the device, lower `FM_CAP`.

Where it goes: the voices run at 24 kHz and are brought back up to 48 kHz after the mix (about half
their cost at full rate); the tape echo runs at 8 kHz and the reverbs at 12 kHz, all in 16-bit
memory; the Pulse's noise alone runs at the full 48 kHz. A voice budget keeps at most the cost of 9 two-operator voices sounding at once (Swell and EP,
with a third oscillator, count 1.5); the quietest decaying note gives way, and the pad, swell, drone
and bass are never cut (a pad or swell breath waits instead). Controls run at 1 kHz.

## Layout

| | |
|---|---|
| `glag/` | the engine (`glag_engine`) and the controls (`glag_ui`): plain C, no hardware |
| `app/` | the Zephyr application: Wakes' SP-1 base plus the Glag hooks in `main.c` and `sp1_audio.c` |
| `boards/`, `zephyr-patches/`, `west.yml` | Wakes' board definition, Zephyr patches and pinned manifest |
| `host/` | control tests, the WAV renderer, the CPU model |
| `web/` | the browser emulator |
| `tools/ci/check_image.py` | Wakes' image safety check |

## Credits and licences

Glag's code is MIT. The SP-1 base is Wakes by Adara Barami | Worldwave (MIT), which builds on
chattock/sp1-tape-looper, timknapen/SP-1-dev and ericlewis/sp1-midi (all MIT) and Zephyr
(Apache-2.0). The idea, and the habit of tending rather than playing, come from Charles Vestal's
AMB-1; no AMB-1 code is used. Full texts and what each covers: [`LICENSES/`](LICENSES/README.md).

Glag is not affiliated with Teenage Engineering, Worldwave, M-VAVE, Charles Vestal or Brian Eno.
