// Optional browser regression test (1.5, 7/12): the phone's online subtitles, its full screen button,
// and the PC's two switches in its menu ("volume equilibrado", "auto-play"). The real page with the
// pt-BR words; every tap checked by what the page sends (tests/remote_test.cpp checks the PC accepts
// those). Requires playwright and Chromium. Run from the source root.
const {chromium} = require('playwright');
const fs = require('fs');
const http = require('http');
const assert = require('assert');
const path = require('path');
process.chdir(path.join(__dirname,'..'));
fs.mkdirSync('build/remote-browser',{recursive:true});
const html = fs.readFileSync('assets/remote/index.html','utf8');
const catalog = JSON.parse(fs.readFileSync('i18n/pt-BR.json','utf8'));
const pageHTML=html.replace('<script>','<script nonce="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa">').replace('/*CUE_BOOT*/','window.CUE='+JSON.stringify({lang:'pt-BR',strings:catalog})+';');
const server=http.createServer((req,res)=> {
  if(req.url==='/font.ttf'){res.setHeader('Content-Type','font/ttf');res.end(fs.readFileSync('assets/fonts/CueOmni.ttf'));return;}
  if(req.url.startsWith('/thumb')||req.url.startsWith('/list')||req.url.startsWith('/queue')){res.statusCode=404;res.end();return;}
  res.setHeader('Content-Type','text/html');res.end(pageHTML);
});
const film={t:'state',view:'play',file:'Severance.S02E03.1080p.WEB.mkv',pos:1534,dur:3014,speed:1,vol:100,paused:false,ended:false,audioOnly:false,media:7,
  sub:{has:false,on:false,delay:0,sync:-1,ph:0,size:36,sizeMin:28,sizeMax:72,pos:93,posDefault:93,posMin:12,posMax:97},
  audio:{n:1,i:0,m:0},timer:{m:0,left:0},next:'',prev:'',nextAuto:true,color:'#5a7fa8',
  even:false,autoplay:true,fs:false,online:{av:true,auto:false,st:0,v:[]}};
(async()=>{
  await new Promise(r=>server.listen(8151,'127.0.0.1',r));
  const browser=await chromium.launch({headless:true,executablePath:process.env.CUE_CHROMIUM_PATH||undefined,args:['--no-sandbox','--disable-dev-shm-usage']});
  const errors=[];
  for(const [width,height] of [[390,844],[375,667]]){
    const context=await browser.newContext({viewport:{width,height},isMobile:true,hasTouch:true});
    const page=await context.newPage();page.on('pageerror',e=>errors.push(e.message));
    await page.addInitScript(first=>{
      localStorage.setItem('cue.token.v2','a'.repeat(64));
      window.__sent=[];
      window.WebSocket=class {
        constructor(){this.readyState=0;setTimeout(()=>{this.readyState=1;this.onopen?.();this.onmessage?.({data:'{"t":"chal","n":"0123456789abcdef0123456789abcdef"}'});},5);}
        send(data){const m=JSON.parse(data);window.__sent.push(m);if(m.t==='auth'){window.__ws=this;setTimeout(()=>{this.onmessage?.({data:JSON.stringify({t:'hello',sid:'a1b2c3d4e5f60718',pc:'Cue PC'})});this.onmessage?.({data:JSON.stringify(first)});},5);}}
        close(){this.readyState=3;}
      };
    },film);
    await page.goto('http://127.0.0.1:8151');await page.waitForTimeout(300);
    const push=s=>page.evaluate(s=>window.__ws.onmessage({data:JSON.stringify(s)}),s);
    const sent=c=>page.evaluate(c=>window.__sent.filter(m=>m.c===c),c);
    const rows=()=>page.evaluate(()=>Array.from(document.querySelectorAll('#rows .row')).map(r=>Array.from(r.children).map(c=>c.textContent.trim()).filter(Boolean).join(' ')));
    const title=()=>page.evaluate(()=>document.getElementById('menuTitleText').textContent);
    const shown=()=>page.evaluate(()=>document.body.innerText);
    const tap=async i=>{await page.locator(`#rows [data-row="${i}"]`).click();await page.waitForTimeout(150);};

    // the full screen button: beside "a seguir" and the folders, only while something plays
    const full=page.locator('#bFull');
    assert(await full.isVisible(),'full screen button');
    assert.equal(await full.getAttribute('aria-label'),catalog['tip.fullscreen']);
    const fb=await full.boundingBox(),qb=await page.locator('#bQueue').boundingBox(),wb=await page.locator('#wheel').boundingBox();
    assert(fb.x+fb.width<=qb.x+1 && Math.abs((fb.y+fb.height/2)-(qb.y+qb.height/2))<2 && fb.y>=wb.y+wb.height-1,'left of "a seguir", under the wheel '+JSON.stringify([fb,qb,wb]));
    assert(fb.width>=43.9 && fb.height>=43.9,'a finger\'s size');
    await full.click();await page.waitForTimeout(100);
    assert.deepEqual((await sent('fs')).map(m=>m.v),[1]);
    assert.equal(await full.getAttribute('aria-label'),catalog['tip.exit_fullscreen'],'the button says what it does now');
    await push({...film,fs:false});await page.waitForTimeout(50);
    assert.equal(await full.getAttribute('aria-label'),catalog['tip.exit_fullscreen'],'kept as tapped until the PC says the same');
    await push({...film,fs:true});await page.waitForTimeout(50);
    await page.screenshot({path:`build/remote-browser/online-fullscreen-${width}x${height}.png`});

    // the menu: the two switches after the audio, auto-play only for a film
    await page.locator('#bMenu').click();await page.waitForTimeout(150);
    let r=await rows();
    assert.deepEqual(r,['legendas ▸','volume equilibrado desligado','auto-play ligado','timer desligado'],JSON.stringify(r));
    if(width===375){
      const box=await page.evaluate(()=>{const b=document.getElementById('rowsBox');return {scroll:b.classList.contains('scroll'),more:b.classList.contains('more'),over:b.scrollHeight>b.clientHeight+8};});
      if(box.over) assert(box.scroll && box.more,'a menu taller than the room scrolls and fades at its foot '+JSON.stringify(box));
    }
    await tap(1);
    assert.deepEqual((await sent('even')).map(m=>m.v),[1]);
    assert((await rows())[1]==='volume equilibrado ligado');
    await tap(2);
    assert.deepEqual((await sent('autoplay')).map(m=>m.v),[0]);
    await push({...film,fs:true,even:true,autoplay:false});await page.waitForTimeout(50);

    // the subtitles: "online" right under the subtitle's own row, also when there is none
    await tap(0);
    assert.equal(await title(),'legendas');
    r=await rows();
    assert.deepEqual(r.slice(0,2),['legenda nenhuma','online ▸'],JSON.stringify(r));
    // nothing looked for yet: opening the page looks (as the PC's own page)
    await tap(1);
    assert.equal(await title(),'online');
    assert.deepEqual((await sent('online-search')).map(m=>m.v),[1]);
    r=await rows();
    assert.deepEqual(r,['automático desligado','procurando…'],JSON.stringify(r));
    assert((await page.locator('#menuFoot').innerText()).includes('OpenSubtitles.com'),'the service\'s credit');
    const st={...film,fs:true,even:true,autoplay:false};
    await push({...st,online:{av:true,auto:false,st:1,v:[]}});await page.waitForTimeout(50);
    await push({...st,online:{av:true,auto:false,st:2,v:[['WEB · 1080p','seu arquivo',true],['WEB · 720p','mais baixada',false],['Blu-ray · 1080p','',false]]}});
    await page.waitForTimeout(100);
    r=await rows();
    assert.deepEqual(r,['automático desligado','WEB · 1080p em uso','WEB · 720p mais baixada','Blu-ray · 1080p','buscar de novo'],JSON.stringify(r));
    await page.screenshot({path:`build/remote-browser/online-versions-${width}x${height}.png`});
    {
      const box=await page.evaluate(()=>{const b=document.getElementById('rowsBox'),l=document.getElementById('rows'),last=l.lastElementChild;return {cls:b.className,top:b.scrollTop,over:l.offsetTop+last.offsetTop+last.offsetHeight>b.clientHeight+b.scrollTop+1};});
      assert(!box.over||/\bmore\b/.test(box.cls),'rows below the foot: it fades there '+JSON.stringify(box));
    }
    // the one on already: nothing to fetch; another one: its place and its label
    await tap(1);
    assert.equal((await sent('online-pick')).length,0,'the version in use is not fetched again');
    await tap(2);
    const picks=await sent('online-pick');
    assert(picks.length===1&&picks[0].v===1&&picks[0].label==='WEB · 720p',JSON.stringify(picks));
    r=await rows();
    assert(r[1]==='WEB · 1080p seu arquivo'&&r[2]==='WEB · 720p em uso',JSON.stringify(r));
    await tap(0);
    assert.deepEqual((await sent('online-auto')).map(m=>m.v),[1]);
    await tap(4);
    assert.deepEqual((await sent('online-search')).map(m=>m.v),[1,1]);
    // the day's limit: said in the list, and where to go on under it
    await page.waitForTimeout(4100);  // (the look just asked for is let go)
    await push({...st,online:{av:true,auto:true,st:6,v:[['WEB · 1080p','seu arquivo',true]]}});await page.waitForTimeout(100);
    r=await rows();
    assert(r.includes(catalog['online.limit'])&&r[r.length-1]==='buscar de novo',JSON.stringify(r));
    assert((await page.locator('#menuFoot').innerText()).includes(catalog['remote.limit_pc']));
    // a song now (or a file that can't look): the page goes back to the subtitles
    await push({...st,online:undefined});await page.waitForTimeout(100);
    assert.equal(await title(),'legendas');
    r=await rows();
    assert(!r.some(x=>x.startsWith('online')),JSON.stringify(r));
    // no word ever shows as its key
    assert(!/\b(remote|online|tip|audio|more)\.[a-z_]+/.test(await shown()),'a word shown as its key');
    // music: no auto-play; at home: no full screen button
    await page.locator('#menuTitle').click();await page.waitForTimeout(150);
    await push({...st,audioOnly:true,online:undefined,title:'Song',artist:'Band'});await page.waitForTimeout(100);
    r=await rows();
    assert(!r.some(x=>x.startsWith('auto-play'))&&r.some(x=>x.startsWith('volume equilibrado')),JSON.stringify(r));
    await page.locator('#menuTitle').click();await page.waitForTimeout(150);
    await push({...st,view:'home',file:'',online:undefined});await page.waitForTimeout(100);
    assert(!(await full.isVisible()),'no full screen button at home');
    await context.close();
  }
  await browser.close();server.close();
  assert.deepEqual(errors,[]);
  console.log('remote online: passed (390x844, 375x667)');
})().catch(e=>{console.error(e);process.exit(1);});
