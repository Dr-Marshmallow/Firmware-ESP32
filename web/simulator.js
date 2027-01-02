"use strict";

// La scheda disegnata nella pagina e il PC finto a cui è collegata.
// Il firmware, compilato da main.cpp, usa l'oggetto `board`.

const $ = (id) => document.getElementById(id);
const canvas = $("screen");
const STORAGE = "firmware-esp32.";

// --- Scheda -------------------------------------------------------------------------------

/// Il firmware legge il tocco ogni 33 ms: un clic più breve gli sfuggirebbe.
const SHORTEST_TOUCH_MS = 70;

const fingers = new Map();
const releases = new Map();
let second = null; // Dito aggiunto con il tasto Maiusc.
let ready = false;

const board = {
  setBrightness(percent) {
    canvas.style.opacity = 0.25 + (percent / 100) * 0.75;
  },
  setRotation(quarterTurns) {
    const landscape = quarterTurns % 2 === 1;
    canvas.width = landscape ? 320 : 240;
    canvas.height = landscape ? 240 : 320;
    $("board").classList.toggle("landscape", landscape);
  },
  setLed(red, green, blue) {
    const top = Math.max(red, green, blue);
    const led = $("led").style;
    if (top === 0) {
      led.background = led.boxShadow = "";
      return;
    }
    // Il LED riceve potenze, lo schermo di chi guarda valori già corretti per l'occhio.
    const shade = (value) => Math.round((value / top) ** (1 / 2.2) * 255);
    const color = [red, green, blue].map(shade).join(" ");
    const strength = 0.35 + 0.65 * Math.sqrt(top / 255);
    led.background = `rgb(${color})`;
    led.boxShadow = `0 0 ${6 + 22 * strength}px ${8 * strength}px rgb(${color} / ${strength})`;
  },
  setSpeaker(on) {
    if (on) startAudio();
    else stopAudio();
  },
  hasCard: () => $("card").checked,
  // Senza memoria del browser, per esempio in incognito, si prova comunque.
  load(key) {
    try {
      return localStorage.getItem(STORAGE + key);
    } catch {
      return null;
    }
  },
  save(key, value) {
    try {
      localStorage.setItem(STORAGE + key, value);
    } catch {
      // Le impostazioni valgono solo fino alla chiusura della pagina.
    }
  },
  receive(line) {
    if ($("connected").checked) pc.receive(JSON.parse(line));
  },
};

function position(event) {
  const area = canvas.getBoundingClientRect();
  const limit = (value, size) => Math.max(0, Math.min(size - 1, Math.floor(value)));
  return {
    x: limit(((event.clientX - area.left) / area.width) * canvas.width, canvas.width),
    y: limit(((event.clientY - area.top) / area.height) * canvas.height, canvas.height),
  };
}

function sendTouch() {
  if (!ready) return;
  const points = [...fingers.values()].slice(0, 2);
  if (points.length === 1 && second !== null) {
    points.push({ x: points[0].x + second, y: points[0].y });
  }
  const [a = { x: 0, y: 0 }, b = { x: 0, y: 0 }] = points;
  Module._boardTouch(points.length, a.x, a.y, b.x, b.y);
}

canvas.addEventListener("pointerdown", (event) => {
  event.preventDefault();
  canvas.setPointerCapture(event.pointerId);
  const point = position(event);
  point.since = performance.now();
  clearTimeout(releases.get(event.pointerId));
  fingers.set(event.pointerId, point);
  const gap = canvas.width / 4;
  second = event.shiftKey ? (point.x + gap < canvas.width ? gap : -gap) : null;
  if (audio) audio.resume();
  sendTouch();
});
canvas.addEventListener("pointermove", (event) => {
  if (!canvas.hasPointerCapture(event.pointerId)) return;
  Object.assign(fingers.get(event.pointerId), position(event));
  sendTouch();
});
for (const type of ["pointerup", "pointercancel"]) {
  canvas.addEventListener(type, (event) => {
    const id = event.pointerId;
    if (!fingers.has(id)) return;
    const held = performance.now() - fingers.get(id).since;
    releases.set(id, setTimeout(() => {
      fingers.delete(id);
      sendTouch();
    }, SHORTEST_TOUCH_MS - held));
  });
}
canvas.addEventListener("contextmenu", (event) => event.preventDefault());

// --- Altoparlante -------------------------------------------------------------------------

let audio = null;

function startAudio() {
  if (!audio) {
    audio = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" });
    // I campioni nascono nel firmware, che gira in questo thread: un AudioWorklet
    // aggiungerebbe solo ritardo.
    const source = audio.createScriptProcessor(512, 0, 1);
    source.onaudioprocess = (event) => {
      const output = event.outputBuffer.getChannelData(0);
      const start = Module._boardAudio(output.length) >> 1;
      for (let i = 0; i < output.length; ++i) output[i] = Module.HEAP16[start + i] / 32768;
    };
    source.connect(audio.destination);
    audio.source = source; // Senza un riferimento il browser lo eliminerebbe.
  }
  audio.resume();
}

function stopAudio() {
  if (audio) audio.suspend();
}

// --- PC finto -----------------------------------------------------------------------------

const APPS = [
  ["Browser", "p"], ["Calcolatrice", "p"], ["Blocco note", "p"], ["Terminale", "p"],
  ["Claude", "p"], ["Annulla", "k"], ["Mostra il desktop", "a"], ["Blocca il PC", "a"],
];
const TRACKS = [
  ["Onda lunga", "Banda inventata", "#2b6cb0", "#f6c643"],
  ["Notte di prova", "I Simulati", "#44337a", "#e8607a"],
  ["Sole finto", "Duo Esempio", "#c4573a", "#fff3d6"],
];
const MEDIA = {
  previous: "brano precedente",
  playpause: "riproduci o pausa",
  next: "brano successivo",
};
const PREVIEW_MS = 120;

const wave = (low, high, seconds) => {
  const phase = (performance.now() / 1000 / seconds) * 2 * Math.PI;
  const value = 0.5 + 0.32 * Math.sin(phase) + 0.18 * Math.sin(phase * 2.7);
  return Math.round(low + (high - low) * value);
};

const pc = {
  volume: 40,
  brightness: 80,
  mute: false,
  pointer: { x: 150, y: 90 },
  window: { x: 30, y: 22 },
  scroll: 0,
  pressed: false,
  camera: { until: 0, width: 0, height: 0, busy: 0, next: 0 },
  imageId: 0,
  track: 0,
  playing: true,
  coverTurn: 0,

  send(message) {
    const text = Module.stringToNewUTF8(JSON.stringify(message) + "\n");
    Module._boardReceive(text);
    Module._free(text);
  },

  sendState() {
    this.send({
      t: "state", cpu: wave(8, 62, 40), ram: wave(48, 56, 90), temp: wave(44, 66, 60),
      gpu: wave(4, 48, 55), gputemp: wave(41, 60, 80), vol: this.volume, mute: this.mute,
      bri: this.brightness, mouse: true, drag: true, camera: true,
    });
  },

  /// Ora locale di chi guarda: serve solo al firmware, che gira in questa pagina.
  sendTime() {
    const now = Date.now();
    const local = now - new Date(now).getTimezoneOffset() * 60000;
    this.send({ t: "time", v: Math.floor(local / 1000) });
  },

  sendTrack() {
    const [title, artist] = TRACKS[this.track];
    this.send({ t: "track", playing: this.playing, title, artist });
  },

  async sendCover() {
    const turn = ++this.coverTurn;
    const picture = drawCover(TRACKS[this.track]);
    const blob = await new Promise((done) => picture.toBlob(done, "image/jpeg", 0.8));
    // Con Fotocamera aperta la copertina aspetta, come nel programma vero.
    while (this.camera.sending || this.camera.shooting || performance.now() < this.camera.until) {
      await new Promise((done) => setTimeout(done, 300));
    }
    if (turn !== this.coverTurn || !$("connected").checked) return;
    this.sendBytes(new Uint8Array(await blob.arrayBuffer()), { cover: true });
  },

  sendAll() {
    this.sendTime();
    this.sendState();
    this.send({
      t: "apps", names: APPS.map(([name]) => name), kinds: APPS.map(([, kind]) => kind).join(""),
    });
    this.sendTrack();
    this.sendCover();
    this.send({
      t: "claude", error: "",
      session: { pct: 34, reset: "esempio, tra 2h 10m" },
      week: { pct: 58, reset: "esempio, tra 3g 4h" },
    });
  },

  receive(message) {
    const value = message.v;
    switch (message.t) {
      case "hello": this.sendAll(); return;
      case "volume": this.volume = value; note(`Volume al ${value}%`); break;
      case "mute": this.mute = value; note(value ? "Audio disattivato" : "Audio riattivato"); break;
      case "brightness": this.brightness = value; note(`Luminosità al ${value}%`); break;
      case "media":
        note(`Tasto multimediale: ${MEDIA[value]}`);
        if (value === "playpause") {
          this.playing = !this.playing;
        } else {
          this.track = (this.track + (value === "next" ? 1 : TRACKS.length - 1)) % TRACKS.length;
          this.sendCover();
        }
        this.sendTrack();
        break;
      case "launch":
        if (APPS[value][1] === "p") $("app").textContent = APPS[value][0];
        note(`Premuto il pulsante ${APPS[value][0]}`);
        break;
      case "move": this.move(message.x, message.y); break;
      case "button": this.press(value, message.down); break;
      case "scroll":
        this.scroll = Math.max(-170, Math.min(0, this.scroll + value / 4));
        note("Scorrimento con due dita");
        break;
      case "camera":
        this.camera.until = value ? performance.now() + 3000 : 0;
        if (value) Object.assign(this.camera, { width: message.w, height: message.h });
        return;
      case "shoot": this.shoot(); return;
      case "got": if (value === this.camera.busy) this.camera.busy = 0; return;
      default: return;
    }
    this.show();
  },

  move(x, y) {
    const area = $("desktop");
    const before = { ...this.pointer };
    this.pointer.x = Math.max(0, Math.min(area.clientWidth - 6, before.x + x / 3));
    this.pointer.y = Math.max(0, Math.min(area.clientHeight - 6, before.y + y / 3));
    if (this.dragging) {
      this.window.x += this.pointer.x - before.x;
      this.window.y += this.pointer.y - before.y;
    }
  },

  press(button, down) {
    if (button === "left" && down && !this.pressed) {
      const x = this.pointer.x - this.window.x;
      const y = this.pointer.y - this.window.y;
      this.dragging = x >= 0 && x <= 190 && y >= 0 && y <= 112;
    }
    // Un pulsante tenuto premuto viene ripetuto: si annuncia una volta sola.
    if (down && !this.pressed) note(button === "left" ? "Clic sinistro" : "Clic destro");
    this.pressed = down;
    if (!down) this.dragging = false;
  },

  show() {
    $("pointer").style.transform = `translate(${this.pointer.x}px, ${this.pointer.y}px)`;
    $("window").style.transform = `translate(${this.window.x - 30}px, ${this.window.y - 22}px)`;
    $("text").style.transform = `translateY(${this.scroll}px)`;
    $("volume").textContent = this.mute ? "Muto" : `Volume ${this.volume}%`;
    $("desktop").style.filter = `brightness(${0.3 + this.brightness / 140})`;
  },

  async sendImage(width, height, quality, photo) {
    const picture = drawScene(width, height);
    const blob = await new Promise((done) => picture.toBlob(done, "image/jpeg", quality));
    const bytes = new Uint8Array(await blob.arrayBuffer());
    this.camera.busy = bytes.length;
    this.camera.next = performance.now() + 2000; // Se la conferma non arriva, si riprova.
    this.sendBytes(bytes, photo && { photo });
  },

  sendBytes(bytes, details) {
    const id = ++this.imageId;
    this.send({ t: "image", id, size: bytes.length, ...details });
    for (let at = 0; at < bytes.length; at += 720) {
      const part = String.fromCharCode(...bytes.subarray(at, at + 720));
      this.send({ t: "data", id, at, v: btoa(part) });
    }
  },

  async preview() {
    const camera = this.camera;
    const now = performance.now();
    if (now > camera.until || camera.sending || camera.shooting) return;
    if (camera.busy ? now < camera.next : now < camera.last + PREVIEW_MS) return;
    camera.sending = true;
    camera.last = now;
    const height = Math.min(camera.height, Math.floor((camera.width * 9) / 16));
    await this.sendImage(Math.floor((height * 16) / 9), height, 0.7);
    camera.sending = false;
  },

  async shoot() {
    this.camera.shooting = true;
    const date = new Date(Date.now() - new Date().getTimezoneOffset() * 60000);
    const name = date.toISOString().slice(0, 19).replace("T", " ").replaceAll(":", ".");
    await this.sendImage(1280, 720, 0.8, name);
    this.camera.shooting = false;
  },
};

function note(text) {
  $("event").textContent = text;
}

function drawCover([, , background, ink]) {
  const picture = document.createElement("canvas");
  picture.width = picture.height = 40;
  const draw = picture.getContext("2d");
  draw.fillStyle = background;
  draw.fillRect(0, 0, 40, 40);
  draw.fillStyle = ink;
  for (let i = 0; i < 5; ++i) {
    const height = 8 + 20 * Math.abs(Math.sin(i * 1.7 + background.length + ink.charCodeAt(1)));
    draw.fillRect(5 + i * 6.5, 20 - height / 2, 4, height);
  }
  return picture;
}

/// Ciò che "vede" la webcam finta: un disegno che si muove, con la scritta che lo dice.
function drawScene(width, height) {
  const picture = document.createElement("canvas");
  picture.width = width;
  picture.height = height;
  const draw = picture.getContext("2d");
  const time = performance.now() / 1000;
  const unit = height / 100;
  const circle = (x, y, radius, color) => {
    draw.fillStyle = color;
    draw.beginPath();
    draw.arc(x, y, radius, 0, 2 * Math.PI);
    draw.fill();
  };
  draw.fillStyle = "#f2d9a8";
  draw.fillRect(0, 0, width, height);
  draw.fillStyle = "#8a5a3c";
  draw.fillRect(0, height * 0.78, width, height);
  // Una pianta che dondola.
  const x = width * 0.5;
  draw.lineWidth = 2.5 * unit;
  draw.strokeStyle = "#2f7d4f";
  for (let i = -3; i <= 3; ++i) {
    const lean = i * 9 * unit + Math.sin(time * 1.6 + i) * 3 * unit;
    draw.beginPath();
    draw.moveTo(x, height * 0.6);
    draw.quadraticCurveTo(x + lean * 0.3, height * 0.4, x + lean, (30 + Math.abs(i) * 4) * unit);
    draw.stroke();
    circle(x + lean, (30 + Math.abs(i) * 4) * unit, 5 * unit, i % 2 ? "#e8607a" : "#f6c643");
  }
  draw.fillStyle = "#c4573a";
  draw.fillRect(x - 13 * unit, height * 0.6, 26 * unit, 22 * unit);
  draw.fillStyle = "#14202b";
  draw.font = `600 ${8 * unit}px system-ui, sans-serif`;
  draw.textAlign = "center";
  draw.fillText("Webcam simulata", x, 13 * unit);
  return picture;
}

// --- Avvio --------------------------------------------------------------------------------

$("text").textContent = [
  "Apri PC Deck > Trackpad:", "muovi il puntatore, fai clic", "e trascina questa finestra.", "",
  "Con due dita il testo", "scorre, e toccando fai", "clic con il tasto destro.", "",
  "Questo PC non esiste:", "è un disegno nella pagina.", "", "Anche volume, luminosità",
  "e applicazioni sono finti.",
].join("\n");

$("connected").addEventListener("change", (event) => {
  $("desktop").classList.toggle("off", !event.target.checked);
  if (event.target.checked) {
    pc.show();
    pc.sendAll();
    note("PC collegato");
  } else {
    $("desktop").style.filter = "";
    pc.camera.until = pc.camera.busy = 0;
    note("PC scollegato: la scheda se ne accorge in 5 secondi");
  }
});

$("alert").addEventListener("click", () => {
  if (!$("connected").checked) return;
  const kinds = ["permission", "question", "done"];
  pc.alerts = (pc.alerts ?? -1) + 1;
  pc.send({ t: "alert", v: kinds[pc.alerts % kinds.length], folder: "Progetto di esempio" });
  note("Avviso di Claude inviato alla scheda: tocca la fascia per chiuderla");
});

$("reset").addEventListener("click", () => {
  for (const key of Object.keys(localStorage)) {
    if (key.startsWith(STORAGE)) localStorage.removeItem(key);
  }
  location.reload();
});

function frame(ms) {
  if (Module._boardTick(ms)) {
    const start = Module._boardPicture();
    const pixels = new Uint8ClampedArray(Module.HEAPU8.buffer, start, 240 * 320 * 4);
    const image = new ImageData(new Uint8ClampedArray(pixels), canvas.width, canvas.height);
    canvas.getContext("2d").putImageData(image, 0, 0);
  }
  if ($("connected").checked) pc.preview();
  requestAnimationFrame(frame);
}

var Module = {
  onRuntimeInitialized() {
    // main() viene eseguito subito dopo.
    setTimeout(() => {
      ready = true;
      $("loading").hidden = true;
      pc.show();
      setInterval(() => $("connected").checked && pc.sendState(), 1000);
      setInterval(() => $("connected").checked && pc.sendTime(), 60000);
      requestAnimationFrame(frame);
    });
  },
  onAbort() {
    $("loading").hidden = false;
    $("loading").textContent = "Il simulatore si è fermato. Ricarica la pagina.";
  },
};
window.addEventListener("error", (event) => {
  if (event.target.tagName === "SCRIPT" || !ready) Module.onAbort();
}, true);
