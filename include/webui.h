#pragma once
#include <pgmspace.h>
static const char SPISAL_WEB_PAGE[] PROGMEM = R"SPISALHTML(
<!doctype html><html lang="ru"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#050505"><title>Spisal OS</title>
<style>
:root{color-scheme:dark;--bg:#050505;--panel:#101010;--line:#303030;--muted:#929292;--fg:#f4f4f4}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 system-ui,sans-serif}
main{max-width:760px;margin:auto;padding:16px 13px 42px}
header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid var(--line);padding:8px 0 15px;margin-bottom:14px}
.logo{font-size:22px;font-weight:950;letter-spacing:.1em}.muted,.hint{color:var(--muted);font-size:12px}
.pill{border:1px solid var(--line);padding:6px 9px;font-size:11px;letter-spacing:.06em}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:12px 0}.stat{border:1px solid var(--line);background:#0d0d0d;padding:11px}.stat b{display:block;font-size:19px}
.card{background:var(--panel);border:1px solid var(--line);padding:14px;margin:11px 0}
h2{font-size:12px;letter-spacing:.14em;margin:0 0 12px;color:#ddd}
label{display:block;color:#bbb;font-size:12px;margin:12px 0 6px}
input,textarea{width:100%;border:1px solid #444;background:#070707;color:white;padding:11px;border-radius:0;font:inherit}
textarea{min-height:84px;resize:vertical}
button{border:1px solid #eee;background:#eee;color:#080808;padding:12px 13px;font-weight:850;font-size:11px;letter-spacing:.06em;border-radius:0}
button.alt{background:#151515;color:#eee;border-color:#444}button:disabled{opacity:.4}
.row{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}.row button{flex:1}
#answer{white-space:pre-wrap;overflow-wrap:anywhere;min-height:65px;background:#070707;border:1px solid var(--line);padding:12px}
#preview{max-width:100%;max-height:230px;display:none;margin-top:10px;border:1px solid var(--line)}
#log{color:#bbb;font-size:12px;min-height:20px;margin-top:9px;overflow-wrap:anywhere}
.history{font-size:12px;color:#aaa;max-height:190px;overflow:auto}.history-item{border-bottom:1px solid #333;padding:8px 0}
.history-item img{width:64px;height:64px;object-fit:cover;margin-top:6px;border:1px solid #444}
details summary{cursor:pointer;color:#ddd;font-size:12px;letter-spacing:.1em}.small{font-size:11px;color:#888}
</style></head><body><main>
<header><div><div class="logo">SPISAL OS</div><div class="muted">M5StickS3 · AI LINK · v3.0</div></div><div class="pill" id="status">CONNECTING</div></header>
<div class="stats"><div class="stat"><span class="muted">STICK BATTERY</span><b id="battery">--%</b></div><div class="stat"><span class="muted">HOTSPOT LINK</span><b id="deviceip">WAITING</b></div></div>
<section class="card"><h2>AI ASSISTANT</h2>
<label for="question">ТВОЙ ВОПРОС</label><textarea id="question" placeholder="Напиши вопрос или надиктуй…"></textarea>
<label for="photo">ФОТО / КАМЕРА ТЕЛЕФОНА</label><input id="photo" type="file" accept="image/*" capture="environment"><img id="preview" alt="Фото">
<div class="row"><button id="mic" class="alt">ЗАПИСАТЬ ГОЛОС</button><button id="ask">СПРОСИТЬ ИИ</button></div>
<div class="hint">Голос распознаётся через Groq Whisper. Для микрофона браузеру может потребоваться HTTPS.</div><div id="log">Введи API-ключ в настройках и проверь подключение.</div></section>
<section class="card"><h2>DISPLAY OUTPUT</h2><div id="answer">Ответ нейросети появится здесь.</div>
<div class="row"><button id="show">ОТПРАВИТЬ НА СТИК</button><button id="clear" class="alt">ОЧИСТИТЬ ЭКРАН</button></div></section>
<section class="card"><h2>IMAGE & CHAT MEMORY</h2><div class="hint">Вопросы, ответы и сжатые копии последних фотографий хранятся в браузере телефона и используются в следующих запросах.</div>
<div class="history" id="history">Пока пусто.</div><div class="row"><button id="forget" class="alt">ОЧИСТИТЬ ПАМЯТЬ</button></div></section>
<section class="card"><details open><summary>GROQ API SETTINGS</summary>
<label for="endpoint">API BASE URL</label><input id="endpoint" type="url" value="https://api.groq.com/openai/v1">
<label for="textmodel">ТЕКСТОВАЯ МОДЕЛЬ</label><input id="textmodel" value="openai/gpt-oss-20b">
<label for="visionmodel">МОДЕЛЬ ДЛЯ ФОТО</label><input id="visionmodel" value="qwen/qwen3.8-27b">
<label for="audiomodel">МОДЕЛЬ ГОЛОСА</label><input id="audiomodel" value="whisper-large-v3-turbo">
<label for="key">GROQ API KEY</label><input id="key" type="password" autocomplete="off" placeholder="gsk_…">
<div class="row"><button id="test">ПРОВЕРИТЬ API</button><button id="save" class="alt">СОХРАНИТЬ</button></div>
<p class="small">Ключ хранится только в sessionStorage этой вкладки, не попадает в прошивку или репозиторий. Запросы идут к официальному HTTPS API Groq.</p>
</details></section></main>
<script>
const $=id=>document.getElementById(id), MEMORY_KEY='spisal_os_memory_v3', SETTINGS_KEY='spisal_os_settings_v3';
let memory=[],selectedImage=null,recorder=null,stream=null,chunks=[],recording=false,recordingTimer=null;
function say(t){$('log').textContent=t}
function settings(){return {endpoint:$('endpoint').value.trim().replace(/\/+$/,''),textmodel:$('textmodel').value.trim(),visionmodel:$('visionmodel').value.trim(),audiomodel:$('audiomodel').value.trim(),key:$('key').value.trim()}}
function saveSettings(){sessionStorage.setItem(SETTINGS_KEY,JSON.stringify(settings()));say('Настройки сохранены в этой вкладке.')}
try{const s=JSON.parse(sessionStorage.getItem(SETTINGS_KEY)||'null');if(s){$('endpoint').value=s.endpoint||$('endpoint').value;$('textmodel').value=s.textmodel||$('textmodel').value;$('visionmodel').value=s.visionmodel||$('visionmodel').value;$('audiomodel').value=s.audiomodel||$('audiomodel').value;$('key').value=s.key||''}memory=JSON.parse(localStorage.getItem(MEMORY_KEY)||'[]')}catch(e){memory=[]}
$('save').onclick=saveSettings;
['endpoint','textmodel','visionmodel','audiomodel','key'].forEach(id=>$(id).addEventListener('change',saveSettings));
function auth(s){return {'Authorization':'Bearer '+s.key}}
async function apiError(r){let m='HTTP '+r.status;try{const j=await r.json();m=j.error?.message||j.message||m}catch(e){}if(r.status===401)m='Неверный API-ключ (401).';if(r.status===403)m='Доступ к модели запрещён (403).';if(r.status===429)m='Лимит или квота Groq (429).';return m}
async function testApi(){const s=settings();if(!s.key||!s.endpoint){say('Введи API URL и ключ.');return}$('test').disabled=true;say('Проверяю Groq API…');try{const r=await fetch(s.endpoint+'/models',{headers:auth(s)});if(!r.ok)throw Error(await apiError(r));const d=await r.json();const ids=(d.data||[]).map(x=>x.id);const missing=[s.textmodel,s.visionmodel,s.audiomodel].filter(x=>x&&!ids.includes(x));say('API работает. Доступно моделей: '+ids.length+(missing.length?'. Не найдены модели: '+missing.join(', '):'. Все выбранные модели доступны.'));saveSettings()}catch(e){say('Ошибка проверки: '+e.message+'. Проверь ключ, интернет и доступ браузера к API.')}finally{$('test').disabled=false}}
$('test').onclick=testApi;
function renderMemory(){const host=$('history');host.replaceChildren();const items=memory.slice(-8).reverse();if(!items.length){host.textContent='Пока пусто.';return}for(const item of items){const box=document.createElement('div');box.className='history-item';const q=document.createElement('b');q.textContent=item.q||'Фото';box.appendChild(q);const a=document.createElement('div');a.textContent=(item.a||'').slice(0,240);box.appendChild(a);if(item.image){const img=document.createElement('img');img.src=item.image;img.alt='Сохранённое фото';box.appendChild(img)}host.appendChild(box)}}
function persistMemory(){memory=memory.slice(-8);try{localStorage.setItem(MEMORY_KEY,JSON.stringify(memory))}catch(e){say('Память заполнена: очисти старые записи.')}renderMemory()}
$('forget').onclick=()=>{memory=[];localStorage.removeItem(MEMORY_KEY);renderMemory();say('Память очищена.')};
async function compressImage(file){const url=URL.createObjectURL(file);try{const img=new Image();img.src=url;await img.decode();const scale=Math.min(1,900/Math.max(img.naturalWidth,img.naturalHeight));const c=document.createElement('canvas');c.width=Math.max(1,Math.round(img.naturalWidth*scale));c.height=Math.max(1,Math.round(img.naturalHeight*scale));c.getContext('2d').drawImage(img,0,0,c.width,c.height);return c.toDataURL('image/jpeg',0.72)}finally{URL.revokeObjectURL(url)}}
$('photo').onchange=async()=>{const f=$('photo').files[0]||null;selectedImage=null;if(!f){$('preview').style.display='none';return}if(!f.type.startsWith('image/')){say('Выбери изображение.');return}try{say('Подготавливаю фото…');selectedImage=await compressImage(f);$('preview').src=selectedImage;$('preview').style.display='block';say('Фото готово.')}catch(e){say('Ошибка фото: '+e.message)}};
function utf8Limit(value,maxBytes){const encoder=new TextEncoder();let out='',used=0;for(const ch of String(value)){const size=encoder.encode(ch).length;if(used+size>maxBytes)break;out+=ch;used+=size}return out}
async function toStick(t){const body=utf8Limit(t,5800);if(!body.trim())throw Error('Нет текста для экрана.');const r=await fetch('/api/text',{method:'POST',headers:{'Content-Type':'text/plain;charset=UTF-8'},body});if(!r.ok){let detail='HTTP '+r.status;try{const e=await r.json();detail=e.error||detail}catch(e){}throw Error('Стик: '+detail)}return body}
$('show').onclick=async()=>{try{const sent=await toStick($('answer').textContent);say(sent.length<$('answer').textContent.length?'Текст укорочен по лимиту UTF-8 и отправлен на стик.':'Ответ отправлен на стик.')}catch(e){say(e.message)}};
$('clear').onclick=async()=>{try{await fetch('/api/clear',{method:'POST'});$('answer').textContent='Готов к новому вопросу.';say('Экран очищен.')}catch(e){say(e.message)}};
function userContent(q,img){return img?[{type:'text',text:q||'Опиши это изображение.'},{type:'image_url',image_url:{url:img}}]:(q||'')};
async function askAI(){const s=settings(),q=$('question').value.trim();if(!s.key){say('Сначала введи Groq API key.');return}if(!q&&!selectedImage){say('Напиши вопрос или добавь фото.');return}
const btn=$('ask');btn.disabled=true;say('Отправляю запрос…');
try{const recent=memory.slice(-5),hasImages=!!selectedImage||recent.some(x=>!!x.image),model=hasImages?s.visionmodel:s.textmodel;
const messages=[{role:'system',content:'Ты полезный русскоязычный ассистент. Отвечай понятно и достаточно кратко. Учитывай историю диалога и сохранённые фотографии.'}];
for(const item of recent){messages.push({role:'user',content:userContent(item.q||'Посмотри сохранённое фото.',item.image||null)});if(item.a)messages.push({role:'assistant',content:item.a})}
messages.push({role:'user',content:userContent(q,selectedImage)});
const r=await fetch(s.endpoint+'/chat/completions',{method:'POST',headers:{...auth(s),'Content-Type':'application/json'},body:JSON.stringify({model,messages,temperature:0.4,max_completion_tokens:800,stream:false})});
if(!r.ok)throw Error(await apiError(r));const d=await r.json();let a=d.choices?.[0]?.message?.content;if(Array.isArray(a))a=a.map(x=>x.text||'').join('\n');if(typeof a!=='string'||!a.trim())throw Error('Groq вернул пустой ответ.');
a=a.trim();$('answer').textContent=a;const sent=await toStick(a);memory.push({q:q||'Анализ фото',a,image:selectedImage||null,time:Date.now()});selectedImage=null;$('photo').value='';$('preview').style.display='none';persistMemory();say(sent.length<a.length?'Ответ отправлен на стик (длинный текст сокращён).':'Готово: ответ на экране стика.')
}catch(e){say('Ошибка AI: '+e.message)}finally{btn.disabled=false}}
$('ask').onclick=askAI;
async function transcribe(blob){const s=settings();if(!s.key)throw Error('Сначала введи API-ключ.');const form=new FormData(),mime=blob.type||'audio/webm',ext=mime.includes('mp4')?'m4a':mime.includes('ogg')?'ogg':'webm';form.append('file',new File([blob],'voice.'+ext,{type:mime}));form.append('model',s.audiomodel);form.append('language','ru');form.append('response_format','json');const r=await fetch(s.endpoint+'/audio/transcriptions',{method:'POST',headers:auth(s),body:form});if(!r.ok)throw Error(await apiError(r));const d=await r.json();if(!d.text?.trim())throw Error('Речь не распознана.');$('question').value=($('question').value.trim()+' '+d.text.trim()).trim();say('Распознано: '+d.text.trim());await askAI()}
async function startRecording(){if(!navigator.mediaDevices?.getUserMedia||!window.MediaRecorder)throw Error('Микрофон недоступен. Браузеру нужна HTTPS-страница и поддержка MediaRecorder. Можно использовать диктовку клавиатуры телефона.');stream=await navigator.mediaDevices.getUserMedia({audio:true});let mime='';for(const t of ['audio/webm;codecs=opus','audio/webm','audio/mp4','audio/ogg'])if(MediaRecorder.isTypeSupported(t)){mime=t;break}recorder=new MediaRecorder(stream,mime?{mimeType:mime}:undefined);chunks=[];recorder.ondataavailable=e=>{if(e.data&&e.data.size)chunks.push(e.data)};recorder.onstop=async()=>{clearTimeout(recordingTimer);stream?.getTracks().forEach(t=>t.stop());stream=null;$('mic').disabled=true;say('Отправляю аудио в Groq Whisper…');try{await transcribe(new Blob(chunks,{type:recorder.mimeType||'audio/webm'}))}catch(e){say('Ошибка голоса: '+e.message)}finally{$('mic').disabled=false;$('mic').textContent='ЗАПИСАТЬ ГОЛОС';recording=false}};recorder.start();recording=true;$('mic').textContent='ОСТАНОВИТЬ ЗАПИСЬ';say('Запись идёт. Нажми ещё раз для отправки. Максимум 20 секунд.');recordingTimer=setTimeout(()=>{if(recording&&recorder?.state==='recording')recorder.stop()},20000)}
$('mic').onclick=async()=>{if(recording){if(recorder?.state==='recording')recorder.stop();return}try{await startRecording()}catch(e){say(e.message)}};
async function refreshStatus(){try{const r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw Error();const d=await r.json();$('status').textContent=d.wifi?'ONLINE':'OFFLINE';$('battery').textContent=Number.isFinite(d.battery)?d.battery+'%':'--%';$('deviceip').textContent=d.wifi?d.ip:'CONNECTING'}catch(e){$('status').textContent='DEVICE OFFLINE';$('battery').textContent='--%';$('deviceip').textContent='--'}}
renderMemory();refreshStatus();setInterval(refreshStatus,4000);
</script></body></html>
)SPISALHTML";
