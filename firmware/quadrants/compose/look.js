// node look.js WIDTH HEIGHT dark|light: opens site/, plays, changes things, reports errors and overflow
const {chromium}=require('playwright'),http=require('http'),fs=require('fs'),path=require('path');
const [W,H,T]=[+process.argv[2],+process.argv[3],process.argv[4]];
(async()=>{
 fs.mkdirSync(__dirname+"/shots",{recursive:true});process.chdir(__dirname);
 const srv=http.createServer((q,r)=>{const f=path.join(__dirname,'site',q.url==='/'?'index.html':q.url.split('?')[0]);if(!fs.existsSync(f)){r.writeHead(404);return r.end()}r.writeHead(200,{'content-type':f.endsWith('.html')?'text/html':'text/javascript'});fs.createReadStream(f).pipe(r)}).listen(0);
 const b=await chromium.launch({args:['--autoplay-policy=no-user-gesture-required']}),p=await b.newPage({viewport:{width:W,height:H},colorScheme:T,deviceScaleFactor:1,hasTouch:W<700}),err=[];
 p.setDefaultTimeout(8000);p.on('pageerror',e=>err.push('page: '+e.message));p.on('console',m=>m.type()==='error'&&!/fonts|ERR_/.test(m.text())&&err.push('console: '+m.text()));
 await p.goto('http://127.0.0.1:'+srv.address().port+'/');const s=n=>p.screenshot({path:`shots/${W}-${T}-${n}.png`});
 await p.waitForFunction(()=>/%/.test(document.getElementById('big').textContent),null,{timeout:20000});await p.waitForTimeout(1500);
 await s('top');await p.click('#go');await p.waitForTimeout(5000);await s('play');
 const over=await p.evaluate(()=>({sw:document.documentElement.scrollWidth,w:innerWidth,small:[...document.querySelectorAll('body *')].filter(e=>e.childNodes.length&&[...e.childNodes].some(n=>n.nodeType===3&&n.textContent.trim())&&parseFloat(getComputedStyle(e).fontSize)<13&&e.offsetParent).length,short:[...document.querySelectorAll('button,select,input,summary')].filter(e=>e.offsetParent&&e.getBoundingClientRect().height<43.5).map(e=>e.id||e.textContent).slice(0,8),now:document.getElementById('now').innerText}));
 console.log(W,T,JSON.stringify(over));
 await p.evaluate(()=>document.getElementById('g-new').open=true);await p.click('#p-forest');await p.waitForTimeout(600);const y0=await p.evaluate(()=>{const e=document.getElementById('r3');e.scrollIntoView({block:'center'});return e.getBoundingClientRect().top});if(W<1000)await p.click('#r3');await p.waitForTimeout(500);const y1=await p.evaluate(()=>document.getElementById('r3').getBoundingClientRect().top);console.log('row moved',Math.round(y1-y0));await s('edit');
 await p.click('#snd');await p.waitForTimeout(400);await s('pick');
 const n=await p.evaluate(()=>[...document.querySelectorAll('#pl button')].length);await p.click('#pl button:not(:disabled):nth-of-type(4)');await p.waitForTimeout(300);await p.click('#px');
 await p.selectOption('#trk','3');await p.waitForTimeout(1500);console.log('list',n,'line 3:',await p.evaluate(()=>document.getElementById('r3').innerText.replace(/\n/g,' | ')));
 for(let i=0;i<3;i++){await p.click('#deal');await p.waitForTimeout(1800);console.log('deal',await p.evaluate(()=>document.getElementById('why').textContent+' '+document.getElementById('big').textContent+' '+document.getElementById('fit').textContent+(document.getElementById('mk').hidden?'':' [fit button]')));}
 if(!await p.evaluate(()=>document.getElementById('mk').hidden)){await p.click('#mk');await p.waitForTimeout(6000);console.log('fit:',await p.evaluate(()=>document.getElementById('why').textContent+' '+document.getElementById('big').textContent))}
 await p.fill('#nm','Test piece');await p.click('#sv button');await p.waitForTimeout(200);console.log('kept',await p.evaluate(()=>document.getElementById('kept').innerText.replace(/\n/g,' | ')));
 await p.screenshot({path:`shots/${W}-${T}-full.png`,fullPage:true});
 console.log('errors',JSON.stringify(err));await b.close();srv.close();
})().catch(e=>{console.log('FAILED',e.message);process.exit(1)});
