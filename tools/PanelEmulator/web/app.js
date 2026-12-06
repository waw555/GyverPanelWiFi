const element = id => document.getElementById(id);
const canvas = element("matrix");
const context = canvas.getContext("2d");
const limit = Number(element("frame").max);
const batchSize = 24;
let settings;
let frame = 0;
let displayedFrame = 0;
let pixels;
let selected = null;
let playing = false;
let generation = 0;
let currentRequest;
let animationRequest;
let nextTime = 0;
const batches = new Map();

function status(message, error = false) {
  element("status").textContent = message;
  element("status").toggleAttribute("data-error", error);
}

function settingsFromForm() {
  const values = {};
  for (const key of ["effect", "width", "height", "seed", "step"]) values[key] = Number(element(key).value);
  for (const key of ["corner", "axis", "wiring"]) values[key] = element(key).value;
  return values;
}

function physicalIndex(x, y) {
  const { width, height, corner, axis, wiring } = settings;
  const fromX = corner.endsWith("r") ? width - 1 - x : x;
  const fromY = corner.startsWith("b") ? height - 1 - y : y;
  const columns = axis === "columns";
  const line = columns ? fromX : fromY;
  const index = columns ? fromY : fromX;
  const length = columns ? height : width;
  return line * length + (wiring === "snake" && line % 2 ? length - 1 - index : index);
}

function draw() {
  if (!settings) return;
  const { width, height } = settings;
  const container = canvas.parentElement;
  const cell = Math.min((container.clientWidth - 36) / width, (container.clientHeight - 36) / height, 30);
  const cssWidth = Math.max(1, width * cell);
  const cssHeight = Math.max(1, height * cell);
  const ratio = window.devicePixelRatio || 1;
  canvas.style.width = cssWidth + "px";
  canvas.style.height = cssHeight + "px";
  canvas.width = Math.round(cssWidth * ratio);
  canvas.height = Math.round(cssHeight * ratio);
  context.setTransform(ratio, 0, 0, ratio, 0, 0);
  const gap = Math.min(3, cell * 0.18);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const index = 3 * physicalIndex(x, y);
      const color = pixels?.subarray(index, index + 3);
      context.fillStyle = color?.some(Boolean) ? "rgb(" + color.join(",") + ")" : "#202a24";
      context.fillRect(x * cell + gap / 2, y * cell + gap / 2, cell - gap, cell - gap);
    }
  }
  if (selected) {
    const { x, y } = selected;
    const index = physicalIndex(x, y);
    const color = pixels?.subarray(3 * index, 3 * index + 3);
    const swatch = color ? "rgb(" + color.join(",") + ")" : "#000";
    context.strokeStyle = "#fff";
    context.lineWidth = Math.min(2, cell / 3);
    context.strokeRect(x * cell + gap / 2, y * cell + gap / 2, cell - gap, cell - gap);
    element("swatch").style.backgroundColor = swatch;
    element("pixel").textContent = "(" + x + ", " + (height - 1 - y) + ") · LED " + index +
      (color ? " · RGB " + color.join("/") : "");
  }
}

async function frameData(target, signal) {
  const start = target - target % batchSize;
  let batch = batches.get(start);
  const stride = settings.width * settings.height * 3;
  if (!batch) {
    const query = new URLSearchParams({
      effect: settings.effect, width: settings.width, height: settings.height, seed: settings.seed,
      step: settings.step, start, count: Math.min(batchSize, limit + 1 - start),
    });
    let response = await fetch("/frames?" + query, { signal });
    if (response.status === 422) {
      // Keep frames preceding a failure inspectable, even inside the same batch.
      query.set("start", target);
      query.set("count", 1);
      response = await fetch("/frames?" + query, { signal });
      if (response.ok) return new Uint8Array(await response.arrayBuffer());
    }
    if (!response.ok) throw new Error(response.statusText || "Ошибка построения кадра");
    batch = new Uint8Array(await response.arrayBuffer());
    if (signal.aborted) throw new DOMException("Aborted", "AbortError");
    if (batches.size >= 8) batches.delete(batches.keys().next().value);
    batches.set(start, batch);
  }
  return batch.subarray((target - start) * stride, (target - start + 1) * stride);
}

async function showFrame(target) {
  currentRequest?.abort();
  const controller = new AbortController();
  currentRequest = controller;
  const run = generation;
  const targetFrame = Math.max(0, Math.min(limit, Math.trunc(target)));
  frame = targetFrame;
  element("frame").value = frame;
  element("timeline").value = frame;
  try {
    const data = await frameData(targetFrame, controller.signal);
    if (run !== generation || controller.signal.aborted) return;
    pixels = data;
    displayedFrame = targetFrame;
    element("time").textContent = targetFrame * settings.step + " мс";
    status(playing ? "Воспроизведение" : "Пауза");
    draw();
  } catch (error) {
    if (error.name === "AbortError" || run !== generation) return;
    setPlaying(false);
    status(error.message + " · показан кадр " + displayedFrame, true);
  }
}

async function tick(now) {
  if (!playing) return;
  if (now >= nextTime) {
    if (frame >= limit) {
      setPlaying(false);
      return;
    }
    nextTime = now + settings.step;
    await showFrame(frame + 1);
  }
  if (playing && !animationRequest) animationRequest = requestAnimationFrame(animate);
}

function animate(now) {
  animationRequest = 0;
  tick(now);
}

function setPlaying(value) {
  playing = value;
  element("play").textContent = value ? "Пауза" : "Пуск";
  status(value ? "Воспроизведение" : "Пауза");
  if (value) {
    nextTime = performance.now() + settings.step;
    if (!animationRequest) animationRequest = requestAnimationFrame(animate);
  } else {
    cancelAnimationFrame(animationRequest);
    animationRequest = 0;
  }
}

function apply() {
  generation++;
  setPlaying(false);
  settings = settingsFromForm();
  selected = null;
  pixels = null;
  displayedFrame = 0;
  batches.clear();
  element("swatch").style.backgroundColor = "#000";
  element("pixel").textContent = "Выберите пиксель";
  element("dimensions").textContent = settings.width + " × " + settings.height + " · " +
    settings.width * settings.height + " LED";
  draw();
  return showFrame(0);
}

function seek(value) {
  if (!settings || !Number.isFinite(value)) return;
  setPlaying(false);
  showFrame(value);
}

canvas.addEventListener("click", event => {
  if (!settings) return;
  const rect = canvas.getBoundingClientRect();
  const x = Math.floor((event.clientX - rect.left) * settings.width / rect.width);
  const y = Math.floor((event.clientY - rect.top) * settings.height / rect.height);
  if (x >= 0 && x < settings.width && y >= 0 && y < settings.height) {
    selected = { x, y };
    draw();
  }
});
canvas.addEventListener("keydown", event => {
  const shifts = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] };
  const shift = shifts[event.key];
  if (!settings || !shift) return;
  event.preventDefault();
  const { x, y } = selected || { x: 0, y: 0 };
  selected = {
    x: Math.max(0, Math.min(settings.width - 1, x + shift[0])),
    y: Math.max(0, Math.min(settings.height - 1, y + shift[1])),
  };
  draw();
});
new ResizeObserver(draw).observe(canvas.parentElement);
element("play").onclick = () => settings && setPlaying(!playing);
element("previous").onclick = () => seek(frame - 1);
element("next").onclick = () => seek(frame + 1);
element("frame").onchange = event => seek(event.target.valueAsNumber);
element("timeline").oninput = event => seek(event.target.valueAsNumber);
element("settings").onsubmit = event => {
  event.preventDefault();
  if (element("effect").value) apply();
};

try {
  const response = await fetch("/effects.json");
  if (!response.ok) throw new Error("Список эффектов недоступен");
  for (const [id, name] of Object.entries(await response.json())) {
    element("effect").add(new Option(name + " · " + id, id));
  }
  element("effect").value = "51";
  await apply();
  setPlaying(true);
} catch (error) {
  status(error.message, true);
}
