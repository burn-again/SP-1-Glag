// the trims that bring every sound to the same loudness in each kind of place, and what it costs there -> trim.json, cost.json
const fs=require('fs'),TO={b:-24,n:-26,h:-29,k:-25,a:-34,p:-34};
const old=fs.existsSync(__dirname+'/trim.json')?JSON.parse(fs.readFileSync(__dirname+'/trim.json')):{},t={},c={};let off=[];
for(const i of [0,1,2,3])for(const [id,k,lu,cost,pk,bad,got] of JSON.parse(fs.readFileSync(__dirname+'/build/m'+i+'.json'))){const o=old[id]?.[k]??0,room=k==='k'?o+20*Math.log10(.4/Math.max(pk,.001)):99;/* (a kit's kick stays under the ceiling) */(t[id]??={})[k]=lu<-90?0:+Math.max(-24,Math.min(12,room,o+TO[k]-lu)).toFixed(1);(c[id]??={})[k]=+cost.toFixed(1);if(bad||got<1||lu<-90||Math.abs(TO[k]-lu)>2)off.push(id+k+' '+lu+' '+t[id][k]+(bad?' bad':'')+(got<1?' none':''))}
fs.writeFileSync(__dirname+'/trim.json',JSON.stringify(t));fs.writeFileSync(__dirname+'/cost.json',JSON.stringify(c));console.log(off.length,'not within 2 dB:',off.slice(0,60).join(', '));
