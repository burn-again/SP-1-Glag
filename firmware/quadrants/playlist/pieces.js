// raw.json + lev*.json -> pieces.json: the level of each, and side C's tempo
const fs=require('fs'),T=-19,P=JSON.parse(fs.readFileSync('raw.json')),M={};for(const k of [0,1,2,3,4])for(const x of JSON.parse(fs.readFileSync(`lev${k}.json`)))M[x.id]=x;
for(const p of P){const m=M[p.id];let b=p.pre?p.bpm:m.bpm||p.bpm;while(b<34)b*=2;p.bpm=Math.round(b);const g=Math.min(Math.pow(10,(T-m.lufs)/20),.85/m.p2);p.g=+g.toFixed(3);if(p.id==='c0111')p.lead=30;if(p.id==='c0110')p.lead=20;if(g<Math.pow(10,(T-m.lufs)/20)*.95)console.log('held back',p.id,(m.lufs+20*Math.log10(g)).toFixed(1))}
fs.writeFileSync('pieces.json',JSON.stringify(P));console.log(P.map(p=>p.id+' '+(20*Math.log10(p.g)).toFixed(1)+' '+p.bpm).join(', '));
