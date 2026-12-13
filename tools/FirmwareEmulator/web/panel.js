const get = id => document.getElementById(id);
const canvas = get("panel");
const context = canvas.getContext("2d");
let paused = false;
let uploading = false;
let connected = false;
let lastFrame;
let names = [];
let lastSelection;
let error = "";
let canConfigure = false;
let loadedConfig = null;

function setStatus(message) {
  get("status").textContent = error || message;
  get("status").toggleAttribute("data-error", Boolean(error));
}

function setConnection(available) {
  connected = available;
  get("connection-help").hidden = available;
  get("image").disabled = !available;
  get("boot").disabled = !available || uploading;
}

function draw() {
  if (!lastFrame) return;
  const [width, height, effect] = lastFrame;
  const box = canvas.parentElement;
  const cell = Math.min((box.clientWidth - 24) / width, (box.clientHeight - 24) / height, 30);
  const ratio = window.devicePixelRatio || 1;
  canvas.style.width = width * cell + "px";
  canvas.style.height = height * cell + "px";
  canvas.width = Math.round(width * cell * ratio);
  canvas.height = Math.round(height * cell * ratio);
  context.setTransform(ratio, 0, 0, ratio, 0, 0);
  const gap = Math.min(3, cell * 0.18);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const offset = (y * width + x) * 3 + 3;
      const r = lastFrame[offset], g = lastFrame[offset + 1], b = lastFrame[offset + 2];
      context.fillStyle = (r || g || b) ? "rgb(" + r + "," + g + "," + b + ")" : "#202a24";
      context.fillRect(x * cell + gap / 2, y * cell + gap / 2, cell - gap, cell - gap);
    }
  }
  get("info").textContent = width + " × " + height + " · " + (names[effect] || effect);
}

async function request(path, options) {
  const response = await fetch(path, options);
  if (!response.ok) {
    const data = await response.json().catch(() => ({}));
    throw new Error(data.error || "Ошибка сервера");
  }
  return response;
}

function setEffects(effects) {
  if (effects.join(",") !== names.join(",")) {
    names = effects;
    get("effect").replaceChildren(...names.flatMap((name, id) => name.trim() ? [new Option(id + " · " + name.trim(), id)] : []));
  }
  get("effect").disabled = get("apply").disabled = !effects.length;
}

async function pollStatus() {
  try {
    if (!uploading) {
      const response = await request("/api/status");
      const state = await response.json();
      if (!uploading) {
        if (!Array.isArray(state.effects)) throw new Error("Сервер эмулятора недоступен");
        setConnection(true);
        setEffects(state.effects);
        if (state.selected !== lastSelection) {
          lastSelection = state.selected;
          if (state.selected !== null) get("effect").value = state.selected;
        }
        canConfigure = Boolean(state.configuration);
        if (!canConfigure) { loadedConfig = null; get("configuration").hidden = true; }
        else if (names.length && loadedConfig !== get("effect").value) refreshConfig();
        get("log").textContent = state.log;
        const message = !state.running ? "ESP32 остановлен" :
          state.timedOut ? "UART-мост не ответил. Проверьте журнал ESP32" :
          names.length ? "ESP32 запущен" : "Загрузка ESP32";
        setStatus(message);
      }
    }
  } catch {
    setConnection(false);
    setEffects([]);
    setStatus("Сервер эмулятора недоступен");
  }
  setTimeout(pollStatus, 500);
}

async function pollFrame() {
  try {
    if (connected && !paused && !uploading) {
      const frame = new Uint8Array(await (await request("/api/frame")).arrayBuffer());
      if (!paused && !uploading && frame.length > 3 && frame.length === 3 + frame[0] * frame[1] * 3) {
        lastFrame = frame;
        get("freeze").disabled = false;
        draw();
      }
    }
  } catch {
    // The status poll checks the connection and updates the controls.
  }
  setTimeout(pollFrame, 50);
}

get("freeze").onclick = () => {
  paused = !paused;
  get("freeze").textContent = paused ? "Продолжить показ" : "Стоп-кадр";
};

get("effects").onsubmit = async event => {
  event.preventDefault();
  error = "";
  try {
    await request("/api/effect", { method: "POST", body: get("effect").value });
  } catch (failure) {
    error = failure.message;
    setStatus("");
  }
};

get("upload").onsubmit = async event => {
  event.preventDefault();
  const file = get("image").files[0];
  if (!file || uploading) return;
  uploading = true;
  error = "";
  get("boot").disabled = true;
  setStatus("Загрузка образа");
  try {
    await request("/api/firmware", { method: "POST", body: file });
    setEffects([]);
    lastSelection = null;
    loadedConfig = null;
    lastFrame = null;
    context.clearRect(0, 0, canvas.width, canvas.height);
    get("info").textContent = "";
    get("freeze").disabled = true;
    paused = false;
    get("freeze").textContent = "Стоп-кадр";
  } catch (failure) {
    error = failure.message;
    setStatus("");
  } finally {
    uploading = false;
    get("boot").disabled = !connected;
  }
};

new ResizeObserver(draw).observe(canvas.parentElement);
if (location.protocol === "file:") {
  setStatus("Открыт HTML-файл. Запустите serve.py");
} else {
  pollStatus();
  pollFrame();
}

async function changeConfig(action) {
  const id = Number(get("effect").value);
  const fields = get("configuration").elements;
  const body = {id, action};
  if (action === "write") {
    for (const name of ["speed", "contrast", "density", "style"]) body[name] = Number(fields[name].value);
  }
  const state = await (await request("/api/config", {method:"POST", body:JSON.stringify(body)})).json();
  if (id !== Number(get("effect").value)) return;
  for (const name of ["speed", "contrast", "density", "style"]) fields[name].value = state[name];
  get("configuration").hidden = false;
}

function refreshConfig() {
  if (!canConfigure) return;
  loadedConfig = get("effect").value;
  get("configuration").hidden = true;
  changeConfig("read").catch(failure => { error = failure.message; setStatus(""); });
}

get("effect").addEventListener("change", refreshConfig);
get("configuration").onsubmit = event => {
  event.preventDefault();
  changeConfig("write").catch(failure => { error = failure.message; setStatus(""); });
};
get("reset-config").onclick = () => {
  changeConfig("reset").catch(failure => { error = failure.message; setStatus(""); });
};
