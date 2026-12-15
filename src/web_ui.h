#pragma once
// The settings page. Its texts follow the game's language (the console's until known) ("lang" in /api/status: es or en).
static const char WEB_UI[]=R"HTML(<!doctype html><html lang="es"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#3B146B"><title>Miami YTRadio</title>
<style>
:root{--card:rgba(52,16,96,.52);--card2:rgba(40,10,78,.5);--line:rgba(255,190,220,.16);--text:#fff4f8;--mute:#e0bfd6;--acc:#C9349B;--acc2:#FF9B55;--pink:#F36A78;--sun:#FFB458;--ok:#5ef2c0;--warn:#FFB458;--glass:blur(16px) saturate(1.25)}
*{box-sizing:border-box}html,body{margin:0}html{background:#9a7fd6}
body{color:var(--text);font:16px/1.45 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;opacity:0;transition:opacity .2s;min-height:100vh}body.ready{opacity:1}
body:before{content:'';position:fixed;inset:0;z-index:-2;background:#b58ad8 url(/bg.jpg) center bottom/cover no-repeat}
body:after{content:'';position:fixed;inset:0;z-index:-1;background:linear-gradient(180deg,rgba(59,20,107,.32) 0%,rgba(59,20,107,.06) 40%,rgba(59,20,107,.12) 100%)}
.wrap{max-width:880px;margin:0 auto;padding:22px 18px 70px}
header{display:flex;align-items:center;gap:14px;margin-bottom:18px}
.logo{width:56px;height:56px;border-radius:0;flex:none;box-shadow:0 0 0 3px rgba(255,255,255,.18),0 6px 24px rgba(201,52,155,.5)}
header h1{font-size:24px;margin:0;line-height:1.1;font-weight:800;letter-spacing:.02em;text-transform:uppercase;font-stretch:condensed;text-shadow:0 2px 14px rgba(59,20,107,.8)}
header small{color:var(--mute);font-size:13px;text-shadow:0 1px 6px rgba(26,8,51,.9)}
.pill{margin-left:auto;display:flex;align-items:center;gap:8px;padding:7px 12px;border-radius:99px;background:var(--card);border:1px solid var(--line);font-size:13px;color:var(--mute);white-space:nowrap;-webkit-backdrop-filter:var(--glass);backdrop-filter:var(--glass)}
.dot{width:9px;height:9px;border-radius:50%;background:var(--warn)}.pill.on .dot{background:var(--ok);box-shadow:0 0 8px var(--ok)}
.card{background:var(--card);border:1px solid var(--line);border-radius:22px;padding:20px;margin:16px 0;-webkit-backdrop-filter:var(--glass);backdrop-filter:var(--glass);box-shadow:0 14px 40px rgba(20,4,40,.35)}
.now{position:relative;overflow:hidden;display:flex;gap:20px;align-items:center;padding:22px}
.now .bgart{position:absolute;inset:-40px;background-size:cover;background-position:center;filter:blur(40px) saturate(1.3);opacity:.3;z-index:0}
.now>*:not(.bgart){position:relative;z-index:1}
.cover{width:150px;height:150px;border-radius:16px;background:rgba(59,20,107,.7) center/cover;flex:none;box-shadow:0 10px 30px rgba(20,4,40,.6)}
.info{flex:1;min-width:0}.eyebrow{font-size:12px;letter-spacing:.12em;text-transform:uppercase;color:var(--sun);font-weight:700}
.title{font-size:24px;font-weight:800;margin:4px 0 2px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.artist{color:#f7dbe8;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.state{color:var(--mute);font-size:13px;margin-top:6px}.err{color:#ffb3b3;font-size:13px;margin-top:4px}
.netwarn{margin:12px auto 0;max-width:520px;text-align:left;background:rgba(243,106,120,.14);border:1px solid rgba(243,106,120,.55);border-radius:14px;padding:12px 14px;font-size:14px;line-height:1.45}.netwarn b{display:block;color:#ffe3ea;font-size:15px;margin-bottom:4px}.netwarn p{margin:0 0 6px}.netwarn .doms{font-family:ui-monospace,Menlo,monospace;color:var(--sun);word-break:break-word}.netwarn a{color:#ffe3ea;font-weight:700}.netwarn ul{margin:2px 0 8px;padding-left:20px}.netwarn li{margin:3px 0}
.controls{display:flex;align-items:center;gap:10px;margin-top:14px;flex-wrap:wrap}
button{font:inherit;color:var(--text);background:rgba(255,255,255,.08);border:1px solid var(--line);border-radius:12px;padding:10px 16px;cursor:pointer}
button:hover,button:focus-visible{background:rgba(255,255,255,.16)}button:disabled{opacity:.5;cursor:default}
.ib{width:46px;height:46px;padding:0;border-radius:50%;display:grid;place-items:center}.ib svg{width:20px;height:20px;fill:currentColor}
.ib.on{background:var(--acc);border-color:var(--acc);color:#fff}
.big{width:58px;height:58px;background:linear-gradient(135deg,var(--pink),var(--sun));color:#3B146B;border:0;box-shadow:0 6px 20px rgba(255,155,85,.45)}.big:hover{background:linear-gradient(135deg,var(--pink),var(--sun));filter:brightness(1.08)}.big svg{width:24px;height:24px}
.vol{display:flex;align-items:center;gap:8px;margin-left:auto;color:var(--mute);font-size:13px}.vol svg{width:18px;height:18px;fill:currentColor}
input[type=range]{accent-color:var(--pink);width:130px}
.tl{display:flex;align-items:center;gap:10px;margin-top:10px;font-size:12px;color:var(--mute);font-variant-numeric:tabular-nums}.tl input[type=range]{flex:1;width:auto;min-width:0}
.primary{background:linear-gradient(135deg,var(--acc),var(--pink) 55%,var(--acc2));border:0;font-weight:700;padding:13px 22px;box-shadow:0 6px 22px rgba(201,52,155,.4)}.primary:hover{filter:brightness(1.08);background:linear-gradient(135deg,var(--acc),var(--pink) 55%,var(--acc2))}
.link{background:none;border:0;color:var(--mute);padding:6px 8px;text-decoration:underline}.link:hover{background:none;color:var(--text)}
h2{font-size:19px;margin:0 0 4px;font-weight:800;letter-spacing:.02em}.sub{color:var(--mute);margin:0 0 16px;font-size:14px}
.tabs{display:flex;gap:6px;background:rgba(20,4,40,.45);border:1px solid var(--line);padding:5px;border-radius:14px;margin-bottom:18px;width:max-content;max-width:100%}
.tabs button{border:0;background:none;color:var(--mute);border-radius:10px;padding:8px 16px;white-space:nowrap}.tabs button.sel{background:linear-gradient(135deg,rgba(201,52,155,.85),rgba(243,106,120,.85));color:#fff}
.hidden{display:none!important}
.steps{display:grid;gap:12px;margin:6px 0 16px}.step{display:flex;gap:12px;align-items:flex-start}.n{width:26px;height:26px;border-radius:50%;background:linear-gradient(135deg,var(--acc),var(--pink));display:grid;place-items:center;font-size:13px;font-weight:700;flex:none;font-style:normal}
.code{font:700 34px/1.1 ui-monospace,Menlo,monospace;letter-spacing:4px;color:var(--sun);background:rgba(20,4,40,.55);border:1px dashed rgba(255,180,88,.5);border-radius:14px;padding:14px 18px;display:inline-block;margin:4px 0}
a{color:var(--sun)}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:14px;max-height:620px;overflow:auto;padding:4px 6px 4px 2px}
.tile{min-width:0;background:var(--card2);border:1px solid var(--line);border-radius:16px;padding:10px;cursor:pointer;transition:transform .12s,border-color .12s;position:relative}
.tile:hover{transform:translateY(-2px);border-color:rgba(243,106,120,.6)}.tile img,.tile .ph{width:100%;aspect-ratio:1;border-radius:11px;object-fit:cover;background:rgba(123,32,143,.5);display:block}
.tile b{display:block;margin-top:8px;font-size:14px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.tile span{font-size:12px;color:var(--mute);display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.tile.active{border-color:var(--pink);box-shadow:0 0 0 2px rgba(243,106,120,.45),0 8px 26px rgba(201,52,155,.35)}.tile .badge{position:absolute;top:16px;left:16px;background:linear-gradient(135deg,var(--pink),var(--sun));color:#3B146B;font-size:11px;font-weight:800;padding:3px 8px;border-radius:99px}
.row{display:flex;gap:10px;flex-wrap:wrap}.row input{flex:1;min-width:220px}
input[type=url],input[type=search]{font:inherit;color:var(--text);background:rgba(20,4,40,.5);border:1px solid var(--line);border-radius:12px;padding:12px 14px}
.bar{display:flex;align-items:center;gap:8px;margin-top:16px;flex-wrap:wrap}
details summary{cursor:pointer;list-style:none;display:flex;align-items:center;gap:8px}details summary::-webkit-details-marker{display:none}
details summary:after{content:'▾';color:var(--mute);margin-left:auto}details[open] summary:after{content:'▴'}
.q{list-style:none;padding:0;margin:14px 0 0;max-height:420px;overflow:auto}.q li{display:flex;align-items:center;gap:12px;padding:8px;border-radius:12px;cursor:pointer}
.q li:hover{background:rgba(255,255,255,.08)}.q img{width:44px;height:44px;border-radius:8px;object-fit:cover;background:rgba(123,32,143,.5);flex:none}
.q .t{min-width:0}.q .t b,.q .t span{display:block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.q .t b{font-weight:500;font-size:14px}.q .t span{font-size:12px;color:var(--mute)}
.songs{max-height:520px}.songs li .go{margin-left:auto;flex:none;width:36px;height:36px;border-radius:50%;display:grid;place-items:center;background:linear-gradient(135deg,var(--pink),var(--sun));color:#3B146B;opacity:.85}.songs li .go svg{width:16px;height:16px;fill:currentColor}.songs li:hover .go{opacity:1}.q li.cur{background:rgba(243,106,120,.18)}.q li.cur b{color:var(--sun);font-weight:700}
.help{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:12px;color:var(--mute);font-size:14px}.help div{background:rgba(20,4,40,.4);border:1px solid var(--line);border-radius:14px;padding:14px}.help b{color:var(--text);display:block;margin-bottom:4px}
.opts{display:flex;gap:8px;flex-wrap:wrap;margin-top:14px}
.chip{display:inline-flex;align-items:center;gap:7px;font-size:13px;font-weight:600;padding:7px 13px 7px 10px;border-radius:99px;background:rgba(20,4,40,.35);color:var(--mute);transition:background .15s,color .15s,border-color .15s}
.chip svg{width:16px;height:16px;fill:currentColor;flex:none}.chip i{width:26px;height:15px;border-radius:99px;background:rgba(255,255,255,.18);position:relative;flex:none;transition:background .15s}
.chip i:after{content:'';position:absolute;top:2px;left:2px;width:11px;height:11px;border-radius:50%;background:#fff;transition:transform .15s}
.chip.on{color:#fff;border-color:rgba(243,106,120,.7);background:rgba(201,52,155,.35)}.chip.on i{background:linear-gradient(135deg,var(--pink),var(--sun))}.chip.on i:after{transform:translateX(11px)}
#bLike.on{background:linear-gradient(135deg,var(--pink),var(--acc));border-color:transparent;color:#fff;animation:pop .35s}
@keyframes pop{40%{transform:scale(1.18)}}
.q li .acts{margin-left:auto;display:flex;gap:4px;flex:none;opacity:0;transition:opacity .15s}.q li:hover .acts,.q li.cur .acts{opacity:1}
.q li .acts button{width:30px;height:30px;padding:0;border-radius:50%;font-size:13px;line-height:1;background:rgba(20,4,40,.4)}.q li .acts button:hover{background:rgba(243,106,120,.35)}
@media(hover:none){.q li .acts{opacity:1}}
.q .num{width:22px;text-align:right;font-size:12px;color:var(--mute);flex:none;font-variant-numeric:tabular-nums}.q li.cur .num{color:var(--sun)}
.songs li .nx{margin-left:auto;flex:none;font-size:12px;font-weight:600;padding:6px 11px;border-radius:99px;background:rgba(20,4,40,.4)}.songs li .nx+.go{margin-left:6px}
.games{display:flex;gap:8px;overflow-x:auto;padding-bottom:4px;margin-bottom:14px;scrollbar-width:none}.games::-webkit-scrollbar{display:none}
.games button{flex:none;font-size:13px;font-weight:700;padding:8px 14px;border-radius:99px;background:rgba(20,4,40,.4);color:var(--mute)}
.games button.sel{background:linear-gradient(135deg,var(--acc),var(--pink));border-color:transparent;color:#fff}
.stations{display:grid;grid-template-columns:repeat(auto-fill,minmax(132px,1fr));gap:12px;max-height:560px;overflow:auto;padding:2px}
.feat{margin:4px 0 22px;padding:16px 16px 14px;border-radius:20px;background:linear-gradient(135deg,rgba(243,106,120,.16),rgba(122,60,220,.18));border:1px solid rgba(255,255,255,.08)}
.feat .fh{display:flex;align-items:center;gap:10px;margin-bottom:4px}.feat h3{margin:0;font-size:17px;display:flex;align-items:center;gap:8px;white-space:nowrap;min-width:0}.feat h3 i,.feat #fAll{white-space:nowrap;flex:none}
.feat h3 i{font-style:normal;font-size:10px;font-weight:800;letter-spacing:.08em;padding:3px 8px;border-radius:99px;background:linear-gradient(135deg,var(--pink),var(--sun));color:#3B146B}
.feat .fh .sp{flex:1}.feat .fh .arr{width:32px;height:32px;padding:0;border-radius:50%;display:grid;place-items:center;font-size:16px;line-height:1}
.feat .sub{margin:0 0 12px}.feat .fgames{margin-bottom:12px}
.frow{display:grid;grid-auto-flow:column;grid-auto-columns:150px;gap:12px;overflow-x:auto;scroll-snap-type:x mandatory;scroll-behavior:smooth;padding:2px 2px 6px;scrollbar-width:none}.frow::-webkit-scrollbar{display:none}
.frow .st{scroll-snap-align:start}
.st{position:relative;text-align:left;padding:0;cursor:pointer;border:1px solid var(--line);border-radius:16px;overflow:hidden;background:var(--card2);transition:transform .12s,border-color .12s,box-shadow .12s}
.st:hover{transform:translateY(-2px);border-color:rgba(243,106,120,.6);background:var(--card2)}
.st .art{display:block;aspect-ratio:1;background:#1a0833 center/auto 100% no-repeat;position:relative;transition:background-size .25s}.st:hover .art{background-size:auto 108%}
.st .art:after{content:'';position:absolute;inset:0;background:linear-gradient(180deg,transparent 55%,rgba(20,4,40,.75))}
.st .txt{display:block;padding:9px 11px 11px}.st b{display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;font-size:14px;line-height:1.25;overflow:hidden}.st .genre{display:block;font-size:12px;font-weight:600;color:var(--sun);margin-top:3px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.st .g{display:block;font-size:11px;color:var(--mute);text-transform:uppercase;letter-spacing:.08em;margin-top:2px}
.yt{position:absolute;top:8px;right:8px;z-index:2;width:30px;height:30px;border-radius:50%;display:grid;place-items:center;background:rgba(20,4,40,.7);color:#fff;opacity:.85;transition:opacity .15s,background .15s}.yt:hover{opacity:1;background:#e62117}.yt svg{width:15px;height:15px;fill:currentColor}
.ytl{display:inline-flex;align-items:center;gap:5px;margin-left:8px;font-size:12px;color:var(--mute);text-decoration:none;vertical-align:middle}.ytl:hover{color:#fff}.ytl svg{width:14px;height:14px;fill:currentColor}
.st .live{position:absolute;top:8px;left:8px;z-index:1;display:none;align-items:center;gap:5px;background:linear-gradient(135deg,var(--pink),var(--sun));color:#3B146B;font-size:10px;font-weight:800;letter-spacing:.06em;padding:3px 8px;border-radius:99px}
.st .live:before{content:'';width:6px;height:6px;border-radius:50%;background:#3B146B;animation:blink 1.2s infinite}
@keyframes blink{50%{opacity:.25}}
.st.active{border-color:var(--pink);box-shadow:0 0 0 2px rgba(243,106,120,.5),0 10px 28px rgba(201,52,155,.4)}.st.active .live{display:inline-flex}
/* vi-ytm 1.0.6: the queue in view (a side panel on a wide screen, right after "Now playing" on a phone) */
.layout{display:grid;grid-template-columns:minmax(0,1fr);column-gap:18px}
.upnext{margin-top:8px;font-size:13px;color:var(--mute);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;cursor:pointer}.upnext b{color:var(--text);font-weight:600}.upnext:hover b{text-decoration:underline}
.qpanel{display:flex;flex-direction:column}
.qhead{display:flex;align-items:flex-end;justify-content:space-between;gap:10px}.qhead h2{margin:0}.qhead .sub{margin:0;white-space:nowrap}
.qsrc{display:block;font-size:13px;font-weight:700;color:var(--sun);overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:260px}
.qtools{display:flex;gap:8px;align-items:center;margin-top:12px}.qtools input{flex:1;min-width:0;padding:9px 12px;font-size:14px}.qtools .link{white-space:nowrap}
.qmsg{display:flex;align-items:center;gap:9px;color:var(--mute);font-size:14px;margin:12px 2px 0}.qmsg:empty{display:none}
.spin{width:15px;height:15px;border:2px solid rgba(255,255,255,.25);border-top-color:var(--sun);border-radius:50%;animation:spin .8s linear infinite;flex:none}@keyframes spin{to{transform:rotate(360deg)}}
.qpanel .q{margin-top:10px;position:relative;transition:opacity .2s}.qpanel.loading .q{opacity:.4;pointer-events:none}
.qpanel .q .t{flex:1}.q li.nomatch{display:none!important}.q li.qsep{display:block;cursor:default;background:none!important;padding:14px 8px 6px;font-size:11px;font-weight:800;letter-spacing:.08em;text-transform:uppercase;color:var(--sun)}.q li.nxt{background:rgba(255,255,255,.05)}
.q li .tag{flex:none;align-self:flex-start;width:fit-content;margin-bottom:3px;font-size:9px;line-height:1.3;font-weight:800;letter-spacing:.06em;text-transform:uppercase;padding:2px 7px;border-radius:99px;background:linear-gradient(135deg,var(--pink),var(--sun));color:#3B146B}.q li .t .tag{display:block}.q li.nxt .tag{background:rgba(255,255,255,.14);color:var(--text)}
.qmore{width:100%;margin-top:10px}
@media(min-width:980px){.wrap{max-width:1260px}.layout{grid-template-columns:minmax(0,1fr) 380px;grid-template-areas:"now side" "choose side" "hist side" "how side";align-items:start}
 .a-now{grid-area:now}.a-choose{grid-area:choose}.a-hist{grid-area:hist}.a-how{grid-area:how}
 .a-side{grid-area:side;position:sticky;top:16px;max-height:calc(100vh - 32px)}.a-side .q{flex:1;min-height:120px;max-height:none}.qmore{display:none!important}}
@media(max-width:979px){.qpanel .q{max-height:none}.qpanel:not(.all):not(.filtering) .q li.far{display:none}}
@media(max-width:620px){.qpanel .q .num{display:none}.qpanel .q li{gap:10px;padding:7px 6px}.qpanel .q li .acts button{width:28px;height:28px}}
.toast{position:fixed;left:50%;bottom:22px;transform:translateX(-50%);background:rgba(59,20,107,.92);border:1px solid rgba(243,106,120,.6);color:#ffe3ea;padding:12px 18px;border-radius:12px;max-width:90vw;opacity:0;transition:opacity .2s;pointer-events:none}.toast.show{opacity:1}
@media(max-width:620px){.feat{padding:14px 12px 12px;margin-left:-4px;margin-right:-4px}.feat .fh .arr{display:none}.feat h3{font-size:16px}.frow{grid-auto-columns:132px}.tabs{display:grid;grid-template-columns:1fr 1fr;width:100%}.tabs button:last-child:nth-child(odd){grid-column:span 2}.tabs button{padding:9px 8px}.opts{justify-content:center}.stations{grid-template-columns:repeat(2,minmax(0,1fr));max-height:none}body:before{background-position:86% bottom}.now{flex-direction:column;text-align:center}.controls{justify-content:center}.vol{margin:6px auto 0}.cover{width:180px;height:180px}.info{width:100%}.pill span{display:none}.grid{grid-template-columns:repeat(2,minmax(0,1fr));gap:10px}.wrap{padding:14px 12px 50px}.card{padding:16px}}
</style>
<div class="wrap">
<header><img class="logo" src="/logo.png" alt=""><div><h1 id="station">YT Music</h1><small data-t="tagline"></small></div><div class="pill" id="pill"><i class="dot"></i><span id="gameTxt"></span></div></header>

<div class="layout">
<section class="card now a-now"><div class="bgart" id="bgart"></div><div class="cover" id="cover"></div><div class="info">
<div class="eyebrow" id="eyebrow" data-t="nowPlaying"></div><div class="title" id="title"></div><div class="artist" id="artist"></div><div class="upnext hidden" id="upNext"><span data-t="upNext"></span> <b id="upNextT"></b></div><div class="state"><span id="state"></span><a class="ytl hidden" id="ytNow" target="_blank" rel="noopener"></a></div><div class="err" id="error"></div><div class="netwarn hidden" id="netWarn"></div>
<div class="tl hidden" id="tl"><span id="tCur">0:00</span><input type="range" id="seek" min="0" max="1" step="1" value="0"><span id="tLen">0:00</span></div>
<div class="controls"><button class="ib" id="bShuffle"><svg viewBox="0 0 24 24"><path d="M10.6 9.2 5.4 4 4 5.4l5.2 5.2zM14.5 4l2 2L4 18.6 5.4 20 18 7.5l2 2V4zm.3 9.4-1.4 1.4 3.1 3.1-2 2H20v-5.5l-2 2z"/></svg></button> <button class="ib" data-action="prev" id="bPrev"><svg viewBox="0 0 24 24"><path d="M6 6h2v12H6zm3.5 6 8.5 6V6z"/></svg></button>
<button class="ib big" id="bPlay"><svg viewBox="0 0 24 24" id="playIcon"><path d="M8 5v14l11-7z"/></svg></button>
<button class="ib" data-action="next" id="bNext"><svg viewBox="0 0 24 24"><path d="M16 6h2v12h-2zM6 18l8.5-6L6 6z"/></svg></button>
<button class="ib" id="bLike"><svg viewBox="0 0 24 24"><path d="M12 21.4 10.6 20C5.4 15.4 2 12.3 2 8.5 2 5.4 4.4 3 7.5 3c1.7 0 3.4.8 4.5 2.1C13.1 3.8 14.8 3 16.5 3 19.6 3 22 5.4 22 8.5c0 3.8-3.4 6.9-8.6 11.5z"/></svg></button>
<div class="vol"><svg viewBox="0 0 24 24"><path d="M3 9v6h4l5 5V4L7 9zm13.5 3A4.5 4.5 0 0 0 14 8v8a4.5 4.5 0 0 0 2.5-4z"/></svg><input id="volume" type="range" min="0" max="200" value="100"><span id="volumeText">100%</span></div></div>
<div class="opts"><button class="chip" id="bEndless"><svg viewBox="0 0 24 24"><path d="M18.6 6.6c-1.4 0-2.8.6-3.9 1.6L12 10.6 10.7 9.4 9.3 10.8l1.3 1.2-1.9 1.7c-.7.6-1.5.9-2.4.9a3.4 3.4 0 0 1 0-6.8c.9 0 1.7.3 2.4.9l.8.7 1.4-1.3-.8-.7A5.4 5.4 0 0 0 1 12a5.4 5.4 0 0 0 9.1 3.9l2.7-2.4 1.3 1.2 1.4-1.4-1.3-1.2 1.9-1.7c.7-.6 1.5-.9 2.4-.9a3.4 3.4 0 0 1 0 6.8c-.9 0-1.7-.3-2.4-.9l-.8-.7-1.4 1.3.8.7A5.4 5.4 0 0 0 23 12a5.4 5.4 0 0 0-4.4-5.4z"/></svg><span data-t="endless"></span><i></i></button><button class="chip" id="bNotify"><svg viewBox="0 0 24 24"><path d="M12 22a2 2 0 0 0 2-2h-4a2 2 0 0 0 2 2zm6-6V11c0-3.1-1.6-5.6-4.5-6.3V4a1.5 1.5 0 0 0-3 0v.7C7.6 5.4 6 7.9 6 11v5l-2 2v1h16v-1z"/></svg><span data-t="notify"></span><i></i></button></div>
</div></section>

<aside class="card qpanel a-side" id="qPanel"><div class="qhead"><div style="min-width:0"><h2 data-t="queue"></h2><span class="qsrc" id="qSrc"></span></div><span class="sub" id="qCount"></span></div>
<div class="qtools"><input id="qFilter" type="search" autocomplete="off" enterkeyhint="search"><button class="link" id="qJump" data-t="jumpCur"></button></div>
<p class="qmsg" id="qMsg"></p><ul class="q" id="list"></ul><button class="qmore hidden" id="qMore"></button></aside>

<section class="card a-choose"><h2 data-t="choose"></h2><p class="sub" data-t="chooseSub"></p>
<div class="feat" id="feat"><div class="fh"><h3><span data-t="featTitle"></span><i data-t="featTag"></i></h3><span class="sp"></span><button class="arr" id="fPrev" aria-label="&lsaquo;">&lsaquo;</button><button class="arr" id="fNext" aria-label="&rsaquo;">&rsaquo;</button><button class="link" id="fAll" data-t="seeAll"></button></div>
 <p class="sub" data-t="featSub"></p><div class="games fgames" id="fgames"></div><div class="frow" id="frow"></div></div>
<div class="tabs"><button id="tabMine" class="sel" data-t="tabMine"></button><button id="tabFind" data-t="tabFind"></button><button id="tabPod" data-t="tabPod"></button><button id="tabLink" data-t="tabLink"></button><button id="tabGames" data-t="tabGames"></button></div>
<div id="paneMine">
 <div id="out"><p data-t="signInWhy"></p><button class="primary" id="login" data-t="signIn"></button></div>
 <div id="flow" class="hidden"><div class="steps">
  <div class="step"><i class="n">1</i><div><span data-t="step1"></span> <a id="codeurl" target="_blank" rel="noopener"></a></div></div>
  <div class="step"><i class="n">2</i><div><span data-t="step2"></span><br><span class="code" id="code"></span> <button class="link" id="copy" data-t="copy"></button></div></div>
  <div class="step"><i class="n">3</i><div data-t="step3"></div></div></div>
  <button id="cancel" data-t="cancel"></button></div>
 <div id="in" class="hidden"><div class="grid" id="playlists"></div><div class="bar"><button class="link" id="refresh" data-t="refresh"></button><button class="link" id="logout" data-t="signOut"></button></div></div>
 <p class="state" id="accState"></p><p class="err" id="accError"></p><div class="netwarn hidden" id="accHelp"></div><div class="netwarn hidden" id="plHelp"></div>
</div>
<div id="paneFind" class="hidden"><p class="sub" data-t="findSub"></p><form class="row" id="findForm"><input id="q" type="search" autocomplete="off" enterkeyhint="search"><button class="primary" id="findBtn" data-t="find"></button></form>
 <p class="state" id="findState"></p><div class="netwarn hidden" id="findHelp"></div><ul class="q songs" id="results"></ul></div>
<div id="panePod" class="hidden"><p class="sub" data-t="podSub"></p><form class="row" id="podForm"><input id="pq" type="search" autocomplete="off" enterkeyhint="search"><button class="primary" id="podBtn" data-t="find"></button></form>
 <p class="state" id="podState"></p><div class="netwarn hidden" id="podHelp"></div><div class="grid" id="pods"></div></div>
<div id="paneGames" class="hidden"><p class="sub" data-t="gamesSub"></p><div class="games" id="games"></div><div class="stations" id="stations"></div></div>
<div id="paneLink" class="hidden"><p class="sub" data-t="linkSub"></p><div class="row"><input id="url" type="url" placeholder="https://music.youtube.com/playlist?list=…"><button class="primary" id="load" data-t="play"></button></div></div>
</section>

<section class="card a-hist"><details id="histBox"><summary><h2 data-t="history"></h2></summary><ul class="q" id="hist"></ul></details></section>

<section class="card a-how"><h2 data-t="howTitle"></h2><div class="help" style="margin-top:12px"><div><b data-t="how1t"></b><span data-t="how1"></span></div><div><b data-t="how2t"></b><span data-t="how2"></span></div><div><b data-t="how3t"></b><span data-t="how3"></span></div></div></section>
</div></div><div class="toast" id="toast"></div>
<script>
const T={es:{shuffleOn:'Aleatorio activado',shuffleOff:'Aleatorio desactivado',shuffle:'Aleatorio',tagline:'YouTube Music en la radio de Miami Simulator',nowPlaying:'Sonando ahora',nothing:'Nada sonando',pick:'Elige una playlist abajo',connected:'Radio conectada',waiting:'Esperando Miami Simulator',offline:'Sin conexión con la PS5',
laterQ:'Después en la cola',featTop:'Destacadas',featTitle:'Emisoras de GTA',featTag:'EN VIVO',featSub:'Radios completas de todos los GTA, de GTA III a GTA V, con sus DJ y anuncios. Toca una para sintonizarla.',seeAll:'Ver todas',choose:'¿Qué quieres escuchar?',chooseSub:'Elige una playlist: su nombre será el de la emisora en la rueda.',tabMine:'Mis playlists',tabLink:'Pegar enlace',tabFind:'Buscar',tabPod:'Podcasts',podSub:'Busca un podcast y tócalo: suena como una emisora, con su portada en la rueda. R2 o Siguiente pasa al próximo episodio.',episodes:'episodios',findSub:'Busca una canción o un artista y tócala: suena ahora y luego la radio sigue con tu playlist.',find:'Buscar',findPh:'Canción o artista…',searching:'Buscando…',noResults:'Sin resultados',nowOn:'Sonando ahora en la radio',
signInWhy:'Conecta tu cuenta de YouTube para ver tus playlists, también las privadas y «Música que me gusta».',signIn:'Conectar con YouTube',
step1:'En el móvil o el ordenador abre',step2:'Escribe este código:',step3:'Elige tu cuenta y acepta. Esta página se actualiza sola.',copy:'Copiar',copied:'Copiado',cancel:'Cancelar',
refresh:'Actualizar',signOut:'Cerrar sesión',confirmOut:'¿Cerrar la sesión de YouTube en la consola?',loadingPl:'Cargando tus playlists…',noPl:'No se pudieron leer tus playlists',emptyPl:'No hay playlists en tu cuenta',playing:'Sonando',
linkSub:'Pega el enlace de una playlist, podcast o canción de YouTube o YouTube Music (pública u oculta).',play:'Reproducir',queue:'Cola',songs:'canciones',
howTitle:'Cómo escucharla',how1t:'1 · En un vehículo o con audífonos',how1:'Abre la rueda de radio: la emisora es la última, con el icono de YT Music.',how2t:'2 · Cambia de canción',how2:'Con la rueda abierta, L2 / R2, o desde esta página.',how3t:'3 · Todo desde aquí',how3:'La PS5 descarga y reproduce el audio; esta página solo la controla.',like:'Me gusta (se añade a «Música que me gusta»)',liked:'Enviado a Me gusta',endless:'Radio sin fin',notify:'Avisos de canción',endlessOn:'Al acabar la cola, la radio sigue con canciones parecidas',endlessOff:'Al acabar la cola, vuelve a empezar',notifyOn:'Aviso en la consola con cada canción',notifyOff:'Sin avisos de canción',hCodeT:'Google no envió el código para conectar tu cuenta',hCodeP:'La consola no pudo llegar a Google para pedirlo. Casi siempre es una lista de bloqueo DNS (nanoDNS, Pi-hole, AdGuard Home o el router).',hCode1:'Permite oauth2.googleapis.com (o googleapis.com) en tu lista de bloqueo. Un comodín como *google* también lo bloquea.',hCode2:'Deja bloqueados los servidores de actualización de Sony: permite solo este dominio.',hCode3:'Después pulsa otra vez Conectar con YouTube. Tu cuenta es opcional: la búsqueda y los enlaces funcionan sin ella.',hLoadT:'YouTube no respondió',hLoadP:'Si no carga nada, casi siempre es una lista de bloqueo DNS (nanoDNS, Pi-hole, AdGuard Home o el router) que también bloquea YouTube.',hLoad1:'Permite youtube.com, googleapis.com, googlevideo.com, ytimg.com y ggpht.com, también si los tapa un comodín (*google*, *youtube*).',hLoad2:'Deja bloqueados los servidores de actualización de Sony: permite solo estos dominios.',hLoad3:'Comprueba que la PS5 tiene Internet y vuelve a probar.',hDns1:'Busca reglas o comodines que los incluyan (*google*, *youtube*) y quítalos o añade estos dominios a la lista de permitidos.',hDns2:'Deja bloqueados los servidores de actualización de Sony: permite solo estos dominios.',hDns3:'Vuelve a poner una canción. Si sigue fallando, reinicia la consola y vuelve a enviar el payload.',hOff1:'Comprueba el cable o el Wi-Fi de la PS5 y que el router tiene Internet.',netBlocked:'Bloqueados ahora:',netDnsT:'Tu DNS está bloqueando YouTube',netDnsP:'La consola no puede llegar a estos dominios, así que no suena nada. Permítelos en tu lista de bloqueo (nanoDNS, Pi-hole, AdGuard o el router):',netOffT:'La consola no tiene Internet',netOffP:'No encuentra YouTube ni ningún otro sitio. Revisa la conexión de red de la PS5.',netHelp:'Cómo solucionarlo',tabGames:'GTA Radios',gamesSub:'Emisoras completas de otros juegos, con sus locutores y anuncios, tal como están en YouTube. Tócala y suena en la radio.',history:'Historial',openYt:'Ver en YouTube',onAir:'EN EL AIRE',playNext:'A continuación',queued:'Sonará a continuación',up:'Subir',down:'Bajar',remove:'Quitar',jumpCur:'Ir a la actual',filterPh:'Buscar en la cola…',showAll:'Ver toda la cola',showLess:'Ver menos',upNext:'Siguiente:',nowTag:'Sonando',nextTag:'Siguiente',emptyQ:'La cola está vacía: elige una playlist o una emisora.',loadingQ:'Cargando la playlist…',loadingName:'Cargando',noMatch:'Ninguna canción coincide'},
en:{shuffleOn:'Shuffle on',shuffleOff:'Shuffle off',shuffle:'Shuffle',tagline:'YouTube Music on the Miami Simulator radio',nowPlaying:'Now playing',nothing:'Nothing playing',pick:'Pick a playlist below',connected:'Radio connected',waiting:'Waiting for Miami Simulator',offline:'No connection to the PS5',
laterQ:'Later in the queue',featTop:'Top picks',featTitle:'GTA stations',featTag:'LIVE',featSub:'Full radio stations of every GTA, from GTA III to GTA V, with their DJs and ads. Tap one to tune in.',seeAll:'See all',choose:'What do you want to hear?',chooseSub:'Pick a playlist: its name becomes the station name on the wheel.',tabMine:'My playlists',tabLink:'Paste a link',tabFind:'Search',tabPod:'Podcasts',podSub:'Search for a podcast and tap it: it plays like a station, with its cover on the wheel. R2 or Next goes to the next episode.',episodes:'episodes',findSub:'Search for a song or an artist and tap it: it plays now, then the radio goes on with your playlist.',find:'Search',findPh:'Song or artist…',searching:'Searching…',noResults:'No results',nowOn:'Now playing on the radio',
signInWhy:'Connect your YouTube account to see your playlists, private ones and “Liked music” too.',signIn:'Connect with YouTube',
step1:'On your phone or computer open',step2:'Enter this code:',step3:'Pick your account and allow. This page updates by itself.',copy:'Copy',copied:'Copied',cancel:'Cancel',
refresh:'Refresh',signOut:'Sign out',confirmOut:'Sign out of YouTube on the console?',loadingPl:'Loading your playlists…',noPl:'Could not read your playlists',emptyPl:'No playlists in your account',playing:'Playing',
linkSub:'Paste a link to a YouTube or YouTube Music playlist, podcast or song (public or unlisted).',play:'Play',queue:'Queue',songs:'songs',
howTitle:'How to listen',how1t:'1 · In a vehicle or with headphones',how1:'Open the radio wheel: the station is the last one, with the YT Music icon.',how2t:'2 · Change songs',how2:'With the wheel open, L2 / R2, or from this page.',how3t:'3 · Everything from here',how3:'The PS5 downloads and plays the audio; this page only controls it.',like:'Like (adds it to Liked Music)',liked:'Sent to Liked Music',endless:'Endless radio',notify:'Song notifications',endlessOn:'When the queue ends, the radio goes on with similar songs',endlessOff:'When the queue ends, it starts again',notifyOn:'A console notification with each song',notifyOff:'No song notifications',hCodeT:'Google didn’t send the code to connect your account',hCodeP:'The console couldn’t reach Google to ask for it. Almost always a DNS blocklist is the cause (nanoDNS, Pi-hole, AdGuard Home or your router).',hCode1:'Allow oauth2.googleapis.com (or googleapis.com) in your blocklist. A wildcard like *google* blocks it too.',hCode2:'Keep Sony’s update servers blocked: only allow this domain.',hCode3:'Then press Connect with YouTube again. Your account is optional: search and links work without it.',hLoadT:'YouTube didn’t answer',hLoadP:'If nothing loads, almost always a DNS blocklist (nanoDNS, Pi-hole, AdGuard Home or your router) is blocking YouTube too.',hLoad1:'Allow youtube.com, googleapis.com, googlevideo.com, ytimg.com and ggpht.com, also when a wildcard covers them (*google*, *youtube*).',hLoad2:'Keep Sony’s update servers blocked: only allow these domains.',hLoad3:'Check that the PS5 has Internet and try again.',hDns1:'Look for rules or wildcards that cover them (*google*, *youtube*) and remove them, or add these domains to the allowlist.',hDns2:'Keep Sony’s update servers blocked: only allow these domains.',hDns3:'Play a song again. If it still fails, restart the console and send the payload again.',hOff1:'Check the PS5’s cable or Wi-Fi and that the router has Internet.',netBlocked:'Blocked now:',netDnsT:'Your DNS is blocking YouTube',netDnsP:'The console can’t reach these domains, so nothing plays. Allow them in your blocklist (nanoDNS, Pi-hole, AdGuard or your router):',netOffT:'The console has no Internet',netOffP:'It can’t find YouTube or any other site. Check the PS5’s network connection.',netHelp:'How to fix it',tabGames:'GTA Radios',gamesSub:'Full stations from other games, with their DJs and ads, as they are on YouTube. Tap one to play it on the radio.',history:'History',openYt:'Watch on YouTube',onAir:'ON AIR',playNext:'Play next',queued:'Plays next',up:'Move up',down:'Move down',remove:'Remove',jumpCur:'Go to current',filterPh:'Search the queue…',showAll:'Show the whole queue',showLess:'Show less',upNext:'Up next:',nowTag:'Playing',nextTag:'Next',emptyQ:'The queue is empty: pick a playlist or a station.',loadingQ:'Loading the playlist…',loadingName:'Loading',noMatch:'No song matches'}};
let LANG=(navigator.language||'').startsWith('es')?'es':'en';const t=k=>T[LANG][k]||k;
const $=id=>document.getElementById(id);
/* vi-ytm 2.1: a warning with what to check when YouTube or Google can't be reached (DNS blocklists, README section) */
let NET={};const NET_ERR=/resolve|connect|time|ssl|tls|did not answer|no respondi|network|internet|dns|host/i;
function helpUrl(){return LANG==='es'?'https://github.com/tepaseointenso/miami-ytradio/blob/main/README.es.md#no-carga-nada-o-no-se-pudo-pedir-el-c%C3%B3digo-revisa-tu-lista-de-bloqueo-dns':'https://github.com/tepaseointenso/miami-ytradio#nothing-loads-or-could-not-get-a-code-check-your-dns-blocklist';}
function helpBox(id,k,title,lead,doms){const b=$(id);b.classList.toggle('hidden',!k);if(!k)return;const key=[k,title,lead,LANG,(doms||[]).join()].join('|');if(b.dataset.k===key)return;b.dataset.k=key;b.replaceChildren();
 const h=document.createElement('b');h.textContent=t(title||k+'T');const p=document.createElement('p');p.textContent=t(lead||k+'P');b.append(h,p);
 if(doms&&doms.length){const d=document.createElement('p');d.className='doms';d.textContent=t('netBlocked')+' '+doms.join(' · ');b.append(d);}
 const ul=document.createElement('ul');for(const n of [1,2,3]){const x=t(k+n);if(x===k+n)continue;const li=document.createElement('li');li.textContent=x;ul.append(li);}if(ul.firstChild)b.append(ul);
 const a=document.createElement('a');a.target='_blank';a.rel='noopener';a.href=helpUrl();a.textContent=t('netHelp');b.append(a);}
function loadHelp(id,err){const dns=NET.kind==='dns';helpBox(id,err&&(dns||NET_ERR.test(err))?'hLoad':'',0,0,dns?NET.blocked:null);}
function applyLang(){document.documentElement.lang=LANG;document.querySelectorAll('[data-t]').forEach(e=>e.textContent=t(e.dataset.t));$('q').placeholder=t('findPh');$('qFilter').placeholder=t('filterPh');}
let toastT;function toast(m){let e=$('toast');e.textContent=m;e.classList.add('show');clearTimeout(toastT);toastT=setTimeout(()=>e.classList.remove('show'),4000);}
async function post(path,data){let r=await fetch(path,{method:'POST',headers:{'Content-Type':'application/json','X-VI-YTM':'1'},body:JSON.stringify(data||{})});if(!r.ok)throw Error(await r.text());}
const fail=e=>toast(e.message);
const thumb=id=>id?'https://i.ytimg.com/vi/'+encodeURIComponent(id)+'/mqdefault.jpg':'';
function tab(n){['Mine','Find','Pod','Link','Games'].forEach(k=>{$('tab'+k).classList.toggle('sel',k===n);$('pane'+k).classList.toggle('hidden',k!==n);});if(n==='Find')$('q').focus();if(n==='Pod')$('pq').focus();}
$('tabMine').onclick=()=>tab('Mine');$('tabFind').onclick=()=>tab('Find');$('tabPod').onclick=()=>tab('Pod');$('tabLink').onclick=()=>tab('Link');$('tabGames').onclick=()=>tab('Games');
const GO='<svg viewBox="0 0 24 24"><path d="M8 5v14l11-7z"/></svg>';let findN=0;
$('findForm').onsubmit=async e=>{e.preventDefault();let q=$('q').value.trim();if(!q)return;let n=++findN,box=$('results');$('findState').textContent=t('searching');$('findBtn').disabled=true;
 try{let r=await(await fetch('/api/search?q='+encodeURIComponent(q),{cache:'no-store'})).json();if(n!==findN)return;box.replaceChildren();$('findState').textContent=r.songs.length?'':(r.error||t('noResults'));loadHelp('findHelp',r.songs.length?'':r.error);
  r.songs.forEach(x=>{let li=document.createElement('li');let img=document.createElement('img');img.loading='lazy';img.referrerPolicy='no-referrer';img.src=thumb(x.id);let d=document.createElement('div');d.className='t';let b=document.createElement('b');b.textContent=x.title;let sp=document.createElement('span');sp.textContent=x.artist;d.append(b,sp);let g=document.createElement('i');g.className='go';g.innerHTML=GO;let nx=document.createElement('button');nx.className='nx';nx.textContent=t('playNext');nx.onclick=ev=>{ev.stopPropagation();post('/api/playnext',{id:x.id,title:x.title,artist:x.artist}).then(()=>toast(t('queued')+': '+x.title)).catch(fail);};li.append(img,d,nx,g);
   li.onclick=()=>post('/api/playnow',{id:x.id,title:x.title,artist:x.artist}).then(()=>toast(t('nowOn')+': '+x.title)).catch(fail);box.appendChild(li);});}
 catch(err){if(n===findN)$('findState').textContent=t('noResults');}finally{if(n===findN)$('findBtn').disabled=false;}};
/* vi-ytm 2.0: podcasts (YouTube Music's podcast search); one loads like a playlist, its episodes in the queue */
let podN=0;$('podForm').onsubmit=async e=>{e.preventDefault();let q=$('pq').value.trim();if(!q)return;let n=++podN,box=$('pods');$('podState').textContent=t('searching');$('podBtn').disabled=true;
 try{let r=await(await fetch('/api/podcasts?q='+encodeURIComponent(q),{cache:'no-store'})).json();if(n!==podN)return;box.replaceChildren();$('podState').textContent=r.podcasts.length?'':(r.error||t('noResults'));loadHelp('podHelp',r.podcasts.length?'':r.error);
  r.podcasts.forEach(p=>{let d=document.createElement('div');d.className='tile';d.dataset.id=p.id;let img=document.createElement('img');img.loading='lazy';img.referrerPolicy='no-referrer';if(p.thumb)img.src=p.thumb;let b=document.createElement('b');b.textContent=p.title;let sp=document.createElement('span');sp.textContent=p.artist;let g=document.createElement('i');g.className='badge hidden';g.textContent=t('playing');d.append(img,g,b,sp);
   d.onclick=()=>post('/api/load',{url:'https://music.youtube.com/playlist?list='+encodeURIComponent(p.id),name:p.title,cover:p.thumb||''}).then(()=>loadingStarted(p.title)).catch(fail);box.appendChild(d);});mark();}
 catch(err){if(n===podN)$('podState').textContent=t('noResults');}finally{if(n===podN)$('podBtn').disabled=false;}};
/* Full radio stations of other games, uploaded to YouTube (GTARadioSoundtracks channel); each one plays as a single long song */
const GAMES=[['GTA Vice City',[['Flash FM','IH9X6LBrADs','80s Pop','Pop de los 80'],['V-Rock','51t5o0PQjZg','Heavy Metal','Heavy metal'],['Fever 105','UQ5mXkJqnb4','Disco · Funk','Disco · Funk'],['Wildstyle','F83ko1SAFDY','Hip Hop · Electro','Hip hop · Electro'],['Emotion 98.3','9mOExO2BIEQ','Power Ballads','Baladas rock'],['Wave 103','9h9oGETYjuc','New Wave','New wave'],['Radio Espantoso','qleI4nDxAI8','Latin · Salsa','Latino · Salsa'],['K-Chat','QeLUIzNZDgc','Talk Radio','Radio hablada'],['VCPR','j-SsbGlYKks','Public Talk Radio','Radio pública hablada']]],
['GTA San Andreas',[['Radio Los Santos','nQByeQ8f6Fk','West Coast Hip Hop','Hip hop West Coast'],['K-DST','LAoHCMu4xto','Classic Rock','Rock clásico'],['Bounce FM','KZUfoNjKAPU','Funk','Funk'],['K-Rose','89Fk57m1eYs','Classic Country','Country clásico'],['Radio X','LKo2DoOb5nc','Alternative · Grunge','Alternativo · Grunge'],['CSR 103.9','ZxBUyIaPOo8','New Jack Swing','New jack swing'],['Playback FM','uvkkN2REaXQ','Golden Age Hip Hop','Hip hop clásico'],['SF-UR','SlVicJ9SZt4','House','House'],['Master Sounds 98.3','OpwzVPXhtWI','Rare Groove · Funk','Rare groove · Funk'],['K-Jah West','CCk3ZBv3KkA','Reggae · Dub','Reggae · Dub'],['WCTR','bZcgMrHnDfI','Talk Radio','Radio hablada']]],
['GTA IV',[['The Journey','rJvoeLBVccw','Ambient','Ambient'],['Liberty Rock Radio','7-XncPlc67s','Classic Rock','Rock clásico'],['Vladivostok FM','PWvpbK27bT0','Russian Pop · Rock','Pop y rock ruso'],['The Beat 102.7','TcU3f6OX6gA','Hip Hop','Hip hop'],['Electro-Choc','xOC0GwunvgA','Electro','Electro'],['Massive B Soundsystem 96.9','TjP8cGVqomo','Dancehall · Reggae','Dancehall · Reggae'],['Fusion FM','6V4U3FyneYc','Jazz Fusion · Funk','Jazz fusión · Funk'],['Jazz Nation Radio 108.5','3K51DawYRwI','Jazz','Jazz'],['The Vibe 98.8','0oATCfERMV0','R&B · Soul','R&B · Soul'],['K109 The Studio','2FtTnv_hLmE','Disco','Disco'],['Liberty City Hardcore','STobvX5-i9I','Hardcore Punk · Metal','Hardcore punk · Metal'],['San Juan Sounds','hB71o1Va_R8','Reggaeton','Reggaetón'],['Radio Broker','keabFxu-unU','Alternative · Indie','Alternativo · Indie'],['The Classics 104.1','6Esu5VZwB1s','Classic Hip Hop','Hip hop clásico'],['IF99','4XyglHX42S8','International Funk','Funk internacional'],['Tuff Gong Radio','MPKJd0lcolY','Reggae','Reggae'],['WKTT Radio','kxP8CNrHhAE','Talk Radio','Radio hablada'],['PLR','zSXjgVTv0V0','Public Talk Radio','Radio pública hablada'],['Vice City FM','JNQkffG6FZI','80s Hits · EFLC','Éxitos de los 80 · EFLC'],['Self-Actualization FM','IVGWMbjsAow','New Age · EFLC','New age · EFLC'],['RamJam FM','TNPnzSJw9DE','Dancehall · EFLC','Dancehall · EFLC']]],
['GTA V',[['Non-Stop-Pop FM','Fjp0wu3lEHk','Pop','Pop'],['Los Santos Rock Radio','xhXAJD_Q8uU','Classic Rock','Rock clásico'],['Radio Los Santos','C3_FSXZtRe8','Hip Hop','Hip hop'],['West Coast Classics','z0Wf3IuZnf0','West Coast Hip Hop','Hip hop West Coast'],['Space 103.2','6TnV43UWoqk','Funk · Boogie','Funk · Boogie'],['FlyLo FM','3P-ux63rHkU','Experimental · Beats','Experimental · Beats'],['The Lowdown 91.1','RT9h-C24idQ','Soul · Disco','Soul · Disco'],['Rebel Radio','HeLsaX1I5B4','Outlaw Country','Country rebelde'],['Radio Mirror Park','SDWHIACuuaQ','Indie · Electropop','Indie · Electropop'],['Vinewood Boulevard Radio','5fnGyUc2eFs','Garage Rock','Rock garage'],['East Los FM','xTpsoTmhdNc','Mexican · Latin','Mexicana · Latina'],['The Lab','Xy75nA56vcc','Hip Hop · Alternative','Hip hop · Alternativo'],['Soulwax FM','EhsQZl8BFz8','Electronic','Electrónica'],['Channel X','HHG44PJ0oyo','Punk Rock','Punk rock'],['Blue Ark','LRdjhqMYSGg','Reggae · Dancehall','Reggae · Dancehall'],['WorldWide FM','GgIB2WClkwY','Electronic · World','Electrónica · World'],['blonded Los Santos 97.8 FM','-tVumJBaTWY','Alternative R&B','R&B alternativo'],['Los Santos Underground Radio','I2Xjuz-mnN0','House · Techno','House · Techno'],['iFruit Radio','fpvJaphZ2_g','Hip Hop · Pop','Hip hop · Pop'],['Still Slipping Los Santos','P3qixldzDow','Lo-fi · Alternative · Online','Lo-fi · Alternativo · Online'],['Kult FM','9cL6IDCtuzs','Alternative Rock · Online','Rock alternativo · Online'],['MOTOMAMI Los Santos','30uA_Hppzpc','Latin · Urban · Online','Latino · Urbano · Online'],['The Music Locker','dBvMBYbUZFc','House · Club · Online','House · Club · Online'],['WCTR','mg2j-__J_5c','Talk Radio','Radio hablada'],['Blaine County Radio','1F6dp4yfF2I','Talk Radio','Radio hablada']]],
['GTA III',[['Flashback 95.6','68oEhjYy25g','80s Pop · Synth','Pop de los 80 · Synth'],['MSX FM','E8CYbJxl0M8','Drum and Bass','Drum and bass'],['Game FM','eeKl3DuHu9o','Hip Hop','Hip hop'],['Lips 106','wCSpNINlZ6I','Pop','Pop'],['Rise FM','oGmy00Ty5CY','Trance · House','Trance · House'],['K-Jah','UaeqnBXhgis','Dub · Reggae','Dub · Reggae'],['Double Clef FM','9bw1KjcAogI','Classical · Opera','Clásica · Ópera'],['Head Radio','ZQ-RJgttbxk','Pop Rock','Pop rock'],['Chatterbox FM','upKHGqZ6W0o','Talk Radio','Radio hablada']]],
['GTA Liberty City Stories',[['The Liberty Jam','XGm7nZ2HMKE','Hip Hop','Hip hop'],['Flashback FM','NYVOGtXtims','80s Pop · Synth','Pop de los 80 · Synth'],['MSX 98','9D-Pt9gR4FE','Jungle · Drum and Bass','Jungle · Drum and bass'],['Radio Del Mundo','HNyOgRt9Dqw','World Music','Música del mundo'],['Lips 106','5WOoh-q7gXM','Pop','Pop'],['Rise FM','nCN6GiJXQE0','House · Dance','House · Dance'],['K-Jah','I5sO-AuWGeY','Reggae · Dancehall','Reggae · Dancehall'],['Double Clef FM','RZfybeNP10M','Classical · Opera','Clásica · Ópera'],['Head Radio','3NTf9s6oC_k','Pop Rock','Pop rock'],['LCFR','fiei3AvegZo','Talk Radio','Radio hablada']]],
['GTA Vice City Stories',[['Emotion 98.3','on8PwFZCep0','Soft Rock · Ballads','Soft rock · Baladas'],['Espantoso','Y2ZxIkZANks','Salsa · Latin','Salsa · Latino'],['Fresh 105 FM','PR61dYsqCBQ','Electro · Old School Hip Hop','Electro · Hip hop old school'],['Wave 103','NDnVROj95lM','New Wave · Synth Pop','New wave · Synth pop'],['VCFL','gQlsIr8wTN0','Soul · Quiet Storm','Soul · Baladas'],['Paradise FM','Ti360Mx_0aE','Disco · Boogie','Disco · Boogie'],['V-Rock','L0ejZEUwSeg','Heavy Metal','Heavy metal'],['Flash FM','-uKkxGb3OcM','80s Pop','Pop de los 80'],['VCPR','woFSlADM_cY','Public Talk Radio','Radio pública hablada']]],
['GTA Chinatown Wars',[['Sinowav FM','jwAxubeaUPo','Traditional Chinese','Tradicional china'],['DFA','RsZSlRJ_haY','Dance Punk · Electronic','Dance punk · Electrónica'],['Turntables on the Hudson','VVy6Ayg7Rd8','Global Dance · Electronic','Dance global · Electrónica'],['Tortoise','i59OkaF9h0k','Post-Rock','Post-rock'],['Anvil','5bdCwPMBpeI','Heavy Metal','Heavy metal'],['Truth & Soul','e8siqui1Cbg','Soul · Funk','Soul · Funk'],['DJ Khalil','GjycUjFvy4c','Hip Hop Beats','Beats de hip hop'],['Prairie Cartel','L4Rzc1l3Oc0','Electronic Rock','Rock electrónico'],['Deadmau5','Am-OjMO4xok','Electro House','Electro house'],['Ticklah','43SOTopgGW4','Dub · Reggae','Dub · Reggae'],['Alchemist','bPdpC1AtJ_A','Hip Hop','Hip hop']]]];
const YT='<svg viewBox="0 0 24 24"><path d="M23 7.2a3 3 0 0 0-2.1-2.1C19 4.6 12 4.6 12 4.6s-7 0-8.9.5A3 3 0 0 0 1 7.2 31 31 0 0 0 .5 12 31 31 0 0 0 1 16.8a3 3 0 0 0 2.1 2.1c1.9.5 8.9.5 8.9.5s7 0 8.9-.5a3 3 0 0 0 2.1-2.1 31 31 0 0 0 .5-4.8 31 31 0 0 0-.5-4.8zM9.7 15.1V8.9L15.5 12z"/></svg>';
let gameSel=0,featSel=-1;
function gameLabel(g){return /^GTA (\d|[IVX]+)$/.test(g)?g:g.replace('GTA ','').replace('Liberty City Stories','LC Stories').replace('Vice City Stories','VC Stories');}
/* a few well-known stations, one per style, shown at the top of the choose card */
const FEAT=[[0,0],[1,0],[3,0],[0,5],[1,1],[2,1],[3,3],[0,2],[1,4],[2,4],[3,4],[0,4]];
function stCard(game,[name,id,gen_en,gen_es]){let b=document.createElement('div');b.className='st';b.tabIndex=0;b.setAttribute('role','button');b.onkeydown=ev=>{if(ev.key==='Enter'||ev.key===' '){ev.preventDefault();b.click();}};b.dataset.v=id;b.title=name+' · '+game;
  let a=document.createElement('span');a.className='art';a.style.backgroundImage='url("https://i.ytimg.com/vi/'+id+'/mqdefault.jpg")';
  let l=document.createElement('em');l.className='live';l.textContent=t('onAir');let x=document.createElement('span');x.className='txt';let n=document.createElement('b');n.textContent=name;let gn=document.createElement('span');gn.className='genre';gn.textContent=LANG==='es'?gen_es:gen_en;let sp=document.createElement('span');sp.className='g';sp.textContent=game;x.append(n,gn,sp);let y=document.createElement('a');y.className='yt';y.href='https://www.youtube.com/watch?v='+id;y.target='_blank';y.rel='noopener';y.title=t('openYt');y.innerHTML=YT;y.onclick=ev=>ev.stopPropagation();b.append(a,l,y,x);
  b.onclick=()=>post('/api/load',{url:'https://www.youtube.com/watch?v='+id,name:name}).then(()=>{current='v='+id;markSt();toast(t('nowOn')+': '+name);}).catch(fail);return b;}
function stations(){let box=$('stations'),tabs=$('games'),row=$('frow');tabs.replaceChildren();box.replaceChildren();row.replaceChildren();
 let fg=$('fgames');fg.replaceChildren();[[-1,t('featTop')]].concat(GAMES.map(([game],gi)=>[gi,gameLabel(game)])).forEach(([gi,label])=>{let b=document.createElement('button');b.textContent=label;b.className=gi===featSel?'sel':'';b.onclick=()=>{featSel=gi;stations();$('frow').scrollTo({left:0,behavior:'instant'});};fg.appendChild(b);});
 if(featSel<0)FEAT.forEach(([g,k])=>{let [game,list]=GAMES[g];if(list[k])row.appendChild(stCard(game,list[k]));});
 else{let [game,list]=GAMES[featSel];list.forEach(st=>row.appendChild(stCard(game,st)));}
 GAMES.forEach(([game],gi)=>{let b=document.createElement('button');b.textContent=gameLabel(game);b.className=gi===gameSel?'sel':'';b.onclick=()=>{gameSel=gi;stations();};tabs.appendChild(b);});
 let [game,list]=GAMES[gameSel];list.forEach(st=>box.appendChild(stCard(game,st)));markSt();}
$('fPrev').onclick=()=>{let r=$('frow');r.scrollBy({left:-r.clientWidth*.8});};$('fNext').onclick=()=>{let r=$('frow');r.scrollBy({left:r.clientWidth*.8});};
$('fAll').onclick=()=>{tab('Games');$('paneGames').scrollIntoView({behavior:'smooth',block:'nearest'});};
function markSt(){document.querySelectorAll('.st').forEach(b=>b.classList.toggle('active',current.includes('v='+b.dataset.v)));}
$('bLike').onclick=()=>post('/api/action',{action:'like'}).then(()=>{let b=$('bLike');b.classList.remove('on');void b.offsetWidth;b.classList.add('on');toast(t('liked'));}).catch(fail);
let endless=true,notify=false;
$('bEndless').onclick=()=>{let on=!endless;post('/api/action',{action:'endless',value:on?1:0}).then(()=>{endless=on;$('bEndless').classList.toggle('on',on);toast(t(on?'endlessOn':'endlessOff'));}).catch(fail);};
$('bNotify').onclick=()=>{let on=!notify;post('/api/action',{action:'notify',value:on?1:0}).then(()=>{notify=on;$('bNotify').classList.toggle('on',on);toast(t(on?'notifyOn':'notifyOff'));}).catch(fail);};
function songRow(q){let li=document.createElement('li');let img=document.createElement('img');img.loading='lazy';img.referrerPolicy='no-referrer';img.src=thumb(q.id);let d=document.createElement('div');d.className='t';let b=document.createElement('b');b.textContent=q.title;let sp=document.createElement('span');sp.textContent=q.artist||'';d.append(b,sp);li.append(img,d);return li;}
function act(label,txt,action,i){let b=document.createElement('button');b.textContent=txt;b.title=t(label);b.onclick=ev=>{ev.stopPropagation();post('/api/action',{action:action,value:i}).catch(fail);};return b;}
let histKey='';
$('load').onclick=()=>{let u=$('url').value.trim();if(u)post('/api/load',{url:u}).then(()=>loadingStarted('')).catch(fail);};
document.querySelectorAll('[data-action]').forEach(b=>b.onclick=()=>post('/api/action',{action:b.dataset.action}).catch(fail));
let shuffle=false;$('bShuffle').onclick=()=>{let on=!shuffle;post('/api/action',{action:'shuffle',value:on?1:0}).then(()=>{shuffle=on;$('bShuffle').classList.toggle('on',on);toast(t(on?'shuffleOn':'shuffleOff'));}).catch(fail);}; let playing=false;$('bPlay').onclick=()=>post('/api/action',{action:playing?'pause':'resume'}).catch(fail);
$('volume').oninput=e=>$('volumeText').textContent=e.target.value+'%';
$('volume').onchange=e=>post('/api/action',{action:'volume',value:+e.target.value}).catch(fail);
$('login').onclick=()=>post('/api/account/login').catch(fail);
$('copy').onclick=()=>{const c=$('code').textContent,ok=()=>{$('copy').textContent=t('copied');setTimeout(()=>$('copy').textContent=t('copy'),1500);},sel=()=>{const r=document.createRange();r.selectNodeContents($('code'));const w=getSelection();w.removeAllRanges();w.addRange(r);},old=()=>{const a=document.createElement('textarea');a.value=c;a.setAttribute('readonly','');a.style.cssText='position:fixed;top:0;left:0;opacity:0';document.body.appendChild(a);a.select();a.setSelectionRange(0,c.length);let r=false;try{r=document.execCommand('copy');}catch(e){}a.remove();r?ok():sel();};navigator.clipboard&&isSecureContext?navigator.clipboard.writeText(c).then(ok,old):old();};
$('cancel').onclick=$('logout').onclick=e=>{if(e.currentTarget.id==='logout'&&!confirm(t('confirmOut')))return;post('/api/account/logout').then(()=>{$('playlists').replaceChildren();loaded=false;}).catch(fail);};
let loaded=false,current='';
async function playlists(){let box=$('playlists');box.textContent=t('loadingPl');try{let r=await(await fetch('/api/account/playlists',{cache:'no-store'})).json();box.replaceChildren();if(r.error)$('accError').textContent=r.error;loadHelp('plHelp',r.error);
 if(!r.playlists.length)box.textContent=t('emptyPl');
 r.playlists.forEach(p=>{let d=document.createElement('div');d.className='tile';d.dataset.id=p.id;let img=document.createElement('img');img.loading='lazy';img.referrerPolicy='no-referrer';if(p.thumb)img.src=p.thumb;let b=document.createElement('b');b.textContent=p.title;let s=document.createElement('span');s.textContent=p.subtitle;let g=document.createElement('i');g.className='badge hidden';g.textContent=t('playing');d.append(img,g,b,s);
  d.onclick=()=>post('/api/load',{url:'https://music.youtube.com/playlist?list='+encodeURIComponent(p.id),name:p.title,cover:p.thumb||''}).then(()=>loadingStarted(p.title)).catch(fail);box.appendChild(d);});mark();loaded=true;}catch(e){box.textContent=t('noPl');}}
$('refresh').onclick=playlists;
function mark(){document.querySelectorAll('.tile').forEach(d=>{let on=current.includes('list='+d.dataset.id);d.classList.toggle('active',on);d.querySelector('.badge').classList.toggle('hidden',!on);});}
const PLAY='<path d="M8 5v14l11-7z"/>',PAUSE='<path d="M6 5h4v14H6zm8 0h4v14h-4z"/>';
let queueKey='',lastLang='',coverId='';
/* the song's timeline: the radio says where it is every poll, the page moves it on in between; dragging it seeks */
let tl={pos:0,len:0,at:0,run:false},seeking=false;
const mmss=v=>{v=Math.max(0,Math.floor(v));let h=Math.floor(v/3600),m=Math.floor(v/60)%60,x=String(v%60).padStart(2,'0');return h?h+':'+String(m).padStart(2,'0')+':'+x:m+':'+x;};
function tlDraw(){let r=$('seek');$('tl').classList.toggle('hidden',!(tl.len>0));if(!(tl.len>0)||seeking)return;let p=Math.min(tl.len,tl.pos+(tl.run?(performance.now()-tl.at)/1000:0));r.max=tl.len;r.value=Math.floor(p);$('tCur').textContent=mmss(p);$('tLen').textContent=mmss(tl.len);}
setInterval(tlDraw,250);
$('seek').oninput=e=>{seeking=true;$('tCur').textContent=mmss(+e.target.value);};
$('seek').onchange=e=>{let v=+e.target.value;post('/api/action',{action:'seek',value:v}).then(()=>{tl.pos=v;tl.at=performance.now();}).catch(fail).finally(()=>{seeking=false;});};
/* the queue panel: current and next marked, kept in view, a filter for long playlists; on a phone the current song and
   the next few until "Show the whole queue" */
let qAll=false,lastIdx=-1,pendingLoad=0,lastUrl='';
function loadingStarted(name){pendingLoad=Date.now();toast(t('loadingName')+(name?': '+name:'…'));if(matchMedia('(max-width:979px)').matches)$('qPanel').scrollIntoView({behavior:'smooth',block:'start'});}
function qMoreTxt(){let n=$('list').children.length;$('qMore').textContent=qAll?t('showLess'):t('showAll')+' ('+n+')';$('qMore').classList.toggle('hidden',n<=7);}
$('qMore').onclick=()=>{qAll=!qAll;$('qPanel').classList.toggle('all',qAll);qMoreTxt();if(!qAll)$('qPanel').scrollIntoView({block:'start'});};
function qFilter(){let f=$('qFilter').value.trim().toLowerCase(),any=false;$('list').querySelectorAll('li').forEach(li=>{let m=!f||li.dataset.s.includes(f);li.classList.toggle('nomatch',!m);if(m)any=true;});$('qPanel').classList.toggle('filtering',!!f);return any||!f;}
function qJump(){let l=$('list'),c=l.querySelector('.cur');if(!c)return;if(l.scrollHeight>l.clientHeight+4)l.scrollTop=Math.max(0,c.offsetTop-l.clientHeight/3);}
$('qFilter').oninput=()=>{qFilter();qMsg();};
$('qJump').onclick=()=>{$('qFilter').value='';qFilter();qMsg();qJump();};
$('upNext').onclick=()=>{qJump();$('qPanel').scrollIntoView({behavior:'smooth',block:'nearest'});};
let qS={loading:false,empty:false};
function qMsg(){let m=$('qMsg'),any=qFilter();m.replaceChildren();if(qS.loading){let sp=document.createElement('i');sp.className='spin';m.append(sp,t('loadingQ'));}else if(qS.empty)m.textContent=t('emptyQ');else if(!any)m.textContent=t('noMatch');$('qPanel').classList.toggle('loading',qS.loading);}
async function update(){try{let s=await(await fetch('/api/status',{cache:'no-store'})).json();
 if(s.lang&&s.lang!==lastLang){lastLang=LANG=s.lang;applyLang();queueKey='';histKey='';stations();if(loaded)playlists();}document.body.classList.add('ready');
 $('station').textContent=s.name||'YT Music';document.title=(s.name||'YT Music')+' · Miami YTRadio';
 let cur=s.queue[s.index];let has=!!(cur&&s.title);
 let live=has&&!!s.live_title;$('title').textContent=live?s.live_title:has?((cur&&cur.title)||s.title):t('nothing');$('artist').textContent=live?(s.live_artist||''):has?(cur.artist||''):t('pick');$('eyebrow').textContent=t('nowPlaying')+(live&&s.name?' · '+s.name:'');
 let id=has?cur.id:'';if(id!==coverId){coverId=id;let u=thumb(id);$('cover').style.backgroundImage=u?'url("'+u+'")':'';$('bgart').style.backgroundImage=u?'url("'+u+'")':'';}
 $('state').textContent=s.state;{let y=$('ytNow');y.classList.toggle('hidden',!id);if(id){y.href='https://www.youtube.com/watch?v='+id;if(!y.firstChild)y.innerHTML=YT+'<span></span>';y.lastChild.textContent=t('openYt');}}$('error').textContent=s.error;
 playing=!s.paused&&!s.stopped&&s.queue.length>0;shuffle=!!s.shuffle;if(!seeking){tl.pos=s.tpos||0;tl.len=s.tlen||0;tl.at=performance.now();tl.run=playing&&(s.state==='Reproduciendo'||s.state==='Playing');}tlDraw();$('bShuffle').classList.toggle('on',shuffle);$('bShuffle').title=t('shuffle');$('playIcon').innerHTML=playing?PAUSE:PLAY;
 $('pill').classList.toggle('on',!!s.game_ready);$('gameTxt').textContent=s.game_ready?t('connected'):t('waiting');
 current=s.url||'';mark();markSt();
 endless=s.endless!==false;notify=!!s.notify;$('bEndless').classList.toggle('on',endless);$('bNotify').classList.toggle('on',notify);$('bLike').title=t('like');
 let hk=JSON.stringify([(s.history||[]).map(h=>h.id),LANG]);if(hk!==histKey){histKey=hk;let hl=$('hist');hl.replaceChildren();(s.history||[]).forEach(h=>{let li=songRow(h);li.onclick=()=>post('/api/playnow',{id:h.id,title:h.title,artist:h.artist}).then(()=>toast(t('nowOn')+': '+h.title)).catch(fail);hl.appendChild(li);});}
 let a=s.account;$('accState').textContent=a.signed_in||a.code?'':a.state;$('accError').textContent=a.error;helpBox('accHelp',!a.signed_in&&!a.code&&a.error?'hCode':'',0,0,s.net&&s.net.kind==='dns'?s.net.blocked:null);let flow=!a.signed_in&&!!a.code;
 $('out').classList.toggle('hidden',a.signed_in||flow);$('flow').classList.toggle('hidden',!flow);$('in').classList.toggle('hidden',!a.signed_in);
 if(flow){$('code').textContent=a.code;$('codeurl').textContent=a.url.replace(/^https?:\/\//,'');$('codeurl').href=a.url;}
 if(a.signed_in&&!loaded){loaded=true;playlists();}if(!a.signed_in)loaded=false;
 {let n=s.net||{},k=n.kind||'';NET=n;helpBox('netWarn',k==='dns'?'hDns':k==='offline'?'hOff':'',k==='dns'?'netDnsT':'netOffT',k==='dns'?'netDnsP':'netOffP',k==='dns'?n.blocked:null);}
 let vol=$('volume');if(document.activeElement!==vol){vol.value=s.volume;$('volumeText').textContent=s.volume+'%';}
 $('qSrc').textContent=s.queue.length?(s.name||''):'';
 if(s.url!==lastUrl){lastUrl=s.url;pendingLoad=0;}if(pendingLoad&&Date.now()-pendingLoad>20000)pendingLoad=0;
 qS.loading=!!pendingLoad||/^(Cargando playlist|Loading playlist)/.test(s.state||'');qS.empty=!s.queue.length;
 let nx=s.live_next||(s.next>=0?s.queue[s.next]:null);$('upNext').classList.toggle('hidden',!nx||!has||(!s.live_next&&s.next===s.index));if(nx)$('upNextT').textContent=nx.title+(nx.artist?' · '+nx.artist:'');
 let stq=Array.isArray(s.st_songs)&&s.st_songs.length&&s.queue[s.index]?s.st_songs:null,sc=stq?s.st_cur:-1;let sn=stq&&s.st_next>=0?s.st_next:sc+1;
 $('qCount').textContent=stq?stq.length+' '+t('songs'):s.queue.length?s.queue.length+' '+t(s.podcast?'episodes':'songs'):'';
 let key=JSON.stringify([s.queue.map(q=>q.id+q.title),s.index,s.next,LANG,stq?stq.length:0,sc,sn]);if(key!==queueKey){queueKey=key;let list=$('list');list.replaceChildren();
  let tag=(li,k)=>{let g=document.createElement('span');g.className='tag';g.textContent=t(k);(li.querySelector('.t')||li).prepend(g);};
  let queueRow=(q,i,isNext)=>{let li=songRow(q);li.dataset.s=(q.title+' '+(q.artist||'')).toLowerCase();let nm=document.createElement('span');nm.className='num';nm.textContent=i+1;li.prepend(nm);
   let cls=[];if(i===s.index)cls.push('cur');else if(isNext)cls.push('nxt');if(i!==s.index&&!isNext&&(stq||s.shuffle||!(i>s.index&&i<=s.index+5)))cls.push('far');li.className=cls.join(' ');
   if(i===s.index||isNext)tag(li,i===s.index?'nowTag':'nextTag');
   let a=document.createElement('div');a.className='acts';a.append(act('up','↑','up',i),act('down','↓','down',i));if(i!==s.index)a.append(act('remove','✕','remove',i));li.append(a);li.onclick=()=>post('/api/action',{action:'play',value:i}).catch(fail);return li;};
  if(stq){   /* a GTA station plays: its songs, then what the queue plays after it */
   let sid=s.queue[s.index].id;
   stq.forEach((q,k)=>{let li=songRow({id:sid,title:q.title,artist:q.artist});li.dataset.s=(q.title+' '+(q.artist||'')).toLowerCase();let nm=document.createElement('span');nm.className='num';nm.textContent=k+1;li.prepend(nm);
    let cls=[];if(k===sc)cls.push('cur');else if(k===sn)cls.push('nxt');if(k!==sc&&k!==sn&&!(k>sc&&k<=sc+5))cls.push('far');li.className=cls.join(' ');
    if(k===sc||k===sn)tag(li,k===sc?'nowTag':'nextTag');
    li.onclick=()=>post('/api/action',{action:'stsong',value:k}).catch(fail);list.appendChild(li);});
   let n=s.queue.length,rest=[];for(let d=1;d<n;d++)rest.push((s.index+d)%n);if(s.shuffle&&s.next>=0)rest=[s.next].concat(rest.filter(i=>i!==s.next));
   if(rest.length){let h=document.createElement('li');h.className='qsep far';h.dataset.s='';h.textContent=t('laterQ');list.appendChild(h);
    rest.forEach(i=>list.appendChild(queueRow(s.queue[i],i,sc+1>=stq.length&&i===s.next)));}
  }else s.queue.forEach((q,i)=>list.appendChild(queueRow(q,i,i===s.next)));
  qMoreTxt();let li2=s.index*10000+sc;if(li2!==lastIdx){lastIdx=li2;requestAnimationFrame(qJump);}}
 qMsg();
}catch(e){document.body.classList.add('ready');$('pill').classList.remove('on');$('gameTxt').textContent=t('offline');}setTimeout(update,1500);}
applyLang();stations();update();setTimeout(()=>document.body.classList.add('ready'),1200);
</script></html>)HTML";
