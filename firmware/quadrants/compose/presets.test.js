// each starting point for a minute and a half: level, peaks, load a half second at a time, silences -> node presets.test.js [name] [wav folder]
const T=require('./t.js'),{PRESETS}=require('./presets.js'),{SOUNDS}=require('./sounds.js'),TR=require('./trim.json'),ana=require('../playlist/ana.js');
const kind=(l,id)=>SOUNDS[id].t==='k'?'k':SOUNDS[id].t==='a'?(l===8?'p':'a'):l===2?'b':l===8?'h':'n';
exports.trimmed=p=>({g:{SEED:1,...p.g},l:p.l.map((o,l)=>o&&{...o,TRIM:TR[o.SND][kind(l,o.SND)]??0})});
if(require.main===module)for(const p of PRESETS){if(process.argv[2]&&process.argv[2]!==p.id&&process.argv[2]!=='all')continue;const half=[];let last=0,acc=0,bpm=[];const r=T.run(exports.trimmed(p),90,(w,i)=>{acc+=w.cx_now();if(i%50===49){half.push(acc/50);acc=0}if(i%100===0)bpm.push(Math.round(new Float32Array(w.memory.buffer,w.cx_state(),8)[4]))});
 const lu=ana.lufs(r.L,r.R),bl=[];for(let i=0;i<180;i++){let s=0;for(let k=0;k<24000;k++)s+=r.L[i*24000+k]**2;bl.push(10*Math.log10(s/24000+1e-12))}
 console.log(p.id.padEnd(9),'LUFS',lu.toFixed(1),'peak',r.pk.toFixed(2),'load',(r.avg*1.05).toFixed(1),'busiest half s',(Math.max(...half)*1.05).toFixed(1),'10 ms',(r.top*1.05).toFixed(0),'bad',r.bad,'\n   parts',r.part.join(' '),'space',r.space,'got',r.got.join(),'\n   level by 5 s',Array.from({length:18},(_,i)=>Math.round(bl.slice(i*10,i*10+10).reduce((a,b)=>a+10**(b/10),0)?10*Math.log10(bl.slice(i*10,i*10+10).reduce((a,b)=>a+10**(b/10),0)/10):-99)).join(' '),'\n   tempo',[...new Set(bpm)].join(' '));
 if(process.argv[3])T.wav(process.argv[3]+'/'+p.id+'.wav',r.L,r.R)}
