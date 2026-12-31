// takes the two tuner pages' own driver classes as they are; only what this page needs differently is changed, each change checked
const fs=require('fs'),S=process.env.WORK+'/';
const rep=(s,a,b)=>{if(s.split(a).length!==2)throw Error('not once: '+a);return s.replace(a,()=>b)};
let q=fs.readFileSync(S+'fw/quadrants/web/tuner_page.html','utf8');q=q.slice(q.indexOf('class QDCore'),q.indexOf('const WORKLET')).trim();
q=rep(q,'this.mod = new WebAssembly.Module(o.wasm);','this.mod = o.wasm;');
let t=fs.readFileSync(S+'gg/firmware/living_lfo/tuner/core.js','utf8');t=t.slice(t.indexOf('class TCore'),t.indexOf('/* Geiger',t.indexOf('class TCore'))>0?undefined:undefined).trim();
t=rep(t,'new WebAssembly.Instance(new WebAssembly.Module(b), {}).exports','new WebAssembly.Instance(b, {}).exports');
const m=t.match(/const c = [^\n]*\n\s*l\.lw_faders\(\.\.\.c\);/);console.log(m&&m[0]);
t=rep(t,'l.lw_faders(...c);','l.lw_faders(...(this.fv || c));');
t=t.split('k > 0.94').join('k > this.top').split('0.94 / k').join('this.top / k');t=rep(t,'this.g = 0; this.vol = o.vol;','this.g = 0; this.vol = o.vol; this.top = o.top || 0.94;');console.log(t.split('this.top').length-1);
fs.writeFileSync('cores.js','/* made by mkcore.js: the drivers of the Harbor tuner and the Side C tuner, unchanged but for ready-made modules and sliders that can move */\n'+q+'\n'+t+'\n');console.log(q.length,t.length);
