"""Offline regression of the exact embedded page. Run from the project root with python -B.
Needs Playwright and Chrome, no device, credentials, local web server or LAN access.
"""
from pathlib import Path
import os
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'temp/browser'
OUT.mkdir(exist_ok=True, parents=True)
os.environ['TEMP'] = os.environ['TMP'] = os.environ['TMPDIR'] = str(OUT)
HTML = (ROOT/'src/web.h').read_text(encoding='utf8').split('R"SCOPE(')[1].split(')SCOPE"')[0]
assert len(HTML.encode()) < 85*1024


MOCK = r"""<script>
// A synthetic 800 × 480 RGB565 frame. No screen dumps, network or instrument.
function demoInstrumentFrame() {
  const panel = document.createElement('canvas');
  panel.width = 800;
  panel.height = 480;
  const ctx = panel.getContext('2d');
  const a = '#ffda31', b = '#63ef91';
  ctx.fillStyle = '#090d11';
  ctx.fillRect(0, 0, 800, 480);
  const label = (s, x, y, color, weight=500, size=16) => {
    ctx.fillStyle = color;
    ctx.font = weight+' '+size+'px Consolas, monospace';
    ctx.fillText(s, x, y);
  };
  const line = (x, y, w, h, color) => {
    ctx.fillStyle = color;
    ctx.fillRect(x, y, w, h);
  };
  for (let i=0; i<=16; i++) line(16+48*i,48,1,385,i===8?'#687179':'#333c43');
  for (let i=0; i<=8; i++) line(16,48+i*48,769,1,i===4?'#687179':'#333c43');
  for(let i=0;i<=160;i++) line(Math.round(16+i*4.8),238,1,5,'#6a757f');
  for(let i=0;i<=80;i++) line(398,Math.round(48+i*4.8),5,1,'#6a757f');
  label('DEMO',16,30,'#d7e2ea',700,20);
  label('AUTO',113,30,b,700,17);
  label('H  100 µs',252,30,'#e2ebed');
  label('2.50 MSa/s',426,30,'#e2ebed');
  label('4 kpt',606,30,'#e2ebed');
  label('T   0 V',709,30,a);
  line(16,449,4,20,a);
  label('CH1   500 mV',31,465,a,600);
  line(232,449,4,20,b);
  label('CH2   200 mV',247,465,b,600);
  label('2.500 kHz',694,465,'#e2ebed');
  const pulse=x=>Math.tanh(16*Math.sin((x-400)*Math.PI/96));
  const response=x=>{
    const phase=((x-400)%192+192)%192;
    const t=phase%96, k=phase<96?1:-1;
    return k*(1-2*Math.exp(-.054*t)*Math.cos(.289*t));
  };
  for (const [fn,base,mag,clr] of [[pulse,147,54,a],[response,329,45,b]]) {
    ctx.beginPath();
    for (let x=16; x<=784; x+=.2) {
      const y=base-mag*fn(x)+.3*Math.sin(x*3.7);
      ctx.lineTo(x,y);
    }
    ctx.strokeStyle=clr;
    ctx.lineWidth=1.9;
    ctx.lineJoin='round';
    ctx.stroke();
  }
  const rgba=ctx.getImageData(0,0,800,480).data;
  const wire=new Uint8Array(512+800*480*2);
  const dv=new DataView(wire.buffer);
  wire.set(new TextEncoder().encode('SCOPEAIR'));
  for (const [i,n] of [[8,1],[10,1],[12,800],[14,480]]) dv.setUint16(i,n,true);
  for (const [i,n] of [[16,1032],[20,768000],[36,99]]) dv.setUint32(i,n,true);
  for (let j=0;j<rgba.length;j+=4)
    dv.setUint16(512+j/2,(rgba[j]>>3)<<11|(rgba[j+1]>>2)<<5|(rgba[j+2]>>3),true);
  let crc=0xffffffff;
  for (let i=0; i<wire.length; ++i) {
    if (i>=60 && i<512) continue;
    crc ^= wire[i];
    for (let k=0;k<8;k++) crc=(crc>>>1)^((crc&1)?0xedb88320:0);
  }
  dv.setUint32(60,(~crc)>>>0,true);
  return wire;
}
const bytes = demoInstrumentFrame();
const model={boot:71,usb:1,reads:3106,writes:4814,kind:1,seq:1032,frameAge:118,commits:1032,
 check:new DataView(bytes.buffer).getUint32(60,true),gentle:0,
 control:{enabled:1,io:1,source:1,session:99,frame:1032,ticket:452,pending:0,setting:0,result:0,ack:0}};
const calls=[],held=[],post=[];
let offline=false,handler=null,miss=false;
window.fetch=async (path,opts={})=>{
 if(opts.method==='POST')post.push([path,String(opts.body)]);
 if(offline)throw Error('offline');
 if(path.startsWith('/watch?')){
  const query=new URLSearchParams(path.split('?')[1]);
  calls.push(path);
  const fresh=+query.get('frame')!==model.seq||+query.get('boot')!==model.boot;
  const send=!+query.get('hold')&&fresh&&model.kind;
  return new Response(send?bytes:null,{headers:{'X-Scope-View':JSON.stringify(model)}});
 }
 if(path==='/status')return Response.json({...model,image:0,csv:0,age:777});
 if(handler)return handler(path,opts);
 miss=path;throw Error('unscripted request');
};
</script>"""
PREVIEW = OUT / 'preview.html'
PREVIEW.write_text(HTML.replace('<script>', MOCK+'<script>', 1), encoding='utf8')
if '--preview' in sys.argv:
    print(PREVIEW)
    sys.exit(0)

from playwright.sync_api import sync_playwright, expect

CHROME = os.environ.get('CHROME') or shutil.which('google-chrome') or shutil.which('chromium')
if not CHROME and os.name == 'nt':
    chrome_path = Path(os.environ.get('PROGRAMFILES', '')) / 'Google/Chrome/Application/chrome.exe'
    if chrome_path.is_file():
        CHROME = str(chrome_path)
errors = []
with sync_playwright() as p:
    browser = p.chromium.launch(
        headless=True, executable_path=CHROME, downloads_path=str(OUT),
        args=['--disable-background-networking', '--disable-component-update',
              '--disable-sync', '--disable-default-apps', '--no-first-run'])
    page = browser.new_page(locale='zh-CN', accept_downloads=True, viewport={'width': 1440, 'height': 900})
    page.on('pageerror', lambda err: errors.append(str(err)))
    def block(route):
        if route.request.url == 'http://scopeair.invalid/':
            route.fulfill(status=200,content_type='text/html; charset=utf-8',body=PREVIEW.read_bytes())
        elif route.request.url.startswith('http://scopeair.invalid/misans.woff2?') and "url('/misans.woff2?" in HTML:
            route.fulfill(status=200, content_type='font/woff2', body=(ROOT/'private/misans.woff2').read_bytes())
        else:
            errors.append(route.request.url)
            route.abort()
    page.route('**/*', block)
    page.goto('http://scopeair.invalid/')
    page.evaluate("document.fonts.ready")
    assert page.get_by_role('heading', name='ScopeAir').count() == 1
    assert page.locator('html').get_attribute('lang') == 'zh-CN'
    assert 'MiSans' in page.locator('#toolsBtn').evaluate('(e)=>getComputedStyle(e).fontFamily')
    loc = page.locator
    ev = page.evaluate
    def click(id_):
        loc('#'+id_).click(timeout=4000)
    def wait(s):
        page.wait_for_function(s, timeout=4000)
    def shot(name):
        page.screenshot(path=OUT/(name+'.png'),full_page=True,animations='disabled')
    def resize(w,h=900):
        page.set_viewport_size({'width':w,'height':h})
    def check_width(w):
        assert ev('document.documentElement.scrollWidth<=innerWidth'),w
        clipped = ev("""[...document.querySelectorAll('button,a')].filter(
          x=>x.offsetWidth&&x.offsetWidth+2<x.scrollWidth).map(x=>x.id||x.textContent)""")
        assert not clipped, (w,clipped)
    wait("!document.getElementById('save').disabled")
    for w,h in [(1440,900),(390,844),(1024,768),(768,1024),(1280,800),(320,640),(360,740),(414,896),(920,944),(921,768)]:
        resize(w,h)
        check_width(w)
        if w in (1440,390,1024,768,320):
            shot(str(w))
    assert not errors,errors
    assert not ev('post.length')
    for w,h in [(1440,900),(390,844),(320,640),(768,1024)]:
        resize(w,h)
        click('toolsBtn')
        shot('menu-'+str(w))
        for tool in ['tabWave','tabMeter','tabKeys','tabSource','tabScpi','tabScreen','tabStatus']:
            click(tool)
            check_width(w)
            click('back')
        click('close')
        click('settingsBtn')
        click('apply')
        click('dismiss')
        click('close')
        click('hold')
        expect(loc('#notice')).to_be_visible()
        click('hold')
        click('zoom')
        page.keyboard.press('Escape')
        click('refresh')
        wait("!document.getElementById('panel').disabled")
    assert not errors and not ev('post.length'),errors
    print('PASS: 10 viewport sizes, tools, preview, settings cancel and refresh without write')
    ev("""() => {
      window.packet=(raw)=>{
       const a=new Uint8Array(524+raw.length),d=new DataView(a.buffer);
       a.set(new TextEncoder().encode('SCOPEAIR'));d.setUint16(8,1,true);d.setUint16(10,5,true);
       for(const [i,x] of [[16,1033],[20,a.length-512],[36,99],[40,7],[44,1],[48,15],[52,1],[56,a.length-512],
          [512,0x36304153],[516,1],[520,raw.length]])d.setUint32(i,x,true);
       a.set(raw,524);d.setUint32(60,crcFrame(a),true);
       return new Response(a,{headers:{'X-Scope-Ticket':'888'}});
      };
      handler=async(path,opts)=>packet(new Uint8Array());
    }""")
    for code in ('TBASE','HPOS','LEVEL','CH1SCALE','CH1POS','CH2SCALE','CH2POS'):
        loc('#function').select_option(code)
        for suffix in ['-','+','.PUSH']:
            loc('#wheel [data-k="'+code+suffix+'"]').click(position={'x':20,'y':35},timeout=3000)
            wait("!document.getElementById('panel').disabled")
            assert ev('post.at(-1)[1]')==':AIR:KEY '+code+suffix
    assert ev('post.length')==21
    print('PASS: 7 knob targets x 3 actions each; no implicit action on selector changes')
    resize(1440,900)
    click('toolsBtn')
    click('tabWave')
    ev("""() => {
      handler=async (url,opts)=>opts.method==='POST'
        ?Response.json({id:7},{status:202}):Response.json({pending:7,session:99});
    }""")
    click('record')
    expect(loc('#reason')).to_contain_text('远程采集中，波形刷新已暂停')
    wait('!document.getElementById("panelout").textContent')
    shot('capture')
    click('stopTask')
    expect(loc('#notice')).to_be_hidden()
    assert not errors, errors
    print('PASS: temporary remote capture notice and cancellation')


    click('close')
    resize(390,844)
    for key in ['RUN','SINGLE','FORCE']:
        loc('[data-k="'+key+'"]').click()
        expect(loc('#prompt')).to_be_visible()
        click('dismiss')
    assert ev('post.length')==22
    click('toolsBtn')
    click('tabSource')
    ev('model.control.source=0')
    expect(loc('#ddsEdit')).to_be_disabled()
    click('back')
    click('tabScpi')
    loc('#command').fill(':DDS:SWIT ON')
    loc('#command').press('Enter')
    assert ev('post.length')==22
    click('sendCmd')
    expect(loc('#answer')).to_contain_text('只读')
    ev('model.control.source=1')
    expect(loc('#armed')).not_to_have_attribute('hidden','')
    click('sendCmd')
    expect(loc('#question')).to_contain_text(':DDS:SWIT ON')
    click('dismiss')
    assert ev('post.length')==22
    ev("""() => { handler=async (path,opts)=>packet(new TextEncoder().encode(opts.body===':RUN?'?'OFF':opts.body===':DDS:SWIT?'?'ON':'')); }""")
    click('back')
    click('tabSource')
    click('ddsQuery')
    expect(loc('#ddsAnswer')).to_contain_text('输出开启')
    click('ddsEdit')
    loc('#command').fill(':DDS:SWIT OFF')
    click('sendCmd')
    click('confirm')
    wait('post.length===24')
    assert ev('post.at(-1)[1]')==':DDS:SWIT OFF'
    print('PASS: mobile RUN, SINGLE, FORCE cancel, generator lock, no Enter write, cancel and one confirmed write')
    click('back')
    click('tabStatus')
    click('runQuery')
    expect(loc('#reason')).to_contain_text('STOP')
    click('close')
    ev('model.capturing=1')
    expect(loc('#reason')).to_contain_text('远程采集中')
    expect(loc('#stopTask')).to_be_hidden()
    ev('model.capturing=0;model.frameAge=2600')
    expect(loc('#reason')).to_contain_text('画面已过期')
    expect(loc('#function')).to_be_disabled()
    ev('model.frameAge=100;offline=true')
    expect(loc('#reason')).to_contain_text('连接中断')
    ev('offline=false;model.boot++;model.control.enabled=0')
    click('refresh')
    expect(loc('#conn')).to_contain_text('仪器已连接')
    expect(loc('#function')).to_be_disabled()
    ev('model.control.enabled=1')
    expect(loc('#function')).to_be_enabled()
    assert ev('post.length')==25 and not errors and not ev('miss'),errors
    resize(1440)
    loc('#function').select_option('TBASE')
    dial=loc('#wheel')
    dial.hover()
    page.mouse.wheel(0,-180)
    wait('post.length===26')
    assert ev('post.at(-1)[1]')==':AIR:KEY TBASE+'
    expect(loc('#function')).to_be_enabled()
    box=dial.bounding_box()
    page.mouse.move(box['x']+box['width']*.5,box['y']+box['height']*.16)
    page.mouse.down()
    page.mouse.move(box['x']+box['width']*.26,box['y']+box['height']*.2,steps=6)
    page.mouse.up()
    wait('post.length===27')
    page.wait_for_timeout(650)
    assert ev('post.length===27') and ev('post.at(-1)[1]')==':AIR:KEY TBASE-'
    print('PASS: Chinese controls, MiSans preference, mouse wheel and drag, no second command on release')
    print('PASS: STOP readback, external capture, stale frame, disconnect, reboot and reconnect with no POST retry')
