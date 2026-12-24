/* The harbors' notes, 0000 to 1111 (F1 F2 F3 F4): sum, one line; does, what plays there as built; why, what it was made
 * after; from, where its parts come from. The page adds the chords, the sliders, the bar of glue
 * and the visitors from the engine itself.
 *
 * “Curly quotes” are word for word and nothing else is: web/quotes.py finds each one in its source, by the tag before it.
 * Proposed: a choice made in the design of Quadrants, not asked for. Likeness: seen afterwards; nothing says one came from
 * the other. Here before, left behind: what the Living LFO had at this corner. */
const NOTES = [
  { sum: "A low hum that barely moves, rain, and someone hammering far away.",
    does: [
      ["Pads", "Hum: a sine at the bottom, on the chord's root, and two of its other notes, much quieter, that come and go by themselves every few seconds. Each note takes 2.5 seconds to arrive, and its overtones open over four."],
      ["Texture", "Tuned rain, quiet: gusts on the beat and drops close by. Its tuned drips need F3 higher than it is here, so they don't play."],
      ["Hammer", "Soft. Groups of three, four or six knocks, three of them in the time of four beats, tuned to the chord's root and nearly all reverb."],
      ["Rests", "None. It is the only harbor without a rest pattern."]],
    why: [
      ["The first brief", "“room tone (near-silent sub hum)”"],
      ["Request for Living LFO v8", "“picture a man in a distant room, hammering once in a while, there is a rhythm there but it is hidden”"],
      ["Request for Living LFO v8", "“the room tone hum could have a slight melody at 8x, at the moment it's just not doing anything”. Here the tune is the slow visitor."]],
    from: [
      ["Living LFO", "The same corner, the same name and the same key, D Dorian."],
      ["Living LFO v8", "The hammer: “3, 4 or 6 knocks a third slower than the grid, in 3 against the 4, mostly in the reverb”. Its code was carried over, and tuned to the chord."],
      ["Quadrants 0.8", "The hum is new. Glag's Drone played here until then, as it did in Hammer room and does in Bouncing."],
      ["Quadrants stage 4", "The rain, one of the four textures made for F3."],
      ["Proposed", "The four chords, 60 BPM, and the rain in this room."]] },
  { sum: "The hammer close up, over iron that groans under a bow, with holes cut in both.",
    does: [
      ["Pads", "Bowed iron: the first four partials of an iron bar, on the chord's root. Each gets louder and softer on its own, as a bow presses more or less. It swells in over 2.5 seconds, then darkens over three."],
      ["Hammer", "Full. Three knocks half the time, otherwise four or six, and the third may come late. The last of a group goes into the echo."],
      ["Echo", "A dotted half long."],
      ["Rests", "Two times in three, beats 3 and 4 of every second bar are silent. With the pauses of the arc, every part is muted a third of the time."]],
    why: [
      ["Request for Quadrants", "“the room with hammering”"],
      ["Request for Quadrants", "“impactful pauses and dramatic envelopes”"],
      ["Request for Living LFO v8", "“picture a man in a distant room, hammering once in a while”"]],
    from: [
      ["Living LFO v8", "The hammer again. There it was a detail of room tone; here it has a harbor of its own, one slider up."],
      ["Quadrants 0.7", "The four partials are those of the iron that F2 brings up here."],
      ["Proposed", "The bowed iron, E Phrygian, 52 BPM, the hard stop, and both visitors."],
      ["Here before, left behind", "Embers, crackle under a noir sax, and Lesnoto Brass, which took its place in v19."]] },
  { sum: "Three voices of detuned saws, breathing through a slow filter with a ghost of themselves behind.",
    does: [
      ["Pads", "Super: three voices of slightly detuned saws. A note two chords share is held, the others go to the nearest. They swell in over 2.5 seconds, and the filter opens and shuts every two bars."],
      ["Texture", "Tape haze: the echo's own tape read at half speed, an octave down, then backwards, then two octaves down."],
      ["Hammer", "Soft, as in Room tone."],
      ["Echo", "A half note long."],
      ["Rests", "Two times in three, the last eighth of every second bar is silent."]],
    why: [
      ["Request for Quadrants", "“the lush synth voices”"],
      ["Request for Living LFO v9", "“the key/scale and chords should be pretty and mysterious”. That was about wind, which sat at this corner."],
      ["Request for Living LFO v8", "“some sonorous twinkling of like 3-5 unresolved notes following the theme an octave or two up would be cool”. That was about off-world; here it is the slow visitor."]],
    from: [
      ["Glag", "The Super voice. Its piece Rubycon puts “a slow supersaw underneath”."],
      ["Living LFO v11", "The music box took over off-world's twinkling, on Glag's voice. Here it plays three to five notes and never ends on the root."],
      ["Living LFO", "Wind was in Lydian as well, on E. Its noise and gusts were not carried over."],
      ["Quadrants stage 4", "Tape haze, one of the four textures."],
      ["Proposed", "C, the four chords, 60 BPM, and the fast visitor."]] },
  { sum: "A low choir whose chords turn over like pages, a frozen reverb under them, and the hammer at full weight.",
    does: [
      ["Pads", "Choir: three low voices on one vowel. Each chord starts two beats early and rises from oo to ah into its place, as if played backwards; then the mouth closes over three seconds."],
      ["Texture", "Frozen chords: a second of the reverb is caught early in each chord and held as a drone."],
      ["Hammer", "Full: threes, fours and sixes, tuned to the chord's root."],
      ["Echo", "A half note long. Four or five times a minute the chord's lowest note is thrown into it."],
      ["Rests", "Two times in three, the seventh eighth of every second bar is silent."]],
    why: [
      ["Request for Quadrants", "“doom nature”"],
      ["Request for Living LFO v2", "“film noir doom jazz stylings in glag”"],
      ["Request for Living LFO v8", "“conjure the chet baker and bohren lessons from glag”"],
      ["Glag", "Its progression after the band Bohren: “a few minor chords turning over like pages, each moving to a distant minor”."]],
    from: [
      ["Glag", "The chords: “i, the minor bVI, iv, the minor v”. Here they last two bars each, not four."],
      ["Living LFO v8", "The bass that walks down in half steps, the slow visitor: monolith “walks the cliché line down”. That line is Glag's too, “its inner line falling a semitone at a time”."],
      ["Glag", "That bass's echo, “the echo as a plucked string: one cycle of the chord's root”."],
      ["Likeness", "Glag's Supernova has “the supersaw low and slow”, and its Velvet Doom is also in E."],
      ["Quadrants 0.8", "The choir is new, and lighter than the five saws that played here until then."],
      ["Proposed", "The choir, E Aeolian at 48 BPM, the chords that rise backwards, and the fast visitor. The muted trumpet F1 brings up is for the Chet Baker in the request above."],
      ["Here before, left behind", "Geiger."]] },
  { sum: "A drum kit alone, whose drums trade places.",
    does: [
      ["Breaks", "Kick on the chord's root, snare with ghost notes, and hats, in lines of 16, 7 and 12 steps with the hits spread evenly, swung 54%. It is the only harbor that still has this kit. Every second bar is turned: the kick's rhythm goes to the snare, the snare's to the hats and the hats' to the kick, or the other way round. These are Glag's own drums; F1 and F3 slide the kit toward three other sets."],
      ["Echo", "A dotted eighth long. The ghost notes late in each bar go into it, about one a second."],
      ["Rests", "Two times in three, the fourth and seventh eighths of every second bar are silent."]],
    why: [
      ["Request for Quadrants", "“the morphing percussion with kit rotate”"],
      ["Glag", "“the kick's hits played by the snare, the snare's by the hat, the hat's by the kick”"],
      ["Request for Living LFO v8", "“new rhythms, with parts dropping out, polyrhythmic and polymetric rhythms”. That was about Geiger; here it is the fast visitor."]],
    from: [
      ["Glag", "The kit, the turning, and the map it slides on: “four corners: Glag, Drill Shimmer, Lich Canvas, Brush Ring”. Glitch Garden is the piece that turns, “now and then”."],
      ["Living LFO v12b", "The first use of the turning outside Glag, in Geiger and in the sequencer."],
      ["Likeness", "Glag's Pulse runs on “euclidean rings of 16, 12 and 7”, the same three numbers."],
      ["Proposed", "G Dorian at 92 BPM, the evenly spread hits, the drums that ring as gongs."],
      ["Here before, left behind", "Raindrops, and umbrella, which took its place in v6."]] },
  { sum: "Bursts, zaps and holes: a kit with more silence in it than sound.",
    does: [
      ["Breaks", "Ratchets and zaps, in lines of 16, 11 and 7 steps: a low thump on the root, bursts on a tuned string drum with each gap shorter than the last, some of them slowing down instead, and saws sweeping down."],
      ["Echo", "An eighth long. The zaps go into it."],
      ["Rests", "Two times in three only the first, fourth and seventh eighths of a bar are heard, 3 3 2. With the pauses of the arc, the drums are muted two thirds of the time."]],
    why: [
      ["Request for Quadrants", "“unusual percussion hits”"],
      ["The first brief", "“ratchets (2-6 rapid repeats, shrinking spacing)”"],
      ["Request for Living LFO v9", "“you can get more clever or creative with the drums”. That was about Geiger."]],
    from: [
      ["Quadrants stage 3", "Ratchets and zaps, the first of four drum instruments made for F2."],
      ["Living LFO v9", "Geiger's own kit, at 0011, with ratchets of its own. The idea came along, not the code."],
      ["Glag", "The kit's string drum and zap, and the echo tape heads that play the last beat backwards or repeat it."],
      ["Proposed", "D Phrygian at 96 BPM, the 3 3 2 cut, the stutter."],
      ["Here before, left behind", "Dripping sat here. Its dub moved to 0110."]] },
  { sum: "A heartbeat played by hand, short dub chords and a long echo, in A minor pentatonic at 74.",
    does: [
      ["Breaks", "Hands on skins, swung 56%: a low drum on beats 1 and 3, each with a softer beat just before it; a hand drum that talks over it, open and slapped; and maracas, loud off the beat. No snare and no hats."],
      ["Pads", "Dub chords: three notes of saw, with a ringing filter that snaps shut, short, on the off-beats of 2 and 4 and sometimes of 1 and 3."],
      ["Texture", "Tape haze."],
      ["Echo", "A dotted quarter long. One stab in four goes into it."],
      ["Rests", "Two times in three, every second bar keeps only its first beat and the start of beat 3."]],
    why: [
      ["Request for Quadrants", "“the dub nature”"],
      ["Request for Quadrants 0.7", "“each harbor must be different enough from the other harbors”"],
      ["Request for Living LFO v6", "“I like this and the dub aspect of it a lot”"],
      ["Request for Living LFO v15", "“this is good, but too slow at 1x try 74bpm, and allow it to be dubby”"],
      ["Request for Living LFO v16", "“look up jah shaka and how he did things”. The fast visitor is his steppers beat."]],
    from: [
      ["Living LFO", "Dripping, at 0101: the same key and the same 74 BPM. It was “a riff that drips through 4 sections (steppers, one drop, dub space, throw)”; the steppers are its fast visitor now and the throw its glue. The one-drop moved on to Heavy dub."],
      ["Likeness", "Glag's Dub Stabs, “thrown into ping-pong echoes”."],
      ["Quadrants stage 4", "Tape haze."],
      ["TINY for Lich", "Its Shakers and its struck membrane showed how to make the maracas and the skins. The code is new."],
      ["Proposed", "The heartbeat, in place of the shared kit, the sound of the stabs, four bars on one chord and four on the next, and the echo that holds itself."],
      ["Here before, left behind", "The Rhodes, which played the stabs until Quadrants 0.8. In the Living LFO, glass, vibes in Japanese scales."]] },
  { sum: "A one-drop made of nothing but filtered noise, with a melodica and long holes.",
    does: [
      ["Breaks", "White noise, shaped and filtered: a thump, a snare held open and cut off short, and hats, some of them backwards. It is a one-drop, kick and snare on beat 3. With the harbor's own rests the drums come in right there, out of a beat of nothing."],
      ["Pads", "Melodica: three reeds, chopped 3 3 2, growing duller over three seconds."],
      ["Texture", "Tape haze, the thickest of any harbor."],
      ["Echo", "A half note long. A snare on beat 3 goes into it, every three bars at most: about four a minute."],
      ["Rests", "Two times in three: a beat of melodica, a beat of nothing, a beat of drums, then one eighth of both. Every part is muted more than two fifths of the time."]],
    why: [
      ["Request for Quadrants 0.7", "“making drum kits out of shaped and filtered noise is thought to be cheap”"],
      ["Request for Quadrants", "“the dub nature”, and “impactful pauses and dramatic envelopes”"],
      ["Request for Living LFO v18", "“make it more dubby and weird”"],
      ["Request for Living LFO v8", "“more dub and delays”"]],
    from: [
      ["Living LFO", "Dripping once more, one slider further than Dub."],
      ["Likeness", "The melodica is a dub instrument: Augustus Pablo played one."],
      ["Likeness", "The fast visitor's hats in twos, threes and fours: in submerged “the crackles play trap hats, eighths with rolls of 2, 3 or 4 in a step”."],
      ["Proposed", "Noise alone for the whole kit, the melodica (strings until Quadrants 0.8), D Aeolian at 70 BPM, its chords, the gate, the root alone, and both visitors."],
      ["Here before, left behind", "Aurora."]] },
  { sum: "Three sequences of 16, 7 and 5 steps, in step again only every 35 bars.",
    does: [
      ["Notes", "Three loops on one clock: 16 steps low, 7 in the middle, 5 up high at half the pace. Some notes leap an octave and some hit twice."],
      ["Echo", "A dotted eighth long."],
      ["Rests", "Two times in three, the last eighth of every second bar is silent."]],
    why: [
      ["Request for Living LFO v16", "“like berlin school - one synth arp/voice 5 notes long, one 7 notes long, one 16, they change chords together”"],
      ["Request for Living LFO v16", "“if need be look up klaus schulze and tangerine dream and all that”"],
      ["Glag", "Sequencer Dawn: “16 steps low (the bass sequence), 7 in the middle, 5 up high in eighths”"]],
    from: [
      ["Living LFO v16", "Umbrella, at 0100: the same three lengths, at the same 96 BPM."],
      ["Glag", "The Seq voice. Rubycon, after Tangerine Dream, has “the Seq bouncing octaves low in sixteenths”."],
      ["Quadrants stage 1", "The first thing built for this instrument, and the first to run on an SP-1."],
      ["AMB-1", "By way of Glag, whose source calls this “AMB-1's way: loops of unequal lengths”."],
      ["Likeness", "Tangerine Dream had a Mellotron, whose keys play tapes. The flutes F3 brings up here waver as such tapes do."],
      ["Proposed", "A Dorian, and the visitors: longer loops when slow, shorter when fast."],
      ["Here before, left behind", "Monolith."]] },
  { sum: "Koto notes that fall like dropped balls, cut off by silence.",
    does: [
      ["Notes", "Three balls on a koto, dropped every 16, 14 and 20 sixteenths. Each gap is 0.72 to 0.85 of the one before, until the ball stops. Some climb or fall through the chord, and some run backwards."],
      ["Pads", "Drone, quieter: the root and its fifth, the filter opening over four seconds."],
      ["Echo", "A quarter long. The end of each ball goes into it."],
      ["Rests", "Two times in three, every second bar keeps only its first, fourth and seventh eighths. With the pauses of the arc, every part is muted more than a third of the time."]],
    why: [
      ["The first brief", "“bouncing ball (gap *= 0.8 each hit, then reset on button)”"],
      ["Request for Quadrants", "“impactful pauses”"],
      ["Request for Quadrants 0.7", "“number 8, bouncing with stops is great, but until I move into another harbor totally, I want my sliders to effect it and its world”"],
      ["Request for Living LFO v8", "“they pause and wait, have pregnant pauses”. That was about Glag's noir and city pop."]],
    from: [
      ["Living LFO", "The bouncing ball was one of its ways of spacing notes, each gap 0.8 of the last."],
      ["Quadrants stage 2", "Bouncing, one of the four arps offered for this instrument and then built."],
      ["Glag", "The Koto: “the harp's tuned plucked strings with a one-sided bridge that buzzes while they ring”."],
      ["Proposed", "E harmonic minor at 88 BPM, the stops, and both visitors."],
      ["Here before, left behind", "Fog."]] },
  { sum: "Two marimbas drifting apart and together over strings that breathe.",
    does: [
      ["Notes", "Two marimbas play the same twelve steps. The second pulls ahead until it is one step on, locks, waits, and moves again; twelve moves bring it home, and only there may the pattern change. Where both land on the same note, a third line sounds it an octave up."],
      ["Pads", "Strings: three voices, swelling and fading every half bar, the filter opening and shutting every two bars."],
      ["Texture", "Frozen chords: a held second of the reverb."],
      ["Echo", "A dotted quarter long. The third line goes into it."],
      ["Rests", "Two times in three, the parts take turns in every second bar, a beat each: both, marimbas, both, strings. It never falls silent."]],
    why: [
      ["Glag", "Its piece Phase: “two marimbas, one drifting a sixteenth ahead and locking there, twelve times round”"],
      ["Request for Living LFO v11", "“weave these together like a nyman or a reich like glag outer edge phase”. That was about the sequencer, at 1110."],
      ["Request for Quadrants", "“the lush synth voices”"]],
    from: [
      ["Glag", "Phase, and the Marimba and Strings voices."],
      ["Living LFO v11", "The sequencer, slowed down, was the first to phase like this."],
      ["Quadrants stage 2", "Two players, the second arp."],
      ["Likeness", "Tide, at this corner, was also chords under a moving filter. The first brief: “pad with LP->BP->HP sweep over minutes”."],
      ["Proposed", "D Ionian, 76 BPM, the breathing strings, and both visitors."]] },
  { sum: "Doom's chords on a harp, strummed slowly, with low bows rising into each one.",
    does: [
      ["Notes", "A harp rolls the chord over five to eight strings every half bar, and a second hand answers higher up, the other way. Over them, a loop of five high notes in dotted eighths."],
      ["Pads", "Low bows: cellos, more or less, down to their lowest C. They start two beats before each chord and rise into it, then darken over three seconds."],
      ["Echo", "A dotted half long. The last note of each strum goes into it."],
      ["Rests", "Two times in three, every second bar is split: harp for the first half, bows for the second."]],
    why: [
      ["Request for Quadrants", "“doom nature”, here with F1 up as well"],
      ["Glag", "The same progression as Doom: “a few minor chords turning over like pages, each moving to a distant minor”"]],
    from: [
      ["Quadrants stage 2", "Slow strums, the fourth arp. It was offered as slow harp or koto strums."],
      ["Glag", "The Harp voice."],
      ["Quadrants 0.8", "The bows are new. Glag's Strings played here until then, as they do in Lush arps."],
      ["Likeness", "The bar that slows down: City Pop II has “the band slowing down” between its sections."],
      ["Likeness", "Off-world, at this corner, was on B too, but in Lydian."],
      ["Proposed", "The bows, B Aeolian at 54 BPM, and both visitors. No request asks for this pairing of harp and doom."]] },
  { sum: "Thumb pianos and tuned skins sharing one bar of twelve, never on the same step.",
    does: [
      ["Notes", "Two hands on a kalimba, one low and one high, share seven steps of twelve, turn about. Every second bar the tune runs backwards. Every eight bars one of the seven moves, and after ninety-six they are all back."],
      ["Breaks", "Two tuned skins play only the five steps that are left over, so skin and metal are never struck together. A little bell marks the bar with the thumb pianos."],
      ["Echo", "A dotted eighth long."],
      ["Rests", "Two times in three, every second bar goes a beat each: both, thumb pianos, both, skins. It never falls silent."]],
    why: [
      ["Request for Quadrants 0.7", "“each harbor must be different enough from the other harbors”. That was about this one, which had two marimbas over the rotating kit."],
      ["Request for Quadrants 0.7", "“no nes or gameboy noises, we are not doing chiptune at all, maybe C and D”. C was shakers, skins and bells."],
      ["Request for Quadrants", "“rhythmic breaks”"],
      ["Request for Living LFO v6", "“the sounds should weave and crossfade in random Euclidean rhythms”. That was about the sequencer; here it is the slow visitor."]],
    from: [
      ["Glag", "The Kalimba voice."],
      ["TINY for Lich", "Its struck membrane and bell showed how light such drums can be. The code is new."],
      ["Living LFO v6", "The weave: “3 in 8, 5 in 13, 4 in 11, 5 in 9”. The visitor uses the first three."],
      ["Likeness", "The seven steps are the bell pattern found in much West African music. The slow turning is a cousin of the players' drift in Lush arps."],
      ["Proposed", "All of it: the bar of twelve, the shared steps, the turning, E Aeolian, its Berlin chords and 96 BPM."],
      ["Here before, left behind", "Two players and kit, in Quadrants 0.5 and 0.6. In the Living LFO, bells over pad, and lamplight, which took its place."]] },
  { sum: "Notes, a stray machine and a pad, one after another, as if the band were an arpeggio.",
    does: [
      ["Notes", "One tune of eight tones, handed from line to line on an electric piano. A line has it for two notes: it begins on the tone the last one stopped at, an octave higher or two octaves lower. Where the parts take turns, that is one line a bar. Each time the eight have gone round, one may change."],
      ["Breaks", "A rungler: two oscillators and a shift register, each deciding the other's next move, through a filter. It runs on between hits, so no two sound alike. A short hard kick under it and a sizzle over it."],
      ["Pads", "A soft pad, struck afresh in each of its own eighths: three notes, the third and the sixth eighth of a bar."],
      ["Echo", "A quarter long. The last note or hit of a turn goes into it."],
      ["Rests", "Two times in three the parts take an eighth each, round and round: notes, drums, pad. With the pauses of the arc, every part is muted a third of the time."]],
    why: [
      ["Request for Quadrants", "“track/voice dropping out as a rhythm or arpeggiating”"],
      ["Request for Quadrants 0.7", "“maybe C and D”. D was strange machines: a rungler, cells, a wandering wave."]],
    from: [
      ["Quadrants", "New here, made for that request."],
      ["Likeness", "Glag's City Pop II has “the lead and the comping voice trading phrases”, as the slow visitor does, and “the band hitting the hook's rhythm with the lead”, as the seventh bar of its eight does."],
      ["Glag", "The EP and Pad voices."],
      ["TINY for Lich", "It has a Rungler among its models; the circuit is Rob Hordijk's. The code here is new."],
      ["Proposed", "The tune handed on, the rungler for this harbor, A Aeolian at 104 BPM, the order of the turns, and both visitors."],
      ["Here before, left behind", "The clashing loops, until Quadrants 0.8. In the Living LFO, submerged."]] },
  { sum: "The royal road at 108: a clean drum machine, a guitar chopping and a comping Rhodes.",
    does: [
      ["Notes", "A clean electric guitar: a low line under the palm, and chops of two strings between the beats, which stay on the same two for half a bar."],
      ["Breaks", "A clean machine, swung 58%: a short kick on beat 1, just before beat 3 and half a beat after it, a snare of noise cut off clean on 2 and 4, hats in sixteenths, and a tambourine on the off-beats."],
      ["Pads", "A comping Rhodes, two notes. Each bar deals one of four rhythms."],
      ["Echo", "An eighth long. The low line's last notes of every four bars go into it."],
      ["Rests", "Two times in three, the seventh eighth of every second bar is silent."]],
    why: [
      ["Request for Quadrants", "“city pop nature”"],
      ["Request for Quadrants 0.7", "“each harbor must be different enough from the other harbors”"],
      ["Request for Living LFO v2", "“the city pop and film noir doom jazz stylings in glag”"],
      ["Glag", "“the royal road (oudou shinkou): IVmaj7, V7, iii7, vi7, the progression Yumi Arai brought in”"],
      ["Request for Living LFO v6", "“maybe going up in time makes the melody happier and going down shifts it like city pop to noir in glag”. That was about full bloom; here it is both visitors, day and night."]],
    from: [
      ["Glag", "The royal road. Its piece Shibuya, 5 PM is “a Friday walk at dusk” on the same four chords, with a Rhodes."],
      ["Living LFO", "The sequencer, at this corner, had the same turn: “IV-V-iii-vi for the sequencer”."],
      ["Living LFO v6", "The bar of short Rhodes chords that F4 brings: the sequencer at x8 had “the comping vamping on the a of each beat”."],
      ["Glag", "The Guitar voice: “a clean electric guitar, as city pop's session players used it”."],
      ["Proposed", "The guitar's part, and the machine, in place of the shared kit. G Ionian at 108 BPM. Night goes to E minor and day to C Lydian."]] },
  { sum: "All four parts at once, on chords that keep falling by fifths.",
    does: [
      ["Notes", "A figure on a piano that adds up: three tones, played twice, then four, then five, up to twelve, and back. So where it begins moves against the bar. A second line plays it half as fast, an octave up, and a third marks each new beginning. A new chord begins the figure again."],
      ["Breaks", "Sixteen cells in a ring, one a step, with a new generation every bar. A cell and its two neighbours pick what plays: a kick, a crack, wood, a string drum, beads, a high skin, or nothing. The rule changes every eight bars, among four."],
      ["Pads", "Overtones: three notes whose own overtones swell and go one by one, each in its own time, 5 to 17 seconds. Gated five in sixteen."],
      ["Texture", "Grains at their fullest: crumbs of what the piano and drums have just played, an octave up and backwards."],
      ["Echo", "A dotted quarter long. One drum hit in eight goes into it."],
      ["Rests", "Two times in three, the last eighth of every bar is silent. With the pauses of the arc, every part is muted three tenths of the time."]],
    why: [
      ["The first brief", "“full bloom (all layers locked in one consonant chord)”. The fast visitor locks every part to the same five steps."],
      ["Request for Quadrants 0.7", "“maybe C and D”. D was strange machines."],
      ["Request for Living LFO v4", "“full bloom is great, but maybe it doesn't change enough”"],
      ["Request for Living LFO v16", "“just as a chill break after a busy section”. Here it is the slow visitor: the parts leave one at a time."],
      ["Request for Living LFO v9", "“see how glag does some drum fills, and add them to the pool”. Here it is the seventh bar of every eight."]],
    from: [
      ["Living LFO", "Full bloom, at the same corner."],
      ["Glag", "Its progression called the fall, “each pulled to the next by a fifth”. Four of its six are here, with the VI made minor."],
      ["Glag", "The voice Grains, “the tape echo's own memory read back in short windows”, is the model. The crumbs are new code, from Quadrants stage 4."],
      ["Glag", "The Piano voice."],
      ["Likeness", "Philip Glass wrote music that grows by adding a note at a time."],
      ["TINY for Lich", "It has an Automaton, a KS drum and Shakers among its models. The code here is new."],
      ["Proposed", "The figure that adds up, the overtones, the cells, C Ionian at 100 BPM, and the gate."],
      ["Here before, left behind", "The two marimbas, on 14 steps, and a soft pad, until Quadrants 0.8."]] },
];
