// how loud and how expensive each sound is, in each kind of place it can go: node measure.js <part> <parts>  -> build/m<part>.json
const T=require('./t.js'),{SOUNDS}=require('./sounds.js'),fs=require('fs');
const ana=require('../playlist/ana.js');
const jobs=[];const L=(l,o)=>{const a=Array(10).fill(null);a[l]={ALWAYS:1,...o};return a};const g={BPM:96,CHORDS:3,CSPEED:2,ELEV:0,RLEV:.25,ECHO:0,SEED:3};
for(const id in SOUNDS){const s=SOUNDS[id],i=+id;
 if(s.t==='k')jobs.push([i,'k',L(0,{SND:i,TRICK:6,D0:.6,D1:.6}),0]);
 if(s.t==='a')jobs.push([i,'a',L(9,{SND:i,TRICK:1,D0:.3,D2:0}),9]);
 if(s.t==='v'){jobs.push([i,'b',L(2,{SND:i,TRICK:7,D0:.4,D1:.4,D2:0}),2]);jobs.push([i,'n',L(5,{SND:i,TRICK:10,D1:.5}),5]);if(i<900||i>901)jobs.push([i,'h',L(8,{SND:i,TRICK:1,D0:.7,D1:0,D2:0}),8]);}}
for(const id of [400,700,701,702,703,704,705,706,800,801,802,803,920,921,922,923,924,925])jobs.push([id,'p',L(8,{SND:id,TRICK:1,D0:.3,D2:0}),8]);
/* ONLY=900,901: these alone, and the rest stay as they were */
const only=process.env.ONLY&&process.env.ONLY.split(',').map(Number);if(only)for(let i=jobs.length;i--;)if(!only.includes(jobs[i][0]))jobs.splice(i,1);
const [a,n]=process.argv.slice(2).map(Number),out=[],trim=fs.existsSync(__dirname+'/trim.json')?JSON.parse(fs.readFileSync(__dirname+'/trim.json')):{};
const mate={SND:3,TRICK:10,D1:.6,ALWAYS:1,DB:-8},base=T.run({g,l:L(3,mate)},14),needs=id=>id===800||id===801||id===803,hears=id=>id===924||id===925,quiet={SND:232,TRICK:7,ALWAYS:1,DB:-30};
jobs.forEach((j,k)=>{if(k%n!==a)return;if(trim[j[0]]&&trim[j[0]][j[1]]!=null)j[2][j[3]].TRIM=trim[j[0]][j[1]];if(needs(j[0]))j[2][3]=mate;if(hears(j[0]))j[2][0]=quiet;/* (drums only it can hear) */const r=T.run({g,l:j[2]},14);if(needs(j[0]))for(let i=0;i<r.L.length;i++){r.L[i]-=base.L[i];r.R[i]-=base.R[i]}const lu=ana.lufs(r.L,r.R);out.push([j[0],j[1],+lu.toFixed(1),r.part[j[3]],+r.pk.toFixed(3),r.bad,r.got[j[3]],+(r.top-r.avg).toFixed(1)])});
fs.writeFileSync(__dirname+'/build/m'+a+'.json',JSON.stringify(out));
