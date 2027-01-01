// node look2.js PART: the paths look.js leaves out
const {chromium}=require('playwright'),http=require('http'),fs=require('fs'),path=require('path'),part=process.argv[2];
(async()=>{
 fs.mkdirSync(__dirname+"/shots",{recursive:true});process.chdir(__dirname);
 const srv=http.createServer((q,r)=>{const f=path.join(__dirname,'site',q.url==='/'?'index.html':q.url.split('?')[0]);if(!fs.existsSync(f)){r.writeHead(404);return r.end()}r.writeHead(200,{'content-type':f.endsWith('.html')?'text/html':'text/javascript'});fs.createReadStream(f).pipe(r)}).listen(0);
 const b=await chromium.launch({args:['--autoplay-policy=no-user-gesture-required']}),c=await b.newContext({viewport:{width:360,height:740},colorScheme:'dark'}),p=await c.newPage(),err=[],url='http://127.0.0.1:'+srv.address().port+'/';
 p.setDefaultTimeout(8000);p.on('pageerror',e=>err.push('page: '+e.message));p.on('console',m=>m.type()==='error'&&!/fonts|ERR_/.test(m.text())&&err.push('console: '+m.text()));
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
  await p.evaluate(()=>document.getElementById('g-new').open=true);await p.click('#p-forest');await ready();await p.fill('#nm','<b>One</b>');await p.click('#sv button');await p.fill('#nm','<b>One</b>');await p.click('#sv button');await p.waitForTimeout(300);console.log(await T('kept'),'|',await T('where'));
  await p.click('#kept li:first-child [data-d]');console.log(await T('said'));await p.click('#ret');console.log(await T('said'));await p.click('#kept li:last-child [data-d]');const big=await T('big');
  await p.reload();await ready();console.log('after reload:',await T('kept'),'|',big,await T('big'),'|',await T('why'));
 }
 if(part==='all'){
  await p.click('#go');await p.waitForTimeout(800);
  await p.evaluate(()=>document.querySelectorAll('#starts details').forEach(d=>d.open=true));for(const id of await p.evaluate(()=>[...document.querySelectorAll('#starts [data-p]')].map(b=>b.id))){await p.click('#'+id);await p.waitForTimeout(1300);console.log(await p.evaluate(()=>document.querySelector('#starts [aria-pressed=true]').textContent),'|',await T('now'),'|',await T('big'),/no place/.test(await T('parts'))?'NO PLACE':'')}
  // every trick on every line that has a sound, every form and tempo: no errors, and the editor draws
  let n=0;for(let l=0;l<10;l++){await p.evaluate(l=>{const e=document.getElementById('r'+l);if(e.getAttribute('aria-expanded')!=='true')e.click();document.getElementById('px').click()},l);const o=await p.evaluate(()=>document.getElementById('trk')?[...document.getElementById('trk').options].map(o=>o.value):[]);for(const v of o){await p.selectOption('#trk',v);n++;const w=await p.evaluate(()=>document.documentElement.scrollWidth);if(w>360)console.log('wide',l,v,w);if(/undefined|NaN/.test(await T('ed')))console.log('BAD TEXT',l,v)}}
  for(const v of [0,1,2,3,4,5,6]){await p.evaluate(()=>document.querySelectorAll('#all details').forEach(d=>d.open=true));await p.selectOption('#gFORM',String(v));await p.selectOption('#gTEMPO',String(v%6));await p.selectOption('#gAROUND',String(v%3));await p.selectOption('#gHAND',String(v%5));if(await p.$('#gFX'))await p.selectOption('#gFX',String(v%3));if(await p.$('#gETYPE'))await p.selectOption('#gETYPE',String(v%2));await p.waitForTimeout(150);if(/undefined|NaN/.test(await T('all')))console.log('BAD TEXT form',v);await p.screenshot({path:`shots/form${v}.png`})}
  console.log('tricks tried',n);await p.screenshot({path:'shots/360-full.png',fullPage:true});
 }
 if(part==='echo'){
  // the pad: what the engine is told while a finger moves, and after it lets go; the page stays where it is
  await p.evaluate(()=>document.getElementById('g-new').open=true);await p.click('#p-echo');await ready();await p.click('#topad');await p.waitForTimeout(700);console.log('idle:',await T('padsay'));await p.click('#go');await p.waitForTimeout(1500);console.log('playing:',await T('padsay'));
  const cdp=await c.newCDPSession(p),r=await p.evaluate(()=>{const q=document.getElementById('pad').getBoundingClientRect();return [q.left,q.top,q.width,q.height,scrollY]}),at=(x,y)=>[{x:r[0]+x*r[2],y:r[1]+y*r[3]}],ev=(type,t)=>cdp.send('Input.dispatchTouchEvent',{type,touchPoints:t});
  await ev('touchStart',at(.1,.5));await p.waitForTimeout(150);console.log(await T('padsay'));for(const [x,y] of [[.3,.3],[.6,.1],[.95,.7],[.5,.95]]){await ev('touchMove',at(x,y));await p.waitForTimeout(200);console.log(' ',await T('padsay'))}await p.screenshot({path:'shots/pad.png'});await ev('touchEnd',[]);await p.waitForTimeout(100);console.log('let go:',await T('padsay'),'| scrolled',await p.evaluate(()=>scrollY)-r[4]);
  await p.click('#latch');await ev('touchStart',at(.3,.4));await ev('touchEnd',[]);console.log('stays:',await T('padsay'));await p.click('#latch');console.log('released:',await T('padsay'));
  const t=await p.evaluate(()=>{const q=document.getElementById('toss').getBoundingClientRect();return {x:q.left+20,y:q.top+20}});await ev('touchStart',[t]);await p.waitForTimeout(100);console.log('throw',await p.getAttribute('#toss','aria-pressed'));await ev('touchEnd',[]);await p.waitForTimeout(50);console.log('throw',await p.getAttribute('#toss','aria-pressed'));
  await p.focus('#pad');await p.keyboard.press('ArrowRight');await p.keyboard.press('ArrowUp');console.log('keys:',await T('padsay'));await p.keyboard.press('Escape');console.log('escape:',await T('padsay'));
  await p.evaluate(()=>document.querySelectorAll('#all details').forEach(d=>d.open=true));await p.selectOption('#gETYPE','1');console.log('one-bit offers',await T('gECHO'),'|',await T('cols'));await p.selectOption('#gECHO','8');console.log('string: pad hidden',await p.evaluate(()=>document.getElementById('padband').hidden));
 }
 if(part==='stars'){
  // pasting a list of stars, again with one more, taking them off, and after a reload
  const a=['TIGHT PARTS','One-bit strings | VOX21 | in 3 | .6,.4,.0,.4 | roll 2','One-bit strings | VOX21 | in 3 | .2,.4,.9,.4','Folding row | RHY10 | in its own setting | .5,.4,.3,.4 level 0.6','Rain on a chord | m1'];await p.evaluate(()=>document.getElementById('g-tight').open=true);
  const add=async t=>{await p.fill('#tt',t);await p.click('#tp button');await p.waitForTimeout(200);console.log(await T('tsay'),'|',await T('pre3'),'|',await T('s-tight'))};await add('hello');await add(a.join('\n'));await add([...a,'Shifted | FX10 | in 7 | .4,.5,.3,.5'].join('\n'));await p.click('#p-s1');await ready();console.log(await T('why'),await T('big'));await p.click('#p-s0');await ready();console.log(await T('why'),await T('big'));await p.screenshot({path:'shots/stars.png',fullPage:false});
  await p.reload();await ready();console.log('after reload:',await T('pre3'),'|',await T('why'));await p.click('#tx');console.log(await T('tsay'));await p.click('#tback');console.log(await T('tsay'),await T('pre3'));await p.fill('#cd','TIGHT PARTS One | m1');await p.click('#ld button');console.log(await T('said'));
 }
 console.log(part,'errors',JSON.stringify(err));await b.close();srv.close();
})().catch(e=>{console.log(part,'FAILED',e.message.slice(0,400));process.exit(1)});
