#pragma once
#include <pgmspace.h>
static const char NETERROR_WEB_PAGE[] PROGMEM = R"NETERRHTML(
<!doctype html><html lang="ru"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><meta name="theme-color" content="#080808"><title>NetErrror OS</title>
<style>
:root{color-scheme:dark;--bg:#080808;--panel:#111;--line:#303030;--muted:#888;--fg:#f4f4f4}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 system-ui,sans-serif}main{max-width:760px;margin:auto;padding:18px 14px 40px}
header{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid var(--line);padding:8px 0 16px;margin-bottom:16px}.logo{font-size:21px;font-weight:900;letter-spacing:.08em}.muted,.hint{color:var(--muted);font-size:12px}
.pill{border:1px solid var(--line);padding:6px 9px;font-size:11px}.card{background:var(--panel);border:1px solid var(--line);padding:15px;margin:12px 0}h2{font-size:13px;letter-spacing:.12em;margin:0 0 12px}
label{display:block;color:#bbb;font-size:12px;margin:12px 0 6px}input,textarea,select{width:100%;border:1px solid #444;background:#080808;color:white;padding:11px;border-radius:0;font:inherit}textarea{min-height:90px;resize:vertical}
button{border:1px solid #eee;background:#eee;color:#080808;padding:12px 14px;font-weight:800;font-size:12px;letter-spacing:.04em;border-radius:0}button.alt{background:#151515;color:#eee;border-color:#444}button:disabled{opacity:.45}
.row{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}.row button{flex:1}#preview{max-width:100%;max-height:220px;display:none;margin-top:10px;border:1px solid var(--line)}#answer{white-space:pre-wrap;overflow-wrap:anywhere;min-height:58px;background:#070707;border:1px solid var(--line);padding:12px}
#log{color:#bbb;font-size:12px;min-height:20px;margin-top:8px}details summary{cursor:pointer;color:#bbb;font-size:13px}.history{font-size:12px;color:#aaa;max-height:150px;overflow:auto}
</style></head><body><main>
<header><div><div class="logo">NETERROR OS</div><div class="muted">M5StickS3 · PHONE AI LINK</div></div><div class="pill" id="status">CONNECTING…</div></header>
<section class="card"><h2>AI ASSISTANT</h2>
<label for="question">Текст вопроса</label><textarea id="question" placeholder="Напиши или надиктуй вопрос…"></textarea>
<label for="photo">Фото / камера телефона</label><input id="photo" type="file" accept="image/*" capture="environment"><img id="preview" alt="Фото">
<div class="row"><button id="mic" class="alt">МИКРОФОН</button><button id="ask">СПРОСИТЬ ИИ</button></div><div class="hint">Голос зависит от поддержки SpeechRecognition браузером. Фото отправляется только выбранному AI-провайдеру.</div><div id="log"></div>
</section>
<section class="card"><h2>ОТВЕТ НА ЭКРАНЕ СТИКА</h2><div id="answer">Ответ появится здесь.</div><div class="row"><button id="show">ОТПРАВИТЬ НА СТИК</button><button id="clear" class="alt">ОЧИСТИТЬ</button></div></section>
<section class="card"><h2>AI MEMORY</h2><div class="hint">История вопросов и краткие описания сохранённых изображений остаются в браузере этого телефона. Последние записи добавляются в контекст следующих запросов.</div><div class="history" id="history">Пока пусто.</div><div class="row"><button id="forget" class="alt">ОЧИСТИТЬ ПАМЯТЬ</button></div></section>
<section class="card"><details open><summary>ПОДКЛЮЧЕНИЕ НЕЙРОСЕТИ</summary>
<label for="endpoint">API base URL</label><input id="endpoint" placeholder="https://api.provider.com/v1" type="url">
<label for="model">Модель (vision для фото)</label><input id="model" placeholder="model-name">
<label for="key">API key</label><input id="key" type="password" autocomplete="off" placeholder="Ключ провайдера">
<p class="hint">Ключ хранится только в sessionStorage текущей вкладки телефона. Стик его не получает. Endpoint должен поддерживать OpenAI-compatible /chat/completions, CORS и vision для фото.</p></details></section>
</main><script>
const $=id=>document.getElementById(id);let photoUrl=null,photoFile=null;
const say=t=>$('log').textContent=t;
const storeKey='neterror_memory_v2';
let memory=[];try{memory=JSON.parse(localStorage.getItem(storeKey)||'[]')}catch(e){}
$('endpoint').value=sessionStorage.getItem('ne_endpoint')||'';
$('model').value=sessionStorage.getItem('ne_model')||'';
$('key').value=sessionStorage.getItem('ne_key')||'';
for(const id of ['endpoint','model','key'])$(id).addEventListener('change',()=>sessionStorage.setItem('ne_'+id,$(id).value));
function renderMemory(){$('history').innerHTML=memory.slice(-8).reverse().map(x=>'<div style="border-bottom:1px solid #333;padding:6px 0"><b>'+escapeHtml(x.q||'Фото')+'</b><br>'+escapeHtml(x.caption||'')+'</div>').join('')||'Пока пусто.'}
function escapeHtml(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
$('photo').onchange=()=>{photoFile=$('photo').files[0]||null;if(photoUrl)URL.revokeObjectURL(photoUrl);photoUrl=photoFile?URL.createObjectURL(photoFile):null;$('preview').src=photoUrl||'';$('preview').style.display=photoUrl?'block':'none'};
async function toStick(s){const r=await fetch('/api/text',{method:'POST',headers:{'Content-Type':'text/plain;charset=UTF-8'},body:s});if(!r.ok)throw Error('Стик HTTP '+r.status)}
$('show').onclick=async()=>{try{await toStick($('answer').textContent);say('Ответ отправлен на дисплей.')}catch(e){say(e.message)}};
$('clear').onclick=async()=>{await fetch('/api/clear',{method:'POST'});$('answer').textContent='Готов к новому вопросу.';say('Экран очищен.')};
$('forget').onclick=()=>{memory=[];localStorage.removeItem(storeKey);renderMemory();say('Память очищена.')};
const SR=window.SpeechRecognition||window.webkitSpeechRecognition;
if(SR){const rec=new SR();rec.lang='ru-RU';rec.interimResults=false;rec.onstart=()=>say('Слушаю…');rec.onresult=e=>$('question').value+=($('question').value?' ':'')+e.results[0][0].transcript;rec.onerror=e=>say('Микрофон: '+e.error);$('mic').onclick=()=>{try{rec.start()}catch(e){say('Не удалось запустить микрофон.')}}}else{$('mic').disabled=true;$('mic').textContent='МИКРОФОН НЕДОСТУПЕН'}
$('ask').onclick=async()=>{
 const q=$('question').value.trim(),base=$('endpoint').value.trim().replace(/\/+$/,''),model=$('model').value.trim(),key=$('key').value.trim();
 if(!q&&!photoFile){say('Введи вопрос или добавь фото.');return}if(!base||!model){say('Укажи API URL и модель.');return}
 const btn=$('ask');btn.disabled=true;say('Отправляю запрос…');
 try{
  const history=memory.slice(-5).map(x=>({role:'user',content:(x.q||'Изображение')+' '+(x.caption||'')})).concat(memory.slice(-5).map(x=>({role:'assistant',content:x.a||''})));
  const userContent=[{type:'text',text:(q||'Проанализируй изображение.')+'\nУчитывай контекст предыдущих сообщений: '+memory.slice(-5).map(x=>x.caption||x.q).join(' | ')}];
  if(photoFile){const data=await new Promise((resolve,reject)=>{const fr=new FileReader();fr.onload=()=>resolve(fr.result);fr.onerror=reject;fr.readAsDataURL(photoFile)});userContent.push({type:'image_url',image_url:{url:data}})}
  const headers={'Content-Type':'application/json'};if(key)headers.Authorization='Bearer '+key;
  const r=await fetch(base+'/chat/completions',{method:'POST',headers,body:JSON.stringify({model,temperature:.3,max_tokens:700,messages:[...history,{role:'user',content:userContent}]})});
  if(!r.ok)throw Error('AI HTTP '+r.status+'; проверь ключ, модель и CORS');
  const d=await r.json();let a=d.choices?.[0]?.message?.content;if(Array.isArray(a))a=a.map(v=>v.text||'').join('\n');if(typeof a!=='string'||!a.trim())throw Error('Пустой ответ модели');
  $('answer').textContent=a.trim();await toStick(a.trim());
  memory.push({q:q||'Разбор фото',caption:photoFile?'Фото приложено; '+a.trim().slice(0,500):'',a:a.trim(),time:Date.now()});memory=memory.slice(-30);localStorage.setItem(storeKey,JSON.stringify(memory));renderMemory();say('Готово. Ответ отправлен на стик.');
 }catch(e){say('Ошибка: '+e.message)}finally{btn.disabled=false}
};
async function status(){try{const d=await(await fetch('/api/status',{cache:'no-store'})).json();$('status').textContent=d.wifi?'ONLINE · '+d.ip:'WIFI OFFLINE'}catch(e){$('status').textContent='DEVICE OFFLINE'}}
renderMemory();status();setInterval(status,5000);
</script></body></html>
)NETERRHTML";
