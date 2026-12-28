# Open water: the way from one harbor to the next

The rules, the glue and the order of change for every pull of one slider. `open-water.js` is the same as code (`trip(H,h,i)` gives the order and the places, `look(t,x)` who plays at x and what it costs), so the tables of the firmware can be made from it. The points are the cost table's, before the two corrections in `BUILD.md`; `*` means that two parts take turns there.

## Six rules

1. **Home keeps the song.** Key, chords, tempo and the tune's notes stay home's until all four sliders are in another harbor. Then they change over four bars, as in 0.21.
2. **Every setting leans, all the way.** Attack, release, filter, swing, line lengths and echo and room amounts slide toward the next harbor's own values.
3. **The players change one at a time.** The pulled slider's part first, a little before halfway; home's best-known voice last. Each change lands on a bar line. Pulling back undoes it, with a little play so that a slider resting on a border does not flutter.
4. **Nothing just stops.** What leaves turns into something, what comes grows out of something that already plays. Where the next harbor has no such part, the pull still does all of this.
5. **The middle has a glue**, strongest between 25 and 75 %. It takes the melting parts in, and the new ones come out of it.
6. **The middle never overloads.** One slider: everyone may play, and the glue. Two or more: fewer parts, taking turns, until the glue and the room carry it. If it is still too much, the two heaviest take turns, a bar each. In a harbor nothing sits out.

The echo has a ceiling: it can swell and never runs away. A held sound is caught again at each chord. No swap is louder than what it replaces.

| Slider | Pulled up | Pulled down |
| --- | --- | --- |
| F1 Notes | Notes grow out of what already rings: an echo, or the top of the chord. | Notes get longer, lower and fewer until they are part of the pad or the hum. |
| F2 Breaks | The groove comes before the drums: as gaps in the pad and accents in the notes. Then the real hits. | Hits get longer and darker and sink into the echo. The groove stays, as the pulse of whatever is left. |
| F3 Pads | The room holds on to what is played until it is a chord. | The chord thins to its root, then lives only in the echo and the room. Everything gets closer and drier. |
| F4 Drama | Pauses open, and something happens in each: a repeat, a backwards swell, a frozen tail. | The pauses close, and the same energy becomes one slow, steady swell. |

## The waves

Four slow waves, 47, 13, 89 and 31 seconds long, each changing the speed and depth of the others. Silent in a harbor, strongest halfway. A pull stirs them; after about eight bars at rest they settle, and still nothing stays the same for more than two bars.

| Slider in the middle | Notes | Breaks | Pads | Drama |
| --- | --- | --- | --- | --- |
| F1 Notes | The lines slip against each other and climb or fall by octaves, always in key | Drums leave gaps where the notes are busy | The filter opens as the notes rise | Busy notes shorten the echo, sparse ones lengthen it |
| F2 Breaks | Notes move onto the hits or between them | The kit turns a step, and drifts to half time and back | The chord is cut in the groove’s pattern | More hits are thrown into the echo |
| F3 Pads | Notes get longer and darker and overlap | Hits ring longer and softer, with more room | The chord turns over, opens and closes, and freezes | Pauses fill with a tail instead of silence |
| F4 Drama | Notes jump an octave or fall to half speed | Drums drop out and come back turned | Chords swell backwards into the next one | The echo feeds back, repeats a slice, and the pauses widen |

## The glues

Points on top of the parts: Echo swell 0, Remix 0, Echo slice 1.4, Frozen chords 4, Frozen reverb 5.3, Grains 7, Tape haze 7.5. They share the textures' 32 KB and read the echo's own tape, so one at a time can record, and a texture sits out while Frozen chords, Grains or Tape haze does.

## Side A, every pull

| Slider | From | Glue | Who changes, and where | Points at 25 / 50 / 75 % |
| --- | --- | --- | --- | --- |
| F1 up | 0000 Room tone → 1000 Clashing loops | Echo slice | notes 38 %: nothing → Clashing loops; pads 62 %: Rain → nothing; drama 86 %: Hum → nothing | 48 / 58 / 51 |
| F2 up | 0000 Room tone → 0100 Rotating kit | Echo swell | breaks 38 %: nothing → Rotating kit; pads 62 %: Rain → nothing; drama 86 %: Hum → nothing | 48 / 56 / 51 |
| F3 up | 0000 Room tone → 0010 Off-world | Frozen reverb | drama 38 %: Hum → Wide saws; pads 86 %: Rain → Music box | 48 / 56 / 50 |
| F4 up | 0000 Room tone → 0001 Hammer room | Frozen reverb | pads 38 %: Rain → nothing; drama 86 %: Hum → Bowed iron | 48 / 48 / 43 |
| F1 up | 0001 Hammer room → 1001 Bouncing | Echo slice | notes 38 %: nothing → Falling strum; drama 86 %: Bowed iron → Low bows | 40 / 54 / 52 |
| F2 up | 0001 Hammer room → 0101 Cut-up kit | Echo slice | breaks 38 %: nothing → Ratchets and zaps; drama 86 %: Bowed iron → nothing | 40 / 50 / 49 |
| F3 up | 0001 Hammer room → 0011 Doom | Frozen reverb | drama 38 %: Bowed iron → Choir; pads 86 %: nothing → Frozen chords | 40 / 47 / 42 |
| F4 down | 0001 Hammer room → 0000 Room tone | Frozen reverb | pads 38 %: nothing → Rain; drama 86 %: Bowed iron → Hum | 40 / 51 / 45 |
| F1 up | 0010 Off-world → 1010 Lush arps | Echo swell | notes 38 %: nothing → Two players; drama 62 %: Wide saws → Strings; pads 86 %: Music box → Frozen chords | 49 / 56 / 55 |
| F2 up | 0010 Off-world → 0110 Dub | Echo swell | breaks 38 %: nothing → Hands on skins; drama 62 %: Wide saws → Dub chords; pads 86 %: Music box → Tape haze | 49 / 55 / 49 |
| F3 down | 0010 Off-world → 0000 Room tone | Frozen reverb | drama 38 %: Wide saws → Hum; pads 86 %: Music box → Rain | 49 / 52 / 46 |
| F4 up | 0010 Off-world → 0011 Doom | Frozen reverb | drama 38 %: Wide saws → Choir; pads 86 %: Music box → Frozen chords | 49 / 51 / 45 |
| F1 up | 0011 Doom → 1011 Doom strums | Frozen reverb | notes 38 %: nothing → Falling strum; pads 62 %: Frozen chords → nothing; drama 86 %: Choir → Low bows | 47 / 64 / 54 |
| F2 up | 0011 Doom → 0111 Heavy dub | Tape haze | breaks 38 %: nothing → Shaped noise; pads 62 %: Frozen chords → Tape haze; drama 86 %: Choir → Melodica | 47 / 55 / 53 |
| F3 down | 0011 Doom → 0001 Hammer room | Frozen reverb | drama 38 %: Choir → Bowed iron; pads 86 %: Frozen chords → nothing | 47 / 51 / 45 |
| F4 down | 0011 Doom → 0010 Off-world | Frozen reverb | pads 38 %: Frozen chords → Music box; drama 86 %: Choir → Wide saws | 47 / 51 / 45 |
| F1 up | 0100 Rotating kit → 1100 Bells and skins | Remix | notes 38 %: nothing → Thumb pianos; breaks 86 %: Rotating kit → Skins | 42 / 48 / 48 |
| F2 down | 0100 Rotating kit → 0000 Room tone | Echo swell | pads 38 %: nothing → Rain; drama 62 %: nothing → Hum; breaks 86 %: Rotating kit → nothing | 42 / 47 / 56 |
| F3 up | 0100 Rotating kit → 0110 Dub | Tape haze | drama 38 %: nothing → Dub chords; pads 62 %: nothing → Tape haze; breaks 86 %: Rotating kit → Hands on skins | 42 / 56 / 54 |
| F4 up | 0100 Rotating kit → 0101 Cut-up kit | Echo slice | breaks 50 %: Rotating kit → Ratchets and zaps | 42 / 44 / 42 |
| F1 up | 0101 Cut-up kit → 1101 Parts taking turns | Grains | notes 38 %: nothing → Handed-on tune; drama 62 %: nothing → Chords in turn; breaks 86 %: Ratchets and zaps → Rungler drums | 42 / 58 / 59 |
| F2 down | 0101 Cut-up kit → 0001 Hammer room | Echo slice | drama 38 %: nothing → Bowed iron; breaks 86 %: Ratchets and zaps → nothing | 42 / 50 / 49 |
| F3 up | 0101 Cut-up kit → 0111 Heavy dub | Tape haze | drama 38 %: nothing → Melodica; pads 62 %: nothing → Tape haze; breaks 86 %: Ratchets and zaps → Shaped noise | 42 / 58 / 55 |
| F4 down | 0101 Cut-up kit → 0100 Rotating kit | Echo slice | breaks 50 %: Ratchets and zaps → Rotating kit | 42 / 43 / 42 |
| F1 up | 0110 Dub → 1110 City pop | Echo swell | notes 38 %: nothing → Guitar; breaks 54 %: Hands on skins → Clean machine; pads 70 %: Tape haze → nothing; drama 86 %: Dub chords → Chord chops | 51 / 63 / 56 |
| F2 down | 0110 Dub → 0010 Off-world | Echo swell | breaks 38 %: Hands on skins → nothing; pads 62 %: Tape haze → Music box; drama 86 %: Dub chords → Wide saws | 51 / 45 / 44 |
| F3 down | 0110 Dub → 0100 Rotating kit | Tape haze | drama 38 %: Dub chords → nothing; pads 62 %: Tape haze → nothing; breaks 86 %: Hands on skins → Rotating kit | 51 / 47 / 39 |
| F4 up | 0110 Dub → 0111 Heavy dub | Echo swell | breaks 38 %: Hands on skins → Shaped noise; pads 62 %: Tape haze → Tape haze; drama 86 %: Dub chords → Melodica | 51 / 51 / 51 |
| F1 up | 0111 Heavy dub → 1111 Everything | Tape haze | notes 38 %: nothing → Piano, adding up; breaks 54 %: Shaped noise → Cells; pads 70 %: Tape haze → Grains; drama 86 %: Melodica → Overtones | 53 / 62 / 58 |
| F2 down | 0111 Heavy dub → 0011 Doom | Tape haze | breaks 38 %: Shaped noise → nothing; pads 62 %: Tape haze → Frozen chords; drama 86 %: Melodica → Choir | 53 / 49 / 47 |
| F3 down | 0111 Heavy dub → 0101 Cut-up kit | Tape haze | drama 38 %: Melodica → nothing; pads 62 %: Tape haze → nothing; breaks 86 %: Shaped noise → Ratchets and zaps | 53 / 47 / 39 |
| F4 down | 0111 Heavy dub → 0110 Dub | Echo swell | breaks 38 %: Shaped noise → Hands on skins; pads 62 %: Tape haze → Tape haze; drama 86 %: Melodica → Dub chords | 53 / 52 / 52 |
| F1 down | 1000 Clashing loops → 0000 Room tone | Echo slice | pads 38 %: nothing → Rain; drama 62 %: nothing → Hum; notes 86 %: Clashing loops → nothing | 42 / 48 / 56 |
| F2 up | 1000 Clashing loops → 1100 Bells and skins | Remix | breaks 38 %: nothing → Skins; notes 86 %: Clashing loops → Thumb pianos | 42 / 47 / 47 |
| F3 up | 1000 Clashing loops → 1010 Lush arps | Frozen chords | drama 38 %: nothing → Strings; pads 62 %: nothing → Frozen chords; notes 86 %: Clashing loops → Two players | 42 / 57 / 58 |
| F4 up | 1000 Clashing loops → 1001 Bouncing | Echo slice | drama 38 %: nothing → Low bows; notes 86 %: Clashing loops → Falling strum | 42 / 52 / 50 |
| F1 down | 1001 Bouncing → 0001 Hammer room | Echo slice | notes 38 %: Falling strum → nothing; drama 86 %: Low bows → Bowed iron | 54 / 43 / 42 |
| F2 up | 1001 Bouncing → 1101 Parts taking turns | Echo slice | breaks 38 %: nothing → Rungler drums; drama 62 %: Low bows → Chords in turn; notes 86 %: Falling strum → Handed-on tune | 54 / 62 / 61 |
| F4 down | 1001 Bouncing → 1000 Clashing loops | Echo slice | drama 38 %: Low bows → nothing; notes 86 %: Falling strum → Clashing loops | 54 / 47 / 45 |
| F1 down | 1010 Lush arps → 0010 Off-world | Echo swell | notes 38 %: Two players → nothing; pads 62 %: Frozen chords → Music box; drama 86 %: Strings → Wide saws | 56 / 49 / 48 |
| F2 up | 1010 Lush arps → 1110 City pop | Frozen chords | breaks 38 %: nothing → Clean machine; pads 54 %: Frozen chords → nothing; drama 70 %: Strings → Chord chops; notes 86 %: Two players → Guitar | 56 / 60 / 50 |
| F3 down | 1010 Lush arps → 1000 Clashing loops | Frozen chords | drama 38 %: Strings → nothing; pads 62 %: Frozen chords → nothing; notes 86 %: Two players → Clashing loops | 56 / 44 / 40 |
| F4 up | 1010 Lush arps → 1011 Doom strums | Frozen reverb | pads 38 %: Frozen chords → nothing; drama 62 %: Strings → Low bows; notes 86 %: Two players → Falling strum | 56 / 57 / 49 |
| F1 down | 1011 Doom strums → 0011 Doom | Frozen reverb | notes 38 %: Falling strum → nothing; drama 62 %: Low bows → Choir; pads 86 %: nothing → Frozen chords | 54 / 47 / 42 |
| F2 up | 1011 Doom strums → 1111 Everything | Grains | breaks 38 %: nothing → Cells; drama 54 %: Low bows → Overtones; pads 70 %: nothing → Grains; notes 86 %: Falling strum → Piano, adding up | 54 / 65 / 63 |
| F4 down | 1011 Doom strums → 1010 Lush arps | Frozen reverb | drama 38 %: Low bows → Strings; pads 62 %: nothing → Frozen chords; notes 86 %: Falling strum → Two players | 54 / 62 / 61 |
| F1 down | 1100 Bells and skins → 0100 Rotating kit | Remix | notes 38 %: Thumb pianos → nothing; breaks 86 %: Skins → Rotating kit | 44 / 38 / 38 |
| F2 down | 1100 Bells and skins → 1000 Clashing loops | Remix | breaks 38 %: Skins → nothing; notes 86 %: Thumb pianos → Clashing loops | 44 / 39 / 39 |
| F3 up | 1100 Bells and skins → 1110 City pop | Frozen chords | drama 38 %: nothing → Chord chops; breaks 62 %: Skins → Clean machine; notes 86 %: Thumb pianos → Guitar | 44 / 53 / 49 |
| F4 up | 1100 Bells and skins → 1101 Parts taking turns | Remix | breaks 38 %: Skins → Rungler drums; drama 62 %: nothing → Chords in turn; notes 86 %: Thumb pianos → Handed-on tune | 44 / 46 / 55 |
| F1 down | 1101 Parts taking turns → 0101 Cut-up kit | Grains | notes 38 %: Handed-on tune → nothing; breaks 62 %: Rungler drums → Ratchets and zaps; drama 86 %: Chords in turn → nothing | 58 / 56 / 51 |
| F2 down | 1101 Parts taking turns → 1001 Bouncing | Echo slice | breaks 38 %: Rungler drums → nothing; drama 62 %: Chords in turn → Low bows; notes 86 %: Handed-on tune → Falling strum | 58 / 52 / 51 |
| F3 up | 1101 Parts taking turns → 1111 Everything | Grains | drama 38 %: Chords in turn → Overtones; pads 54 %: nothing → Grains; breaks 70 %: Rungler drums → Cells; notes 86 %: Handed-on tune → Piano, adding up | 58 / 65 / 60 |
| F4 down | 1101 Parts taking turns → 1100 Bells and skins | Remix | breaks 38 %: Rungler drums → Skins; drama 62 %: Chords in turn → nothing; notes 86 %: Handed-on tune → Thumb pianos | 58 / 56 / 47 |
| F1 down | 1110 City pop → 0110 Dub | Echo swell | notes 38 %: Guitar → nothing; breaks 54 %: Clean machine → Hands on skins; drama 70 %: Chord chops → Dub chords; pads 86 %: nothing → Tape haze | 55 / 43 / 46 |
| F2 down | 1110 City pop → 1010 Lush arps | Frozen chords | breaks 38 %: Clean machine → nothing; drama 54 %: Chord chops → Strings; pads 70 %: nothing → Frozen chords; notes 86 %: Guitar → Two players | 55 / 55 / 61 |
| F3 down | 1110 City pop → 1100 Bells and skins | Frozen chords | drama 38 %: Chord chops → nothing; breaks 62 %: Clean machine → Skins; notes 86 %: Guitar → Thumb pianos | 55 / 54 / 50 |
| F4 up | 1110 City pop → 1111 Everything | Grains | breaks 38 %: Clean machine → Cells; drama 54 %: Chord chops → Overtones; pads 70 %: nothing → Grains; notes 86 %: Guitar → Piano, adding up | 55 / 62 / 63 |
| F1 down | 1111 Everything → 0111 Heavy dub | Tape haze | notes 38 %: Piano, adding up → nothing; breaks 54 %: Cells → Shaped noise; pads 70 %: Grains → Tape haze; drama 86 %: Overtones → Melodica | 58 / 54 / 53 |
| F2 down | 1111 Everything → 1011 Doom strums | Grains | breaks 38 %: Cells → nothing; pads 54 %: Grains → nothing; drama 70 %: Overtones → Low bows; notes 86 %: Piano, adding up → Falling strum | 58 / 56 / 49 |
| F3 down | 1111 Everything → 1101 Parts taking turns | Grains | drama 38 %: Overtones → Chords in turn; pads 54 %: Grains → nothing; breaks 70 %: Cells → Rungler drums; notes 86 %: Piano, adding up → Handed-on tune | 58 / 60 / 56 |
| F4 down | 1111 Everything → 1110 City pop | Grains | breaks 38 %: Cells → Clean machine; pads 54 %: Grains → nothing; drama 70 %: Overtones → Chord chops; notes 86 %: Piano, adding up → Guitar | 58 / 60 / 50 |

`1001` and `1011` are one harbor; there is no crossing between them on side A.

## Side A, what it should sound like

- **0000 Room tone and 1000 Clashing loops** (Echo slice). Up: The hum's long notes are cut into loops of 16, 7 and 5 steps that slip against each other. Down: The loops stretch and drop an octave until they are the hum's long notes, with rain around them.
- **0001 Hammer room and 1001 Bouncing** (Echo slice). Up: Each hammer blow starts to bounce, and the bounces pick up notes. Down: The bounces slow down, lose their pitch and come back as single blows.
- **0010 Off-world and 1010 Lush arps** (Echo swell). Up: The music box answers itself in the echo until two players are weaving. Down: The two players thin out to one, and it plays like a music box.
- **0011 Doom and 1011 Doom strums** (Frozen reverb). Up: The choir's chord is spread out, note by note, into a strum running backwards. Down: The strum's notes pile up until they are one held choir chord.
- **0100 Rotating kit and 1100 Bells and skins** (Remix). Up: The thumb pianos take over the kit's turning pattern, step for step. Down: The thumb pianos get shorter and drier until their pattern is only drums.
- **0101 Cut-up kit and 1101 Parts taking turns** (Grains). Up: The drum fills trade bars with a quick tune, and the tune gets the longer turns. Down: The tune's runs break into the same twos, threes and fours as the drum fills.
- **0110 Dub and 1110 City pop** (Echo swell). Up: The dub chords' echoes turn into a guitar, playing in the echo's own rhythm. Down: The guitar drops out note by note, and its echoes carry the rhythm on.
- **0111 Heavy dub and 1111 Everything** (Tape haze). Up: The slow tape speeds up into small bright pieces, and a piano line grows out of them. Down: The pieces slow to half speed and an octave down until they are tape haze.
- **0000 Room tone and 0100 Rotating kit** (Echo swell). Up: Raindrops fall onto the beat and harden into hats and ghost notes. Down: The hits get softer and longer and drift off the beat until they are rain.
- **0001 Hammer room and 0101 Cut-up kit** (Echo slice). Up: One blow splits into two, three, then four, until it is a drum fill. Down: The fills lose hits until one heavy blow is left, with a long tail.
- **0010 Off-world and 0110 Dub** (Echo swell). Up: The chords are thrown into the echo, and the repeats become the beat. Down: The drums sink into the echo, and its repeats keep the pulse under the wide saws.
- **0011 Doom and 0111 Heavy dub** (Tape haze). Up: The choir starts to pulse, and the pulse turns into one heavy drum a bar. Down: The drum rings longer each bar until it is the choir's swell.
- **1000 Clashing loops and 1100 Bells and skins** (Remix). Up: Soft skins land exactly where the loops' notes are, then find steps of their own. Down: The skins fade into accents on the loops, which keep the rhythm.
- **1001 Bouncing and 1101 Parts taking turns** (Echo slice). Up: The bouncing notes turn into drum rolls, and the parts start taking turns. Down: The rolls turn back into notes that bounce to a stop.
- **1010 Lush arps and 1110 City pop** (Frozen chords). Up: The strings are chopped in the drum machine's pattern before any drum is heard. Down: The beat goes, but its pattern stays as a pulse in the strings.
- **1011 Doom strums and 1111 Everything** (Grains). Up: The strum scatters into small pieces that fall into a drum pattern. Down: The drums break into pieces that fall together into one slow strum.
- **0000 Room tone and 0010 Off-world** (Frozen reverb). Up: The hum and rain freeze into one wide chord, and a music box starts over it. Down: The wide chord narrows to a hum, and its air turns into rain.
- **0001 Hammer room and 0011 Doom** (Frozen reverb). Up: The ring after each blow is held until it sings like a choir. Down: The choir gets shorter and harder until only the blows ring.
- **0100 Rotating kit and 0110 Dub** (Tape haze). Up: The drums' echo is held until it is a chord, then cut into stabs. Down: The stabs get shorter and drier until they are just hits in the pattern.
- **0101 Cut-up kit and 0111 Heavy dub** (Tape haze). Up: The fills fall to half speed, an octave down, into slow tape and a melodica. Down: The melodica breaks into repeats that speed up into drum fills.
- **1000 Clashing loops and 1010 Lush arps** (Frozen chords). Up: The loops' notes last longer and longer until they overlap as strings. Down: The strings are cut into single notes, each loop at its own length.
- **1100 Bells and skins and 1110 City pop** (Frozen chords). Up: The thumb pianos' ring is caught and played back on the off-beats as chords. Down: The chords shrink to single plucks that fall into the thumb pianos' pattern.
- **1101 Parts taking turns and 1111 Everything** (Grains). Up: The turns start to overlap until everyone plays at once, in small pieces. Down: The parts stop overlapping and start to answer each other.
- **0000 Room tone and 0001 Hammer room** (Frozen reverb). Up: The room gets bigger and emptier, and the hum breaks into single blows. Down: The blows come closer and softer until they blur into a hum.
- **0010 Off-world and 0011 Doom** (Frozen reverb). Up: The wide chord sinks and starts to swell backwards into each change. Down: The backwards swells open out into one steady, wide chord.
- **0100 Rotating kit and 0101 Cut-up kit** (Echo slice). Up: The pattern turns faster and faster until single hits repeat. Down: The repeats open up into a pattern that turns one step at a time.
- **0110 Dub and 0111 Heavy dub** (Echo swell). Up: More and more goes into the echo, longer each time, until the beat is half as fast. Down: The echo shortens, and the beat comes forward, close and dry.
- **1000 Clashing loops and 1001 Bouncing** (Echo slice). Up: The loops shrink until they bounce. Down: The bounces even out into loops that slip against each other.
- **1010 Lush arps and 1011 Doom strums** (Frozen reverb). Up: The two players fall together into one strum, with silence around it. Down: The strum opens out into two players who fill the silence.
- **1100 Bells and skins and 1101 Parts taking turns** (Remix). Up: The parts stop weaving and start to answer each other. Down: The answers overlap until they weave.
- **1110 City pop and 1111 Everything** (Grains). Up: Pauses open, and in each one a piece of the last bar comes back. Down: The pauses close, and a steady groove takes over.

## Side C to side C

The glue is side A's for the same pull, except for the three without an echo (fog, lamplight, full bloom): a frozen reverb instead of an echo swell, a remix instead of an echo slice. The order of change: the pulled slider's parts first (F1 arp, melody, answer, comp; F2 kit, hats, hammer; F3 pad, more, wind; F4 low, bass), then the rest, and last the part that is loudest in that piece at x1.

| Slider | From | To | Glue |
| --- | --- | --- | --- |
| F1 | 0000 room tone | 1000 monolith | Echo slice |
| F2 | 0000 room tone | 0100 umbrella | Echo swell |
| F3 | 0000 room tone | 0010 wind | Frozen reverb |
| F2 | 0010 wind | 0110 glass | Echo swell |
| F4 | 0010 wind | 0011 Geiger | Frozen reverb |
| F1 | 0011 Geiger | 1011 off-world | Frozen reverb |
| F2 | 0011 Geiger | 0111 aurora | Tape haze |
| F1 | 0100 umbrella | 1100 lamplight | Remix |
| F3 | 0100 umbrella | 0110 glass | Tape haze |
| F4 | 0100 umbrella | 0101 dripping | Echo slice |
| F3 | 0101 dripping | 0111 aurora | Tape haze |
| F4 | 0110 glass | 0111 aurora | Echo swell |
| F1 | 0111 aurora | 1111 full bloom | Tape haze |
| F2 | 1000 monolith | 1100 lamplight | Remix |
| F4 | 1000 monolith | 1001 fog | Remix |
| F3 | 1001 fog | 1011 off-world | Frozen reverb |
| F2 | 1011 off-world | 1111 full bloom | Grains |

## Side C to side A, where no side C is tuned

| Slider | From | To | Glue |
| --- | --- | --- | --- |
| F4 | 0000 room tone | 0001 Hammer room (side A) | Frozen reverb |
| F1 | 0010 wind | 1010 Lush arps (side A) | Echo swell |
| F3 | 0011 Geiger | 0001 Hammer room (side A) | Frozen reverb |
| F1 | 0101 dripping | 1101 Parts taking turns (side A) | Grains |
| F2 | 0101 dripping | 0001 Hammer room (side A) | Echo slice |
| F1 | 0110 glass | 1110 City pop (side A) | Echo swell |
| F3 | 1000 monolith | 1010 Lush arps (side A) | Frozen chords |
| F1 | 1001 fog | 0001 Hammer room (side A) | Remix |
| F2 | 1001 fog | 1101 Parts taking turns (side A) | Remix |
| F4 | 1011 off-world | 1010 Lush arps (side A) | Frozen reverb |
| F3 | 1100 lamplight | 1110 City pop (side A) | Frozen chords |
| F4 | 1100 lamplight | 1101 Parts taking turns (side A) | Remix |
| F3 | 1111 full bloom | 1101 Parts taking turns (side A) | Grains |
| F4 | 1111 full bloom | 1110 City pop (side A) | Grains |

The side is remembered: from such a harbor, the next one that has a side C is played on side C again.
