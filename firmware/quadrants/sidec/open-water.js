const H=[{"key":"D Dorian","bpm":90,"parts":[null,null,["rain",2,5.0],["hum",6,9.4]],"c":[50,"SWELL","OPENS","UNGATED","E1"],"arp":"0","kit":"0"},{"key":"E Phrygian","bpm":52,"parts":[null,null,null,["irons",7,6.8]],"c":[50,"SWELL","CLOSES","UNGATED","E2D"],"arp":"0","kit":"0"},{"key":"B Lydian","bpm":60,"parts":[null,null,["box",4,3.5],["saws",17,12.0]],"c":[50,"SWELL","STILL","UNGATED","E2"],"arp":"0","kit":"0"},{"key":"E Aeolian","bpm":48,"parts":[null,null,["frozen",3,5.0],["choir",8,8.4]],"c":[50,"BACKWARDS","CLOSES","UNGATED","E2"],"arp":"0","kit":"0"},{"key":"G Dorian","bpm":92,"parts":[null,["turning",4,8.6],null,null],"c":[54,"HOLD","STILL","UNGATED","E8D"],"arp":"0","kit":"16, 7, 12"},{"key":"D Phrygian","bpm":96,"parts":[null,["ratchets",0,8.7],null,null],"c":[50,"STAB","SNAP","THREES","E8"],"arp":"0","kit":"16, 11, 7"},{"key":"A minor pentatonic","bpm":74,"parts":[null,["hands",9,5.7],["haze",1,5.0],["stabs",4,6.6]],"c":[56,"STAB","SNAP","UNGATED","E4D"],"arp":"0","kit":"16, 16, 16"},{"key":"D Aeolian","bpm":70,"parts":[null,["noises",7,6.0],["haze",1,5.0],["reed",11,8.3]],"c":[52,"HOLD","CLOSES","THREES","E2"],"arp":"0","kit":"16, 16, 12"},{"key":"A Dorian","bpm":96,"parts":[["loops",0,8.4],null,null,null],"c":[50,"HOLD","SNAP","UNGATED","E8D"],"arp":"16, 7, 5","kit":"0"},{"key":"B Aeolian","bpm":69,"parts":[["falls",16,12.0],null,null,["bows",13,8.4]],"c":[50,"HOLD","CLOSES","UNGATED","E4D"],"arp":"0","kit":"0"},{"key":"D Ionian","bpm":76,"parts":[["pair",1,6.9],null,["frozen",3,5.0],["strings",2,10.9]],"c":[50,"BREATH","WAVE","UNGATED","E4D"],"arp":"12, 12, 12","kit":"0"},{"key":"B Aeolian","bpm":69,"parts":[["falls",16,12.0],null,null,["bows",13,8.4]],"c":[50,"HOLD","CLOSES","UNGATED","E4D"],"arp":"0","kit":"0"},{"key":"E Aeolian","bpm":96,"parts":[["thumbs",4,5.7],["skins",5,5.0],null,null],"c":[50,"STAB","SNAP","EIGHTHS","E8D"],"arp":"12, 12, 12","kit":"12, 12, 12"},{"key":"A Aeolian","bpm":104,"parts":[["relay",13,8.7],["rungled",6,6.8],null,["turns",16,8.6]],"c":[50,"STAB","SNAP","UNGATED","E4"],"arp":"8, 8, 8","kit":"16, 16, 16"},{"key":"G Ionian","bpm":108,"parts":[["guitar",14,12.0],["machine",10,4.4],null,["comp",5,5.2]],"c":[58,"STAB","SNAP","OFFBEATS","E8"],"arp":"16, 16, 16","kit":"16, 16, 16"},{"key":"C Ionian","bpm":100,"parts":[["adding",15,6.9],["cells",8,4.3],["grains",0,5.0],["tones",15,8.6]],"c":[50,"BREATH","WAVE","FIVES","E4D"],"arp":"12, 12, 12","kit":"16, 16, 16"}];
/* the plan's rules, shared by the check and the page */
const FLOOR=33.4,GLUE={E:['Echo swell',0],X:['Remix',0],S:['Echo slice',1.4],F:['Frozen chords',4],V:['Frozen reverb',5.3],G:['Grains',7],H:['Tape haze',7.5]};
const EDGE={'0-8':'S','1-9':'S','2-10':'E','3-11':'V','4-12':'X','5-13':'G','6-14':'E','7-15':'H','0-4':'E','1-5':'S','2-6':'E','3-7':'H','8-12':'X','9-13':'S','10-14':'F','11-15':'G','0-2':'V','1-3':'V','4-6':'H','5-7':'H','8-10':'F','12-14':'F','13-15':'G','0-1':'V','2-3':'V','4-5':'S','6-7':'E','8-9':'S','10-11':'V','12-13':'X','14-15':'G'};
const SIG=[3,3,2,3,1,1,3,3,0,0,0,0,0,0,0,0];            /* a harbor's best-known part: the last to leave */
const OWN=[[0],[1],[3,2],[]];
const wild=x=>4*x*(1-x), ceil=x=>66;
function trip(H,h,i){
 const d=h^(8>>i);if((h|2)===11&&(d|2)===11)return null;
 const g=EDGE[Math.min(h,d)+'-'+Math.max(h,d)],p=H[h].parts,q=H[d].parts;
 const all=[0,1,2,3].filter(k=>p[k]||q[k]),own=OWN[i].filter(k=>all.includes(k));
 const alone=p.filter(Boolean).length===1&&own.includes(SIG[h])&&!q[SIG[h]]; if(alone)own.splice(own.indexOf(SIG[h]),1);   /* its only part: something else comes first */
 const rest=all.filter(k=>!own.includes(k)&&k!==SIG[h]).sort((a,b)=>(p[b]?1:0)-(p[a]?1:0)),last=!alone&&own.includes(SIG[h])||!all.includes(SIG[h])?[]:[SIG[h]];
 const order=[...own,...rest,...last],n=order.length,at={};
 order.forEach((k,j)=>at[k]=n<2?0.5:0.38+j*(0.86-0.38)/(n-1));
 return {h,d,i,g,p,q,order,at,n};}
/* who plays at x: a part from home, one from ahead, or a melting one; what it costs; who takes turns */
function look(t,x){
 const tape='FGH'.includes(t.g),w=wild(x),glue=w>0.75,on=[];
 for(const k of t.order){const old=x<t.at[k],v=old?t.p[k]:t.q[k];if(!v)continue;if(k===2&&glue&&tape)continue;on.push({k,name:v[0],c:v[2],home:old});}
 let c=FLOOR+(glue?GLUE[t.g][1]:0)+on.reduce((s,v)=>s+v.c,0),turns=0;const raw=c;
 const by=[...on].sort((a,b)=>b.c-a.c);
 while(c>ceil(x)&&turns<by.length-1){turns++;c-=by[turns].c;by[turns].turn=by[0].turn=true;}
 return {on,glue,cost:c,raw,turns};}
const NAME=['Room tone','Hammer room','Off-world','Doom','Rotating kit','Cut-up kit','Dub','Heavy dub','Clashing loops','Bouncing','Lush arps','Doom strums','Bells and skins','Parts taking turns','City pop','Everything'];
const PLAYER={hum:'Hum',rain:'Rain',irons:'Bowed iron',saws:'Wide saws',box:'Music box',choir:'Choir',frozen:'Frozen chords',turning:'Rotating kit',ratchets:'Ratchets and zaps',hands:'Hands on skins',stabs:'Dub chords',haze:'Tape haze',noises:'Shaped noise',reed:'Melodica',loops:'Clashing loops',falls:'Falling strum',bows:'Low bows',pair:'Two players',strings:'Strings',thumbs:'Thumb pianos',skins:'Skins',relay:'Handed-on tune',rungled:'Rungler drums',turns:'Chords in turn',guitar:'Guitar',machine:'Clean machine',comp:'Chord chops',adding:'Piano, adding up',cells:'Cells',grains:'Grains',tones:'Overtones'};
/* each crossing: from the harbor with the slider down to the one with it up, and back */
const TALE={
'0-8':["The hum's long notes are cut into loops of 16, 7 and 5 steps that slip against each other.","The loops stretch and drop an octave until they are the hum's long notes, with rain around them."],
'1-9':["Each hammer blow starts to bounce, and the bounces pick up notes.","The bounces slow down, lose their pitch and come back as single blows."],
'2-10':["The music box answers itself in the echo until two players are weaving.","The two players thin out to one, and it plays like a music box."],
'3-11':["The choir's chord is spread out, note by note, into a strum running backwards.","The strum's notes pile up until they are one held choir chord."],
'4-12':["The thumb pianos take over the kit's turning pattern, step for step.","The thumb pianos get shorter and drier until their pattern is only drums."],
'5-13':["The drum fills trade bars with a quick tune, and the tune gets the longer turns.","The tune's runs break into the same twos, threes and fours as the drum fills."],
'6-14':["The dub chords' echoes turn into a guitar, playing in the echo's own rhythm.","The guitar drops out note by note, and its echoes carry the rhythm on."],
'7-15':["The slow tape speeds up into small bright pieces, and a piano line grows out of them.","The pieces slow to half speed and an octave down until they are tape haze."],
'0-4':["Raindrops fall onto the beat and harden into hats and ghost notes.","The hits get softer and longer and drift off the beat until they are rain."],
'1-5':["One blow splits into two, three, then four, until it is a drum fill.","The fills lose hits until one heavy blow is left, with a long tail."],
'2-6':["The chords are thrown into the echo, and the repeats become the beat.","The drums sink into the echo, and its repeats keep the pulse under the wide saws."],
'3-7':["The choir starts to pulse, and the pulse turns into one heavy drum a bar.","The drum rings longer each bar until it is the choir's swell."],
'8-12':["Soft skins land exactly where the loops' notes are, then find steps of their own.","The skins fade into accents on the loops, which keep the rhythm."],
'9-13':["The bouncing notes turn into drum rolls, and the parts start taking turns.","The rolls turn back into notes that bounce to a stop."],
'10-14':["The strings are chopped in the drum machine's pattern before any drum is heard.","The beat goes, but its pattern stays as a pulse in the strings."],
'11-15':["The strum scatters into small pieces that fall into a drum pattern.","The drums break into pieces that fall together into one slow strum."],
'0-2':["The hum and rain freeze into one wide chord, and a music box starts over it.","The wide chord narrows to a hum, and its air turns into rain."],
'1-3':["The ring after each blow is held until it sings like a choir.","The choir gets shorter and harder until only the blows ring."],
'4-6':["The drums' echo is held until it is a chord, then cut into stabs.","The stabs get shorter and drier until they are just hits in the pattern."],
'5-7':["The fills fall to half speed, an octave down, into slow tape and a melodica.","The melodica breaks into repeats that speed up into drum fills."],
'8-10':["The loops' notes last longer and longer until they overlap as strings.","The strings are cut into single notes, each loop at its own length."],
'12-14':["The thumb pianos' ring is caught and played back on the off-beats as chords.","The chords shrink to single plucks that fall into the thumb pianos' pattern."],
'13-15':["The turns start to overlap until everyone plays at once, in small pieces.","The parts stop overlapping and start to answer each other."],
'0-1':["The room gets bigger and emptier, and the hum breaks into single blows.","The blows come closer and softer until they blur into a hum."],
'2-3':["The wide chord sinks and starts to swell backwards into each change.","The backwards swells open out into one steady, wide chord."],
'4-5':["The pattern turns faster and faster until single hits repeat.","The repeats open up into a pattern that turns one step at a time."],
'6-7':["More and more goes into the echo, longer each time, until the beat is half as fast.","The echo shortens, and the beat comes forward, close and dry."],
'8-9':["The loops shrink until they bounce.","The bounces even out into loops that slip against each other."],
'10-11':["The two players fall together into one strum, with silence around it.","The strum opens out into two players who fill the silence."],
'12-13':["The parts stop weaving and start to answer each other.","The answers overlap until they weave."],
'14-15':["Pauses open, and in each one a piece of the last bar comes back.","The pauses close, and a steady groove takes over."]};
const DIR=[['F1 Notes','Notes grow out of what already rings: an echo, or the top of the chord.','Notes get longer, lower and fewer until they are part of the pad or the hum.'],
['F2 Breaks','The groove comes before the drums: as gaps in the pad and accents in the notes. Then the real hits.','Hits get longer and darker and sink into the echo. The groove stays, as the pulse of whatever is left.'],
['F3 Pads','The room holds on to what is played until it is a chord.','The chord thins to its root, then lives only in the echo and the room. Everything gets closer and drier.'],
['F4 Drama','Pauses open, and something happens in each: a repeat, a backwards swell, a frozen tail.','The pauses close, and the same energy becomes one slow, steady swell.']];
const MX=[['F1 Notes','The lines slip against each other and climb or fall by octaves, always in key','Drums leave gaps where the notes are busy','The filter opens as the notes rise','Busy notes shorten the echo, sparse ones lengthen it'],
['F2 Breaks','Notes move onto the hits or between them','The kit turns a step, and drifts to half time and back','The chord is cut in the groove’s pattern','More hits are thrown into the echo'],
['F3 Pads','Notes get longer and darker and overlap','Hits ring longer and softer, with more room','The chord turns over, opens and closes, and freezes','Pauses fill with a tail instead of silence'],
['F4 Drama','Notes jump an octave or fall to half speed','Drums drop out and come back turned','Chords swell backwards into the next one','The echo feeds back, repeats a slice, and the pauses widen']];
const ENVN={SWELL:[2.5,4],HOLD:[.3,1.5],STAB:[.01,.25],BREATH:[1,2],BACKWARDS:[2,.25]},FIL={STILL:'still',SNAP:'snaps shut',CLOSES:'closes slowly',OPENS:'opens slowly',WAVE:'waves'},ECHO={E4D:'dotted quarter',E2:'half note',E2D:'dotted half',E1:'whole bar',E1X2:'two bars',E8:'eighth',E8D:'dotted eighth',E4:'quarter'},GATE={UNGATED:'none',THREES:'threes',EIGHTHS:'eighths',OFFBEATS:'off-beats',FIVES:'fives'};
