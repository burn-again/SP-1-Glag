const fs=require('fs');module.exports=new Function(fs.readFileSync(__dirname+'/cores.js','utf8')+fs.readFileSync(__dirname+'/engine.js','utf8')+';return{QDCore,TCore,BenchCore,Voice,Glue,Player,GLUES}')();
const S=process.env.WORK+'/',M=f=>new WebAssembly.Module(fs.readFileSync(f));
module.exports.mods=()=>({a:M(S+'fw/quadrants/web/buildt/tuner.wasm'),l:M(S+'gg/firmware/living_lfo/tuner/build/l.wasm'),q:M(S+'gg/firmware/living_lfo/tuner/build/q.wasm'),b:M(S+'lab/lab.wasm')});
