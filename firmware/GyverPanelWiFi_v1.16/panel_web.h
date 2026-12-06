#pragma once
static const char PANEL_WEB[] PROGMEM = R"PANEL(
<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>GyverPanelWiFi</title>
<style>
:root{color-scheme:dark;font:16px system-ui;background:#111719;color:#ecf4f3}
body{max-width:760px;margin:auto;padding:20px}h1{font-size:clamp(1.7rem,6vw,2.4rem);margin:.3em 0}h2{font-size:1.15rem;margin:0 0 12px}
section{border:1px solid #3b5050;border-radius:12px;padding:16px;margin:12px 0;background:#192222}label{display:block;margin:10px 0}
input,select,button{font:inherit;border:1px solid #536a69;border-radius:7px;padding:9px;color:inherit;background:#253131}input[type=range]{width:100%;padding:0;accent-color:#69e8b3}
input[type=number]{width:5em}button{cursor:pointer;min-height:44px}button.primary{background:#69e8b3;color:#0b241a;font-weight:650}select{max-width:100%}output{color:#69e8b3}
#message{min-height:1.5em;color:#d9aa87}.arrows{display:grid;grid-template-columns:repeat(3,56px);gap:6px;margin-top:8px}.up{grid-column:2}.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
</style>
<h1>GyverPanelWiFi</h1><p id="identity">Подключение…</p><p id="message" role="status"></p>
<section><h2>Эффекты</h2><div class="row"><select id="effects" aria-label="Эффект"></select><button id="activate" class="primary">Включить</button></div>
<div id="knobs"></div><div class="row"><button id="saveEffect" class="primary">Сохранить эффект</button><button id="reset">По умолчанию</button></div></section>
<section><h2>Панель</h2><label>Яркость <input id="brightness" type="range" min="0" max="255"></label><label><input id="on" type="checkbox"> Питание панели</label><button id="savePanel">Сохранить панель</button></section>
<section><h2>Размер и разводка</h2><div class="row"><label>Ширина <input id="width" type="number" min="4" max="64"></label><label>Высота <input id="height" type="number" min="4" max="64"></label></div>
<label>Старт <select id="angle"><option>Снизу слева</option><option>Сверху слева</option><option>Сверху справа</option><option>Снизу справа</option></select></label>
<label>Направление <select id="direction"><option>Вправо</option><option>Вверх</option><option>Влево</option><option>Вниз</option></select></label>
<label>Разводка <select id="layout"><option>Зигзаг</option><option>Параллельная</option></select></label><button id="saveGeometry">Сохранить и перезапустить</button></section>
<section><h2>Игры</h2><div class="row"><select id="game" aria-label="Игра"><option>Лабиринт</option><option>Змейка</option><option>Тетрис</option><option>Арканоид</option></select><button id="startGame">Выбрать игру</button></div>
<div class="arrows"><button type="button" class="up" data-key="0" aria-label="Вверх">↑</button><span></span><button data-key="3" aria-label="Влево">←</button><button data-key="4">ОК</button><button data-key="1" aria-label="Вправо">→</button><span></span><button data-key="2" aria-label="Вниз">↓</button></div></section>
<script>
const $=id=>document.getElementById(id);
let settings=null, selection=0, gameActive=false;
async function request(path, data) {
  const response=await fetch('/api/v1/'+path,data?{method:'POST',headers:{'X-Panel-Control':'1'},body:new URLSearchParams(data),signal:AbortSignal.timeout(6000)}:{cache:'no-store',signal:AbortSignal.timeout(6000)});
  if(!response.ok) throw Error(await response.text()||response.status);
  return path==='effects'?response.text():response.json();
}
function run(action){return async()=>{try{$('message').textContent='';await action()}catch(error){$('message').textContent=error.message}}}
function status(s){$('identity').textContent=s.version+' · '+s.width+'×'+s.height;$('brightness').value=s.brightness;$('on').checked=s.on;
for(const field of ['width','height'])$(field).value=s[field];
for(const field of ['angle','direction','layout'])$(field).selectedIndex=s[field];}
function numeric(name,title,min,max){const label=document.createElement('label'), output=document.createElement('output'), input=document.createElement('input');
label.textContent=title+' ';input.type='range';input.min=min;input.max=max;input.value=settings[name];output.value=input.value;
input.oninput=()=>{settings[name]=+input.value;output.value=input.value};label.append(output,input);$('knobs').append(label)}
function param(name, value, title) {
  if(!value||value==='X')return;
  const [type,,options]=value.split('>');
  if(type==='L'&&options){const label=document.createElement('label'), select=document.createElement('select');label.textContent=title+' ';
    options.split(',').forEach((v,i)=>select.append(new Option(v,i)));select.value=settings[name];select.onchange=()=>settings[name]=+select.value;label.append(select);$('knobs').append(label);}
  else if(type==='C'){const label=document.createElement('label'), check=document.createElement('input');check.type='checkbox';check.checked=Boolean(settings[name]);check.onchange=()=>settings[name]=+check.checked;label.append(check,' '+options);$('knobs').append(label);}
  else numeric(name,/^\d+$/.test(value)?title:value,0,255);
}
function show(s){settings=s;$('knobs').replaceChildren();numeric('speed','Скорость',0,255);numeric('contrast','Яркость эффекта',10,255);param('density',s.densityControl,'Заполнение / параметр 1');param('style',s.styleControl,'Вариант / параметр 2');}
async function effect(){const id=+$('effects').value, current=++selection;settings=null;$('knobs').replaceChildren();const s=await request('effect?id='+id);if(current===selection)show(s)}
const write=data=>request('control',data);
$('effects').onchange=run(effect);
$('activate').onclick=run(async()=>{status(await write({action:'select',id:$('effects').value}));gameActive=false;});
$('saveEffect').onclick=run(async()=>{if(!settings)return;const old=settings.id;const next=await write({action:'effect',id:old,speed:settings.speed,contrast:settings.contrast,density:settings.density,style:settings.style});if(+$('effects').value===old)show(next);$('message').textContent='Сохранено в панели'});
$('reset').onclick=run(async()=>{const id=$('effects').value;const next=await write({action:'reset',id});if($('effects').value===id)show(next)});
$('savePanel').onclick=run(async()=>status(await write({action:'panel',brightness:$('brightness').value,on:+$('on').checked})));
$('saveGeometry').onclick=run(async()=>{await write({action:'geometry',width:$('width').value,height:$('height').value,angle:$('angle').selectedIndex,direction:$('direction').selectedIndex,layout:$('layout').selectedIndex});$('message').textContent='Панель перезапускается. Обновите страницу через несколько секунд.'});
$('startGame').onclick=run(async()=>{await write({action:'game',game:$('game').selectedIndex});gameActive=true;$('message').textContent='Игра выбрана. Нажмите ОК или стрелку.'});
const key=k=>run(()=>write({action:'key',key:k}))();
document.querySelectorAll('[data-key]').forEach(b=>b.onclick=()=>key(b.dataset.key));
document.addEventListener('keydown',event=>{const k=['ArrowUp','ArrowRight','ArrowDown','ArrowLeft','Enter'].indexOf(event.key);if(gameActive&&k>=0&&!event.repeat){event.preventDefault();key(k)}});
run(async()=>{const [state,names]=await Promise.all([request('status'),request('effects')]);status(state);names.split(',').forEach((name,id)=>$('effects').append(new Option(name,id)));if(state.effect>=0&&state.effect<$('effects').length)$('effects').value=state.effect;await effect()})();
</script></html>
)PANEL";
