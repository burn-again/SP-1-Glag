// the 41 pieces: names, sliders, starts, keys and loads. node data.js -> pieces.json
const fs=require('fs'),S=process.env.WORK+'/';const{QDCore}=require('./node.js');
const KEYS=['C','D♭','D','E♭','E','F','F♯','G','A♭','A','B♭','B'],bits=h=>h.toString(2).padStart(4,'0'),corner=h=>[8,4,2,1].map(b=>h&b?1:0);
const mod=new WebAssembly.Module(fs.readFileSync(S+'fw/quadrants/web/buildt/tuner.wasm')),w=new QDCore({wasm:mod,rate:48000,vol:1,first:[]}).w,dec=new TextDecoder(),text=a=>{const u=new Uint8Array(w.memory.buffer);let e=a;while(u[e])e++;return dec.decode(u.slice(a,e))};
const P=[];
/* side A, as the Harbor tuner has it: 0110 and 0111 are the two descents, each of them two tracks */
const loadA={'0000':51.5,'0001':41.7,'0010':49.9,'0011':48.7,'0100':38.0,'0101':38.9,'1000':40.9,'1001':54.2,'1010':59.3,'1011':null,'1100':38.7,'1101':41.6,'1110':51.6,'1111':48.5};
for(let h=0;h<16;h++){const d=h===6||h===7,both=h===9||h===11,sc=d?text(w.qw_side_name(h+16,1)):text(w.qw_harbor(h,1)),k=d?w.qw_side_number(h+16,0):w.qw_harbor_number(h,0),bpm=d?w.qw_side_number(h+16,2):w.qw_harbor_number(h,2),name=d?text(w.qw_side_name(h+16,0)).split(',')[0]:h===9?'Bouncing':h===11?'Doom strums':text(w.qw_harbor(h,0));
 const base={k:'A',code:bits(h),name,key:KEYS[k%12]+' '+sc,root:k%12,scale:sc,bpm,f:corner(h),seed:7,stop:h===9?2:h===11?-2:0,load:loadA[bits(h)]??null,set:h===11?9:h};
 P.push({id:'a'+bits(h),...base,...(both?{two:h===9?'a1011':'a1001'}:d?{two:'a'+bits(h)+'d'}:{})});
 if(d)P.push({id:'a'+bits(h)+'d',...base,name:name+', dark half',stop:-2,dark:1,set:h+16,two:'a'+bits(h)});
 /* City pop's rocker goes down to noir, a band of its own in the relative minor at 72 % of the tempo */
 if(h===14){P.at(-1).two='a1110n';P.push({id:'a1110n',...base,name:name+', noir half',key:'E minor',root:4,scale:'minor',bpm:78,stop:-1,noir:1,load:61,two:'a1110'})}}
/* side C: the settings of the thirteen codes, as the tuner's own page gave them */
const st=JSON.parse(fs.readFileSync(''+process.env.REPO+'/firmware/quadrants/sidec/settings.json')),CK=["D Dorian","","E Lydian","F♯ altered","E minor","A minor pentatonic","F hirajoshi","A♭ Mixolydian ♭6","C♯ Phrygian dominant","B♭ minor","F♯ minor","B Lydian","G minor","E Hungarian minor","E♭ major","D♭ major"],loadC={'0000':44,'0010':39.6,'0011':38.9,'0100':52.4,'0101':37,'0110':37.3,'0111':38,'1000':40.2,'1001':42.5,'1010':45,'1011':44.3,'1100':40.2,'1111':50.1},pc=s=>['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'].indexOf(s)>=0?['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'].indexOf(s):s==='D♭'?1:-1;
for(const b of Object.keys(st).sort()){const h=parseInt(b,2),{name,...go}=st[b];go.at=0;P.push({id:'c'+b,k:'C',code:b,name:name[0].toUpperCase()+name.slice(1),key:CK[h],root:pc(CK[h].split(' ')[0]),scale:CK[h].slice(CK[h].indexOf(' ')+1),bpm:0,f:corner(h),stop:go.k,load:loadC[b],go});
 /* Full bloom crosses to v23's noir at 1/4 and 1/8: the relative minor, eighths at 70 */
 if(h===15){const c=P.at(-1);c.two='c1111n';P.push({...c,id:'c1111n',name:c.name+', noir half',key:'B♭ minor',root:10,scale:'minor',bpm:70,stop:-2,pre:38,load:47.5,two:'c1111',go:{...go,k:-2}})}}
/* the ten starred settings of the Sound bench */
const B=JSON.parse(require('child_process').execFileSync('node',['-e',`const E=require('${S}four/eng.js');const w=E.born();console.log(JSON.stringify(E.C.map((c,j)=>{E.load(w,j+1);const g=i=>w.lab_get(i);return{name:c.name,rig:c.rig,sets:c.sets,root:g(113),sc:g(114),bpm:g(112),stop:g(125),f:[121,122,123,124].map(g)}})))`]));
const SC=['Dorian','minor','Phrygian','Lydian','pentatonic','insen','hirajoshi','major','harmonic minor','in'],LD=[53,57,70,61,37,77,89,77,55,44];
B.forEach((c,j)=>P.push({id:'n'+(j+1),k:'B',code:'',name:c.name,key:KEYS[c.root%12]+' '+SC[c.sc],root:c.root%12,scale:SC[c.sc],bpm:c.bpm,f:c.f.map(v=>+v.toFixed(3)),stop:c.stop,load:LD[j],rig:c.rig,sets:c.sets}));
for(const p of P)p.g=1;fs.writeFileSync('raw.json',JSON.stringify(P));console.log(P.length);for(const p of P)console.log(p.id,p.name,'|',p.key,p.root,p.bpm,p.stop,p.load,p.two||'');
