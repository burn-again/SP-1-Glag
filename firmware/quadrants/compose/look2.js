// node look2.js PART: the paths look.js leaves out
const {chromium}=require('playwright'),http=require('http'),fs=require('fs'),path=require('path'),part=process.argv[2];
(async()=>{
 fs.mkdirSync(__dirname+"/shots",{recursive:true});process.chdir(__dirname);const srv=http.createServer((q,r)=>{const f=path.join(__dirname,'site',q.url==='/'?'index.html':q.url.split('?')[0]);if(!fs.existsSync(f)){r.writeHead(404);return r.end()}r.writeHead(200,{'content-type':f.endsWith('.html')?'text/html':'text/javascript'});fs.createReadStream(f).pipe(r)}).listen(0);
 const b=await chromium.launch({args:['--autoplay-policy=no-user-gesture-required']}),c=await b.newContext({viewport:{width:360,height:740},colorScheme:'dark'}),p=await c.newPage(),err=[],url='http://127.0.0.1:'+srv.address().port+'/';
 p.on('pageerror',e=>err.push('page: '+e.message));p.on('console',m=>m.type()==='error'&&!/fonts|ERR_/.test(m.text())&&err.push('console: '+m.text()));
 const T=s=>p.evaluate(s=>document.getElementById(s).innerText.replace(/\s*\n\s*/g,' | '),s),ready=async()=>{await p.waitForTimeout(500);await p.waitForFunction(()=>/%/.test(document.getElementById('big').textContent),null,{timeout:20000});await p.waitForTimeout(1300)};
 if(part==='db')await p.addInitScript(()=>{const m=JSON.parse(localStorage.getItem('mock')||'{}');let f;const snap=()=>({docs:Object.entries(m).map(([id,d])=>({id,data:()=>d})),metadata:{fromCache:false,hasPendingWrites:false}});window.claude={use:async()=>({collection:()=>({onSnapshot(g){f=g;setTimeout(()=>g(snap()),50)}}),doc:k=>({set:async v=>{m[k.split('/')[1]]=v;localStorage.setItem('mock',JSON.stringify(m));f(snap())}})})}});
 await p.goto(url);await ready();
 if(part==='fit'){
  // a heavy piece: the hall, filters everywhere, dear voices
  const res=await p.evaluate(()=>{const g=[172,2,0,13,2,0,0,.5,1,0,2,.5,.2,6,.4,.4,0,0,.6,.7,1,0],k=(s,t)=>[s,t,-3,0,2,.5,.4,.3,0,0,.5,.5,.5,.5,0,0,0,0,0].join(',');return 'HC1|'+g.join(',')+'|0:'+k(200,1)+'|2:'+k(2,7)+'|3:'+k(4,1)+'|4:'+k(46,2)+'|5:'+k(57,10)+'|6:'+k(7,6)+'|8:'+k(58,1)});
  await p.fill('#cd',res);await p.click('#ld button');await ready();console.log('before',await T('big'),await T('fit'));await p.click('#mk');await p.waitForFunction(()=>/^(Changed|Nothing)/.test(document.getElementById('why').textContent),null,{timeout:60000});await ready();console.log('after',await T('big'),await T('fit'),'\n ',await T('why'));await p.click('#undo');await ready();console.log('undone',await T('big'));
 }
 if(part==='deal'){let o=[0,0,0],top=[];for(let i=0;i<28;i++){await p.click('#deal');await p.waitForTimeout(350);await p.waitForFunction(()=>true);await ready();const f=await T('fit');o[/should fit/.test(f)?0:/tight/.test(f)?1:2]++;top.push((await T('big'))+(/no place/.test(await T('parts'))?'!noplace':''))}console.log('deals: fit',o[0],'tight',o[1],'too much',o[2],top.join(' '))}
 if(part==='db'||part==='keep'){
  await p.click('#pre button:nth-child(3)');await ready();await p.fill('#nm','<b>One</b>');await p.click('#sv button');await p.fill('#nm','<b>One</b>');await p.click('#sv button');await p.waitForTimeout(300);console.log(await T('kept'),'|',await T('where'));
  await p.click('#kept li:first-child [data-d]');console.log(await T('said'));await p.click('#ret');console.log(await T('said'));await p.click('#kept li:last-child [data-d]');const big=await T('big');
  await p.reload();await ready();console.log('after reload:',await T('kept'),'|',big,await T('big'),'|',await T('why'));
 }
 if(part==='all'){
  await p.click('#go');await p.waitForTimeout(800);
  for(let i=1;i<=8;i++){await p.click(`#pre button:nth-child(${i})`);await p.waitForTimeout(1600);console.log(await p.evaluate(()=>document.querySelector('#pre [aria-pressed=true]').textContent),'|',await T('now'),'|',await T('big'),/no place/.test(await T('parts'))?'NO PLACE':'')}
  // every trick on every line that has a sound, every form and tempo: no errors, and the editor draws
  let n=0;for(let l=0;l<10;l++){await p.evaluate(l=>{const e=document.getElementById('r'+l);if(e.getAttribute('aria-expanded')!=='true')e.click();document.getElementById('px').click()},l);const o=await p.evaluate(()=>document.getElementById('trk')?[...document.getElementById('trk').options].map(o=>o.value):[]);for(const v of o){await p.selectOption('#trk',v);n++;const w=await p.evaluate(()=>document.documentElement.scrollWidth);if(w>360)console.log('wide',l,v,w);if(/undefined|NaN/.test(await T('ed')))console.log('BAD TEXT',l,v)}}
  for(const v of [0,1,2,3,4,5]){await p.evaluate(()=>document.querySelectorAll('#all details').forEach(d=>d.open=true));await p.selectOption('#gFORM',String(v));await p.selectOption('#gTEMPO',String(v));await p.waitForTimeout(150);if(/undefined|NaN/.test(await T('all')))console.log('BAD TEXT form',v);await p.screenshot({path:`shots/form${v}.png`})}
  console.log('tricks tried',n);await p.screenshot({path:'shots/360-full.png',fullPage:true});
 }
 console.log(part,'errors',JSON.stringify(err));await b.close();srv.close();
})().catch(e=>{console.log(part,'FAILED',e.message.slice(0,400));process.exit(1)});
