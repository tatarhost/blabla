#pragma once
#include <pgmspace.h>
static const char SPISAL_WEB_PAGE[] PROGMEM = R"SPISALHTML(
<!doctype html><html lang="ru"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#050505"><title>Spisal OS AI</title>
<style>
:root{color-scheme:dark;--bg:#050505;--panel:#101010;--line:#333;--muted:#999;--fg:#f4f4f4}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 system-ui,sans-serif}
main{max-width:720px;margin:auto;padding:16px 13px 40px}
header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid var(--line);padding:8px 0 15px;margin-bottom:14px}
.logo{font-size:22px;font-weight:950;letter-spacing:.1em}.muted,.hint{color:var(--muted);font-size:12px}
.pill{border:1px solid var(--line);padding:6px 9px;font-size:11px;letter-spacing:.06em}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:12px 0}.stat,.card{border:1px solid var(--line);background:var(--panel);padding:13px}
.stat b{display:block;font-size:19px}.card{margin:11px 0}
h2{font-size:12px;letter-spacing:.14em;margin:0 0 12px;color:#ddd}
label{display:block;color:#bbb;font-size:12px;margin:12px 0 6px}
input,textarea{width:100%;border:1px solid #444;background:#070707;color:white;padding:11px;border-radius:0;font:inherit}
textarea{min-height:84px;resize:vertical}
button{border:1px solid #eee;background:#eee;color:#080808;padding:12px 13px;font-weight:850;font-size:11px;letter-spacing:.06em;border-radius:0}
button.alt{background:#151515;color:#eee;border-color:#444}button:disabled{opacity:.4}
.row{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}.row button{flex:1}
#answer{white-space:pre-wrap;overflow-wrap:anywhere;min-height:65px;background:#070707;border:1px solid var(--line);padding:12px}
#log{color:#bbb;font-size:12px;min-height:20px;margin-top:9px;overflow-wrap:anywhere}
.small{font-size:11px;color:#888}
</style></head><body><main>
<header><div><div class="logo">SPISAL OS AI</div><div class="muted">M5StickS3 · VOICE ASSISTANT · 3.1</div></div><div class="pill" id="status">CONNECTING</div></header>
<div class="stats"><div class="stat"><span class="muted">BATTERY</span><b id="battery">--%</b></div><div class="stat"><span class="muted">PHONE HOTSPOT</span><b id="deviceip">WAITING</b></div></div>
<section class="card"><h2>VOICE ASSISTANT · ON-DEVICE MIC</h2>
<p class="hint">Микрофон встроен в M5StickS3. Нажми кнопку B на стике или кнопку ниже. Устройство запишет 5 секунд звука, отправит запись в Groq Whisper, затем задаст вопрос ИИ и покажет ответ на своём дисплее.</p>
<div class="row"><button id="voice">ЗАПИСАТЬ ГОЛОС НА СТИКЕ</button></div>
<div id="recognized" class="hint"></div></section>
<section class="card"><h2>TEXT REQUEST</h2>
<label for="question">ВОПРОС</label><textarea id="question" placeholder="Напиши запрос для ИИ…"></textarea>
<div class="row"><button id="ask">СПРОСИТЬ GROQ</button><button id="clear" class="alt">ОЧИСТИТЬ ЭКРАН</button></div>
</section>
<section class="card"><h2>AI RESPONSE</h2><div id="answer">Ответ появится здесь и на дисплее M5StickS3.</div><div id="log">Подключи устройство к точке доступа телефона.</div></section>
<section class="card"><h2>GROQ API SETTINGS</h2>
<label for="textmodel">ТЕКСТОВАЯ МОДЕЛЬ</label><input id="textmodel" value="openai/gpt-oss-20b">
<label for="sttmodel">МОДЕЛЬ РАСПОЗНАВАНИЯ РЕЧИ</label><input id="sttmodel" value="whisper-large-v3-turbo">
<label for="key">GROQ API KEY</label><input id="key" type="password" autocomplete="off" placeholder="Вставь ключ Groq">
<div class="row"><button id="save">СОХРАНИТЬ НА СТИК</button><button id="test" class="alt">ПРОВЕРИТЬ GROQ</button></div>
<p class="small">Ключ сохраняется в энергонезависимой памяти M5StickS3 и не включается в прошивку. Передавай его только в своей доверенной Wi‑Fi сети. Для смены ключа введи новый и нажми «Сохранить».</p>
</section></main>
<script>
const $=id=>document.getElementById(id);
function log(t){$('log').textContent=t}
async function post(path,data={}){const r=await fetch(path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)});let j={};try{j=await r.json()}catch{}if(!r.ok||j.ok===false)throw Error(j.error||('HTTP '+r.status));return j}
$('save').onclick=async()=>{const btn=$('save');btn.disabled=true;try{await post('/api/config',{api_key:$('key').value.trim(),text_model:$('textmodel').value.trim(),stt_model:$('sttmodel').value.trim()});$('key').value='';log('Настройки и ключ сохранены в памяти стика.');refresh()}catch(e){log('Ошибка сохранения: '+e.message)}finally{btn.disabled=false}};
$('test').onclick=async()=>{const btn=$('test');btn.disabled=true;try{const j=await post('/api/test');log(j.message||'Соединение с Groq работает.')}catch(e){log('Groq: '+e.message)}finally{btn.disabled=false}};
$('voice').onclick=async()=>{const btn=$('voice');btn.disabled=true;$('recognized').textContent='Запись на микрофонном модуле M5StickS3…';log('Запись и обработка на устройстве. Не отключай Wi‑Fi.');try{const j=await post('/api/voice');$('recognized').textContent='Распознано: '+(j.transcript||'');$('answer').textContent=j.answer||'Готово';log('Голос распознан, ответ отправлен на дисплей стика.')}catch(e){log('Ошибка голоса: '+e.message)}finally{btn.disabled=false}};
$('ask').onclick=async()=>{const prompt=$('question').value.trim();if(!prompt){log('Сначала введи вопрос.');return}const btn=$('ask');btn.disabled=true;log('Запрос отправляется со стика в Groq…');try{const j=await post('/api/ask',{prompt});$('answer').textContent=j.answer||'';log('Ответ получен и отправлен на дисплей.')}catch(e){log('Ошибка запроса: '+e.message)}finally{btn.disabled=false}};
$('clear').onclick=async()=>{try{await fetch('/api/clear',{method:'POST'});$('answer').textContent='Экран очищен.';$('recognized').textContent='';log('Готов к новому запросу.')}catch(e){log(e.message)}};
async function refresh(){try{const r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw Error();const d=await r.json();$('status').textContent=d.wifi?'ONLINE':'OFFLINE';$('battery').textContent=d.battery+'%';$('deviceip').textContent=d.wifi?d.ip:'CONNECTING';if(d.api_configured){$('key').placeholder='Ключ уже сохранён на устройстве';}}catch(e){$('status').textContent='DEVICE OFFLINE';$('battery').textContent='--%';$('deviceip').textContent='--'}}
refresh();setInterval(refresh,4000);
</script></body></html>
)SPISALHTML";
