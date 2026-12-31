const T=require('./t.js'),{PRESETS}=require('./presets.js'),{trimmed}=require('./presets.test.js');
const p=PRESETS.find(p=>p.id===process.argv[2]),q=trimmed(p);const solo=process.argv[3];if(solo)q.l=q.l.map((o,l)=>solo.split(',').includes(''+l)?o:null);
const r=T.run(q,+process.argv[4]||90);const a=[];for(let i=0;i<r.L.length/480;i++){let m=0;for(let k=0;k<480;k++)m=Math.max(m,Math.abs(r.L[i*480+k]),Math.abs(r.R[i*480+k]));a.push([m,i/100])}a.sort((x,y)=>y[0]-x[0]);console.log(process.argv.slice(2).join(' '),a.slice(0,6).map(x=>x[0].toFixed(2)+'@'+x[1]).join(' '));
