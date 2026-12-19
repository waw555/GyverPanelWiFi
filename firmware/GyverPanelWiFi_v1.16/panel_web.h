#pragma once
static const char PANEL_WEB[] PROGMEM = R"PANEL(
<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Gyver LED Panel WiFi</title>
<style>
:root{color-scheme:dark;font:16px/1.5 system-ui,sans-serif;background:#101419;color:#eef2f8;--surface:#191f28;--line:#364151;--accent:#92e5c7;--muted:#aebdcd}
*{box-sizing:border-box}body{max-width:980px;margin:auto;padding:24px clamp(14px,4vw,36px) calc(106px + env(safe-area-inset-bottom))}h1{font-size:clamp(1.8rem,5vw,2.7rem);margin:0;letter-spacing:-.04em}h2{font-size:1.15rem;margin:0 0 14px}p{margin:.5rem 0;color:var(--muted)}
section{border:1px solid var(--line);border-radius:16px;padding:clamp(14px,3vw,24px);margin:14px 0;background:var(--surface)}label{display:block;margin:10px 0}
input,select,button{font:inherit;border:1px solid var(--line);border-radius:10px;padding:9px 12px;color:inherit;background:#111720;max-width:100%;min-height:44px}
input[type=range]{width:100%;padding:0;accent-color:var(--accent);min-height:30px}
input[type=checkbox]{min-height:0;accent-color:var(--accent);width:1.1em;height:1.1em;vertical-align:middle}
input[type=number]{width:7em}button{cursor:pointer}button.primary{background:var(--accent);color:#132820;font-weight:650}button:disabled{opacity:.55}
:focus-visible{outline:2px solid var(--accent);outline-offset:3px}output{color:var(--accent)}summary{cursor:pointer;font-weight:650;padding:10px 0}details+details{border-top:1px solid var(--line)}
.panel-header{display:grid;grid-template-columns:minmax(0,3fr) minmax(0,2fr);gap:8px 16px;align-items:center}.panel-header p{margin:0;text-align:right;font-size:.875rem;overflow-wrap:anywhere}.effect-icon{display:inline-grid;place-items:center;width:44px;padding:0}.effect-icon svg{width:20px;height:20px}#message{color:#e8c799}#message:empty{display:none}#gamesView .row{justify-content:center}.arrows{display:grid;grid-template-columns:repeat(3,64px);gap:8px;justify-content:center;margin-top:14px}.arrows button{min-height:56px;font-size:1.15rem}.up{grid-column:2}.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
#settingsView section>form,#wallForm{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,245px),1fr));gap:4px 16px}
#settingsView section>form>button,#wallForm>button{justify-self:start;align-self:end;margin-top:8px}
#settingsView form label>input:not([type=checkbox]):not([type=number]),#settingsView form label>select{display:block;margin-top:4px;width:100%}
#effectSyncPeers{grid-column:1/-1} .bottom-nav{position:fixed;inset:auto 0 0;background:#191f28;border-top:1px solid var(--line);display:flex;justify-content:center;padding-bottom:env(safe-area-inset-bottom);z-index:2}
.bottom-nav a{width:min(20%,250px);display:grid;justify-items:center;gap:3px;padding:10px 0;color:var(--muted);text-decoration:none;font-size:clamp(.65rem,3.2vw,.84rem)}
.bottom-nav a[aria-current=page]{color:var(--accent);background:#24323b}
.bottom-nav .icon{font-size:1.32rem;line-height:1}[hidden]{display:none!important}
.percent-slider{display:grid;grid-template-columns:minmax(0,1fr) auto;align-items:center;gap:4px 10px}
.percent-slider input{grid-column:1/-1}.percent-slider output{text-align:right;font-variant-numeric:tabular-nums}
.timing-list{display:grid;gap:6px;margin:0 0 14px}
.timing-row{display:grid;grid-template-columns:6.25rem 7rem minmax(0,1fr);align-items:center;gap:8px}
.timing-row>select,.timing-row>input{width:100%;min-width:0}
.timing-row.solar>select{grid-column:2/-1}
.alarm-days{display:grid;gap:6px;margin-bottom:14px}
.alarm-fields{display:grid;gap:6px;margin-bottom:14px}
.alarm-fields label,.alarm-day label{margin:0}
.alarm-fields label{display:grid;grid-template-columns:1fr auto;align-items:center;gap:8px}
.alarm-fields label:first-child{grid-column:1/-1;grid-template-columns:auto minmax(0,1fr)}
.alarm-fields input[type=number]{width:5rem}
.alarm-day{display:grid;grid-template-columns:1fr 7rem;align-items:center;gap:8px}
@media(max-width:440px){.timing-row{grid-template-columns:7rem minmax(0,1fr);gap:4px 8px}.timing-row:not(.solar)>span{grid-column:1/-1}.timing-row.solar>select{grid-column:2}}
#knobs label:has(>select),#settingsView label:has(>select,>input:not([type=checkbox]):not([type=range])){
  display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);align-items:center;gap:8px;
}
#knobs label>select,#settingsView label>select,#settingsView label>input:not([type=checkbox]):not([type=range]){
  width:100%;min-width:0;margin:0;
}
#settingsView section>form,#wallForm{grid-template-columns:minmax(0,1fr)}
#settingsView .row>label{flex-basis:100%}
#settingsView .preference-block{margin:0}
</style>
<header class="panel-header"><h1>Gyver LED Panel WiFi</h1><div><p id="identity">Подключение…</p><p id="message" role="status"></p></div></header>
<main>
<div id="effectsView">
<section><h2>Эффекты</h2><div class="row"><select id="effects" aria-label="Эффект"></select><div class="row"><button id="activate" class="primary effect-icon" aria-label="Включить" title="Включить" disabled><svg aria-hidden="true" viewBox="0 0 24 24" fill="currentColor"><path d="M7 4v16l13-8z"/></svg></button><button id="previousEffect" class="effect-icon" aria-label="Предыдущий" title="Предыдущий" disabled><svg aria-hidden="true" viewBox="0 0 24 24" fill="currentColor"><path d="M5 5h2v14H5zm14 0L8 12l11 7z"/></svg></button><button id="nextEffect" class="effect-icon" aria-label="Следующий" title="Следующий" disabled><svg aria-hidden="true" viewBox="0 0 24 24" fill="currentColor"><path d="M17 5h2v14h-2zM5 5l11 7-11 7z"/></svg></button></div><button id="toggleEffectsPanel" disabled>Включить матрицу</button></div>

<div id="knobs"></div><div class="row" id="effectActions"><button id="saveEffect" class="primary">Сохранить эффект</button><button id="reset">По умолчанию</button></div>
<div id="textControls" hidden><label>Воспроизведение <select id="textSource"></select></label>
<label><input id="textDemo" type="checkbox"> Демо режим</label><p id="textLimit"></p><div id="textLines"></div></div></section>
<section id="effectSyncAction" hidden><h2>Настройки эффектов на всех панелях</h2>
<button id="syncEffects">Синхронизировать настройки эффектов</button>
<p id="effectSyncStatus" role="status"></p></section>

<section><h2>Список эффектов</h2>
<form id="demoList">
<div id="demoListEntries"></div>
<button id="saveDemoList" type="submit" class="primary" disabled>Сохранить список демо</button>
</form></section>

</div>
<div id="gamesView" hidden>
<section><h2>Игры</h2><div class="row"><select id="game" aria-label="Игра"><option>Лабиринт</option><option>Змейка</option><option>Тетрис</option><option>Арканоид</option><option>Теннис</option></select><button id="startGame">Выбрать игру</button><label><input id="gameDemoEnabled" type="checkbox" disabled> Демо режим</label></div>
<div class="arrows"><button type="button" class="up" data-key="0" aria-label="Вверх">↑</button><span></span><button data-key="3" aria-label="Влево">←</button><button data-key="4">ОК</button><button data-key="1" aria-label="Вправо">→</button><span></span><button data-key="2" aria-label="Вниз">↓</button></div></section>
</div>
<div id="alarmView" hidden>
<section><h2>Будильник</h2><div id="alarmPreferences"></div></section>
</div>
<div id="scheduleView" hidden>
<section><h2>Расписание</h2><div id="schedulePreferences"></div></section>
</div>
<div id="settingsView" hidden>
<p id="panelMemory" hidden></p>
<section><h2>Панель</h2><label class="percent-slider"><span>Глобальная яркость</span><output id="brightnessPercent" for="brightness">0%</output><input id="brightness" type="range" min="0" max="100" aria-label="Глобальная яркость панели"></label><div class="row"><button id="savePanel">Сохранить яркость</button><button id="togglePanel" disabled>Выключить матрицу</button><button id="restartPanel">Перезагрузить панель</button></div></section>
<section><h2>Размер и подключение</h2><div class="row"><label>Ширина сегмента <input id="width" type="number" min="4" max="64"></label><label>Высота сегмента <input id="height" type="number" min="4" max="64"></label></div>
<label>Старт <select id="angle"><option>Снизу слева</option><option>Сверху слева</option><option>Сверху справа</option><option>Снизу справа</option></select></label>
<label>Направление <select id="direction"><option>Вправо</option><option>Вверх</option><option>Влево</option><option>Вниз</option></select></label>
<label>Разводка <select id="layout"><option>Зигзаг</option><option>Параллельная</option></select></label>
<button id="saveGeometry">Сохранить размер и перезапустить</button><div id="maps" hidden><label>Карта индексов <select id="mapIndex"></select></label><button id="saveMap">Применить карту и перезапустить</button></div>
<h3>Тест подключения</h3><p>Один диод пробежит по физической цепочке DATA. Первый светится зелёным, последний красным.</p>
<div class="row"><button id="startWiringTest">Запустить тест</button><button id="stopWiringTest">Остановить</button></div></section>
<section><h2>Составная матрица и общее полотно</h2><h3>Сегменты матрицы</h3><div class="row"><label>Сегментов по ширине <input id="columns" type="number" min="1" max="15"></label><label>Сегментов по высоте <input id="rows" type="number" min="1" max="15"></label></div>
<label>Первый сегмент <select id="segmentAngle"><option>Снизу слева</option><option>Сверху слева</option><option>Сверху справа</option><option>Снизу справа</option></select></label>
<label>Направление сегментов <select id="segmentDirection"><option>Вправо</option><option>Вверх</option><option>Влево</option><option>Вниз</option></select></label>
<label>Разводка сегментов <select id="segmentLayout"><option>Зигзаг</option><option>Параллельная</option></select></label>
<h3>Общее полотно</h3><form id="wallForm">
<label>Роль <select name="role"><option value="0">Отдельная панель</option><option value="1">Ведущая, слева</option><option value="2">Ведомая, справа</option><option value="3">Ведущая, справа</option><option value="4">Ведомая, слева</option></select></label>
<label>IP второй панели <input name="peer" inputmode="decimal" placeholder="Например, 192.168.1.25"></label>
<label id="wallWidth">Ширина второй панели <input name="peerWidth" type="number" min="4" max="32" value="12"></label>
<button>Сохранить полотно и перезапустить</button></form>
<p id="wallStatus" role="status"></p></section>
<section><h2>Синхронизация настроек эффектов</h2><form id="effectSyncForm">
<label>IP ведущей панели <input name="source" placeholder="Заполняется на ведомой"></label>
<div id="effectSyncPeers"></div>
<label><input name="automatic" type="checkbox"> Автоматически отправлять изменения</label>
<button>Сохранить синхронизацию и перезапустить</button></form></section>
<section><h2>Подключение выводов</h2>
<form id="pinForm">
<label>Выход на матрицу <select id="dataTopology"><option value="1">Один DATA, модули цепочкой</option><option value="separate">Свой DATA на каждый модуль</option></select></label>
<div id="dataPins"></div><small id="dataPinHint"></small>
<label>Питание матрицы MOSFET <select id="powerPin" name="powerPin"></select></label>
<label>Активный уровень MOSFET <select name="powerActiveLow"><option value="0">Высокий (HIGH)</option><option value="1">Низкий (LOW)</option></select></label>
<div id="buttonPins"></div>
<label>Активный уровень кнопки Вкл/Выкл <select name="powerButtonActiveHigh"><option value="0">Низкий, кнопка на GND</option><option value="1">Высокий, активный модуль</option></select></label>
<small id="pinHint"></small>
<button class="primary">Сохранить выводы и перезапустить</button>
</form>
</section>
<section><h2>Wi‑Fi</h2><form id="networkForm">
<label>Имя сети роутера <input name="ssid" required maxlength="32" autocomplete="off"></label>
<label>Пароль роутера <input name="password" type="password" minlength="8" maxlength="63" autocomplete="new-password" placeholder="Оставить текущий"></label>
<label><input name="openNetwork" type="checkbox"> Открытая сеть без пароля</label>
<label>Имя панели в роутере <input name="hostname" required maxlength="31" pattern="[A-Za-z0-9][A-Za-z0-9\-]*" autocomplete="off"></label>
<label>Статический IP <input name="ip" inputmode="decimal" placeholder="Автоматически (DHCP)"></label>
<button class="primary">Сохранить Wi‑Fi и перезапустить</button></form></section>
<section><h2>Точка доступа</h2><form id="apForm">
<label>Имя точки доступа панели <input name="apName" required maxlength="10"></label>
<label>Пароль точки доступа <input name="apPassword" type="password" minlength="8" maxlength="16" autocomplete="new-password" placeholder="Оставить текущий"></label>
<label><input name="keepAp" type="checkbox"> Оставлять точку доступа включённой после подключения к роутеру</label>
<button class="primary">Сохранить точку доступа и перезапустить</button></form></section>
<section><h2>Дата и время</h2>
<form id="timeSettings">
<label><input name="ntp" type="checkbox"> Получать дату и время автоматически (NTP)</label>
<label>Сервер NTP <input name="server" maxlength="30" autocomplete="off"></label>
<label>Интервал синхронизации, мин <input name="period" type="number" min="1" max="255" required></label>
<label>Смещение от UTC, ч <input name="timezone" type="number" min="-12" max="14" required></label>
<div class="row"><button class="primary">Сохранить настройки времени</button><button type="button" id="ntpRefresh">Синхронизировать сейчас</button></div>
</form><p id="ntpStatus" role="status"></p>
<form id="manualTime"><label>Дата и время вручную <input type="datetime-local" required></label><button>Установить время</button></form></section>
<section id="weatherSection" hidden><h2>Погода</h2>
<form id="weatherForm">
<label>Сервис погоды <select name="provider"><option value="0">Выключен</option><option value="1">Яндекс</option><option value="2">OpenWeatherMap</option></select></label>
<label id="yandexSettings">Код региона Яндекса <input name="yandexRegion" type="number" min="0" max="2147483647" required></label>
<div id="openWeatherSettings">
<label>ID города OpenWeatherMap <input name="openWeatherCity" type="number" min="0" max="2147483647" required></label>
<label>Ключ OpenWeatherMap <input name="key" type="password" maxlength="32" autocomplete="new-password"></label>
<label><input name="resetKey" type="checkbox"> Удалить личный ключ и использовать ключ прошивки</label>
</div>
<label>Интервал обновления, мин <input name="period" type="number" min="1" max="255" required></label>
<label><input name="showInClock" type="checkbox"> Показывать температуру в часах</label>
<label><input name="dayColor" type="checkbox"> Цвет температуры днём</label>
<label><input name="nightColor" type="checkbox"> Цвет температуры ночью</label>
<div class="row"><button class="primary">Сохранить погоду</button><button type="button" id="weatherRefresh">Обновить погоду</button></div>
</form><p id="weatherStatus" role="status"></p></section>
<div id="preferences"></div>
<section><h2>Резервная копия настроек</h2>
<button id="downloadBackup">Сохранить на ПК</button>
<form id="backupUpload"><label>Копия EEPROM с ПК <input type="file" accept=".bin" required></label><button>Восстановить из файла</button></form>
<p>Копия EEPROM включает настройки матрицы и эффектов, сохранённые в EEPROM. Отдельные файлы LittleFS в неё не входят.</p></section>
</div>
</main>
<nav class="bottom-nav" aria-label="Разделы панели">
<a href="#effects" data-view="effects" aria-current="page"><span class="icon" aria-hidden="true">✦</span>Эффекты</a>
<a href="#games" data-view="games"><span class="icon" aria-hidden="true">▦</span>Игры</a>
<a href="#alarm" data-view="alarm"><span class="icon" aria-hidden="true">◴</span>Будильник</a>
<a href="#schedule" data-view="schedule"><span class="icon" aria-hidden="true">◷</span>Расписание</a>
<a href="#settings" data-view="settings"><span class="icon" aria-hidden="true">⚙</span>Настройки</a>
</nav>
<script>
const $=id=>document.getElementById(id);
let activeView='effects';
function openView(){
  const requested=location.hash.slice(1);
  activeView=['effects','games','alarm','schedule','settings'].includes(requested)?requested:'effects';
  document.querySelectorAll('[data-view]').forEach(link=>{
    const current=link.dataset.view===activeView;
    $(link.dataset.view+'View').hidden=!current;
    if(current)link.setAttribute('aria-current','page');
    else link.removeAttribute('aria-current');
  });
  window.scrollTo(0,0);
}
window.addEventListener('hashchange',openView);
openView();
let settings=null, selection=0, gameActive=false, panelBrightness=0;
let initializing=true, pendingRequests=0;
async function request(path, data) {
  const post=data!==undefined;
  const endpoint=path.split('?')[0];
  pendingRequests++;
  try {
    for(let attempt=0;;attempt++){
      const options=post?{method:'POST',headers:{'X-Panel-Control':'1'},body:new URLSearchParams(data)}:{cache:'no-store'};
      const abort=new AbortController();
      const timeout=setTimeout(()=>abort.abort(),6000);
      let response, body;
      try{
        response=await fetch('/api/v1/'+path,{...options,signal:abort.signal});
        body=await response.text();
      }catch(error){
        if(!post&&attempt===0){
          await new Promise(resolve=>setTimeout(resolve,300));
          continue;
        }
        throw Error('Панель не ответила ('+endpoint+').');
      }finally{clearTimeout(timeout);}
      if(!response.ok)throw Error(endpoint+' · HTTP '+response.status+(body?' · '+body:''));
      if(path==='effects'){
        const count=Number(response.headers.get('X-Effect-Count'));
        const names=body.split(',');
        if(!names[0]||(count&&names.length!==count)){
          if(attempt===0)continue;
          throw Error('Панель вернула неполный список эффектов.');
        }
        return names;
      }
      try{return JSON.parse(body)}catch(error){throw Error('Неполный или неверный ответ панели ('+endpoint+').');}
    }
  }finally{pendingRequests--;}
}
function run(action){return async()=>{try{$('message').textContent='';await action()}catch(error){$('message').textContent=error.message}}}
let panelOn=false, panelPowerReady=false, panelPowerBusy=false;
const panelPowerButtons=[$('togglePanel'),$('toggleEffectsPanel')];
function showPanelPower(){
  for(const button of panelPowerButtons){
    button.textContent=panelOn?'Выключить матрицу':'Включить матрицу';
    button.disabled=!panelPowerReady||panelPowerBusy;
  }
}
function status(s){$('identity').textContent=s.version+' · '+s.width+'×'+s.height;panelBrightness=s.brightness;showPercent($('brightness'),$('brightnessPercent'),panelBrightness,0,255);panelOn=Boolean(s.on);panelPowerReady=true;showPanelPower();
$('width').value=s.segmentWidth;$('height').value=s.segmentHeight;
for(const field of ['columns','rows'])$(field).value=s[field];
for(const field of ['angle','direction','layout','segmentAngle','segmentDirection','segmentLayout'])$(field).selectedIndex=s[field];}
function showPercent(input,output,value,min,max){
  input.value=Math.round((value-min)*100/(max-min));
  output.value=input.value+'%';
}
function bindPercent(input,output,min,max,onChange){
  input.oninput=()=>{
    onChange(min+Math.round(+input.value*(max-min)/100));
    output.value=input.value+'%';
  };
}
bindPercent($('brightness'),$('brightnessPercent'),0,255,value=>panelBrightness=value);
function numeric(name,title,min,max,reverse=false){
  const label=document.createElement('label'), caption=document.createElement('span');
  const output=document.createElement('output'), input=document.createElement('input');
  label.className='percent-slider';caption.textContent=title;
  input.type='range';input.min=0;input.max=100;input.setAttribute('aria-label',title);
  const convert=value=>reverse?max+min-value:value;
  showPercent(input,output,convert(settings[name]),min,max);
  bindPercent(input,output,min,max,value=>settings[name]=convert(value));
  label.append(caption,output,input);$('knobs').append(label);
  return label;
}
function param(name, value, title, reverse=false) {
  if(!value||value==='X')return;
  const [type,,options]=value.split('>');
  if(type==='L'&&options){const label=document.createElement('label'), select=document.createElement('select');label.textContent=title+' ';select.setAttribute('aria-label',title);
    options.split(',').forEach((v,i)=>select.append(new Option(v,i)));select.value=settings[name];select.onchange=()=>settings[name]=+select.value;label.append(select);$('knobs').append(label);}
  else if(type==='C'){const label=document.createElement('label'), check=document.createElement('input');check.type='checkbox';check.checked=Boolean(settings[name]);check.onchange=()=>settings[name]=+check.checked;label.append(check,' '+options);$('knobs').append(label);}
  else numeric(name,/^\d+$/.test(value)?title:value,0,255,reverse);
}
function effectFlag(name,title){
  const label=document.createElement('label'),check=document.createElement('input');
  check.type='checkbox';check.checked=settings[name];check.onchange=()=>settings[name]=check.checked;
  label.append(check,' '+title);$('knobs').append(label);
  return check;
}
function wallEffectOption(enabled){
  const label=document.createElement('label'), select=document.createElement('select');
  select.append(new Option('Одна панель',0),new Option('Общее полотно',1));
  select.value=+enabled;select.onchange=()=>settings.wall=+select.value===1;
  label.append('Воспроизведение ',select);$('knobs').append(label);
}
function cubeSizeControl(){
  const label=document.createElement('label'), title=document.createElement('span');
  const input=document.createElement('input'), output=document.createElement('output');
  const max=settings.cubeMaxSize;
  label.className='percent-slider';title.textContent='Размер кубика';
  input.type='range';input.min=2;input.max=max;input.value=settings.cubeSize;
  input.disabled=max===2;
  input.setAttribute('aria-label',title.textContent);
  const showSize=()=>{
    const size=+input.value, percent=max===2?0:Math.round((size-2)*100/(max-2));
    output.value=size+'×'+size+' · '+percent+'%';
    input.setAttribute('aria-valuetext',size+' на '+size+' пикселей');
  };
  showSize();
  input.oninput=()=>{
    settings.density=Math.round((+input.value-2)*255/(max-2));
    showSize();
  };
  label.append(title,output,input);$('knobs').append(label);
}
function effectColor(field,title,color){
  const label=document.createElement('label'),input=document.createElement('input');
  input.type='color';input.value='#'+color.toString(16).padStart(6,'0');
  input.oninput=()=>{(settings.colorChange ||= {})[field]=parseInt(input.value.slice(1),16);};
  label.append(title+' ',input);$('knobs').append(label);
  return label;
}
function effectChoice(title,choices,selected,change){
  const label=document.createElement('label'),select=document.createElement('select');
  select.setAttribute('aria-label',title);
  choices.forEach(([value,text])=>select.append(new Option(text,value)));
  select.value=selected;
  select.onchange=()=>change(+select.value);
  label.append(title+' ',select);$('knobs').append(label);
  return select;
}
function paletteChoice(title,selected,names){
  return effectChoice(title,names.map((name,i)=>[i,name]),selected,
    value=>settings.style=Math.round(value*255/(names.length-1)));
}
function effectCount(title,min,max,selected,encode,suffix=''){
  const choices=Array.from({length:max-min+1},(_,i)=>[i+min,suffix?(i+min)+suffix+(i+min):i+min]);
  effectChoice(title,choices,selected,value=>settings.density=encode(value));
}
function cubeColorControls(s){
  const select=effectChoice('Режим цвета',[[0,'Автосмена цвета'],[1,'Один цвет']],+s.cubeColorMode,value=>{
    (settings.colorChange ||= {}).cubeColorMode=value;
    color.hidden=value!==1;
  });
  const color=effectColor('cubeColor','Цвет кубика',s.cubeColor);
  color.hidden=select.value!=='1';
}
function lampColorControls(s){
  const auto=effectFlag('lampAutoColor','Автоматическая смена цвета');
  const fixed=effectColor('lampColor','Цвет лампы',s.lampColor);
  const speed=numeric('lampColorSpeed','Скорость смены цвета',0,100);
  function update(){
    settings.lampAutoColor=auto.checked;
    fixed.hidden=auto.checked;
    speed.hidden=!auto.checked;
  }
  auto.onchange=update;
  update();
}
function clockColorControls(s){
  const label=document.createElement('label'),select=document.createElement('select');
  const modes=['Выбранный цвет','Случайный при включении','Отдельный для каждого символа',
    'Плавный перелив','Радуга по цифрам','Горизонтальная радуга','Вертикальная радуга','Диагональная радуга'];
  modes.forEach((name,index)=>select.append(new Option(name,index)));
  select.value=s.clockEffectMode??0;
  label.append('Режим цвета ',select);$('knobs').append(label);
  const base=effectColor('clockColor','Цвет часов',s.clockColor);
  const names=['Десятки часов','Единицы часов','Двоеточие','Десятки минут','Единицы минут'];
  const symbols=names.map((name,index)=>effectColor('clockSymbol'+index,name,s.clockSymbols?.[index]??s.clockColor));
  function update(){
    base.hidden=select.value!=='0';
    symbols.forEach(control=>control.hidden=select.value!=='2');
  }
  select.onchange=()=>{
    (settings.colorChange ||= {}).clockEffectMode=+select.value;
    update();
  };
  update();
}
function show(s){
  settings=s;$('knobs').replaceChildren();
  const clock='clockColor' in s;
  if(s.speedEnabled!==false&&!clock)numeric('speed','Скорость',0,255);
  numeric('contrast','Яркость',10,255).title='Доля глобальной яркости панели';
  if(clock)clockColorControls(s);
  else if('lampColor' in s)lampColorControls(s);
  else if('cubeSize' in s){cubeSizeControl();cubeColorControls(s);}
  else if('fireColor' in s)effectColor('fireColor','Цвет',s.fireColor);
  else if('aircraftSize' in s){
    const halfHeight=Math.floor((s.aircraftPanelHeight-1)/2);
    effectChoice('Размер самолёта',Array.from({length:5},(_,i)=>[i+11,(i+11)+' × '+(1+2*Math.min(halfHeight,3+(i>=2)))]),
      s.aircraftSize,value=>settings.density=Math.round((value-11)*255/4));
    effectChoice('Направление полёта',[
      [0,'Справа налево'],[1,'Слева направо'],[2,'Снизу вверх'],[3,'Сверху вниз'],
      [8,'Авто']
    ],s.aircraftDirection,value=>(settings.colorChange ||= {}).aircraftDirection=value);
    paletteChoice('Цвет самолёта',s.aircraftPalette,['Синий','Красный','Зелёный','Золотой','Фиолетовый','Белый']);
  }
  else if('trainCars' in s){
    effectCount('Количество вагонов',1,5,s.trainCars,n=>Math.round((n-1)*255/4));
    effectColor('trainColor','Цвет состава',s.trainColor);
  }
  else if('radarMarks' in s){
    effectCount('Количество отметок',1,5,s.radarMarks,n=>Math.round((n-1)*255/4));
    numeric('radarBrightness','Яркость отметок',0,255);
    const mode=effectChoice('Цвет отметок',[[0,'Один цвет'],[1,'Случайный цвет'],[2,'Разноцветные']],s.radarColorMode,value=>{
      (settings.colorChange ||= {}).radarColorMode=value;
      color.hidden=value!==0;
    });
    const color=effectColor('radarColor','Выбрать цвет отметок',s.radarColor);
    color.hidden=mode.value!=='0';
    const grid=effectChoice('Сетка',[[1,'Включена'],[0,'Выключена']],+s.radarGrid,value=>{
      (settings.colorChange ||= {}).radarGrid=value;
      updateGrid();
    });
    const gridColor=effectColor('radarGridColor','Цвет сетки',s.radarGridColor);
    const gridLight=numeric('radarGridBrightness','Яркость сетки',0,s.radarGridLimit);
    function updateGrid(){gridColor.hidden=gridLight.hidden=grid.value!=='1';}
    updateGrid();
    param('style',s.styleControl,'Длина послесвечения');
  }
  else if('fireworksLimit' in s){
    effectChoice('Максимум ракет за залп',[[3,'3'],[4,'4']],s.fireworksLimit,
      n=>(settings.colorChange ||= {}).fireworksLimit=n);
    const limits=['density','style'].map((key,i)=>{
      const label=document.createElement('label'), title=document.createElement('span');
      const output=document.createElement('output'), input=document.createElement('input');
      title.textContent=i?'Максимальная пауза':'Минимальная пауза';
      label.className='percent-slider';input.type='range';input.min=2;input.max=80;
      input.value=settings[key];input.setAttribute('aria-label',title.textContent);
      label.append(title,output,input);$('knobs').append(label);
      return {key,input,output};
    });
    function update(){
      for(const {key,input,output} of limits){
        settings[key]=+input.value;
        output.value=(settings[key]/10).toFixed(1).replace('.',',')+' с';
        input.setAttribute('aria-valuetext',output.value);
      }
    }
    limits[0].input.oninput=()=>{
      if(+limits[0].input.value>+limits[1].input.value)limits[1].input.value=limits[0].input.value;
      update();
    };
    limits[1].input.oninput=()=>{
      if(+limits[1].input.value<+limits[0].input.value)limits[0].input.value=limits[1].input.value;
      update();
    };
    limits[1].input.value=Math.max(+limits[0].input.value,+limits[1].input.value);
    update();
  }
  else if('ecgPulses' in s){
    const pulses=effectChoice('Количество импульсов',[[1,'1'],[2,'2'],[0,'Авто']],s.ecgPulses,
      value=>settings.density=value===0?255:value===2?128:0);
    if(s.ecgMaxPulses<2)pulses.options[1].disabled=true;
    effectChoice('Импульсы',[[0,'Фиксированные'],[1,'Случайные']],+s.ecgRandom,value=>{
      (settings.colorChange ||= {}).ecgRandom=value;
    });
    const grid=effectChoice('Сетка',[[1,'Включена'],[0,'Выключена']],+s.ecgGrid,value=>{
      (settings.colorChange ||= {}).ecgGrid=value;
      updateGrid();
    });
    const color=effectColor('ecgGridColor','Цвет сетки',s.ecgGridColor);
    settings.style=Math.min(settings.style,s.ecgGridLimit);
    const light=numeric('style','Яркость сетки',0,s.ecgGridLimit);
    function updateGrid(){color.hidden=light.hidden=grid.value!=='1';}
    updateGrid();
  }
  else {
    if('paintballs' in s)effectCount('Количество шариков',1,4,s.paintballs,n=>32+64*(n-1));
    else if('orbitPlanets' in s)effectCount('Количество планет',1,5,s.orbitPlanets,n=>Math.round((n-1)*255/4));
    else if('galaxyRings' in s)effectCount('Число колец',2,4,s.galaxyRings,n=>[0,128,255][n-2]);
    else if('pinwheelRays' in s){
      effectChoice('Число лучей',[[5,'5'],[6,'6'],[7,'7'],[8,'8'],[9,'9'],[0,'Авто']],s.pinwheelRays,n=>{
        (settings.colorChange ||= {}).pinwheelAuto=+(n===0);
        if(n)settings.density=(n-5)*50;
      });
    }
    else if('tetrisRainRows' in s)effectCount('Высота слоя',3,8,s.tetrisRainRows,n=>[0,128,255,252,253,254][n-3]);
    else if('spectrumBars' in s)effectCount('Количество полос снизу',2,5,s.spectrumBars,n=>32+64*(n-2));
    else if('starsColors' in s){
      const choices=Array.from({length:12},(_,i)=>[i+1,i+1]);
      effectChoice('Количество цветов',choices,s.starsColors,n=>{
        settings.density=255-Math.floor((n-.5)*256/12);
        color.hidden=n!==1;
      });
      const color=effectColor('starsColor','Цвет',s.starsColor);
      color.hidden=s.starsColors!==1;
    }
    else if('curtainColor' in s)effectColor('curtainColor','Цвет',s.curtainColor);
    else if('slideSeconds' in s){
      const choices=Array.from({length:30},(_,i)=>[i+1,(i+1)+' с']);
      effectChoice('Время показа слайда',choices,s.slideSeconds,
        value=>settings.density=255-Math.floor((value-.5)*256/30));
    }
    else if('rubikSize' in s){
      effectCount('Размер кубика',3,5,s.rubikSize,n=>Math.round((n-3)*255/2),'×');
      numeric('rubikArea','Занимаемая площадь',0,100);
    }
    else if('patternDirection' in s){
      const directions=['Переменное движение','Снизу вверх','Сверху вниз','Справа налево','Слева направо'];
      effectChoice('Направление движения',directions.map((label,i)=>[i,label]),s.patternDirection,
        value=>settings.density=Math.floor((value+.5)*256/5));
    }
    else param('density',s.densityControl,'Заполнение / параметр 1',s.reverseDensity);
    param('style',s.styleControl,s.styleTitle||'Вариант / параметр 2');
    if(s.styleControl?.endsWith('>Сегменты')){
      const hint=document.createElement('small');
      hint.textContent='Делит вытянутую матрицу на квадраты и повторяет эффект в каждом.';
      $('knobs').append(hint);
    }
  }
  if('ribbonOrientation' in s){
    effectChoice('Ориентация восьмёрки',[[0,'Горизонтальная'],[1,'Вертикальная'],[2,'Авто']],
      s.ribbonOrientation,n=>(settings.colorChange ||= {}).ribbonOrientation=n);
    effectChoice('Направление движения',[[0,'Прямое'],[1,'Обратное'],[2,'Авто']],
      s.ribbonMovement,n=>(settings.colorChange ||= {}).ribbonMovement=n);
  }
  if('pause' in s){
    const label=document.createElement('label'), title=document.createElement('span');
    const input=document.createElement('input'), output=document.createElement('output');
    label.className='percent-slider';title.textContent='Пауза между проходами';
    input.type='range';input.min=0;input.max=30;input.value=s.pause;
    input.setAttribute('aria-label',title.textContent);
    const refresh=()=>{output.value=input.value+' с';input.setAttribute('aria-valuetext',output.value);};
    input.oninput=()=>{settings.pause=+input.value;refresh();};
    refresh();label.append(title,output,input);$('knobs').append(label);
  }
  if('wall' in s)wallEffectOption(s.wall);
  const demo=effectFlag('autoplay','Демо режим');
  demo.id='effectDemo';
  demo.disabled=s.demoAllowed===false;
}
async function effect(){
  const selected=$('effects').value, current=++selection;
  const text=selected==='text';
  settings=null;
  $('knobs').replaceChildren();
  $('textControls').hidden=!text;
  $('effectActions').hidden=text;
  if(text){await loadText();return;}
  if(!selected)return;
  const s=await request('effect?id='+selected);
  if(current===selection)show(s);
}
const write=data=>request('control',data);
function uploadFile(path,file){
  return new Promise((resolve,reject)=>{
    const xhr=new XMLHttpRequest(), form=new FormData();
    form.append('file',file);
    xhr.open('POST','/api/v1/'+path);
    xhr.setRequestHeader('X-Panel-Control','1');
    xhr.timeout=120000;
    xhr.onload=()=>xhr.status>=200&&xhr.status<300?resolve(xhr.responseText):reject(Error(xhr.responseText||xhr.status));
    xhr.onerror=xhr.ontimeout=()=>reject(Error('Связь с панелью прервалась'));
    xhr.send(form);
  });
}
const effectSyncForm=$('effectSyncForm');
function effectSyncState(state){
  const peers=state.peers.filter(peer=>peer.ip);
  $('effectSyncAction').hidden=Boolean(state.source)||!peers.length;
  $('effectSyncStatus').textContent=peers.map(peer=>peer.ip+' · '+(peer.confirmed?'сохранено':state.pending?'ожидание подтверждения':'готово к отправке')).join(' · ');
}
async function loadEffectSync(){
  const state=await request('effect-sync'), fields=effectSyncForm.elements;
  fields.source.value=state.source;
  fields.automatic.checked=state.automatic;
  $('effectSyncPeers').replaceChildren();
  state.peers.forEach((peer,index)=>{
    const label=document.createElement('label'), input=document.createElement('input');
    input.name='peer'+index;input.value=peer.ip;input.placeholder='IP ведомой панели';
    label.append('Ведомая панель '+(index+1)+' ',input);$('effectSyncPeers').append(label);
  });
  const update=()=>{
    $('effectSyncPeers').hidden=Boolean(fields.source.value);
    $('effectSyncPeers').querySelectorAll('input').forEach(input=>input.disabled=Boolean(fields.source.value));
    fields.automatic.disabled=Boolean(fields.source.value);
  };
  fields.source.oninput=update;update();
  effectSyncState(state);
}
effectSyncForm.onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    const fields=effectSyncForm.elements;
    await write({...Object.fromEntries(new FormData(effectSyncForm)),action:'effectSyncConfig',automatic:+(!fields.source.value&&fields.automatic.checked)});
    $('message').textContent='Настройки сохранены. Панель перезапускается.';
  })();
};
$('syncEffects').onclick=run(async()=>effectSyncState(await write({action:'effectSyncNow'})));
setInterval(()=>{
  if(!initializing&&!pendingRequests&&activeView==='effects'&&!document.hidden)request('effect-sync').then(effectSyncState).catch(()=>{});
},2000);
const wallForm=$('wallForm'), wallFields=wallForm.elements;
wallFields.role.onchange=()=>{
  const leader=['1','3'].includes(wallFields.role.value);
  $('wallWidth').hidden=!leader;
  wallFields.peerWidth.disabled=!leader;
  wallFields.peer.required=wallFields.role.value!=='0';
};
function showWallStatus(state){
  const modes=['Одна панель','Общее полотно','Выключено'];
  $('wallStatus').textContent=state.role===0?'':(state.confirmed?'Вторая панель на связи · '+modes[state.mode]:'Ожидание подтверждения от второй панели');
}
async function loadWall(){
  const state=await request('wall');
  wallFields.role.value=state.role;
  wallFields.peer.value=state.peer==='0.0.0.0'?'':state.peer;
  wallFields.peerWidth.value=state.peerWidth||12;
  wallFields.role.onchange();
  showWallStatus(state);
}
wallForm.onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    await write({...Object.fromEntries(new FormData(wallForm)),action:'wall'});
    $('message').textContent='Полотно сохранено. Панель перезапускается.';
  })();
};
setInterval(()=>{
  if(!initializing&&!pendingRequests&&activeView==='settings'&&!document.hidden)request('wall').then(showWallStatus).catch(()=>{});
},2000);
$('startWiringTest').onclick=run(async()=>{
  await write({action:'wiringTest'});
  $('message').textContent='Тест запущен. Эффект вернётся после последнего диода.';
});
$('stopWiringTest').onclick=run(async()=>{
  await write({action:'stopWiringTest'});
  $('message').textContent='Тест остановлен.';
});
$('manualTime').onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    const [year,month,day,hour,minute]=event.target.querySelector('input').value.split(/[-T:]/);
    await write({action:'time',year,month,day,hour,minute});
    $('message').textContent='Время установлено';
  })();
};
const restartMessage = 'Панель перезапускается. После смены Wi‑Fi подключись к роутеру и найди IP панели. Если подключение не удалось, снова открой точку доступа панели.';
async function loadNetwork(){
  const network=await request('network');
  const wifi=$('networkForm').elements, ap=$('apForm').elements;
  for(const name of ['ssid','ip','hostname'])wifi[name].value=network[name];
  wifi.openNetwork.checked=!network.hasPassword;
  ap.apName.value=network.apName;
  ap.keepAp.checked=network.keepAp;
}
$('networkForm').onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    const fields=event.target.elements;
    if(fields.password.value) fields.openNetwork.checked=false;
    const data=Object.fromEntries(new FormData(event.target));
    await write({...data,action:'wifi',openNetwork:+fields.openNetwork.checked});
    fields.password.value='';
    $('message').textContent=restartMessage;
  })();
};
$('apForm').onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    const fields=event.target.elements;
    await write({action:'accessPoint',apName:fields.apName.value,apPassword:fields.apPassword.value,keepAp:+fields.keepAp.checked});
    fields.apPassword.value='';
    $('message').textContent='Точка доступа сохранена. Панель перезапускается.';
  })();
};
function showTimeSettings(state){
  const fields=$('timeSettings').elements;
  fields.ntp.checked=Boolean(state.ntp);
  fields.server.value=state.ntpServer;
  fields.server.placeholder=state.ntpDefault;
  fields.period.value=state.ntpPeriod;
  fields.timezone.value=state.timezone;
  $('ntpRefresh').disabled=!fields.ntp.checked;
}
$('timeSettings').onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    const f=event.target.elements;
    const response=await write({action:'timeSettings',ntp:+f.ntp.checked,server:f.server.value,period:f.period.value,timezone:f.timezone.value});
    showTimeSettings(response);
    $('message').textContent='Настройки времени сохранены';
  })();
};
async function refreshWithResult(button, output, action, path, pending, result, updateButton){
  if(button.disabled)return;
  button.disabled=true;
  output.textContent=pending;
  try{
    await write({action});
    const deadline=Date.now()+30000;
    let lastError;
    while(Date.now()<deadline){
      await new Promise(resolve=>setTimeout(resolve,1000));
      let state;
      try{state=await request(path);lastError=null}
      catch(error){lastError=error;continue}
      const text=result(state);
      if(text){
        output.textContent=text;
        return;
      }
    }
    output.textContent=lastError?'Ошибка связи с панелью. Результат неизвестен.':'Панель не сообщила результат вовремя.';
  }catch(error){
    output.textContent=error.message;
  }finally{
    updateButton();
  }
}
$('ntpRefresh').onclick=()=>refreshWithResult(
  $('ntpRefresh'),$('ntpStatus'),'ntpRefresh','time-sync','Ожидаем ответ NTP-сервера…',
  state=>({
    success:'Время синхронизировано. Установлено '+state.time,
    dns:'Не удалось определить адрес NTP-сервера.',
    timeout:'NTP-сервер не ответил или прислал некорректный ответ.',
    rejected:'Панель отклонила полученное время.',
    cancelled:'Синхронизация отменена. Проверьте подключение и настройки.',
    idle:'Панель не сохранила результат синхронизации.'
  })[state.status],
  ()=>$('ntpRefresh').disabled=!$('timeSettings').elements.ntp.checked
);
function weatherError(state){
  if(!state.provider)return 'Погода выключена';
  if(!state.online)return 'Подключите панель к роутеру';
  if(!state.timeReady)return 'Установите дату и время для HTTPS';
  if(state.provider===2&&state.status===401)return 'OpenWeatherMap отклонил API-ключ';
  if(state.status===-100)return 'Ответ сервера не содержит данных о погоде';
  return state.status>0?'Сервер погоды ответил HTTP '+state.status:'Не удалось подключиться к серверу погоды по HTTPS';
}
function weatherValue(state){
  return state.temperature+' °C'+(state.description?' · '+state.description:'');
}
function showWeatherStatus(state){
  let text=state.status===0&&state.provider&&state.online&&state.timeReady?'Ожидается обновление':weatherError(state);
  if('temperature' in state){
    text=state.status===200?weatherValue(state):weatherValue(state)+' · '+text;
  }
  $('weatherStatus').textContent=text;
  $('weatherRefresh').disabled=!state.provider||!state.online||!state.timeReady;
}
function updateWeatherFields(){
  const fields=$('weatherForm').elements, provider=fields.provider.value;
  $('yandexSettings').hidden=provider!=='1';
  $('openWeatherSettings').hidden=provider!=='2';
  fields.yandexRegion.disabled=provider!=='1';
  fields.openWeatherCity.disabled=provider!=='2';
}
function showWeatherSettings(state){
  const f=$('weatherForm').elements;
  for(const name of ['provider','period','yandexRegion','openWeatherCity'])f[name].value=state[name];
  for(const name of ['showInClock','dayColor','nightColor'])f[name].checked=state[name];
  f.key.placeholder=state.hasCustomKey?'Личный ключ сохранён':'Ключ из прошивки';
  f.key.value='';
  f.resetKey.checked=false;
  updateWeatherFields();
  showWeatherStatus(state);
}
async function loadWeather(){
  showWeatherSettings(await request('weather'));
  $('weatherSection').hidden=false;
}
let weatherPoll=0;
function pollWeatherStatus(){
  const poll=++weatherPoll;
  for(const delay of [1000,3500,8000]){
    setTimeout(async()=>{
      if(poll!==weatherPoll)return;
      try{
        const state=await request('weather');
        if(poll===weatherPoll)showWeatherStatus(state);
      }catch{}
    },delay);
  }
}
$('weatherForm').elements.provider.onchange=updateWeatherFields;
$('weatherForm').onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    const f=event.target.elements, open=f.provider.value==='2';
    const state=await write({action:'weatherSettings',provider:f.provider.value,period:f.period.value,
      yandexRegion:f.yandexRegion.value,openWeatherCity:f.openWeatherCity.value,
      showInClock:+f.showInClock.checked,dayColor:+f.dayColor.checked,nightColor:+f.nightColor.checked,
      key:open?f.key.value:'',resetKey:+(open&&f.resetKey.checked)});
    showWeatherSettings(state);
    $('message').textContent='Настройки погоды сохранены';
    if(state.provider&&state.online&&state.timeReady)pollWeatherStatus();
  })();
};
$('weatherRefresh').onclick=()=>{
  ++weatherPoll;
  let available=true;
  return refreshWithResult(
    $('weatherRefresh'),$('weatherStatus'),'weatherRefresh','weather','Ожидаем данные от сервиса погоды…',
    state=>{
      available=Boolean(state.provider&&state.online&&state.timeReady);
      if(!available)return 'Не удалось обновить погоду. '+weatherError(state)+'.';
      if(state.status===0)return;
      if(state.status===200&&'temperature' in state)return 'Погода обновлена. '+weatherValue(state);
      return 'Не удалось обновить погоду. '+weatherError(state)+'.'
        +('temperature' in state?' Последние данные '+weatherValue(state):'');
    },
    ()=>$('weatherRefresh').disabled=!available
  );
};
async function loadPins(nodeMcu){
  const state=await request('pins');
  const form=$('pinForm'), topology=$('dataTopology'), hint=$('dataPinHint');
  const aliases={0:'D3',2:'D4',4:'D2',5:'D1',12:'D6',13:'D7',14:'D5',16:'D0'};
  const gpioName=gpio=>nodeMcu&&aliases[gpio]?aliases[gpio]+' (GPIO'+gpio+')':'GPIO'+gpio;
  function choices(select,pins,value,empty){
    select.replaceChildren(new Option(empty?'Не подключено':'Выберите GPIO',0));
    pins.forEach(pin=>select.append(new Option(gpioName(pin),pin+1)));
    select.value=value>=0?value+1:0;
    select.required=!empty;
  }
  function field(name,title,pins,value,empty){
    const label=document.createElement('label'),select=document.createElement('select');
    select.name=name;
    choices(select,pins,value,empty);
    label.append(title+' ',select);
    return label;
  }
  const splitPossible=state.modules>1&&state.modules<=state.dataChoices.length;
  topology.options[1].disabled=!splitPossible;
  topology.value=state.data.length>1?'separate':'1';
  topology.disabled=!splitPossible;
  const data=state.data.slice();
  function renderData(){
    const count=topology.value==='separate'?state.modules:1;
    const labels=Array.from({length:count},(_,i)=>{
      const position=state.positions?.[i]-1;
      const title=count===1?'DATA':'DATA модуля '+(i+1)+
        (position>=0?' (ряд '+(1+Math.floor(position/state.columns))+', столбец '+(1+position%state.columns)+')':'');
      return field('data'+i,title,state.dataChoices,data[i],false);
    });
    $('dataPins').replaceChildren(...labels);
    for(const [i,label] of labels.entries())label.querySelector('select').onchange=e=>data[i]=+e.target.value-1;
    hint.textContent=count>1?'Номера модулей идут по порядку подключения. Ряды считаются сверху, столбцы — слева.':
      state.modules>1&&!splitPossible?'Для отдельного DATA каждого модуля не хватает доступных GPIO.':'';
  }
  topology.onchange=renderData;
  renderData();
  choices($('powerPin'),state.powerChoices,state.power,true);
  form.elements.powerActiveLow.value=+state.powerActiveLow;
  form.elements.powerButtonActiveHigh.value=+state.powerButtonActiveHigh;
  const buttonNames=['Вкл/Выкл','Вверх','Вправо','Вниз','Влево'];
  $('buttonPins').replaceChildren(...[0,1,3,4,2].map(i=>field('button'+i,'Кнопка '+buttonNames[i],state.buttonChoices,state.buttons[i],true)));
  $('pinHint').textContent='В играх кнопки управляют движением. В эффектах ↑/↓ меняют яркость, ←/→ переключают эффекты.'+
    (nodeMcu?' Для кнопки на D0 нужен внешний резистор 10 кОм к 3,3 В. Не держите кнопку D3 нажатой при включении питания.':'');
  form.onsubmit=event=>{
    event.preventDefault();
    run(async()=>{
      const values=Object.fromEntries(new FormData(form));
      const dataCount=topology.value==='separate'?state.modules:1;
      const outputs=Object.entries(values).filter(([name,pin])=>/^(data\d+|button\d+|powerPin)$/.test(name)&&+pin>0);
      if(Array.from({length:dataCount},(_,i)=>+values['data'+i]).some(pin=>!pin)){
        throw Error('Выберите DATA для каждого модуля.');
      }
      if(new Set(outputs.map(([,pin])=>pin)).size<outputs.length)throw Error('Каждому устройству нужен отдельный GPIO.');
      await write({...values,action:'pins',dataCount});
      $('message').textContent='Выводы сохранены. Панель перезапускается.';
    })();
  };
}
const preferenceGroups={
  'Питание и автосмена':{current:'Лимит тока, мА (0 — без ограничения)',manual:'Ручной выбор эффекта',random:'Случайный порядок',autoplay:'Длительность эффекта, с',idle:'Возврат к автосмене, мин',color:'Цвет лампы'},
  'Часы':{clockOverlay:'Часы поверх эффектов',clockSize:'Размер (0 — авто, 1 — малый, 2 — большой)',clockOrientation:'Вертикальные часы',clockColorMode:'Режим цвета (0–3)',clockColor:'Цвет часов',clockSpeed:'Скорость прокрутки',nightBrightness:'Яркость ночных часов',nightColor:'Цвет ночных часов (0–6)',showDate:'Показывать дату',dateDuration:'Показывать дату, с',dateInterval:'Интервал показа даты, с',displayOff:'Гасить TM1637 вместе с панелью'},
  'Бегущая строка':{textOverlay:'Строка поверх эффектов',textPeriod:'Интервал показа, с',textColorMode:'Режим цвета (0–2)',textColor:'Цвет строки',textSpeed:'Скорость прокрутки'},
  'Синхронизация E1.31':{syncMode:'Режим работы',syncData:'Данные',syncGroup:'Группа'},
  'MQTT':{mqttEnabled:'MQTT включён',mqttServer:'Сервер',mqttPort:'Порт',mqttUser:'Пользователь',mqttPassword:'Пароль',mqttPrefix:'Префикс темы'}
};
function renderPreferences(state,names){
  const flags=new Set(['clockOrientation']);
  const choices={
    syncMode:['Отдельно','Ведущая','Ведомая'],
    syncData:['Физический порядок','Координаты','Команды']
  };
  const container=$('preferences');
  container.replaceChildren();
  for(const [title,fields] of Object.entries(preferenceGroups)){
    const section=document.createElement('section'), heading=document.createElement('h2');
    section.className='preference-block';
    heading.textContent=title;section.append(heading);
    const form=document.createElement('form'), inputs=[];
    const legacy=title==='MQTT';
    for(const [field,label] of Object.entries(fields)){
      if(!(field in state)&&!(field==='mqttPassword'&&'mqttServer' in state))continue;
      const initial=state[field], caption=document.createElement('label');
      const options=choices[field], input=document.createElement(options?'select':'input');
      input.name=field;
      if(options){
        input.append(...options.map((label,value)=>new Option(label,value)));
        input.value=initial;
        input.required=true;
      }
      else if(typeof initial==='boolean'||flags.has(field)){input.type='checkbox';input.checked=Boolean(initial);}
      else if(['color','textColor','clockColor'].includes(field)){input.type='color';input.value='#'+initial.toString(16).padStart(6,'0');}
      else {input.type=field==='mqttPassword'?'password':typeof initial==='number'?'number':'text';input.value=initial??'';}
      caption.append(label,input);
      inputs.push(input);form.append(caption);
    }
    if(!inputs.length)continue;
    const save=document.createElement('button');save.textContent='Сохранить';save.className='primary';
    form.append(save);section.append(form);container.append(section);
    const valueOf=input=>input.type==='checkbox'?+input.checked:
      input.type==='color'?parseInt(input.value.slice(1),16):input.value;
    form.onsubmit=event=>{event.preventDefault();run(async()=>{
      save.disabled=true;
      try{
        const data=Object.fromEntries(inputs.map(input=>[input.name,valueOf(input)]));
        const response=await write({action:'preferenceBlock',...data});
        $('message').textContent=response.restarting?'Настройки сохранены. Панель перезапускается.':'Сохранено в панели';
      }finally{save.disabled=false;}
    })();};
    if(legacy){
      form.onsubmit=null;save.remove();
      for(const input of inputs){
        const button=document.createElement('button');button.type='button';button.textContent='Сохранить';
        button.onclick=run(async()=>{
          await write({action:'preference',field:input.name,value:valueOf(input)});
          if(input.type==='password')input.value='';
          $('message').textContent='Настройки сохранены. Панель перезапускается.';
        });
        input.parentElement.after(button);
      }
    }
  }
  renderSchedule(state,names);
  renderAlarm(state,names);
}
function timeInput(name,minutes,title){
  const input=document.createElement('input');
  input.type='time';input.name=name;input.required=true;
  input.value=[Math.floor(minutes/60),minutes%60].map(n=>String(n).padStart(2,'0')).join(':');
  input.setAttribute('aria-label',title);
  return input;
}
function timingEffect(name,value,title,names,schedule){
  const select=document.createElement('select');
  select.name=name;select.required=true;select.setAttribute('aria-label',title);
  if(schedule)select.append(new Option('Пропустить',-3),new Option('Выключить панель',-2),new Option('Ночные часы',-1),new Option('Случайный эффект',0));
  names.forEach((effect,index)=>{if(effect)select.append(new Option(effect,schedule?index+1:index));});
  select.value=value;
  if(select.selectedIndex<0)select.selectedIndex=0;
  return select;
}
function timingForm(container,action){
  const form=document.createElement('form');
  const controls=document.createElement('div'), actions=document.createElement('div');
  actions.className='row';
  const save=document.createElement('button');
  save.className='primary';save.textContent='Сохранить';save.type='submit';actions.append(save);
  form.append(controls,actions);
  $(container).replaceChildren(form);
  form.onsubmit=event=>{event.preventDefault();run(async()=>{
    save.disabled=true;
    try{
      const data={};
      for(const [key,value] of new FormData(form)){
        if(key.startsWith('day'))data.alarmDays=(data.alarmDays||0)|Number(value);
        else if(key.endsWith('Time')||key.startsWith('alarmTime')){
          const [hour,minute]=value.split(':').map(Number);data[key]=hour*60+minute;
        }else data[key]=Number(value);
      }
      if(action==='alarm')data.alarmDays??=0;
      await write({action,...data});
      $('message').textContent='Сохранено в панели';
    }finally{save.disabled=false;}
  })();};
  return {controls,actions};
}
function renderSchedule(state,names){
  const {controls}=timingForm('schedulePreferences','schedule');
  controls.className='timing-list';
  for(let i=1;i<=state.scheduleSlots;i++){
    const row=document.createElement('div'), label=document.createElement('span'), key='schedule'+i;
    row.className='timing-row';label.textContent='Режим '+i;
    row.append(label,timeInput(key+'Time',state[key+'Hour']*60+state[key+'Minute'],'Время режима '+i),
      timingEffect(key+'Effect',state[key+'Effect'],'Эффект режима '+i,names,true));
    controls.append(row);
  }
  for(const [key,title] of [['sunriseEffect','Рассвет'],['sunsetEffect','Закат']]){
    const row=document.createElement('div'), label=document.createElement('span');
    row.className='timing-row solar';label.textContent=title;
    row.append(label,timingEffect(key,state[key],title,names,true));controls.append(row);
  }
}
function renderAlarm(state,names){
  const {controls,actions}=timingForm('alarmPreferences','alarm');
  const fields=document.createElement('div'), days=document.createElement('div');
  fields.className='alarm-fields';days.className='alarm-days';
  const effect=document.createElement('label');
  effect.append('Эффект рассвета',timingEffect('alarmEffect',state.alarmEffect,'Эффект рассвета',names,false));fields.append(effect);
  for(const [key,title,max] of [['dawnDuration','Рассвет, мин',59],['alarmDuration','Будильник, мин',10]]){
    const label=document.createElement('label'), input=document.createElement('input');
    input.type='number';input.name=key;input.min=1;input.max=max;input.value=state[key];input.required=true;
    label.append(title,input);fields.append(label);
  }
  const namesOfDays=['Понедельник','Вторник','Среда','Четверг','Пятница','Суббота','Воскресенье'];
  namesOfDays.forEach((day,i)=>{
    const row=document.createElement('div'), label=document.createElement('label'), checkbox=document.createElement('input');
    row.className='alarm-day';checkbox.type='checkbox';checkbox.name='day'+i;
    checkbox.value=1<<i;checkbox.checked=Boolean(state.alarmDays & (1<<i));
    label.append(checkbox,' '+day);
    row.append(label,timeInput('alarmTime'+(i+1),state.alarmTimes[i],'Время · '+day));days.append(row);
  });
  controls.append(fields,days);
  const stop=document.createElement('button');
  stop.type='button';stop.textContent='Остановить будильник';
  stop.onclick=run(async()=>{await write({action:'stopAlarm'});$('message').textContent='Будильник остановлен';});
  actions.append(stop);
}
async function loadText(){
  const {limit,lines,source:selected,autoplay}=await request('text');
  const source=$('textSource'), container=$('textLines');
  source.replaceChildren(...lines.map((_,i)=>new Option('Строка '+(i+1),i)),new Option('Случайный режим (сохранённые строки)',lines.length));
  source.value=selected;
  source.dataset.saved=source.value;
  $('textDemo').checked=Boolean(autoplay);
  container.replaceChildren();
  $('textLimit').textContent='До '+limit+' символов на строку';
  lines.forEach((value,i)=>{
    const row=document.createElement('div'), label=document.createElement('label');
    const input=document.createElement('input'), save=document.createElement('button');
    row.className='row';
    label.textContent='Строка '+(i+1)+' ';
    input.type='text';input.id='textLine'+i;input.value=value;
    input.oninput=()=>{input.value=Array.from(input.value).slice(0,limit).join('');};
    save.textContent='Сохранить';
    save.onclick=run(async()=>{
      await write({action:'text',index:i,text:input.value});
      $('message').textContent='Строка '+(i+1)+' сохранена';
    });
    label.append(input);row.append(label,save);container.append(row);
  });
}
$('textDemo').onchange=run(async()=>{
  const checkbox=$('textDemo'), enabled=checkbox.checked;
  checkbox.disabled=true;
  try {
    const saved=await write({action:'textSettings',autoplay:+enabled});
    checkbox.checked=saved.autoplay;
    if(effectNames)refreshDemoListFlag(effectNames.length,saved.autoplay);
  }catch(error){checkbox.checked=!enabled;throw error;}
  finally{checkbox.disabled=false;}
});
$('textSource').onchange=run(async()=>{
  const source=$('textSource');
  source.disabled=true;
  try {const saved=await write({action:'textSettings',source:source.value});source.value=saved.source;source.dataset.saved=source.value;}
  catch(error){source.value=source.dataset.saved;throw error;}
  finally{source.disabled=false;}
});
$('downloadBackup').onclick=run(async()=>{
  const response=await fetch('/api/v1/backup',{headers:{'X-Panel-Control':'1'},cache:'no-store'});
  if(!response.ok)throw Error(await response.text());
  const file=await response.blob();
  if(file.size!==4096)throw Error('Получена неполная резервная копия');
  const url=URL.createObjectURL(file), link=document.createElement('a');
  link.href=url;link.download='GyverPanelWiFi-eeprom.bin';link.click();
  setTimeout(()=>URL.revokeObjectURL(url),1000);
  $('message').textContent='Копия EEPROM готова к скачиванию';
});
$('backupUpload').onsubmit=event=>{
  event.preventDefault();
  const file=event.target.querySelector('input').files[0];
  if(!file||!confirm('Восстановить настройки EEPROM из файла и перезапустить панель?'))return;
  run(async()=>{
    if(file.size!==4096)throw Error('Размер файла EEPROM должен быть 4096 байт');
    await uploadFile('backup',file);
    $('message').textContent='Копия восстановлена. Панель перезапускается.';
  })();
};
$('saveMap').onclick=run(async()=>{
  await write({action:'map',index:$('mapIndex').value});
  $('message').textContent='Карта сохранена. Панель перезапускается.';
});
async function loadMaps(){
  const {maps}=await request('maps');
  if(maps.length){
    maps.forEach((name,index)=>$('mapIndex').append(new Option(name,index)));
    $('maps').hidden=false;
  }
}

const effectPicker=$('effects');
const effectButtons=[$('activate'),$('previousEffect'),$('nextEffect')];
function enableEffectButtons(){
  effectButtons[0].disabled=!effectPicker.value;
  const hasEffects=Array.from(effectPicker.options).some(option=>option.value!=='text'&&!option.disabled);
  effectButtons[1].disabled=effectButtons[2].disabled=!hasEffects;
}
async function activateEffect(id,updatePicker=false){
  if(!id||effectPicker.disabled)return;
  effectPicker.disabled=true;
  effectButtons.forEach(button=>button.disabled=true);
  try{
    status(await write(id==='text'?{action:'scrollText',configured:1}:{action:'select',id}));
    gameActive=false;
    if(updatePicker){
      effectPicker.value=id;
      await effect();
    }
  }finally{
    effectPicker.disabled=false;
    enableEffectButtons();
  }
}
function stepEffect(step){
  const options=effectPicker.options, count=options.length;
  for(let distance=1;distance<=count;distance++){
    const index=(effectPicker.selectedIndex+step*distance+count*2)%count;
    const candidate=options[index];
    if(candidate.value!=='text'&&!candidate.disabled)return activateEffect(candidate.value,true);
  }
}
effectPicker.onchange=run(effect);
effectButtons[0].onclick=run(()=>activateEffect(effectPicker.value));
effectButtons[1].onclick=run(()=>stepEffect(-1));
effectButtons[2].onclick=run(()=>stepEffect(1));
async function saveEffectAndReload(data,message){
  const save=$('saveEffect'), reset=$('reset'), picker=$('effects');
  if(save.disabled||reset.disabled)return;
  save.disabled=reset.disabled=true;
  const id=String(data.id);
  try{
    await write({...data,ack:1});
    if(picker.value===id){
      try{
        const next=await request('effect?id='+id);
        refreshDemoListFlag(Number(id),next.autoplay);
        if(picker.value===id)show(next);
      }catch(error){
        throw Error(message+' '+error.message);
      }
    }
    $('message').textContent=message;
  }finally{save.disabled=reset.disabled=false;}
}
$('saveEffect').onclick=run(async()=>{
  if(!settings)return;
  const s=settings;
  await saveEffectAndReload({
    action:'effect',id:s.id,speed:s.speed,contrast:s.contrast,density:s.density,style:s.style,
    autoplay:+s.autoplay,...(s.colorChange||{}),
    ...('radarMarks' in s?{radarBrightness:s.radarBrightness,radarGridBrightness:s.radarGridBrightness}:{}),
    ...('rubikArea' in s?{rubikArea:s.rubikArea}:{}),
    ...('lampColor' in s?{lampAutoColor:+s.lampAutoColor,lampColorSpeed:s.lampColorSpeed}:{}),
    ...('pause' in s?{pause:s.pause}:{}),
    ...('wall' in s?{wall:+s.wall}:{})
  },'Настройки эффекта сохранены.');
});
$('reset').onclick=run(()=>saveEffectAndReload(
  {action:'reset',id:$('effects').value},'Настройки по умолчанию восстановлены.'
));
$('savePanel').onclick=run(async()=>status(await write({action:'panel',brightness:panelBrightness,on:+panelOn})));
const togglePanelPower=run(async()=>{
  if(!panelPowerReady||panelPowerBusy)return;
  panelPowerBusy=true;
  showPanelPower();
  try{
    status(await write({action:'power',on:+!panelOn}));
    $('message').textContent=panelOn?'Матрица включена.':'Матрица выключена.';
  }finally{
    panelPowerBusy=false;
    showPanelPower();
  }
});
for(const button of panelPowerButtons)button.onclick=togglePanelPower;
$('restartPanel').onclick=run(async()=>{
  if(!confirm('Перезагрузить панель?'))return;
  const button=$('restartPanel');
  button.disabled=true;
  try{
    await write({action:'reboot'});
    $('message').textContent='Панель перезапускается. Обновите страницу через несколько секунд.';
  }catch(error){button.disabled=false;throw error;}
});
$('saveGeometry').onclick=run(async()=>{await write({action:'geometry',width:$('width').value,height:$('height').value,angle:$('angle').selectedIndex,direction:$('direction').selectedIndex,layout:$('layout').selectedIndex,columns:$('columns').value,rows:$('rows').value,segmentAngle:$('segmentAngle').selectedIndex,segmentDirection:$('segmentDirection').selectedIndex,segmentLayout:$('segmentLayout').selectedIndex});$('message').textContent='Панель перезапускается. Обновите страницу через несколько секунд.'});
let gameDemoMask=null, gameDemoSaving=false;
function showGameDemo(){
  const checkbox=$('gameDemoEnabled');
  checkbox.checked=Boolean(gameDemoMask&(1<<$('game').selectedIndex));
  checkbox.disabled=gameDemoMask===null||gameDemoSaving;
}
$('game').onchange=showGameDemo;
$('gameDemoEnabled').onchange=run(async()=>{
  const game=$('game').selectedIndex, enabled=+$('gameDemoEnabled').checked;
  gameDemoSaving=true;
  $('gameDemoEnabled').disabled=true;
  try{
    gameDemoMask=(await write({action:'gameDemo',game,enabled})).mask;
    if(demoListFlags!==null&&!/[01]/.test(demoListChanges()))showDemoList((await request('demo-list')).flags);
    $('message').textContent='Настройка демо игры сохранена.';
  }finally{gameDemoSaving=false;showGameDemo();}
});
$('startGame').onclick=run(async()=>{await write({action:'game',game:$('game').selectedIndex});gameActive=true;$('message').textContent='Игра выбрана. Нажмите ОК или стрелку.'});
const key=k=>run(()=>write({action:'key',key:k}))();
document.querySelectorAll('[data-key]').forEach(b=>b.onclick=()=>key(b.dataset.key));
document.addEventListener('keydown',event=>{const k=['ArrowUp','ArrowRight','ArrowDown','ArrowLeft','Enter'].indexOf(event.key);if(activeView==='games'&&gameActive&&k>=0&&!event.repeat&&!event.target.matches('input,select,button,textarea,a')){event.preventDefault();key(k)}});
let demoListFlags=null;
const demoListForm=$('demoList'), demoListEntries=$('demoListEntries'), saveDemoList=$('saveDemoList');
function showDemoList(flags){
  if(typeof flags!=='string'||flags.length!==effectNames.length+1||/[^01]/.test(flags)){
    throw Error('Панель вернула неполный список демо.');
  }
  demoListFlags=flags;
  const names=[...effectNames,'Бегущая строка'];
  const labels=[];
  for(const enabled of [true,false]){
    names.forEach((name,id)=>{
      if(!name||(flags[id]==='1')!==enabled)return;
      const label=document.createElement('label'), input=document.createElement('input');
      input.type='checkbox';
      input.checked=enabled;
      input.dataset.effect=id;
      label.append(input,' '+name);
      labels.push(label);
    });
  }
  demoListEntries.replaceChildren(...labels);
  saveDemoList.disabled=true;
}
function refreshDemoListFlag(id, enabled){
  if(demoListFlags===null||typeof enabled!=='boolean')return;
  const changes=demoListChanges();
  const next=demoListFlags.split('');
  next[id]=enabled?'1':'0';
  showDemoList(next.join(''));
  for(const input of demoListEntries.querySelectorAll('input')){
    const pending=changes[Number(input.dataset.effect)];
    if(pending==='0'||pending==='1')input.checked=pending==='1';
  }
  demoListForm.onchange();
}
function demoListChanges(){
  const changes=Array(demoListFlags.length).fill('-');
  for(const input of demoListEntries.querySelectorAll('input')){
    const id=Number(input.dataset.effect), value=input.checked?'1':'0';
    if(value!==demoListFlags[id])changes[id]=value;
  }
  return changes.join('');
}
demoListForm.onchange=()=>{saveDemoList.disabled=!/[01]/.test(demoListChanges());};
demoListForm.onsubmit=event=>{
  event.preventDefault();
  run(async()=>{
    if(saveDemoList.disabled)return;
    const flags=demoListChanges();
    const inputs=[...demoListEntries.querySelectorAll('input')];
    saveDemoList.disabled=true;
    inputs.forEach(input=>input.disabled=true);
    try{
      showDemoList((await write({action:'demoList',flags})).flags);
      const selected=$('effects').value;
      if(selected==='text')$('textDemo').checked=demoListFlags[effectNames.length]==='1';
      else if(settings&&String(settings.id)===selected&&$('effectDemo')){
        settings.autoplay=demoListFlags[settings.id]==='1';
        $('effectDemo').checked=settings.autoplay;
      }
      $('message').textContent='Список демо сохранён.';
    }finally{
      inputs.forEach(input=>input.disabled=false);
      demoListForm.onchange();
    }
  })();
};
const loadedViews=new Set();
let panelState, effectNames, preferencesRendered=false, loadedEffectSelection=false;
let viewLoad=Promise.resolve();

async function loadView(view){
  if(loadedViews.has(view)||view!==activeView)return;
  initializing=true;
  const errors=[];
  const load=async(label,action)=>{
    if(view!==activeView)return;
    try{return await action()}catch(error){errors.push(label+' — '+error.message);}
  };
  try{
    if(!panelState){
      panelState=await load('Панель',()=>request('status'));
      if(panelState){
        status(panelState);
        if(Number.isFinite(panelState.freeHeap)){
          const memory=$('panelMemory');
          memory.textContent='Свободная ОЗУ '+Math.round(panelState.freeHeap/1024)+' КБ'
            +(Number.isFinite(panelState.maxFreeBlock)?' · непрерывный блок '+Math.round(panelState.maxFreeBlock/1024)+' КБ':'');
          memory.hidden=false;
        }
      }
    }
    if(!effectNames&&view!=='games'){
      const names=await load('Список эффектов',()=>request('effects'));
      if(names)effectNames=names;
    }
    if(view==='effects'&&effectNames){
      if(!loadedEffectSelection){
        effectNames.forEach((name,id)=>{if(name)$('effects').append(new Option(name,id));});
        $('effects').add(new Option('Бегущая строка','text'),effectNames[0]?1:0);
        if(panelState?.scrollingText)$('effects').value='text';
        else if(panelState&&effectNames[panelState.effect])$('effects').value=panelState.effect;
        loadedEffectSelection=true;
        enableEffectButtons();
      }
      await load('Эффект',effect);
      await load('Список демо',async()=>showDemoList((await request('demo-list')).flags));
    }
    if(['alarm','schedule','settings'].includes(view)&&effectNames&&!preferencesRendered){
      await load('Настройки и расписание',async()=>{
        const p=await request('preferences');
        showTimeSettings(p);
        renderPreferences(p,effectNames);
        $('weatherSection').dataset.available=String('weather' in p);
        preferencesRendered=true;
      });
    }
    if(view==='games'){
      await load('Демо режим игр',async()=>{
        gameDemoMask=(await request('game-demo')).mask;
        showGameDemo();
      });
    }
    if(view==='settings'){
      await load('Подключение выводов',()=>loadPins(panelState?.nodeMcu));
      await load('Wi-Fi и точка доступа',loadNetwork);
      if($('weatherSection').dataset.available==='true')await load('Погода',loadWeather);
      await load('Общее полотно',loadWall);
      await load('Синхронизация',loadEffectSync);
      await load('Карты',loadMaps);
    }
    if(errors.length)$('message').textContent=errors.join(' ');
    else if(view===activeView)loadedViews.add(view);
  }finally{initializing=false;}
}
function queueViewLoad(){
  const view=activeView;
  viewLoad=viewLoad.then(()=>loadView(view));
}
window.addEventListener('hashchange',queueViewLoad);
queueViewLoad();

</script></html>
)PANEL";
