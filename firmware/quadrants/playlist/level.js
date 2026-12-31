// node level.js part of: each piece alone for SEC seconds: loudness, peaks, silences, work
const N=require('./node.js'),A=require('./ana.js'),fs=require('fs');const[k,of]=process.argv.slice(2).map(Number),SEC=+process.env.SEC||150;const P=JSON.parse(fs.readFileSync('raw.json')),mods=N.mods(),v=new N.Voice(mods,48000),out=[];
P.forEach((p,i)=>{if(i%of!==k)return;p={...p,bpm:p.bpm||80};v.begin(p,p.id);let mx=0,steps=0;while(!v.ready){const t=process.hrtime.bigint();v.work();mx=Math.max(mx,Number(process.hrtime.bigint()-t)/1e6);steps++}
 const n=Math.floor(SEC*375),L=new Float32Array(n*128),R=new Float32Array(n*128);let bpm=0,wb=0;const t0=Date.now();for(let j=0;j<n;j++){const t=process.hrtime.bigint();v.run();wb=Math.max(wb,Number(process.hrtime.bigint()-t)/1e6);L.set(v.L,j*128);R.set(v.R,j*128)}const ms=Date.now()-t0;if(p.k==='C')bpm=v.e.C.lsp[5];
 let pk=0,over=0;for(let j=0;j<L.length;j++){const a=Math.max(Math.abs(L[j]),Math.abs(R[j]));if(a>pk)pk=a}const all=A.lufs(L,R),th=[0,1,2].map(q=>+A.lufs(L.subarray(q*L.length/3,(q+1)*L.length/3),R.subarray(q*L.length/3,(q+1)*L.length/3)).toFixed(1)),b=A.blocks(L,R,48000,48000).map(x=>-.691+A.db(x));let q=0,ql=0;for(const x of b){q=x<all-25?q+1:0;ql=Math.max(ql,q)}
 // peak that is passed for only 0.02% of the time
 const s=new Float32Array(Math.ceil(L.length/16));for(let j=0;j<s.length;j++){let m=0;for(let z=j*16;z<j*16+16&&z<L.length;z++)m=Math.max(m,Math.abs(L[z]),Math.abs(R[z]));s[j]=m}s.sort();
 out.push({id:p.id,lufs:+all.toFixed(2),pk:+pk.toFixed(3),p2:+s[Math.floor(s.length*.9995)].toFixed(3),th,quiet:ql,max1s:+Math.max(...b).toFixed(1),steps,load:+mx.toFixed(1),x:+(SEC*1000/ms).toFixed(0),wb:+wb.toFixed(2),bpm});console.log(JSON.stringify(out.at(-1)))});
fs.writeFileSync(`lev${k}.json`,JSON.stringify(out));
