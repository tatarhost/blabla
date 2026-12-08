#pragma once
#include <pgmspace.h>
static const char SPISAL_AUDIO_PAGE[] PROGMEM = R"AUDIOHTML(
<!doctype html><html lang="ru"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#050505"><title>Spisal Audio OS</title>
<style>
:root{color-scheme:dark;--bg:#050505;--panel:#101010;--line:#303030;--muted:#999;--fg:#f4f4f4}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 system-ui,sans-serif}
main{max-width:720px;margin:auto;padding:18px 14px 40px}
header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid var(--line);padding:8px 0 16px}
.logo{font-size:22px;font-weight:950;letter-spacing:.12em}.muted,.hint{color:var(--muted);font-size:12px}
.pill{border:1px solid var(--line);padding:6px 9px;font-size:11px}
.card{background:var(--panel);border:1px solid var(--line);padding:14px;margin:13px 0}
h2{font-size:12px;letter-spacing:.15em;margin:0 0 12px;color:#ddd}
button{border:1px solid #eee;background:#eee;color:#080808;padding:12px 13px;font-weight:850;font-size:11px;letter-spacing:.07em;border-radius:0}
button.alt{background:#151515;color:#eee;border-color:#444}button:disabled{opacity:.4}
.row{display:flex;gap:8px;margin-top:10px}.row button{flex:1}
input[type=file]{width:100%;border:1px dashed #555;background:#080808;color:#ddd;padding:14px}
input[type=range]{width:100%;accent-color:white}
.track{display:flex;gap:8px;align-items:center;border-top:1px solid #292929;padding:10px 0}
.track .name{flex:1;overflow-wrap:anywhere;font-size:13px}.track button{padding:8px 10px}
#now{font-size:20px;font-weight:800;overflow-wrap:anywhere;min-height:28px}
#log{color:#aaa;font-size:12px;min-height:18px;margin-top:10px;overflow-wrap:anywhere}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:12px 0}.stat{border:1px solid var(--line);padding:10px;background:#0c0c0c}.stat b{display:block;font-size:17px}
</style></head><body><main>
<header><div><div class="logo">SPISAL AUDIO</div><div class="muted">M5StickS3 · MUSIC PLAYER · SEPARATE OS</div></div><div class="pill" id="status">CONNECTING</div></header>
<div class="stats"><div class="stat"><span class="muted">BATTERY</span><b id="battery">--%</b></div><div class="stat"><span class="muted">DEVICE</span><b id="ip">WAITING</b></div></div>
<section class="card"><h2>NOW PLAYING</h2><div id="now">Ничего не играет</div><div class="hint" id="state">Подключи стик к точке доступа телефона</div>
<div class="row"><button class="alt" id="prev">⏮ НАЗАД</button><button id="toggle">▶ PLAY</button><button class="alt" id="next">ДАЛЕЕ ⏭</button></div>
<label class="hint" for="volume">ГРОМКОСТЬ (НА БАТАРЕЕ НЕ ВЫШЕ 75%)</label><input id="volume" type="range" min="0" max="190" value="140">
</section>
<section class="card"><h2>ЗАГРУЗИТЬ АУДИО</h2>
<input id="files" type="file" accept=".mp3,.wav,audio/mpeg,audio/wav">
<div class="hint">Форматы: MP3 и WAV. До 1,8 МБ на файл. Файлы сохраняются во флеш-памяти стика.</div>
<div class="row"><button id="upload">ЗАГРУЗИТЬ НА СТИК</button></div>
<div id="storage" class="hint"></div><div id="log"></div></section>
<section class="card"><h2>МОЯ МУЗЫКА</h2><div id="tracks" class="hint">Загружаю список…</div><div class="row"><button class="alt" id="refresh">ОБНОВИТЬ СПИСОК</button></div></section>
</main><script>
const $=id=>document.getElementById(id);
let paused=false,playing=false,current='';
function log(t){$('log').textContent=t}
async function post(path){const r=await fetch(path,{method:'POST'});if(!r.ok){let e='HTTP '+r.status;try{e=(await r.json()).error||e}catch(_){}throw Error(e)}return r.json()}
async function loadTracks(){try{const r=await fetch('/api/tracks',{cache:'no-store'});const d=await r.json();$('storage').textContent='Занято '+(d.used/1024/1024).toFixed(2)+' / '+(d.total/1024/1024).toFixed(2)+' МБ';const host=$('tracks');host.replaceChildren();if(!d.tracks.length){host.textContent='Пока нет музыки. Загрузи MP3 или WAV выше.';return}for(const t of d.tracks){const row=document.createElement('div');row.className='track';const name=document.createElement('div');name.className='name';name.textContent=t.name;const play=document.createElement('button');play.textContent='PLAY';play.onclick=()=>playTrack(t.index);const del=document.createElement('button');del.className='alt';del.textContent='×';del.title='Удалить';del.onclick=async()=>{if(!confirm('Удалить '+t.name+'?'))return;try{await post('/api/delete?name='+encodeURIComponent(t.name));await loadTracks();log('Файл удалён.')}catch(e){log(e.message)}};row.append(name,play,del);host.append(row)}}catch(e){log('Не удалось получить список: '+e.message)}}
async function playTrack(i){try{await post('/api/play?i='+i);await refreshStatus();log('Воспроизведение запущено.')}catch(e){log('Ошибка: '+e.message)}}
async function refreshStatus(){try{const r=await fetch('/api/status',{cache:'no-store'});const d=await r.json();$('status').textContent=d.wifi?'ONLINE':'OFFLINE';$('battery').textContent=d.battery+'%';$('ip').textContent=d.ip||'WAITING';playing=d.playing;paused=d.paused;current=d.track||'';$('now').textContent=current||'Ничего не играет';$('state').textContent=paused?'ПАУЗА':playing?'ВОСПРОИЗВЕДЕНИЕ':'ОЖИДАНИЕ';$('toggle').textContent=playing?'Ⅱ ПАУЗА':paused?'▶ ПРОДОЛЖИТЬ':'▶ PLAY';$('volume').value=d.volume}catch(e){$('status').textContent='OFFLINE'}}
$('toggle').onclick=async()=>{try{if(playing||paused)await post('/api/pause');else await playTrack(0);await refreshStatus()}catch(e){log(e.message)}};
$('next').onclick=async()=>{try{await post('/api/next');await refreshStatus()}catch(e){log(e.message)}};
$('prev').onclick=async()=>{try{await post('/api/prev');await refreshStatus()}catch(e){log(e.message)}};
$('volume').onchange=async()=>{try{await post('/api/volume?v='+$('volume').value)}catch(e){log(e.message)}};
$('upload').onclick=async()=>{const f=$('files').files[0];if(!f){log('Сначала выбери аудиофайл.');return}if(!/\.(mp3|wav)$/i.test(f.name)){log('Поддерживаются MP3 и WAV.');return}if(f.size>1800*1024){log('Файл больше 1,8 МБ.');return}const data=new FormData();data.append('file',f,f.name);$('upload').disabled=true;log('Загружаю '+f.name+'…');try{const r=await fetch('/api/upload',{method:'POST',body:data});const d=await r.json();if(!r.ok)throw Error(d.error||'Ошибка загрузки');$('files').value='';await loadTracks();log('Загрузка завершена.')}catch(e){log('Ошибка: '+e.message)}finally{$('upload').disabled=false}};
$('refresh').onclick=loadTracks;loadTracks();refreshStatus();setInterval(refreshStatus,2500);
</script></body></html>
)AUDIOHTML";
