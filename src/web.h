#pragma once
const char frontPage[] PROGMEM=R"SCOPE(<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#eae9e3"><link rel="icon" href="data:,">
<title>ScopeAir · 汉泰 DSO2D15 示波器</title>
<style>
@font-face{font-family:'MiSans';font-style:normal;font-weight:150 700;font-display:swap;src:local('MiSans VF'),local('MiSansVF'),local('MiSans')}
:root{--canvas:#eae9e3;--ink:#191a18;--paper:#f5f4ee;--signal:#fa5b17;--faint:#6f706c;--side:clamp(258px,22vw,320px);--gutter:clamp(32px,5.4vw,82px);--ring:clamp(202px,18.5vw,266px);--button:54px}
*{box-sizing:border-box}
body{margin:0;min-height:100svh;background:var(--canvas);color:var(--ink);display:grid;align-items:center;font:16px/1.45 'MiSans',-apple-system,BlinkMacSystemFont,'Segoe UI Variable Text','Segoe UI','PingFang SC','Microsoft YaHei',system-ui,sans-serif;-webkit-font-smoothing:antialiased;font-variant-numeric:tabular-nums}
main{width:min(1332px,92vw);margin:clamp(26px,5vh,76px) auto}
h1,h2,h3,p,figure,fieldset{margin:0}h1,h2,h3{font-weight:650}h1{font-family:inherit;font-size:32px;letter-spacing:-1.85px}h2{font-size:24px}h3{font-size:18px}
button,a,select,input{appearance:none;border:none;color:inherit;font:inherit;padding:0;margin:0;background:none;min-width:0}
button,a,select{cursor:pointer;text-decoration:none;touch-action:manipulation}button,a{display:inline-flex;align-items:center;justify-content:center;gap:10px;white-space:nowrap;font-weight:600}
button:disabled,select:disabled{cursor:default;color:#81837f}
:focus-visible{outline:3px solid #1d6e94;outline-offset:3px}
button:enabled:active{transform:translateY(1px)}
svg{width:23px;height:23px;pointer-events:none;stroke:currentColor;fill:none;stroke-linecap:round;stroke-linejoin:round;stroke-width:1.8}
[hidden]{display:none!important}.flex{display:flex;align-items:center;gap:12px}.push{margin-left:auto}.between{justify-content:space-between}.wrap{flex-wrap:wrap}
header{margin:0 0 26px;gap:18px!important}
.brand{gap:14px}
.brand svg{width:46px;height:38px;stroke-width:3.6;stroke-linejoin:round}
.status{gap:13px;letter-spacing:.3px;font-size:18px;font-family:inherit}
#infoBtn{height:46px}
#conn{display:block;width:10px;height:10px;overflow:hidden;color:transparent;border-radius:50%;background:#999;box-shadow:inset 1px 1px 3px #0003,0 1px 1px #fff}
#conn[data-state=up]{background:#27ab64}#conn[data-state=down]{background:#da5018}
#conn[data-state=idle]{background:#d99e29}
.round{border-radius:50%;width:46px;height:46px;flex:none}
.round:hover:enabled,.status:hover,.plain:hover:enabled{background:#1515100b}
.station{display:grid;grid-template-columns:minmax(0,1fr) var(--side);align-items:stretch;column-gap:var(--gutter)}
.display{min-width:0}
figure{position:relative;background:#030303;padding:clamp(10px,1vw,16px);border-radius:20px;border:3px solid #2e2f2d;box-shadow:0 2px 1px #fff,0 -2px 1px #999b94,0 0 0 5px #dbdad3,inset 0 2px 5px #111}
canvas{aspect-ratio:5/3;width:100%;height:auto;display:block;object-fit:contain;background:#000}
#help{position:absolute;inset:0;display:grid;place-content:center;text-align:center;color:#e8eae8;font-weight:500;font-size:19px;padding:18px;line-height:1.75}
#notice{background:#282925;border-radius:10px;color:#fff;padding:12px 16px;margin-top:18px;gap:14px;justify-content:space-between}
#notice:before{content:'';width:9px;height:9px;flex:none;border-radius:50%;background:#ffb155}
#notice[data-kind=error]:before{background:#ff6346}#notice[data-kind=info]:before{background:#bbcad0}
#reason{flex:1}
#notice button{color:#181918;background:#fff;padding:10px 14px;border-radius:7px}
.toolbar{margin:clamp(22px,2.6vw,40px) 0 0;gap:16px}
.steel,.dark,.orange,.flow button,.flow a,.form button,.action a,#prompt button{
 min-height:var(--button);padding-inline:20px;position:relative;border-radius:12px;
 border:1px solid #c6c6bd;background:linear-gradient(#fbfaf6,#eeeee8);box-shadow:inset 0 1px 1px #fff,0 2px 0 #bdbeb6,0 3px 5px #25221516}
.steel:enabled:hover,.flow button:enabled:hover,.form button:enabled:hover{background:#fff}
.steel:enabled:active,.dark:enabled:active,.orange:enabled:active,.flow button:enabled:active{transform:translateY(2px);box-shadow:inset 0 2px 5px #0002}
button.dark,.flow button.primary,.form button.primary,#prompt #confirm{background:linear-gradient(180deg,#353634,#262724);border:1px solid #1c1d1b;box-shadow:inset 0 1px 2px #ffffff24,0 2px 0 #10110f,0 5px 7px #16160e12;color:#fff}
button.dark:hover:enabled{background:#171815}
button.orange{color:#160f08;background:linear-gradient(#ff7739,#fe5a15);border-color:#ec581b;box-shadow:inset 0 1px 1px #ffffff63,0 2px 0 #bf4111,0 4px 7px #682a1020}
button.orange:hover:enabled{background:#ff7036}
button.orange:disabled{background:#e5ded6;box-shadow:0 2px 0 #c2c1b8;border-color:#c6c6bd;color:#797975}
.toolbar .symbol{width:calc(var(--button) + 8px);padding-inline:0}
#hold{font-size:0;gap:0}
#hold:before{content:"";width:5px;height:18px;border:solid currentColor;border-width:0 4px}
#hold[aria-pressed=true]:before{width:0;height:0;border-width:10px 0 10px 16px;border-color:transparent transparent transparent currentColor}
#monitor.large{position:fixed;inset:0;display:flex;flex-direction:column;background:#131412;color:#fff;z-index:8;padding:16px}
#monitor.large figure{padding:0;box-shadow:none;flex:1;min-height:0;border:0;border-radius:0}
#monitor.large canvas{height:100%;position:absolute;inset:0}
#monitor.large .toolbar{justify-content:center;color:var(--ink)}
#monitor.large .extra{display:none}
body:has(.large){overflow:hidden}
.tools{position:relative;min-width:0}
#panel{border:0;padding:0;display:flex;flex-direction:column;align-items:center;min-width:0;min-height:100%;justify-content:space-around}
.tune{position:relative;display:flex;justify-content:center;align-items:center;gap:14px;margin:4px 0 12px}
.tune select{padding:6px 42px 6px 20px;text-align:center;text-align-last:center;font-weight:650;font-size:23px;line-height:1.5;max-width:100%;border-radius:9px}
.tune select:hover{background:#00000008}.tune select option{font-size:17px}
.tune svg{position:absolute;right:10px;width:19px}
.dial{display:grid;place-items:center;width:var(--ring);aspect-ratio:1;position:relative;isolation:isolate;flex:none;--angle:0deg;--mark:var(--signal)}
.dial>.marks{position:absolute;inset:0;width:100%;height:100%;stroke:#50524d;stroke-linecap:butt;stroke-width:1.1}
.dial .marks path:nth-child(2){stroke-width:2.2;stroke:#232421}
.dial:before{content:'';position:absolute;inset:10%;border-radius:50%;background:linear-gradient(#b6b7b0,#f3f3ed);box-shadow:inset 0 2px 4px #06080422,0 1px 2px #f9faf4}
.wheel{border-radius:50%;position:absolute;inset:13%;background:repeating-conic-gradient(#363633 0deg,#2a2c28 1.4deg,#181917 1.65deg,#31322e 2.15deg);box-shadow:0 1px 0 1px #323332,0 4px 0 #141613,0 9px 12px #0c0d0866,0 17px 26px #13150f30}
.wheel:before{position:absolute;inset:3%;content:'';border-radius:50%;border:1px solid #111;background:linear-gradient(145deg,#535550,#252624 65%);box-shadow:inset 0 1px 1px #a7a99d,0 1px 2px #20211e}
.wheel:after{content:'';position:absolute;inset:4%;border-radius:50%;background:linear-gradient(155deg,#41433f,#272825 67%);box-shadow:inset 1px 1px 4px #ffffff0a}
.wheel i{position:absolute;inset:0;border-radius:50%;transform:rotate(var(--angle));z-index:2;pointer-events:none;transition:transform .17s ease-out}
.wheel i:after{content:'';position:absolute;top:3%;left:calc(50% - 2.5px);background:var(--mark);width:5px;height:15%;border-radius:2px;box-shadow:0 1px 1px #0008}
.wheel button{position:absolute;z-index:1;top:0;width:50%;height:100%;border-radius:100% 0 0 100% / 50% 0 0 50%}
.wheel button[data-k$="+"]{right:0;transform:scaleX(-1)}
.wheel button[data-k$="-"]{left:0}
.wheel button[data-k$=".PUSH"]{z-index:2;inset:26%;width:48%;height:48%;border:1px solid #4e504a;background:linear-gradient(135deg,#232420,#373935);border-radius:50%;box-shadow:inset 1px 1.2px 3px #10110e8a,0 1px 1px #ffffff0c}
.wheel button[data-k$=".PUSH"]:enabled:hover{background:linear-gradient(145deg,#262723,#41423f)}
.wheel button[data-k$=".PUSH"]:enabled:active{box-shadow:inset 0 4px 9px #0a0b0955}
.detent{display:flex;align-items:center;justify-content:space-between;width:calc(var(--ring)*.92);margin-top:calc(var(--ring)*-.2);z-index:2;pointer-events:none}
.detent button{pointer-events:auto;width:47px;height:47px;font:500 30px/1 Arial,sans-serif;border-radius:50%}
.detent button:enabled:hover{background:#2325210a}
#panel:disabled .wheel{opacity:.6}
#panel .keys{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:16px;margin-top:clamp(16px,1.5vw,26px);width:100%}
.keys .orange{grid-column:1/-1;font-size:18px;min-height:calc(var(--button) + 4px);gap:15px}
.keys .orange svg{width:20px}
.keys .steel{padding-inline:8px}
#panelout{position:fixed;z-index:18;bottom:24px;left:50%;transform:translateX(-50%);max-width:90vw;border-radius:12px;background:#21231f;color:#fff;padding:14px 20px;pointer-events:none;box-shadow:0 4px 12px #191a1626}
#panelout:empty{display:none}#panelout[data-step='1']{position:fixed;clip-path:inset(100%);margin:-1px;width:1px;height:1px;overflow:hidden;white-space:nowrap;padding:0}
#drawer{position:absolute;inset:0 -12px auto;max-height:100%;overflow:auto;padding:0 12px 12px;scrollbar-width:thin;scrollbar-color:#bbb transparent}
#drawer .bar{display:flex;align-items:center;gap:12px;margin-bottom:18px}
#drawer .bar h2{font-size:22px}
#drawer .bar button{margin-right:-6px}
#drawer .bar button:first-child{margin-left:-9px}
#drawer .flow>h2,#drawer #control h2{display:none}
#menu button{display:flex;width:100%;height:62px;gap:20px;justify-content:flex-start;border-bottom:1px solid #0002;padding:0 6px;font-size:18px;font-weight:500}
#menu button:hover{background:#15141409}
#menu button:after{content:"";width:7px;height:7px;border:1.7px solid currentColor;border-left:none;border-bottom:none;transform:rotate(45deg);margin-left:auto}
#menu svg{color:#55554e}
.flow>*+*,.form>*{margin-top:16px}
.flow>button,.flow>a,.flow>input,.form>*{display:flex;width:100%}
.action{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px}
.action .wide,.action .primary{grid-column:1/-1}
.flow button,.flow a,.form button,#prompt button{font-size:16px;padding-inline:10px;min-height:48px;white-space:normal}
.flow output,.flow p,#feedback,.form label{display:block;overflow-wrap:anywhere;font-size:16px;line-height:1.65}
.flow output:empty,.action:not(:has(>:not([hidden]))){display:none}
.flow output:not(:empty){background:#e0dfd9;border-radius:8px;padding:12px;white-space:pre-wrap}
.flow .action:has(#ddsQuery){grid-template-columns:1.2fr 1fr}
.flow label{font-weight:600}
.flow select,.flow input,.form select{appearance:auto;background:#f7f6f1;border:1px solid #c5c6be;border-radius:8px;min-height:50px;font-size:16px;padding-inline:10px}
#menuKeys{display:flex;flex-flow:row wrap;gap:12px}
#menuKeys button{min-width:26%;flex:auto}
#prompt{background:var(--paper);border-radius:18px;border:none;box-shadow:0 24px 64px #1718142a;color:inherit;max-width:min(92vw,440px);padding:26px}
#prompt::backdrop{background:#282b263d}
#prompt button{min-width:84px}
#question{white-space:pre-wrap;overflow-wrap:anywhere}
#feedback{margin-block:8px}
#metrics{overflow:auto}
table{width:100%;font-size:15px;border-collapse:collapse}
td{text-align:right;padding:9px 4px;border-bottom:1px solid #0001}
td:first-child{text-align:left}
@media(max-width:1120px){
 :root{--button:48px;--side:242px;--gutter:32px;--ring:202px}
 .toolbar{gap:12px}.toolbar .steel,.toolbar .dark{padding-inline:15px}
 .toolbar .symbol{width:50px}
 .tune select{font-size:21px}
 .action{grid-template-columns:1fr}
}
@media(max-width:920px){
 :root{--gutter:26px;--button:48px;--ring:clamp(176px,32vw,222px)}
 main{width:min(92vw,780px);margin:26px auto}
 header{margin-bottom:22px}
 .station{grid-template-columns:1fr;gap:30px}
 #panel{display:grid;grid-template-columns:1fr 1fr;column-gap:24px;justify-items:center}
 .tune{grid-column:1;grid-row:1;margin:0}.dial{grid-column:1;grid-row:2}.detent{grid-column:1;grid-row:3}
 #panel .keys{grid-column:2;grid-row:1/4;align-self:center;max-width:305px;margin:0}
 #drawer{position:relative;inset:auto;padding:0;width:100%;max-height:none}
 #menu button{height:58px}
 .action{grid-template-columns:repeat(2,minmax(0,1fr))}
}
@media(max-width:600px){
 :root{--ring:clamp(154px,44vw,188px);--button:46px}
 main{width:100%;padding:0 18px;margin:20px 0;align-self:start}
 header{margin-bottom:18px;gap:6px!important}
 h1{font-size:24px;letter-spacing:-1.4px}
 .brand{gap:8px}.brand svg{width:33px}
 .status{gap:8px;font-size:15px}
 .round{width:40px;height:44px}
 figure{padding:5px;border-radius:10px;border-width:2px;box-shadow:0 1px 1px #fff,0 -1px 1px #999b94,0 0 0 3px #dbdad3}
 .toolbar{gap:8px;margin-top:18px}
 .toolbar .symbol{padding:0;width:44px;border-radius:10px}
 .toolbar .extra{padding-inline:14px;gap:8px;font-size:16px;border-radius:10px}
 .toolbar .extra svg{width:18px}
 .station{gap:24px}
 #panel{column-gap:18px;grid-template-columns:minmax(0,1fr) minmax(0,1fr)}
 #panel .keys{grid-template-columns:1fr;gap:14px}
 .keys .orange{font-size:16px;padding-inline:6px;gap:8px}
 .keys .orange svg{width:16px}
 .tune{max-width:100%}
 .tune select{font-size:19px;padding-left:6px;padding-right:28px}
 .tune svg{right:4px;width:16px}
 .detent button{width:43px;height:44px;font-size:27px}
 #notice{font-size:15px}
 #help{font-size:16px;line-height:1.55}
 #monitor.large{padding:10px}
}
@media(max-width:405px){
 .toolbar .extra svg{display:none}
}
@media(max-width:365px){
 main{padding:0 14px}
 #panel{column-gap:12px}
 .toolbar{gap:6px}
 .toolbar .extra{padding-inline:10px;font-size:15px}
 .keys .orange svg{display:none}
 .status{font-size:14px}
}
@media(prefers-reduced-motion:reduce){*{transition:none!important}}
@media(min-width:1150px){
 .tools{--pad:clamp(8px,2vw,34px)}
 #panel{padding-block:0 var(--pad)}
 #panel .keys{margin-top:clamp(20px,3vw,44px)}
 #panel .keys .steel,#panel .keys .orange{min-height:58px}
 .tools .dial{margin-block:8px}
}
@media(min-width:1240px){
 #panel{min-height:100%;justify-content:space-between}
 #panel .tune{margin-top:15px}
 #panel .keys{margin:14px 0 52px}
}
@media(max-width:600px) and (min-height:700px){
 :root{--ring:clamp(186px,min(61vw,29svh),260px)}
 .station{gap:clamp(14px,2.8vh,26px)}
 #panel{display:flex;flex-flow:column;align-items:center;gap:0}
 #panel .keys{display:grid;grid-template-columns:1.8fr 1fr 1fr;margin:clamp(12px,2.8vh,26px) 0 0;max-width:none;gap:10px}
 #panel .keys .orange{grid-column:auto;gap:8px}
 #panel .keys .steel{font-size:16px}
 .tune{margin:0 0 5px}
 .tune select{font-size:21px}
 .detent button{width:44px;height:44px}
}
.tune select{field-sizing:content}
.dial .marks{stroke-linejoin:round}
@media(min-width:921px){
 #drawer{inset:0 -6px auto}
}
h1{font-family:'MiSans',-apple-system,BlinkMacSystemFont,"Segoe UI Variable Text","Segoe UI",system-ui,sans-serif;font-size:34px;letter-spacing:-1.8px;line-height:1; font-weight:600}
button,a{letter-spacing:-.2px}
#panel{height:100%}
#panel .keys{align-self:center}
.tune select{font-size:22px;letter-spacing:-.5px;padding-left:10px;padding-right:32px}
.tune svg{right:7px}
@media(min-width:1240px){#panel{padding:0}#panel .keys{margin-bottom:clamp(56px,5.7vw,90px)}}
@media(max-width:600px){
 h1{font-size:28px;letter-spacing:-1.3px}
 .toolbar .extra{padding-inline:12px;font-size:15px}
 .toolbar .extra svg{display:none}
 .tune select{font-size:19px}
 .action button{font-size:15px}
}
@media(max-width:374px){
 .toolbar .extra{padding-inline:8px}
 .toolbar .symbol{width:42px}
 .tune select{font-size:17px;padding-left:2px}
}

#menuKeys{display:block;border:0;margin:0}
#menuKeys button{width:100%;margin:0;box-shadow:none;padding:0 6px;border:0;border-bottom:1px solid #0002;background:none;justify-content:space-between;border-radius:0;font-size:17px;font-weight:500}
#menuKeys button:after{content:"";width:6px;height:6px;border:1.5px solid currentColor;border-left:0;border-bottom:0;transform:rotate(45deg);margin-right:4px}
#menuKeys button:enabled:hover{background:#00000008}
#monitor.large .toolbar{margin-top:12px;min-height:52px}
#monitor.large #notice{padding-block:6px;margin-top:6px}
@media (max-width:378px){#infoBtn{letter-spacing:0}}

.brand{margin-left:auto}
header{gap:12px!important}
#infoBtn{border-radius:8px;padding-inline:4px}
#infoBtn:hover{background:#00000007}
@media (max-width:600px){
 header{gap:4px!important}
 .toolbar .extra{font-size:16px;padding-inline:16px}
 .tune select{font-size:20px}
 .toolbar{gap:9px}
}
@media (max-width:365px){
 .toolbar .extra{padding-inline:10px}
 .toolbar{gap:6px}
 .tune select{font-size:17px}
}

.brand{height:43px}
.brand h1{display:flex;align-items:center;line-height:1;font-size:0}
.brand svg.wordmark{display:block;width:143px;height:auto;stroke-width:0;fill:none}
.status{font-weight:515;font-variant-numeric:tabular-nums}
body,button,input,select{font-family:'MiSans','MiSans VF',-apple-system,BlinkMacSystemFont,'Segoe UI Variable Text','Microsoft YaHei UI',sans-serif}
button,.tune select,.toolbar .extra,.keys button,.steel,.orange,select{font-weight:490}
.tune select{font-weight:535}
.wheel{touch-action:none;user-select:none;-webkit-user-select:none}
.wheel button{touch-action:none}
#conn[data-state=up]{background:#1baa58;box-shadow:inset 0 1px 2px #036c43,0 0 0 2px #fff7}
#fontNote{font-size:15px;line-height:1.6;color:#575a52}
#fontNote a{text-decoration:underline;color:inherit;background:none!important;padding:0!important;border:0;box-shadow:none!important;border-radius:0;font-size:inherit!important;min-height:0!important}
#notice{font-weight:490}
#panelout:empty{display:none}
@media(max-width:600px){.brand svg.wordmark{width:111px}.brand{height:34px}}
@media(max-width:365px){.brand svg.wordmark{width:92px}#infoBtn{gap:7px;font-size:14px}.status{letter-spacing:0}}

</style>
</head>
<body>
<main>
<header class="flex">
<button id="infoBtn" class="status" data-screen="status" title="连接与权限"><span id="conn" role="status">连接中</span>DSO2D15</button>
<button class="round" id="refresh" title="重新连接" aria-label="重新连接"><svg viewBox="0 0 24 24"><path d="M20 10a8 8 0 1 0-2 8M20 4v6h-6"/></svg></button>
<div class="brand flex"><h1 aria-label="ScopeAir"><svg class="wordmark" viewBox="0 0 450 125" role="img" aria-label="ScopeAir" xmlns="http://www.w3.org/2000/svg">
<title>ScopeAir</title>
<g transform="translate(2 2)" fill="none" stroke="currentColor" stroke-width="13" stroke-linecap="butt" stroke-linejoin="round">
<path d="M51 28V25C51 13 43 7 30 7S8 14 8 27C8 38 14 43 26 48M34 51C47 56 52 61 52 73C52 87 43 93 30 93S7 86 7 73V70"/>
<path d="M109 51V49C109 39 103 33 93 33S76 39 76 51V75C76 87 82 93 93 93S109 87 109 77V74"/>
<path d="M152 33Q132 33 132 52V74Q132 93 152 93M160 33Q177 34 177 52V74Q177 92 160 93"/>
<path d="M200 28V121M211 34C213 33 217 33 219 33C230 33 236 39 236 51V75C236 87 230 93 219 93Q214 93 211 92"/>
<path d="M297 76C297 88 290 93 278 93S259 87 259 75V51C259 39 266 33 278 33S297 39 297 51V62H270"/>
<path d="M317 98L342 7H345L370 98M339 73H363"/>
<path d="M392 28V98M392 1V16M417 28V98M428 39Q434 32 447 33"/>
</g></svg></h1></div>
</header>
<div class="station">
<div class="display">
<section id="monitor" aria-label="仪器画面">
<figure><canvas id="view" width="800" height="480" aria-label="仪器画面"></canvas><div id="help">正在连接…</div></figure>
<div class="flex" id="notice" role="status" hidden><span id="reason"></span><button id="stopTask" hidden>停止读取</button></div>
<div class="flex toolbar">
<button id="hold" aria-pressed="false" class="steel symbol" title="暂停预览">暂停预览</button>
<button id="save" disabled title="保存 PNG" aria-label="保存 PNG" class="steel symbol"><svg viewBox="0 0 24 24"><path d="M3 6h4l2-3h6l2 3h4a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1Z"/><circle cx="12" cy="12.7" r="4"/></svg></button>
<button class="steel symbol" id="zoom" title="放大画面" aria-label="放大画面" aria-pressed="false"><svg viewBox="0 0 24 24"><path d="M4 9V4h5m6 0h5v5m0 6v5h-5M9 20H4v-5"/></svg></button>
<button class="steel extra push" data-screen="control" id="settingsBtn"><svg viewBox="0 0 24 24"><path d="M3 7h9m5 0h4M3 17h4m5 0h9"/><circle cx="14.5" cy="7" r="2.5"/><circle cx="9.5" cy="17" r="2.5"/></svg>设置</button>
<button class="dark extra" data-screen="menu" id="toolsBtn"><svg viewBox="0 0 24 24"><path d="M3 8h6V2H3zM15 8h6V2h-6zM3 20h6v-6H3zM15 20h6v-6h-6z"/></svg>工具</button>
</div>
</section>
</div>
<div class="tools">
<fieldset id="panel" disabled>
<label class="tune"><select id="function" title="选择旋钮" aria-label="选择旋钮">
<option value="TBASE">时基</option><option value="HPOS">水平位置</option><option value="LEVEL">触发电平</option><option value="CH1SCALE">CH1 档位</option><option value="CH1POS">CH1 位置</option><option value="CH2SCALE">CH2 档位</option><option value="CH2POS">CH2 位置</option></select>
<svg viewBox="0 0 24 24"><path d="m6 9 6 6 6-6"/></svg></label>
<div class="dial" id="dial">
<svg class="marks" viewBox="0 0 240 240" aria-hidden="true"><path id="thin"></path><path id="thick"></path></svg>
<div class="wheel" id="wheel" aria-label="旋钮，滚轮或滑动调节，每次一格">
<button id="minus" data-k="TBASE-" aria-label="左转一格" title="左转一格"></button>
<button id="plus" data-k="TBASE+" aria-label="右转一格" title="右转一格"></button>
<button id="press" data-k="TBASE.PUSH" aria-label="按下" title="按下"></button>
<button hidden data-k="HPOS-" title="左转一格" aria-label="水平位置 左转一格"></button><button hidden data-k="HPOS+" title="右转一格" aria-label="水平位置 右转一格"></button><button hidden data-k="HPOS.PUSH" title="按下" aria-label="水平位置 按下"></button><button hidden data-k="LEVEL-" title="左转一格" aria-label="触发电平 左转一格"></button><button hidden data-k="LEVEL+" title="右转一格" aria-label="触发电平 右转一格"></button><button hidden data-k="LEVEL.PUSH" title="按下" aria-label="触发电平 按下"></button><button hidden data-k="CH1SCALE-" title="左转一格" aria-label="CH1 档位 左转一格"></button><button hidden data-k="CH1SCALE+" title="右转一格" aria-label="CH1 档位 右转一格"></button><button hidden data-k="CH1SCALE.PUSH" title="按下" aria-label="CH1 档位 按下"></button><button hidden data-k="CH1POS-" title="左转一格" aria-label="CH1 位置 左转一格"></button><button hidden data-k="CH1POS+" title="右转一格" aria-label="CH1 位置 右转一格"></button><button hidden data-k="CH1POS.PUSH" title="按下" aria-label="CH1 位置 按下"></button><button hidden data-k="CH2SCALE-" title="左转一格" aria-label="CH2 档位 左转一格"></button><button hidden data-k="CH2SCALE+" title="右转一格" aria-label="CH2 档位 右转一格"></button><button hidden data-k="CH2SCALE.PUSH" title="按下" aria-label="CH2 档位 按下"></button><button hidden data-k="CH2POS-" title="左转一格" aria-label="CH2 位置 左转一格"></button><button hidden data-k="CH2POS+" title="右转一格" aria-label="CH2 位置 右转一格"></button><button hidden data-k="CH2POS.PUSH" title="按下" aria-label="CH2 位置 按下"></button><i></i>
</div>
</div>
<div class="detent"><button id="left" data-k="TBASE-" aria-label="左转一格">−</button>
<button id="right" data-k="TBASE+" aria-label="右转一格">+</button></div>
<div class="keys">
<button class="orange" data-k="RUN"><svg viewBox="0 0 24 24" fill="none"><path d="M3 5v14l10-7ZM17 6v12m4-12v12"/></svg>运行 / 停止</button>
<button class="steel" data-k="SINGLE">单次</button>
<button class="steel" data-k="FORCE">强制</button>
</div>
</fieldset>
<output id="panelout" role="status"></output>
<div id="drawer" hidden>
<div class="bar"><button id="back" aria-label="返回" class="round"><svg viewBox="0 0 24 24"><path d="m15 5-7 7 7 7"/></svg></button><h2 id="title">工具</h2>
<button id="close" class="round push" aria-label="收起"><svg viewBox="0 0 24 24"><path d="M6 6l12 12M6 18 18 6"/></svg></button>
</div>
<div id="menu" hidden>
<button id="tabWave" data-screen="wave"><svg viewBox="0 0 24 24"><path d="M2 12h4V5h6v14h6v-7h4"/></svg>原始波形</button>
<button id="tabMeter" data-screen="measure"><svg viewBox="0 0 24 24"><path d="M3 18a10 10 0 1 1 18 0H3m9-4 5-6"/><circle cx="12" cy="14" r="1.5"/></svg>测量</button>
<button id="tabKeys" data-screen="keys"><svg viewBox="0 0 24 24"><path d="M4 5v14M12 5v14M20 5v14M1 9h6M9 15h6M17 9h6"/></svg>功能键</button>
<button id="tabSource" data-screen="source"><svg viewBox="0 0 24 24"><path d="M2 12q5-16 10 0t10 0"/></svg>信号源</button>
<button id="tabScpi" data-screen="scpi"><svg viewBox="0 0 24 24"><path d="m3 6 6 6-6 6m9 0h9"/></svg>SCPI</button>
<button id="tabScreen" data-screen="screen"><svg viewBox="0 0 24 24"><rect x="2" y="4" width="20" height="15" rx="2"/><path d="M8 22h8"/></svg>屏幕</button>
<button id="tabStatus" data-screen="status"><svg viewBox="0 0 24 24"><path d="M2 7q10-8 20 0M5 11q7-6 14 0M8 15q4-3.5 8 0M12 19v1"/></svg>连接</button>
</div>
<div id="status" class="flow" hidden>
<p id="access">只读</p><span id="mobileAccess" hidden>只读</span><p id="armed" hidden>输出状态需单独查询</p>
<p id="traffic"></p><button id="runQuery" disabled>查询采集状态</button>
<button id="guide">连接与权限</button>
<p id="fontNote">界面字体使用 MiSans · <a href="https://hyperos.mi.com/font/zh/" target="_blank" rel="noreferrer">小米</a></p>
</div>
<div id="screen" class="flow" hidden>
<p id="label">等待画面</p>
<button id="swap" hidden aria-pressed="false" title="只调整显示">红蓝互换</button>
<a id="bmp" href="/image" download="scope.bmp" hidden>原始截图</a><a id="csv" href="/csv" download="scope.csv" hidden>下载 CSV</a><button id="samples" hidden>保存采样点</button>
</div>
<div id="keys" class="flow" hidden><fieldset id="menuKeys" disabled>
<button data-k="CH1"><span class="ch1">CH1</span></button><button data-k="CH2"><span class="ch2">CH2</span></button><button data-k="MATH">数学</button><button data-k="CURSOR">光标</button>
<button data-k="ACQUIRE">采集</button><button data-k="TRIGGER">触发</button><button data-k="MEASURE">测量</button><button data-k="AUTO" title="自动调整，将改变仪器设置">自动设置</button>
<button data-k="DISPLAY">显示</button><button data-k="HORIZONTAL">水平</button><button data-k="DECODE">解码</button></fieldset></div>
<section class="surface" id="control">
<div class="flex between"><h2>快捷设置</h2><output id="feedback" role="status">等待仪器就绪</output></div>
<div class="form">
<select disabled id="setting" aria-label="设置项目"><option value="1">时基 / 格</option><option value="2">CH1 电压 / 格</option><option value="3">CH2 电压 / 格</option><option value="5">采集状态</option><option value="6">CH1 显示</option><option value="7">CH2 显示</option><option value="8">CH1 耦合</option><option value="9">CH2 耦合</option><option value="10">触发扫描</option><option value="11">边沿触发源</option><option value="12">边沿方向</option><option value="13">存储深度</option><option value="14">采集方式</option></select><select disabled id="choice" aria-label="目标档位"></select>
<button disabled id="apply" class="primary">应用设置</button></div>
</section><section id="wave" class="flow" hidden>
<h2>原始波形</h2>
<p>连续模式限 4 k 或 40 k，读取可能短暂停采。</p>
<div class="action">
<button disabled id="live">连续读波形</button>
<button disabled id="record">读取完整记录</button>
</div>
<output id="progress" role="status" class="readout"></output>
<div class="action">
<button hidden id="quickCSV">末帧 CSV</button>
<button hidden id="quickBin">末帧原始数据</button>
<a hidden id="recordLink" class="wide" download>保存上次记录</a>
</div>


</section>
<section id="measure" class="flow" hidden>
<h2>自动测量</h2>
<button id="meter" disabled>读取现有测量</button>
<output id="metrics" class="readout" aria-live="polite"></output>


<button id="basicMeter" disabled>加入双通道常用测量</button>
<button id="meterStream" disabled>开启测量并连续读数</button>
</section>
<section id="source" class="flow" hidden>
<h2>信号源</h2>
<p id="permit">等待仪器授权状态</p>

<label for="dds" class="split" style="display:block">查询项目</label>
<div class="action">
<select id="dds"><option value="SWIT">输出状态</option><option value="TYPE">波形类型</option><option value="FREQ">频率</option><option value="AMP">幅度</option><option value="OFFS">偏置</option><option value="DUTY">占空比</option></select>
<button id="ddsQuery" disabled>查询仪器</button>
</div>
<output id="ddsAnswer" class="readout" role="status"></output>


<button id="ddsEdit" disabled>填写 SCPI 指令</button>
</section>
<section id="scpi" class="flow" hidden>
<h2>SCPI 指令</h2>
<label for="command" style="display:block">单条指令</label>
<input id="command" autocomplete="off" spellcheck="false" autocapitalize="none" maxlength="255" value=":ACQ:SRAT?">
<button id="sendCmd" disabled>发送一条</button>
<output id="answer" class="readout" aria-live="polite"></output>
<a id="binaryLink" download hidden>保存二进制回复</a>
<h3 class="split">常用查询</h3>
<div class="action" id="queries">
<button data-cmd=":TIM:SCAL?">时基</button><button data-cmd=":ACQ:SRAT?">采样率</button><button data-cmd=":ACQ:POIN?">存储深度</button><button data-cmd=":RUN?">采集状态</button>
<button data-cmd=":TRIG:STAT?">触发状态</button><button data-cmd="*IDN?">设备信息</button>
</div>

</section>
</div>
</div>
</div>
</main>
<dialog id="prompt" aria-labelledby="promptTitle" aria-describedby="question">
<form method="dialog" class="flow">
<h2 id="promptTitle">连接与权限</h2>
<p id="question"></p>
<div class="flex"><button class="push" value="cancel" id="dismiss" autofocus>取消</button><button value="ok" id="confirm">确认发送</button></div>
</form>
</dialog>

<script>

'use strict';
const $=id=>document.getElementById(id),canvas=$('view'),ctx=canvas.getContext('2d');
let paused=false, last='', when=0, mode='', points=null, boot=-1;
function pixels(a,kind){
 const out=new Uint16Array(384000);let i=0,j=0;
 if(kind===1){if(a.length!==768000)throw Error();return new Uint16Array(a.buffer,a.byteOffset,384000)}
 if(kind===6){
  while(i<a.length){
   const op=a[i++];let n;
   if(op===127||op===255){
    if(i+2>a.length)throw Error();
    n=a[i]|a[i+1]<<8;i+=2;
   }else n=op<64?op+1:op<127?op-61:op-127;
   if(!n||j+n>out.length)throw Error();
   if(op>=128){
    if(j<800)throw Error();
    while(n--){out[j]=out[j-800];j++}
   }else if(op>=64){
    if(i+2>a.length)throw Error();
    out.fill(a[i]|a[i+1]<<8,j,j+n);j+=n;i+=2;
   }else{
    if(i+2*n>a.length)throw Error();
    while(n--){out[j++]=a[i]|a[i+1]<<8;i+=2}
   }
  }
  if(j!==out.length)throw Error();return out;
 }
 if(kind!==2)throw Error();
 while(i<a.length){
   let h=a[i++],n=1+(h&127);
   if(j+n>out.length||i+(h&128?2:2*n)>a.length)throw Error();
   if(h&128){out.fill(a[i]|(a[i+1]<<8),j,j+n);j+=n;i+=2}
   else while(n--){out[j++]=a[i]|(a[i+1]<<8);i+=2}
 }
 if(j!==out.length)throw Error();return out;
}
function showFrame(buf){
 const d=new DataView(buf),kind=d.getUint16(10,true);
 if(buf.byteLength<512||d.getUint32(20,true)!==buf.byteLength-512)throw Error();
 if(kind===3){
  points=buf;$('samples').hidden=false;
  return '采样点 '+d.getUint32(32,true)+' 点/通道';
 }
 const words=pixels(new Uint8Array(buf,512),kind);
 paint(words);
 preview=words;$('swap').hidden=false;
 return '屏幕帧 #'+d.getUint32(16,true);
}
let preview=null,swapRB=false;
function clearPreview(){
 preview=null;$('swap').hidden=true;
}
function paint(words){
 const im=ctx.createImageData(800,480);
 const red=swapRB?0:11,blue=swapRB?11:0;
 for(let j=0,k=0;j<words.length;j++){
  const v=words[j];im.data[k++]=((v>>red)&31)*255/31;im.data[k++]=((v>>5)&63)*255/63;im.data[k++]=((v>>blue)&31)*255/31;im.data[k++]=255;
 }
 ctx.putImageData(im,0,0);
}
$('swap').onclick=()=>{
 if(!preview)return;
 swapRB=!swapRB;
 $('swap').setAttribute('aria-pressed',String(swapRB));
 $('swap').textContent=swapRB?'恢复原色':'红蓝互换';
 paint(preview);
};
function download(href,name){const a=document.createElement('a');a.href=href;a.download=name;a.click()}
$('samples').onclick=()=>{
 if(!points)return;
 const d=new DataView(points), a=new Int8Array(points,512),m=d.getUint32(28,true),r=d.getUint32(24,true);
 const lines=['time_s,'+(m===3?'ch1_code,ch2_code':(m===1?'ch1_code':'ch2_code'))];
 for(let j=0,k=0;j<a.length;k++)lines.push([k/r,a[j++],...(m===3?[a[j++]]:[])].join(','));
 const url=URL.createObjectURL(new Blob([lines.join('\n')],{type:'text/csv'}));
 download(url,'raw-'+Date.now()+'.csv');setTimeout(()=>URL.revokeObjectURL(url),3000);
};
$('save').onclick=()=>download(canvas.toDataURL('image/png'),'DSO2D15-'+Date.now()+'.png');
$('hold').onclick=()=>{
 if(capture)return;
 paused=!paused;if(!paused)last='';
 holdState();noticeBar();
};
async function get(path){
 const ctrl=new AbortController(), timer=setTimeout(()=>ctrl.abort(),22000);
 if(capture==='long'){stillReading();recordFetch=ctrl}
 try{
  const r=await fetch(path,{cache:'no-store',signal:ctrl.signal});
  if(!r.ok)throw Error('设备未返回数据');
  return await r.arrayBuffer();
 }finally{if(recordFetch===ctrl)recordFetch=null;clearTimeout(timer)}
}
const chunkSize=524288, maxRecord=8000128;
let waveNote='', waveBlobUrl=null;
const crcTable=Uint32Array.from({length:256},(_,i)=>{
 for(let k=0;k<8;k++)i=i>>>1^((i&1)?0xedb88320:0);return i>>>0;
});
function crcFrame(bytes){
 let x=0xffffffff;
 for(let i=0;i<60;i++)x=crcTable[(x^bytes[i])&255]^(x>>>8);
 for(let i=512;i<bytes.length;i++)x=crcTable[(x^bytes[i])&255]^(x>>>8);
 return (~x)>>>0;
}
function unpackRecord(buf,c,expected,offset){
 if(buf.byteLength<513||buf.byteLength>chunkSize+512)throw Error('分段长度错误');
 const a=new Uint8Array(buf),d=new DataView(buf),u=i=>d.getUint32(i,true);
 const page=offset/chunkSize+1;
 if(String.fromCharCode(...a.subarray(0,8))!=='SCOPEAIR'||d.getUint16(8,true)!==1||d.getUint16(10,true)!==4||
  u(12)!==0||!u(16)||u(20)!==a.length-512||u(24)!==c.actual||u(28)!==offset||
  !expected||u(32)!==expected||u(36)!==c.session||u(40)!==c.ack||u(44)!==1||u(48)!==4||
  u(52)!==page||u(56)!==c.actual||c.actual<2128||c.actual>maxRecord||
  a.length-512!==Math.min(chunkSize,c.actual-offset)||u(60)!==crcFrame(a))throw Error('波形分段校验失败');
 return a.subarray(512);
}
async function pageRequest(c,page){
 stillReading();
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),5000);
 let res;
 try{
  res=await fetch('/control',{method:'POST',headers:{'X-Scope-Ticket':String(c.ticket)},
   body:new URLSearchParams({session:c.session,frame:c.frame,setting:4,choice:page}),signal:controller.signal});
 }finally{clearTimeout(timer)}
 if(res.status!==202)throw Error('仪器忙或画面已过期');
 const grant=await res.json();
 if(!grant.id)throw Error('需要新版开发板固件');
 const until=Date.now()+(page===1?365000:95000);
 do{
  await new Promise(resolve=>setTimeout(resolve,95));
  const status=JSON.parse(new TextDecoder().decode(await get('/control')));
  stillReading();
  if(status.session&&status.session!==c.session)throw Error('连接已变化');
  if(status.pending){if(status.pending!==grant.id)throw Error('请求已变化');continue}
  if(!status.enabled||status.session!==c.session||status.ack!==grant.id||status.setting!==4||status.choice!==page||status.result!==1)
    throw Error(status.result===5?'无可读记录、内存不足或数据格式不支持':'未收到本次记录的确认');
  return status;
 }while(Date.now()<until);
 throw Error('读取超时');
}
async function fetchRecord(){
 if(!cap||!cap.enabled||cap.pending||busy)return;
 busy=true;captureStart('long');setControls(false);$('recordLink').hidden=true;
 let c=cap,record=null,id=0,off=0;
 waveNote='正在等待完整记录，校验后可下载。';$('progress').textContent=waveNote;
 try{
  for(let page=1;page<=16;page++){
   c=await pageRequest(c,page);
   if(!record){if(c.actual<2128||c.actual>maxRecord)throw Error('记录过长');record=new Uint8Array(c.actual);id=c.ack}
   if(c.actual!==record.length)throw Error('记录长度发生变化');
   const fragment=unpackRecord(await get('/record'),c,id,off);
   stillReading();record.set(fragment,off);off+=fragment.length;
   $('progress').textContent='已收 '+off+' / '+record.length+' 字节';
   if(off===record.length)break;
   c=JSON.parse(new TextDecoder().decode(await get('/control')));
   if(!c.enabled||c.session!==cap.session||c.pending||c.ack===0||c.setting!==4||c.choice!==page||c.result!==1)throw Error('记录已失效');
  }
  const hdr=String.fromCharCode(...record.subarray(0,29));
  if(off!==record.length||!/^#9[0-9]{27}$/.test(hdr)||Number(hdr.slice(11,20))!==off-128||Number(hdr.slice(20)))throw Error('记录头校验失败');
  const exportLink=$('recordLink');
  if(waveBlobUrl)URL.revokeObjectURL(waveBlobUrl);
  waveBlobUrl=URL.createObjectURL(new Blob([record],{type:'application/octet-stream'}));
  exportLink.href=waveBlobUrl;exportLink.download='DSO2D15-'+Date.now()+'.bin';exportLink.hidden=false;
  exportLink.textContent='保存记录 · '+(off-128).toLocaleString()+' 点';
  waveNote='校验通过，点击保存原始波形';
 }catch(e){connectionError(e);waveNote='中止 · '+(cancelled?'读取已取消':e.message||'连接中断')+'。未自动重试'}
 finally{cap=null;busy=false;last='';captureEnd();$('progress').textContent=waveNote}
}
$('record').onclick=fetchRecord;


let streaming=false,lastTrace=null;
function unpackFast(buf,c,id=0){
 if(buf.byteLength<524||buf.byteLength>80652)throw Error('波形长度错误');
 const a=new Uint8Array(buf),d=new DataView(buf),u=i=>d.getUint32(i,true);
 const str=(i,j)=>String.fromCharCode(...a.subarray(i,j));
 if(str(0,8)!=='SCOPEAIR'||d.getUint16(8,true)!==1||d.getUint16(10,true)!==5||
   !u(16)||u(20)!==a.length-512||u(36)!==c.session||u(40)<=c.ack||id&&u(40)!==id||
   u(48)!==15||u(52)!==1||u(56)!==a.length-512||u(60)!==crcFrame(a))throw Error('波形校验失败');
 if(u(44)!==1||str(512,516)==='SAE!')throw Error(({7:'请先将存储深度设为 4 k 或 40 k',8:'未触发或无新记录',9:'波形不完整或设置变化',10:'另一个程序正在读取波形'})[u(520)]||'仪器未返回波形');
 if(str(512,516)!=='SA06'||u(516)!==1||u(520)!==a.length-524||u(520)<2128)throw Error('数据长度不符');
 const start=524,field=(i,j)=>str(start+i,start+j);
 const header=field(0,29),n=a.length-start-128,mask=field(75,79),rate=Number(field(79,88));
 if(!/^#9[0-9]{27}$/.test(header)||Number(header.slice(2,11))<=128||Number(header.slice(2,11))>n+128||
    Number(header.slice(11,20))!==n||Number(header.slice(20))||!/^(1000|0100|1100)$/.test(mask)||!Number.isFinite(rate)||rate<=0)throw Error('无效的示波器记录头');
 const lines=[];
 for(let j=0;j<2;j++)if(mask[j]==='1'){
  const v=Number(field(47+7*j,54+7*j));
  if(!Number.isFinite(v)||v<=0)throw Error('无效的电压档位');
  lines.push({id:j+1,offset:d.getInt16(start+39+2*j,true),v,color:['#ffe26a','#58e1df'][j]});
 }
 if(n%(2000*lines.length))throw Error('通道数据不完整');
 return {lines,rate,n:n/lines.length,seq:u(16),ack:u(40),ms:u(24),bytes:a.subarray(start),codes:new Int8Array(buf,start+128)};
}
function traceCode(trace,i,j){
 return trace.codes[(Math.floor(i/2000)*trace.lines.length+j)*2000+i%2000];
}
function traceCSV(trace){
 const data=['time_s,'+trace.lines.map(l=>'CH'+l.id+'_code,CH'+l.id+'_V').join(',')];
 for(let i=0;i<trace.n;i++){
  let s=String(i/trace.rate);
  for(let j=0;j<trace.lines.length;j++){
   const k=traceCode(trace,i,j),line=trace.lines[j];s+=','+k+','+((k-line.offset)*line.v/25).toPrecision(9);
  }
  data.push(s);
 }
 return data.join('\n');
}
function drawTrace(t){
 ctx.fillStyle='#070b10';ctx.fillRect(0,0,800,480);
 ctx.strokeStyle='#293943';ctx.lineWidth=1;ctx.beginPath();
 for(let x=20;x<=780;x+=76){ctx.moveTo(x+.5,40);ctx.lineTo(x+.5,440)}
 for(let y=40;y<=440;y+=50){ctx.moveTo(20,y+.5);ctx.lineTo(780,y+.5)}
 ctx.stroke();
 ctx.save();ctx.beginPath();ctx.rect(20,40,760,400);ctx.clip();
 for(let j=0;j<t.lines.length;j++){
  ctx.strokeStyle=t.lines[j].color;ctx.lineWidth=1.5;ctx.beginPath();
  for(let x=0;x<760;x++){
   const lo=Math.floor(t.n*x/760),end=Math.floor(t.n*(x+1)/760);
   let min=128,max=-129,iLo=0,iHi=0;
   for(let i=lo;i<end;i++){
     const v=traceCode(t,i,j);if(v<min){min=v;iLo=i}if(v>max){max=v;iHi=i}
   }
   const a=240-2*(iLo<iHi?min:max),b=240-2*(iLo<iHi?max:min);
   if(!x)ctx.moveTo(x+20.5,a);else ctx.lineTo(x+20.5,a);
   ctx.lineTo(x+20.5,b);
  }
  ctx.stroke();
 }
 ctx.restore();
 ctx.font='16px monospace';
 t.lines.forEach((line,j)=>{ctx.fillStyle=line.color;ctx.fillText('CH'+line.id+'  '+line.v+' V/div',20+j*220,25)});
 ctx.fillStyle='#d5e6ea';ctx.fillText((t.rate/1e6).toFixed(3)+' MSa/s',580,25);
 ctx.fillText(t.n+' pts/ch    '+((t.n-1)*1e6/t.rate).toPrecision(5)+' µs    |    t = 0 at first sample',20,466);
}
function singleReply(buf,c,id){
 if(buf.byteLength<524||buf.byteLength>524800)throw Error('回复长度错误');
 const a=new Uint8Array(buf),d=new DataView(buf),u=i=>d.getUint32(i,true);
 if(String.fromCharCode(...a.subarray(0,8))!=='SCOPEAIR'||d.getUint16(8,true)!==1||d.getUint16(10,true)!==5||
    !u(16)||u(20)!==buf.byteLength-512||u(36)!==c.session||u(40)<=c.ack||id&&id!==u(40)||
    u(48)!==15||u(52)!==1||u(56)!==u(20)||u(60)!==crcFrame(a))throw Error('回复不匹配');
 if(u(44)!==1)throw Error(u(520)===6?'未返回数据，请核对指令和参数':'仪器未确认');
 if(u(512)!==0x36304153||u(516)!==1||u(520)!==a.length-524)throw Error('返回格式错误');
 return {seq:u(16),ack:u(40),raw:a.subarray(524),ms:u(24)};
}
function displayMeters(a){
 if(a.length===1&&a[0]===0)return '仪器测量已关闭。可在仪器上按 MEASURE 开启。';
 if(a.length===1&&a[0]===2)return '在等待新的测量值，请稍后再读取。';
 if(a.length<1307||a.length>1371||a[0]!==1||a.length!==1307+2*a[1306])throw Error('测量记录格式错误');
 const d=new DataView(a.buffer,a.byteOffset,a.byteLength),lines=[];
 const keys=['频率','周期','平均值','最大值','最小值','峰峰值','有效值'];
 for(const ch of [0,1,4]){
   const at=1+261*ch,mask=d.getUint32(at+1,true);if(a[at]!==1||!mask)continue;
   const values=[];
   [0,1,2,3,4,5,10].forEach((n,k)=>{
     if(!(mask&(1<<n)))return;
     const v=d.getFloat64(at+5+8*n,true);
     if(Number.isFinite(v)&&Math.abs(v)<=1e30)values.push(keys[k]+' '+Number(v.toPrecision(6))+(k===0?' Hz':k===1?' s':' V'));
   });
   if(values.length)lines.push((ch===4?'MATH':'CH'+(ch+1))+'   '+values.join('    '));
 }
 return lines.join('\n')||'暂无读数。请检查通道和测量项目。';
}
async function submitOne(cmd,dest,meter=false){
 if(busy||!cap||!cap.enabled||!cap.io||cap.pending)return;
 cmd=cmd.trim();
 if(!/^[\x20-\x7e]{1,255}$/.test(cmd)||cmd.includes(';')){
  $(dest).textContent='请输入一条仪器指令';return;
 }
 const source=sourceWrite(cmd),session=cap.session;
 if(source&&!cap.source){$(dest).textContent='信号源只读';return}
 const query=cmd.split(' ')[0].endsWith('?')&&!/^:?AIR:MEAS\? +/i.test(cmd);
 if(!query){
  const warning=source?'可能改变实际输出，请确认负载和接线。':'这条指令会改变示波器设置。';
  if(!await askUser(source?'确认修改信号源':'确认发送指令',warning+'\n\n'+cmd))return;
  if(!permitOK(session)||source&&!cap.source){$(dest).textContent='连接或权限已变化，未发送';return}
  if(source)$('ddsAnswer').textContent='请重新查询输出状态';
  clearRun();
 }
 if(dest==='answer')$('binaryLink').hidden=true;
 const raw=/^:?AIR:(?:WAVE|BURST)\?|^:?WAV(?:EFORM)?:DATA:(?:ALL|DISP)\?/i.test(cmd);
 if(raw)captureStart('single');
 const t=cap;busy=true;setControls(false);$(dest).textContent='正在等待仪器回复';
 try{
  let [r]=await fastRequest(t,cmd,singleReply);
  if(raw)stillReading();
  if(meter){
   if(r.raw[0]===2&&cmd.endsWith(' BASIC')){
    await new Promise(done=>setTimeout(done,300));
    const fresh=JSON.parse(new TextDecoder().decode(await get('/control')));
    if(!fresh.enabled||fresh.session!==t.session||fresh.pending)throw Error('会话已变化');
    [r]=await fastRequest(fresh,':AIR:MEAS?',singleReply);
   }
   printMeters(displayMeters(r.raw));return;
  }
  let msg='已送出，修改结果请查询确认';
  if(r.raw.length){
   if(r.raw[0]===35||r.raw.length>3000||r.raw.some(x=>x>126||x<32&&![0,10,13].includes(x))){msg='收到 '+r.raw.length+' 字节';if(dest==='answer')replyDownload(r.raw)}
   else{
    msg=new TextDecoder().decode(r.raw).replace(/[\0\r\n]+$/,'');
    if(/^:?RUN(?:NING)?\?$/i.test(cmd)){markRun(msg);if(runRead)msg=runRead}
    if(dest==='ddsAnswer'){
     if(cmd===':DDS:SWIT?')msg=({0:'输出关闭',1:'输出开启',OFF:'输出关闭',ON:'输出开启'})[msg.trim().toUpperCase()]||msg;
     msg=cmd+'  →  '+msg+'  ·  '+new Date().toTimeString().slice(0,8);
    }
    if(cmd.toUpperCase()==='*IDN?'){const f=msg.split(',');if(f.length>2)f[2]='[已隐藏]';msg=f.join(',')}
   }
  }
  $(dest).textContent=msg;
 }catch(e){connectionError(e);$(dest).textContent=cancelled?'读取已取消':'未确认 · '+e.message+'。请核对仪器，未自动重发。'}
 finally{cap=null;last='';busy=false;if(raw)captureEnd()}
}
$('sendCmd').onclick=()=>submitOne($('command').value,'answer');
$('meter').onclick=()=>submitOne(':AIR:MEAS?','metrics',true);
$('basicMeter').onclick=()=>submitOne(':AIR:MEAS? BASIC','metrics',true);
let readingMeters=false;
$('meterStream').onclick=async()=>{
 const btn=$('meterStream');
 if(readingMeters){readingMeters=false;btn.disabled=true;noticeBar();return}
 if(busy||!cap||!cap.io||!cap.enabled||cap.pending)return;
 const session=cap.session;
 if(!await askUser('开启连续测量','将在仪器上开启测量并添加双通道常用测量。停止连续读数后保留测量设置。')||!permitOK(session))return;
 readingMeters=true;busy=true;setControls(false);noticeBar();
 btn.textContent='停止连续读数';btn.disabled=false;
 const t=cap.session;
 let state=cap;
 async function ask(cmd){
  if(!state)state=JSON.parse(new TextDecoder().decode(await get('/control')));
  if(!state.enabled||!state.io||state.session!==t||state.pending)throw Error('测量连接已变化');
  if(!readingMeters||document.hidden)throw Error('已停止读取');
  const [result,next]=await fastRequest(state,cmd,singleReply);
  state=next;return result.raw;
 }
 try{
  const getSwitch=async()=>new TextDecoder().decode(await ask(':MEAS:ENAB?')).replace(/[\0\s]+$/,'').toUpperCase();
  let enabled=await getSwitch();
  if((enabled==='OFF'||enabled==='0')&&readingMeters&&!document.hidden){
   await ask(':MEAS:ENAB ON');
   if(readingMeters)enabled=await getSwitch();
  }
  if(!readingMeters||document.hidden)return;
  if(!['ON','1'].includes(enabled))throw Error('请检查仪器测量开关');
  let start=performance.now(),count=0,first=true,lastDraw=start;
  while(readingMeters&&!document.hidden){
   const raw=await ask(first?':AIR:MEAS? BASIC':':AIR:MEAS?');first=false;
   const line=displayMeters(raw);
   if(raw[0]===0)throw Error(line);
   if(raw[0]===1)count++;
   printMeters(line,'收到 '+count+' 份测量结果，每秒 '+(count*1000/Math.max(1,performance.now()-start)).toFixed(2)+' 份');
   if(raw[0]!==1)await new Promise(done=>setTimeout(done,180));
   if(!readingMeters||document.hidden)break;
   if(!paused&&performance.now()-lastDraw>500){
    const view=await pollView();
    if(view.s.control&&view.s.control.session===t&&view.s.control.enabled&&view.buf&&view.s.frameAge<1200){
     mode=showFrame(view.buf);$('help').hidden=true;$('save').disabled=false;
     when=performance.now()-view.s.frameAge;
     $('label').textContent=mode+' · 同步测量中';
    }
    lastDraw=performance.now();
   }
  }
 }catch(e){connectionError(e);$('metrics').textContent='已停止读取 · '+e.message+'。请核对仪器。'}
 finally{
  readingMeters=false;busy=false;cap=null;last='';
  btn.disabled=true;btn.textContent='开启测量并连续读数';noticeBar();
 }
};
function keyReceipt(buf,c,id){
 if(buf.byteLength!==524)throw Error('按键未获确认');
 const a=new Uint8Array(buf),d=new DataView(buf),u=i=>d.getUint32(i,true);
 if(String.fromCharCode(...a.subarray(0,8))!=='SCOPEAIR'||d.getUint16(8,true)!==1||d.getUint16(10,true)!==5||
   !u(16)||u(20)!==12||u(36)!==c.session||u(40)<=c.ack||id&&id!==u(40)||u(44)!==1||u(48)!==15||
   u(52)!==1||u(56)!==12||u(60)!==crcFrame(a)||u(512)!==0x36304153||u(516)!==1||u(520)!==0)throw Error('按键未获确认');
 return {seq:u(16),ack:u(40)};
}
async function fastRequest(c,message=':AIR:WAVE?',decode=unpackFast){
 let url='/io?session='+c.session+'&frame='+c.frame, options={method:'POST',
  headers:{'X-Scope-Ticket':String(c.ticket),'Content-Type':'text/plain'},body:message};
 const ctl=new AbortController(),timer=setTimeout(()=>ctl.abort(),18000);
 if(capture==='single'||capture==='trace')recordFetch=ctl;
 let id=0;
 try{
  for(;;){
   const r=await fetch(url,{cache:'no-store',...options,signal:ctl.signal});
   if(r.status===200){
    const t=decode(await r.arrayBuffer(),c,id);
    const ticket=Number(r.headers.get('X-Scope-Ticket'));
    return [t,ticket?{...c,ticket,frame:t.seq,ack:t.ack}:null];
   }
   if(r.status!==202)throw Error('请求未确认，请查看仪器');
   const grant=await r.json();
   if(!grant.id||id&&grant.id!==id)throw Error('请求已变化');
   id=grant.id;url='/answer?session='+c.session+'&id='+id;options={};
   await new Promise(resolve=>setTimeout(resolve,45));
  }
 }finally{if(recordFetch===ctl)recordFetch=null;clearTimeout(timer)}
}
$('panel').onclick=async e=>{
 const key=e.target?.closest?.('[data-k]')?.dataset.k||e.target?.dataset?.k;
 if(!key||busy||!cap||!cap.io||cap.pending||!cap.enabled||$('panel').disabled)return;
 const session=cap.session;
 if(['AUTO','RUN','SINGLE','FORCE'].includes(key)){
  const action={AUTO:'自动调整会改变多个仪器设置。',RUN:'切换仪器的运行与停止状态。',SINGLE:'让仪器等待单次触发。',FORCE:'立即向仪器发送一次强制触发。'}[key];
  if(!await askUser('确认面板操作',action)||!permitOK(session))return;
 }
 clearRun();busy=true;setControls(false);attribute($('panelout'),'data-step','0');$('panelout').textContent='';
 try{
  await fastRequest(cap,':AIR:KEY '+key,keyReceipt);
  animateKnob(key);
  paused=false;last='';holdState();noticeBar();
  attribute($('panelout'),'data-step',key.endsWith('+')||key.endsWith('-')?'1':'0');
  $('panelout').textContent='已送出';
 }catch(err){connectionError(err);$('panelout').textContent='按键未确认，未自动补发'}
 finally{cap=null;busy=false}
};
function traceDownload(csv){
 if(!lastTrace)return;
 const url=URL.createObjectURL(new Blob([csv?traceCSV(lastTrace):lastTrace.bytes],{type:csv?'text/csv':'application/octet-stream'}));
 download(url,'DSO2D15-wave-'+Date.now()+(csv?'.csv':'.bin'));setTimeout(()=>URL.revokeObjectURL(url),10000);
}
$('quickCSV').onclick=()=>traceDownload(true);
$('quickBin').onclick=()=>traceDownload(false);
$('live').onclick=async()=>{
 if(streaming){streaming=false;cancelled=true;noticeBar();$('live').disabled=true;$('progress').textContent='等本次读取结束';return}
 if(busy||!cap||!cap.enabled||!cap.io||cap.pending)return;
 busy=true;streaming=true;captureStart('trace');setControls(false);
 $('live').disabled=false;$('live').textContent='停止读波形';$('hold').disabled=true;
 $('progress').textContent='正在读原始采样点，采集可能短暂停顿';clearPreview();
 let begin=performance.now(),count=0,c=cap;
 try{
  while(streaming&&!document.hidden){
   if(!c)c=JSON.parse(new TextDecoder().decode(await get('/control')));
   if(!c.enabled||!c.io||c.pending||c.session!==cap.session)throw Error('连接已变化');
   if(!streaming||document.hidden)break;
   const [t,next]=await fastRequest(c);c=next;count++;
   drawTrace(t);lastTrace=t;when=performance.now();last='';mode='波形 #'+count;
   $('save').disabled=false;$('help').hidden=true;$('quickCSV').hidden=false;$('quickBin').hidden=false;
   setLink('读取波形中','up');$('label').textContent=mode+' · '+(count*1000/Math.max(1,when-begin)).toFixed(2)+' 次/秒';
   $('progress').textContent=t.n.toLocaleString()+' 点/通道 · 仪器用时 '+t.ms+' ms';
  }
  waveNote=count?'已停止，可以保存最后一帧':'已停止';
 }catch(e){connectionError(e);waveNote=cancelled?'读取已取消':'已停止 · '+(e.message||'连接中断')+'。未自动重试'}
 finally{
  streaming=false;busy=false;cap=null;$('progress').textContent=waveNote;
  $('live').textContent='连续读波形';$('live').disabled=true;$('hold').disabled=false;
  if(count){paused=true;$('label').textContent='已保留波形 #'+count}
  else last='';
  captureEnd();
 }
};

let cap=null,busy=false,notice=false,localPending=false,epoch=0;
const setControls=allow=>{
 const io=allow&&cap?.io;
 if(busy){
  generation++;
  $('feedback').textContent=capture?'远程采集占用中':readingMeters?'正在连续测量':'操作中，请稍候';
 }
 for(const id of ['meterStream','meter','sendCmd','basicMeter','live','panel','ddsQuery'])$(id).disabled=!io;
 for(const id of ['setting','choice','apply','record'])$(id).disabled=!allow;
 $('runQuery').disabled=$('menuKeys').disabled=!io;
 $('ddsEdit').disabled=!(io&&cap.source);$('refresh').disabled=busy;
 $('armed').hidden=!cap?.source;
 const access=cap?.source?'可控制仪器与信号源':cap?.enabled?'可控制仪器':remoteCapture?'采集中':'只读';
 if($('access').textContent!==access)$('access').textContent=$('mobileAccess').textContent=access;
 const permit=cap?.source?'允许修改信号源':cap?.io?'信号源只读':'信号源不可用';
 if($('permit').textContent!==permit)$('permit').textContent=permit;
};
const extraLabels={"5":["采集状态",["运行","停止"]],"6":["CH1 显示",["显示","隐藏"]],"7":["CH2 显示",["显示","隐藏"]],"8":["CH1 耦合",["直流 DC","交流 AC","接地 GND"]],"9":["CH2 耦合",["直流 DC","交流 AC","接地 GND"]],"10":["触发扫描",["自动","正常","单次"]],"11":["边沿触发源",["CH1","CH2"]],"12":["边沿方向",["上升沿","下降沿","双边沿"]],"13":["存储深度",["4 k","40 k","400 k","4 M","8 M（单通道）"]],"14":["采集方式",["普通","平均","峰值检测","高分辨率"]]};
function options(){
 const extra=extraLabels[$('setting').value];
 const list=extra?extra[1]:$('setting').value==='1'?['1 µs','2 µs','5 µs','10 µs','20 µs','50 µs','100 µs','200 µs','500 µs','1 ms']:['10 mV','20 mV','50 mV','100 mV','200 mV','500 mV','1 V','2 V'];
 $('choice').replaceChildren(...list.map((s,i)=>new Option(s,''+(i+1))));
  $('choice').value=extra||$('setting').value==='1'?'1':'5';
}
options();$('setting').onchange=options;
function readOnly(){
 cap=null;setControls(false);
 $('feedback').textContent=localPending?'未收到回读 · 请核对仪器':'当前只读 · 等待仪器端就绪';
}
async function controlStatus(s,snapshot=null){
 if(busy)return;
 if(!s.kind||s.frameAge>2200){readOnly();return}
 const c=snapshot||JSON.parse(new TextDecoder().decode(await get('/control')));
 if(busy)return;
 if(!c.enabled){readOnly();return}
 if(epoch&&c.session!==epoch){localPending=false;notice=true}
 if(epoch&&c.session!==epoch){runAck='';runRead='';$('ddsAnswer').textContent='连接已变化，请重新查询'}
 epoch=c.session;cap=c;
 const stamp=c.session+'-'+c.ack;
 if(c.ack&&stamp!==runAck){
  if((localPending||runAck)&&c.setting===5&&c.result===1&&[1,2].includes(c.actual))markRun(c.actual===2?'STOP':'RUN');
  else if(c.setting!==15)runRead='';
  runAck=stamp;
 }
 setControls(!c.pending);
 if(!c.pending&&c.result)localPending=false;
 $('feedback').textContent=c.pending?'等待仪器回读':c.setting===15&&c.result===1?'仪器已回复':c.result===6?'指令未完成 · 请核对仪器':c.setting===4&&c.result===1?'仪器已返回记录':c.result===5?'记录读取失败':c.result===1&&extraLabels[c.setting]?extraLabels[c.setting][0]+' · 已回读 '+(extraLabels[c.setting][1][c.actual-1]||'未知'):c.result===1?['','时基','CH1','CH2'][c.setting]+' · 已回读 '+(c.setting===1?c.actual/1000+' µs':c.actual/1000000+' mV')+'/格':c.result===2?'读回值与请求设置不符':c.result===4?'等待超时 · 请核对仪器':notice?'连接已变化，请核对仪器':'仪器已就绪';
}
$('apply').onclick=async()=>{
 if(!cap||!cap.enabled||cap.pending||busy)return;
 const setting=$('setting'),choice=$('choice'),session=cap.session;
 if(setting.selectedOptions){
  const text=setting.selectedOptions[0].text+'  →  '+choice.selectedOptions[0].text;
  if(!await askUser('应用到示波器',text+'\n\n这将修改仪器的实际设置。'))return;
  if(busy||!cap?.enabled||cap.pending||cap.session!==session){$('feedback').textContent='连接已变化，未发送';return}
 }
 clearRun();busy=true;setControls(false);localPending=true;
 const req=new URLSearchParams({session:cap.session,frame:cap.frame,setting:$('setting').value,choice:$('choice').value});
 $('feedback').textContent='发送中';
 try{
  const ctl=new AbortController(), tm=setTimeout(()=>ctl.abort(),4500);
  const r=await fetch('/control',{method:'POST',headers:{'X-Scope-Ticket':String(cap.ticket)},body:req,signal:ctl.signal});clearTimeout(tm);
  if(r.status!==202)throw Error();
  $('feedback').textContent='等待仪器回读';
 }catch(e){connectionError(e);$('feedback').textContent='未能确认提交 · 请核对仪器';notice=true}
 finally{cap=null;busy=false}
};
let seenSeq=0;
async function pollView(){
 // All live metadata and (if new) the matching image arrive in one request.
 const prev=last?seenSeq:0,station=boot<0?0:boot;
 const ctl=new AbortController(),tm=setTimeout(()=>ctl.abort(),9000);viewCall=ctl;
 try{
  const r=await fetch('/watch?boot='+station+'&frame='+prev+'&hold='+(paused?1:0),{cache:'no-store',signal:ctl.signal});
  if(!r.ok)throw Error('未连上开发板');
  const s=JSON.parse(r.headers.get('X-Scope-View'));
  if(!s||!s.control||!Number.isInteger(s.seq)||!Number.isInteger(s.boot))throw Error('缺少连接状态');
  const buf=await r.arrayBuffer();
  if(!s.kind){
   const status=JSON.parse(new TextDecoder().decode(await get('/status')));
   return {s:{...status,capturing:s.capturing},buf:null};
  }
  if(buf.byteLength){
   const a=new Uint8Array(buf),dv=new DataView(buf),u=i=>dv.getUint32(i,true);
   if(buf.byteLength<=512||buf.byteLength>768512||String.fromCharCode(...a.subarray(0,8))!=='SCOPEAIR'||
      dv.getUint16(8,true)!==1||dv.getUint16(10,true)!==s.kind||u(16)!==s.seq||
      u(20)!==buf.byteLength-512||u(60)!==s.check||u(60)!==crcFrame(a))throw Error('数据校验失败');
   if(s.kind!==3&&(![1,2,6].includes(s.kind)||dv.getUint16(12,true)!==800||dv.getUint16(14,true)!==480))throw Error('未知画面格式');
  }
  return {s,buf:buf.byteLength?buf:null};
 }finally{clearTimeout(tm);if(viewCall===ctl)viewCall=null}
}

// Local display state is separate from USB link, acquisition state and write permission.
let capture='',remoteCapture=false,cancelled=false,recordFetch=null;
let fault='',runRead='',runAck='',netState='',generation=0,viewCall=null,wake=null,polling=false;
function attribute(el,k,v){el.setAttribute?.(k,String(v))}
function holdState(){
 const held=paused&&mode.startsWith('波形');
 $('hold').title=$('hold').textContent=held?'返回仪器画面':paused?'继续预览':'暂停预览';
 attribute($('hold'),'aria-pressed',paused);
}
function noticeBar(){
 const raw=capture==='trace',stop=$('stopTask'),bar=$('notice');
 let text='',kind='busy';
 if(capture)text=cancelled?'正在结束本次读取…':raw?'远程采集中，仪器画面已暂停':'远程采集中，波形刷新已暂停';
 else if(fault){text=fault;kind='error'}
 else if(remoteCapture)text='远程采集中，波形刷新已暂停';
 else if(paused){text=mode.startsWith('波形')?'已保留最后一帧波形':'预览已暂停';kind='info'}
 else if(readingMeters){text='连续测量中';kind='info'}
 else if(runRead){text=runRead;kind='info'}
 stop.hidden=!capture&&!readingMeters;stop.disabled=cancelled;
 stop.textContent=readingMeters?'停止读数':'停止读取';
 bar.hidden=!text;attribute(bar,'data-kind',kind);
 if($('reason').textContent!==text)$('reason').textContent=text;
 $('hold').disabled=!!capture;
}
function setLink(text,state){
 if(netState!==text){$('conn').textContent=text;netState=text}
 attribute($('conn'),'data-state',state);
}
function markRun(value){
 const v=String(value).trim().toUpperCase();
 const state=['0','OFF','STOP'].includes(v)?'STOP · 采集已停止':['1','ON','RUN'].includes(v)?'RUN · 正在采集':'';
 runRead=state?'仪器回读 '+state+'（'+new Date().toTimeString().slice(0,8)+'）':'';
 noticeBar();
}
function clearRun(){runRead='';noticeBar()}
function captureStart(type){
 capture=type;cancelled=remoteCapture=false;fault='';clearRun();
 $('label').textContent=mode||'正在读取';
}
function captureEnd(){
 capture='';cancelled=false;recordFetch=null;remoteCapture=false;
 $('feedback').textContent='正在更新状态';
 holdState();noticeBar();
}
function stillReading(){
 if(cancelled)throw Error('读取已取消');
}
function connectionError(e){
 if(!cancelled&&(e.name==='AbortError'||e.name==='TypeError')){
  fault='连接超时或中断，正在重连';remoteCapture=false;clearRun();setLink('等待重连','down');
 }
}
$('stopTask').onclick=()=>{
 if(readingMeters){$('meterStream').onclick();return}
 if(!capture||cancelled)return;
 cancelled=true;if(streaming)streaming=false;
 if(recordFetch)recordFetch.abort();noticeBar();
};
const views={menu:'工具',control:'设置',wave:'原始波形',measure:'测量',source:'信号源',scpi:'SCPI',keys:'功能键',screen:'屏幕',status:'连接'};
function openView(id){
 $('panel').hidden=!!id;$('drawer').hidden=!id;
 for(const item of Object.keys(views))$(item).hidden=item!==id;
 $('title').textContent=views[id]||'';
 $('back').hidden=!id||id==='menu';
 $('drawer').scrollTop=0;
}
function setTab(button){openView(button.dataset.screen)}
let rotation=0,alertTimer;
function animateKnob(key){
 if(!key.endsWith('+')&&!key.endsWith('-'))return;
 rotation+=key.endsWith('+')?9:-9;
 $('dial').style?.setProperty('--angle',rotation+'deg');
}
if(document.querySelectorAll){
 for(const button of document.querySelectorAll('[data-screen]'))button.onclick=()=>setTab(button);
 $('close').onclick=()=>openView('');
 $('back').onclick=()=>openView('menu');
 $('menuKeys').onclick=e=>$('panel').onclick(e);
// A deliberate gesture means one detent. Never queue steps through a link loss.
 const dial=$('wheel');let drag=null,scrollAt=-1000,suppressUntil=0;
 const turnOK=()=>!$('panel').disabled&&!$('panel').hidden&&!busy&&cap?.enabled&&cap.io&&!cap.pending;
 function nudge(forward){if(turnOK())$(forward?'right':'left').click()}
 dial.addEventListener('keydown',e=>{
  if(!['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.key))return;
  e.preventDefault();if(!e.repeat)nudge(e.key==='ArrowRight'||e.key==='ArrowUp')
 });
 dial.addEventListener('wheel',e=>{
  if(e.ctrlKey||e.metaKey||e.shiftKey||!e.deltaY||$('panel').hidden)return;
  e.preventDefault();const t=performance.now(),dt=t-scrollAt;scrollAt=t;
  if(dt<225||!turnOK())return;
  nudge(e.deltaY<0);
 },{passive:false});
 dial.addEventListener('pointerdown',e=>{
  if(e.button!==0||!e.isPrimary||!turnOK())return;
  const r=dial.getBoundingClientRect();
  drag={x:e.clientX,y:e.clientY,cx:r.x+r.width/2,cy:r.y+r.height/2,
    session:cap.session,key:$('function').value,id:e.pointerId,moved:false,r:r.width/2};
 });
 dial.addEventListener('pointermove',e=>{
  if(!drag||drag.id!==e.pointerId)return;
  if(!drag.moved&&Math.hypot(e.clientX-drag.x,e.clientY-drag.y)>=9){
   drag.moved=true;
   try{dial.setPointerCapture(e.pointerId)}catch{}
  }
 });
 dial.addEventListener('pointercancel',()=>{drag=null});
 dial.addEventListener('pointerup',e=>{
  const d=drag;drag=null;
  if(!d||e.pointerId!==d.id)return;
  const dx=e.clientX-d.x,dy=e.clientY-d.y;
  if(!d.moved&&Math.hypot(dx,dy)<9)return;
  suppressUntil=performance.now()+400;
  if(!turnOK()||d.session!==cap.session||d.key!==$('function').value)return;
  const a=d.x-d.cx,b=d.y-d.cy;
  const t=Math.hypot(a,b)<d.r*.48?(Math.abs(dx)>Math.abs(dy)?dx:-dy):(a*dy-b*dx)/Math.hypot(a,b);
  if(Math.abs(t)>=14)nudge(t>0);
 });
 dial.addEventListener('click',e=>{
  if(e.detail&&performance.now()<suppressUntil){e.preventDefault();e.stopImmediatePropagation()}
 },true);
 const paths=['',''];
 for(let i=-30;i<=30;i++){
  const x=Math.sin(i*Math.PI/40),y=-Math.cos(i*Math.PI/40),r=i%5?108:102;
  paths[i%5?0:1]+='M'+(120+r*x)+' '+(120+r*y)+'L'+(120+116*x)+' '+(120+116*y);
 }
 $('thin').setAttribute('d',paths[0]);$('thick').setAttribute('d',paths[1]);
 $('function').onchange=()=>{
  const key=$('function').value;
  for(const button of $('wheel').querySelectorAll('[data-k]'))button.hidden=!button.dataset.k.startsWith(key);
  for(const [name,suffix] of [['left','-'],['right','+']]){
   $(name).dataset.k=key+suffix;
  }
  rotation=0;$('dial').style.setProperty('--angle','0deg');
  $('dial').style.setProperty('--mark',key.startsWith('CH1')?'#ffe26a':key.startsWith('CH2')?'#58e1df':'#ff6524');
 };
 new MutationObserver(()=>{
  clearTimeout(alertTimer);
  if($('panelout').textContent!=='已送出')attribute($('panelout'),'data-step','0');
  if($('panelout').textContent)alertTimer=setTimeout(()=>$('panelout').textContent='',$('panelout').textContent==='已送出'?780:3200);
 }).observe($('panelout'),{childList:true});
}

$('zoom').onclick=()=>{
 const zoom=$('zoom'),big=$('monitor').classList.toggle('large');
 attribute(zoom,'aria-pressed',big);zoom.title=big?'还原画面':'放大画面';attribute(zoom,'aria-label',zoom.title);
 zoom.querySelector('path').setAttribute('d',big?'M9 4v5H4m16 0h-5V4M4 15h5v5m6 0v-5h5':'M4 9V4h5m6 0h5v5m0 6v5h-5M9 20H4v-5');
 for(const item of document.querySelectorAll('header,.tools'))item.inert=big;
};
document.onkeydown=e=>{
 if(e.key==='Escape'&&!$('prompt').open){
  if($('monitor').classList.contains('large'))$('zoom').onclick();else openView('');
 }
 if(e.repeat&&e.key==='Enter'&&e.target.tagName==='BUTTON')e.preventDefault();
};
function askUser(title,message,action=true){
 const dlg=$('prompt');
 if(!dlg.showModal)return typeof window==='undefined'||(!action?(window.alert(message),true):window.confirm(message));
 if(dlg.open)return false;
 $('promptTitle').textContent=title;$('question').textContent=message;
 $('confirm').hidden=!action;$('dismiss').textContent=action?'取消':'知道了';dlg.returnValue='';
 return new Promise(done=>{dlg.onclose=()=>done(dlg.returnValue==='ok');dlg.showModal()});
}
$('guide').onclick=()=>askUser('汉泰 DSO2D15 · 连接与权限',
 '仅看屏幕 · View\n仪器控制 · Control\n含信号源控制 · Air + Output\n停止传输 · Stop\n\n连接不会开启输出，断开不会关闭输出。',false);
function permitOK(session){return !busy&&cap?.enabled&&cap.io&&!cap.pending&&cap.session===session}
function sourceWrite(cmd){return /^:?(?:DDS:|MASK:(?:SOO(?:UTPUT)?|OUTP(?:UT)?)(?: |$))/i.test(cmd)&&!cmd.split(' ')[0].endsWith('?')}
function fillCommand(value){$('command').value=value;$('command').focus()}
$('queries').onclick=e=>{if(e.target.dataset.cmd)fillCommand(e.target.dataset.cmd)};
$('ddsEdit').onclick=()=>{if(!cap?.source)return;setTab($('tabScpi'));fillCommand(':DDS:'+$('dds').value+' ')};
$('ddsQuery').onclick=()=>submitOne(':DDS:'+$('dds').value+'?','ddsAnswer');
$('runQuery').onclick=()=>submitOne(':RUN?','panelout');
$('dds').onchange=()=>{$('ddsAnswer').textContent='尚未查询'};
let binaryURL='';
function replyDownload(data){
 const a=$('binaryLink');
 if(binaryURL)URL.revokeObjectURL(binaryURL);
 binaryURL=URL.createObjectURL(new Blob([data],{type:'application/octet-stream'}));
 a.href=binaryURL;a.download='DSO2D15-reply-'+Date.now()+'.bin';a.hidden=false;
}
function printMeters(line,detail=''){
 const elem=$('metrics');elem.textContent=line+(detail?'\n'+detail:'');
 if(!document.createElement||!/^CH[12] |^MATH /.test(line))return;
 const table=document.createElement('table'),cols=[],rows=new Map();
 for(const one of line.split('\n')){
  const [id,...pairs]=one.split(/ {3,}/);cols.push(id);
  for(const pair of pairs){
   const n=pair.indexOf(' '),key=pair.slice(0,n);
   if(!rows.has(key))rows.set(key,{});
   rows.get(key)[id]=pair.slice(n+1);
  }
 }
 const header=table.insertRow();header.insertCell().textContent='测量项';
 for(const id of cols){const cell=header.insertCell();cell.textContent=id;cell.className=id.toLowerCase()}
 for(const [key,values] of rows){
  const row=table.insertRow();row.insertCell().textContent=key;
  for(const id of cols)row.insertCell().textContent=values[id]??'—';
 }
 elem.replaceChildren(table);if(detail)elem.append(detail);
}
function schedule(ms){clearTimeout(wake);wake=setTimeout(tick,ms)}
$('refresh').onclick=()=>{
 if(busy)return;
 ++generation;readOnly();last='';seenSeq=0;fault='';remoteCapture=false;
 setLink('正在重连','idle');clearRun();
 if(viewCall)viewCall.abort();
 if(!polling)schedule(0);
};
function resetDevice(){
 $('answer').textContent=$('metrics').textContent='';
 $('ddsAnswer').textContent='尚未查询';runAck='';runRead='';
 epoch=0;localPending=false;notice=false;
 seenSeq=0;clearPreview();last='';points=null;$('samples').hidden=true;
 mode='';$('help').hidden=false;$('save').disabled=true;ctx.clearRect(0,0,800,480);
 if(boot>=0){paused=false;holdState();$('panelout').textContent='设备已重连，请核对仪器状态。'}
}
async function tick(){
 if(busy){schedule(300);return}
 const v=generation;
 polling=true;let wait=300;
 try{
  const {s,buf}=await pollView();
  if(busy||v!==generation)return;
  if(s.boot!==boot)resetDevice();
  boot=s.boot;
  fault='';remoteCapture=!!s.capturing;
  const fresh=s.kind&&s.frameAge<=2200;
  if(!fresh&&!remoteCapture)runRead='';
  if(!s.usb){setLink('USB 未启动','idle');if(mode)fault='USB 未启动，保留上次画面'}
  else if(remoteCapture)setLink('远程采集','up');
  else if(s.kind&&!fresh){setLink('画面已过期','idle');fault='画面已过期，操作已锁定'}
  else if(fresh)setLink('仪器已连接','up');
  else setLink(s.reads||s.writes?'等待仪器画面':'等待 USB 连接','idle');
  $('traffic').textContent='USB 读取 '+s.reads.toLocaleString()+' · 写入 '+s.writes.toLocaleString()+(s.gentle?' · 已限速，请检查供电':'');
  $('csv').hidden=!s.csv||s.age<=600;$('bmp').hidden=!s.image||s.age<=600;
  $('help').textContent=s.reads||s.writes?'等待仪器画面':'等待 USB 连接';
  const key=s.kind?'F'+s.commits+'-'+s.seq+'-'+s.check:s.image&&s.age>600?'I'+s.writes:'';
  if(!remoteCapture&&!paused&&key&&key!==last){
   if(s.kind){
    if(!buf){seenSeq=0;wait=45;readOnly();noticeBar();return}
    mode=showFrame(buf);seenSeq=s.seq;
   }else{
    const img=await createImageBitmap(new Blob([await get('/image')]));
    if(v!==generation||busy||paused){img.close();return}
    ctx.drawImage(img,0,0,800,480);img.close();clearPreview();mode='单张截图';
   }
   if(s.kind!==3){$('help').hidden=true;$('save').disabled=false}
   last=key;when=performance.now()-(s.kind?s.frameAge:s.age);
  }
  if(!s.kind&&mode.startsWith('屏幕帧')&&!remoteCapture)fault='仪器未传屏，保留上次画面';
  const age=Math.max(0,(performance.now()-when)/1000);
  $('label').textContent=paused?(mode.startsWith('波形')?'已保留'+mode:'预览已暂停'):mode?mode+' · '+age.toFixed(1)+' 秒前':'尚无画面';
  if(remoteCapture||!s.usb){readOnly();if(remoteCapture)$('feedback').textContent='远程采集占用中'}
  else await controlStatus(s,s.control);
  noticeBar();
  wait=remoteCapture?280:s.kind&&!paused?(buf?12:40):450;
 }catch(e){
  if(v!==generation||busy)return;
  seenSeq=0;last='';remoteCapture=false;readOnly();
  setLink('自动重连中','down');
  fault=(e.name==='SyntaxError'||/校验|未知画面|缺少连接/.test(e.message))?'画面校验失败，正在重试':'连接中断，正在重试';
  clearRun();$('label').textContent=mode?'保留上次画面':'等待连接';
  if(!mode)$('help').textContent='无法读取画面\n请检查局域网连接或点击右上角重新连接。';
  wait=3000;
 }finally{polling=false;schedule(v!==generation?0:wait)}
}
tick();
</script></body></html>)SCOPE";
