// node build.js: site/index.html, app.js, qt1.js (names, pieces, the Harbor tuner's code reader), engines.js (the C code as WebAssembly and the worklet)
const fs=require('fs'),S=process.env.WORK+'/',R=f=>fs.readFileSync(f),src=R(S+'fw/quadrants/web/tuner_page.html','utf8').toString(),line=n=>{const i=src.indexOf('\nconst '+n);if(i<0)throw n;return src.slice(i+1,src.indexOf('\n',i+1))},until=(a,b)=>{const i=src.indexOf(a),j=src.indexOf(b,i);if(i<0||j<0)throw a;return src.slice(i,j+b.length)};
const FIX={};for(const f of fs.readdirSync(S+'fw/quadrants/web/tuner_fix'))FIX[f.slice(0,-5)]=JSON.parse(R(S+'fw/quadrants/web/tuner_fix/'+f));
const P=JSON.parse(R('pieces.json')),HN=Object.fromEntries(P.filter(p=>p.k==='A'&&!p.noir).map(p=>[p.set,p.name]));HN[9]='Doom strums and Bouncing';
/* reading QT1: the Harbor tuner's own tables and its own reader, cut out of its page */
const parts=`const parts = (s) => { const d = DESC[s & 15]; return d ? d[s > 15 ? 1 : 0].map(([name, type], q) => ({ q, name, type, desc: 1, key: \`ch\${q}(\${name})\` })) : [[0, "arp", "line"], [1, "drums", "drums"], [3, "pad", "chords"], [2, "texture", "tex"]].map(([q, key, type]) => ({ q, type, key })); };`;
const qt=`/* made by build.js */
const PIECES = ${JSON.stringify(P).replace(/\{"id"/g,'\n{"id"')};
/* the Harbor tuner's codes (QT1): its own tables and its own reader, taken from its page */
const QT = (() => {
const clamp = (x, a, b) => x < a ? a : x > b ? b : x, up = (n) => [...Array(n).keys()], Q4 = up(4);
${line('VOICE')}\n${line('AIR =')}\n${until('const KIT = {','};')}\n${line('TEX')}\n${until('const DESC = {','] };')}\n${line('F = [')}\n${line('both')}
let E = {};
${line('part')}\n${until('function write(','\n')}const FIX = ${JSON.stringify(FIX)};
${line('BIT').replace(/BIT = \{[^}]*\}, MUTE = 256, /,'').replace(/, Q5 = .*;/,';')}
${line('FR = ')}\n${line('roomOf')}\n${until('function writeRoom(','\n')}${line('fix ')}\n${line('fields')}\n${line('tunes')}
const fk = (t) => t.type === "drums" ? "k" : "v";
${parts}
const NAMES = {}; VOICE.forEach((n, i) => { NAMES[n.toLowerCase()] = i; }); AIR.forEach((n, i) => { if (i) NAMES[n.toLowerCase()] = 100 + i; });
const KITNO = {}; for (const k of Object.keys(KIT)) KITNO[KIT[k].toLowerCase()] = +k;
${until('function parse(l) {','\n}\n')}
const HN = ${JSON.stringify(HN)};
return { any: false, n: 0, tunes: (s) => tunes(s), has: (p) => p.k === "A" && !p.noir && touched(p.set), load(txt) { const ok = String(txt).split(/\\n+/).filter((l) => l.trim()).map(parse).filter(Boolean); E = {}; for (const g of ok) { delete E[g.s]; for (const q of Object.keys(g.out)) if (+q === 5) writeRoom(g.s, g.out[5]); else write(g.s, +q, g.out[q]); } if (ok.length) this.any = true; this.n++; return { n: ok.length, names: ok.map((g) => HN[g.s]), odd: ok.flatMap((g) => g.odd) }; } };
})();
`;
fs.writeFileSync('site/qt1.js',qt);
const w=f=>require('zlib').gzipSync(R(f),{level:9}).toString('base64'),work=R('cores.js').toString()+R('engine.js').toString()+'\nregisterProcessor("playlist", class extends AudioWorkletProcessor { constructor(o) { super(); this.p = new Player({ mods: o.processorOptions.mods, rate: sampleRate, post: (m) => this.port.postMessage(m) }); this.port.onmessage = (e) => this.p.cmd(e.data); this.z = new Float32Array(128); } process(_, o) { const L = o[0][0], R = o[0][1] || this.z; this.p.process(L, R); return true; } });\n';
fs.writeFileSync('site/engines.js',`/* made by build.js: the instruments' C code as WebAssembly, gzipped (a: side A, l and q: side C, b: the Sound bench), and the player that runs them */\nconst ENG = {\na: "${w(S+'fw/quadrants/web/buildt/tuner.wasm')}",\nl: "${w(S+'gg/firmware/living_lfo/tuner/build/l.wasm')}",\nq: "${w(S+'gg/firmware/living_lfo/tuner/build/q.wasm')}",\nb: "${w(S+'lab/lab.wasm')}",\nworklet: ${JSON.stringify(work)}\n};\n`);
for(const f of ['index.html','app.js'])fs.copyFileSync(f,'site/'+f);for(const f of fs.readdirSync('site'))console.log(f,fs.statSync('site/'+f).size);
