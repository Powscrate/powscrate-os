/* Powscrate OS — démo web du bureau : gestionnaire de fenêtres + applications */
"use strict";
const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => [...r.querySelectorAll(s)];

/* ---------------- Registre des applications ---------------- */
const APPS = {
  term:     { name: "Terminal",   icon: "i-term",     w: 680, h: 440 },
  files:    { name: "Fichiers",   icon: "i-files",    w: 640, h: 420 },
  settings: { name: "Paramètres", icon: "i-settings", w: 560, h: 480 },
  about:    { name: "À propos",   icon: "i-about",    w: 520, h: 460 },
};
const APP_ORDER = ["term", "files", "settings", "about"];

/* ---------------- État ---------------- */
let zTop = 10, winSeq = 0;
const windows = new Map(); // id -> {id, app, el, minimized, maximized, prev}
const settings = { dark: true, accent: "#67d5e8", wall: 0, anim: true };

/* ---------------- Icônes du bureau ---------------- */
const desk = $("#desktop-icons");
APP_ORDER.forEach(id => {
  const d = document.createElement("div");
  d.className = "dicon";
  d.dataset.app = id;
  d.innerHTML = `<svg><use href="#${APPS[id].icon}"/></svg><span>${APPS[id].name}</span>`;
  d.addEventListener("click", () => {
    $$(".dicon", desk).forEach(x => x.classList.remove("sel"));
    d.classList.add("sel");
  });
  d.addEventListener("dblclick", () => openApp(id));
  desk.appendChild(d);
});

/* ---------------- Menu Démarrer ---------------- */
const startEl = $("#start"), startInput = $("#start-input"), startGrid = $("#start-grid");
function renderStartGrid(filter = "") {
  startGrid.innerHTML = "";
  const q = filter.toLowerCase();
  const entries = APP_ORDER.map(id => ({name: APPS[id].name, icon: APPS[id].icon, run: () => openApp(id)}));
  entries.push(
    {name: "Changer de thème", icon: "i-settings", run: () => {settings.dark = !settings.dark; applySettings();}},
    {name: "Changer le paysage", icon: "i-files", run: () => {settings.wall = (settings.wall + 1) % 3; applySettings();}},
    {name: "Ouvrir les widgets", icon: "i-about", run: () => widgetsEl.classList.add("open")}
  );
  entries.filter(item => item.name.toLocaleLowerCase("fr").normalize("NFD").replace(/[\u0300-\u036f]/g, "").includes(q.normalize("NFD").replace(/[\u0300-\u036f]/g, ""))).forEach(item => {
    const t = document.createElement("button");
    t.className = "app-tile";
    t.innerHTML = `<svg><use href="#${item.icon}"/></svg><span>${item.name}</span>`;
    t.addEventListener("click", () => { item.run(); toggleStart(false); });
    startGrid.appendChild(t);
  });
  if (!startGrid.children.length) {
    const empty = document.createElement("p"); empty.className = "flux-empty";
    empty.textContent = "Aucun résultat. Essayez terminal, thème ou paysage.";
    startGrid.appendChild(empty);
  }
}
function toggleStart(force) {
  const open = force !== undefined ? force : !startEl.classList.contains("open");
  startEl.classList.toggle("open", open);
  if (open) { startInput.value = ""; renderStartGrid(); setTimeout(() => startInput.focus(), 60); }
}
startInput.addEventListener("input", () => renderStartGrid(startInput.value));
startInput.addEventListener("keydown", e => {
  if (e.key === "Enter") { const first = $(".app-tile", startGrid); if (first) first.click(); }
});
$("#open-flux").addEventListener("click", () => toggleStart(true));
$("#tb-start").addEventListener("click", () => toggleStart());
$("#btn-shutdown").addEventListener("click", () => showOverlay("Arrêt en cours...", "Powscrate OS s'éteint. À bientôt !"));
$("#btn-reboot").addEventListener("click", () => showOverlay("Redémarrage...", "Le système redémarre..."));
function showOverlay(title, text) {
  $("#ov-title").textContent = title;
  $("#ov-text").textContent = text;
  $("#overlay").classList.add("show");
  toggleStart(false);
}
$("#ov-btn").addEventListener("click", () => $("#overlay").classList.remove("show"));

/* ---------------- Widgets ---------------- */
const widgetsEl = $("#widgets");
$("#tb-tray").addEventListener("click", () => widgetsEl.classList.toggle("open"));
$("#tb-weather").addEventListener("click", () => widgetsEl.classList.add("open"));
function tickClock() {
  const n = new Date();
  const hh = String(n.getHours()).padStart(2, "0"), mm = String(n.getMinutes()).padStart(2, "0");
  $("#tb-clock b").textContent = `${hh}:${mm}`;
  $("#tb-clock span").textContent = n.toLocaleDateString("fr-FR");
  $("#w-clock").textContent = `${hh}:${mm}`;
  $("#w-date").textContent = n.toLocaleDateString("fr-FR", { weekday: "long", day: "numeric", month: "long" });
}
function renderCalendar() {
  const n = new Date(), y = n.getFullYear(), m = n.getMonth();
  $("#w-month").textContent = n.toLocaleDateString("fr-FR", { month: "long", year: "numeric" });
  const cal = $("#w-cal"); cal.innerHTML = "";
  ["L", "M", "M", "J", "V", "S", "D"].forEach(d => {
    const e = document.createElement("div"); e.className = "dow"; e.textContent = d; cal.appendChild(e);
  });
  const first = (new Date(y, m, 1).getDay() + 6) % 7;
  const dim = new Date(y, m + 1, 0).getDate();
  for (let i = 0; i < first; i++) cal.appendChild(document.createElement("div"));
  for (let d = 1; d <= dim; d++) {
    const e = document.createElement("div");
    e.className = "day" + (d === n.getDate() ? " today" : "");
    e.textContent = d; cal.appendChild(e);
  }
}
function tickStats() {
  $("#w-ram-label").textContent = "RAM : non mesurée (aperçu web)";
  $("#w-cpu-label").textContent = "CPU : non mesuré (aperçu web)";
  $("#w-ram-bar").style.width = "0%";
  $("#w-cpu-bar").style.width = "0%";
}
tickClock(); renderCalendar(); tickStats();
setInterval(tickClock, 1000); setInterval(tickStats, 2500);

/* ---------------- Fenêtres ---------------- */
const winLayer = $("#windows"), tbCenter = $("#tb-center");
function openApp(appId) {
  const app = APPS[appId];
  const id = "w" + (++winSeq);
  const el = document.createElement("div");
  el.className = "window";
  const w = app.w, h = app.h;
  el.style.width = w + "px"; el.style.height = h + "px";
  el.style.left = (90 + (winSeq % 5) * 34) + "px";
  el.style.top = (50 + (winSeq % 5) * 30) + "px";
  el.innerHTML = `
    <div class="titlebar">
      <svg><use href="#${app.icon}"/></svg>
      <span class="t">${app.name}</span>
      <div class="winbtns">
        <div class="winbtn" data-a="min" title="Réduire"><svg><use href="#i-min"/></svg></div>
        <div class="winbtn" data-a="max" title="Agrandir"><svg><use href="#i-max"/></svg></div>
        <div class="winbtn close" data-a="close" title="Fermer"><svg><use href="#i-close"/></svg></div>
      </div>
    </div>
    <div class="winbody"></div>
    <div class="resize-handle"></div>`;
  winLayer.appendChild(el);
  const rec = { id, app: appId, el, minimized: false, maximized: false, prev: null };
  windows.set(id, rec);
  buildApp(rec, $(".winbody", el));
  wireWindow(rec);
  addTaskbarBtn(rec);
  focusWin(rec);
  return rec;
}
function focusWin(rec) {
  windows.forEach(r => r.el.classList.remove("focused"));
  rec.el.classList.add("focused");
  rec.el.style.zIndex = ++zTop;
  $$(".tb-btn[data-win]").forEach(b => b.classList.toggle("active", b.dataset.win === rec.id));
}
function closeWin(rec) {
  rec.el.remove();
  windows.delete(rec.id);
  $(`.tb-btn[data-win="${rec.id}"]`)?.remove();
}
function toggleMin(rec) {
  rec.minimized = !rec.minimized;
  rec.el.style.display = rec.minimized ? "none" : "flex";
  if (!rec.minimized) focusWin(rec);
}
function toggleMax(rec) {
  const el = rec.el;
  if (!rec.maximized) {
    rec.prev = { l: el.style.left, t: el.style.top, w: el.style.width, h: el.style.height };
    el.style.left = "0px"; el.style.top = "0px";
    el.style.width = "100%"; el.style.height = `calc(100vh - 52px)`;
    el.classList.add("maximized");
  } else {
    Object.assign(el.style, { left: rec.prev.l, top: rec.prev.t, width: rec.prev.w, height: rec.prev.h });
    el.classList.remove("maximized");
  }
  rec.maximized = !rec.maximized;
}
function wireWindow(rec) {
  const el = rec.el, bar = $(".titlebar", el);
  el.addEventListener("pointerdown", () => focusWin(rec));
  $$(".winbtn", el).forEach(b => b.addEventListener("click", e => {
    e.stopPropagation();
    const a = b.dataset.a;
    if (a === "close") closeWin(rec);
    if (a === "min") toggleMin(rec);
    if (a === "max") toggleMax(rec);
  }));
  // Déplacement
  bar.addEventListener("pointerdown", e => {
    if (rec.maximized || e.target.closest(".winbtn")) return;
    const sx = e.clientX - el.offsetLeft, sy = e.clientY - el.offsetTop;
    const move = ev => {
      el.style.left = Math.max(-el.offsetWidth + 90, Math.min(innerWidth - 90, ev.clientX - sx)) + "px";
      el.style.top = Math.max(0, Math.min(innerHeight - 90, ev.clientY - sy)) + "px";
    };
    const up = () => { removeEventListener("pointermove", move); removeEventListener("pointerup", up); };
    addEventListener("pointermove", move); addEventListener("pointerup", up);
  });
  bar.addEventListener("dblclick", e => { if (!e.target.closest(".winbtn")) toggleMax(rec); });
  // Redimensionnement
  $(".resize-handle", el).addEventListener("pointerdown", e => {
    if (rec.maximized) return;
    e.stopPropagation();
    const sx = e.clientX, sy = e.clientY, sw = el.offsetWidth, sh = el.offsetHeight;
    const move = ev => {
      el.style.width = Math.max(340, sw + ev.clientX - sx) + "px";
      el.style.height = Math.max(220, sh + ev.clientY - sy) + "px";
    };
    const up = () => { removeEventListener("pointermove", move); removeEventListener("pointerup", up); };
    addEventListener("pointermove", move); addEventListener("pointerup", up);
  });
}
function addTaskbarBtn(rec) {
  const b = document.createElement("div");
  b.className = "tb-btn"; b.dataset.win = rec.id;
  b.title = APPS[rec.app].name;
  b.innerHTML = `<svg><use href="#${APPS[rec.app].icon}"/></svg><span class="dot"></span>`;
  b.addEventListener("click", () => {
    if (rec.minimized || !rec.el.classList.contains("focused")) { rec.minimized = false; rec.el.style.display = "flex"; focusWin(rec); }
    else toggleMin(rec);
  });
  tbCenter.appendChild(b);
}

/* ---------------- Contenu des applications ---------------- */
function buildApp(rec, body) {
  if (rec.app === "term") buildTerm(body);
  if (rec.app === "files") buildFiles(body);
  if (rec.app === "settings") buildSettings(body);
  if (rec.app === "about") buildAbout(body);
}

/* --- Terminal --- */
function buildTerm(body) {
  const t = document.createElement("div");
  t.className = "term";
  body.appendChild(t);
  const print = (html, cls = "") => {
    const d = document.createElement("div");
    d.className = "out " + cls; d.innerHTML = html;
    t.insertBefore(d, inputRow);
    t.scrollTop = t.scrollHeight;
  };
  const inputRow = document.createElement("div");
  inputRow.innerHTML = `<span class="prompt">powscrate@os:~$</span> <input spellcheck="false">`;
  t.appendChild(inputRow);
  const input = $("input", inputRow);
  const cmds = {
    help: () => print("Commandes : help, neofetch, echo, clear, ls, whoami, about, theme, exit"),
    neofetch: () => print(`    ____     <b>powscrate@os</b>
   / __ \\     -------------
  / /_/ /    OS: Powscrate OS 1.0
  \\  __/     Noyau: Linux framebuffer
   / /       Shell: powscrate-sh
  /_/        RAM: non mesurée (démo)
             Bureau: Powscrate Desktop`),
    ls: () => print("Documents  Images  Musique  Téléchargements  .bashrc"),
    whoami: () => print("utilisateur"),
    about: () => print("Powscrate OS 1.0.0 — léger, rapide, beau."),
    theme: () => { settings.dark = !settings.dark; applySettings(); print(settings.dark ? "Thème sombre activé." : "Thème clair activé."); },
    clear: () => { $$(".out", t).forEach(e => e.remove()); },
    exit: () => { const rec = [...windows.values()].find(r => r.el.contains(t)); if (rec) closeWin(rec); },
  };
  input.addEventListener("keydown", e => {
    if (e.key !== "Enter") return;
    const cmd = input.value.trim();
    print(`<span class="prompt">powscrate@os:~$</span> ${cmd.replace(/</g, "&lt;")}`);
    input.value = "";
    const [name, ...args] = cmd.split(/\s+/);
    if (!name) return;
    if (cmds[name]) cmds[name](args);
    else if (name === "echo") print(args.join(" ").replace(/</g, "&lt;"));
    else print(`sh: commande introuvable : ${name.replace(/</g, "&lt;")}`);
  });
  t.addEventListener("click", () => input.focus());
  print("Powscrate OS 1.0 — shell. Tapez <b>help</b> pour voir les commandes.");
  setTimeout(() => input.focus(), 50);
}

/* --- Fichiers --- */
const FAKE_FS = {
  "/": ["Documents", "Images", "Musique", "Téléchargements"],
  "/Documents": ["notes.txt", "projet-powscrate.md", "budget.ods"],
  "/Images": ["fond-ecran.png", "logo.svg", "capture.png"],
  "/Musique": ["album.flac", "playlist.m3u"],
  "/Téléchargements": ["powscrate-os.iso", "driver.deb"],
};
function buildFiles(body) {
  body.innerHTML = `
    <div class="files-toolbar">
      <button id="f-up">&lt; Haut</button>
      <span class="files-path" id="f-path">/</span>
    </div>
    <div class="files-list" id="f-list"></div>`;
  let path = "/";
  const list = $("#f-list", body), pathEl = $("#f-path", body);
  function render() {
    pathEl.textContent = path;
    list.innerHTML = "";
    (FAKE_FS[path] || []).forEach(name => {
      const isDir = !!FAKE_FS[path === "/" ? "/" + name : path + "/" + name];
      const row = document.createElement("div");
      row.className = "frow";
      row.innerHTML = `<svg><use href="#${isDir ? "i-files" : "i-about"}"/></svg><span>${name}</span>`;
      row.addEventListener("click", () => { $$(".frow", list).forEach(r => r.classList.remove("sel")); row.classList.add("sel"); });
      row.addEventListener("dblclick", () => {
        if (isDir) { path = (path === "/" ? "" : path) + "/" + name; render(); }
        else toast(name, "Aperçu non disponible dans la démo.");
      });
      list.appendChild(row);
    });
  }
  $("#f-up", body).addEventListener("click", () => {
    if (path !== "/") { path = path.slice(0, path.lastIndexOf("/")) || "/"; render(); }
  });
  render();
}

/* --- Paramètres --- */
function buildSettings(body) {
  body.innerHTML = `
    <div class="settings">
      <h2>Paramètres</h2>
      <div class="set-group">
        <label>Thème</label>
        <div class="seg" id="s-theme">
          <button data-v="dark">Sombre</button>
          <button data-v="light">Clair</button>
        </div>
      </div>
      <div class="set-group">
        <label>Couleur d'accentuation</label>
        <div class="swatches" id="s-accents"></div>
      </div>
      <div class="set-group">
        <label>Fond d'écran</label>
        <div class="wall-thumbs" id="s-walls">
          <div class="wthumb wt0" data-v="0"><span>Bleu</span></div>
          <div class="wthumb wt1" data-v="1"><span>Soleil</span></div>
          <div class="wthumb wt2" data-v="2"><span>Forêt</span></div>
        </div>
      </div>
      <div class="set-group">
        <label>Animations</label>
        <div class="set-row"><div class="toggle" id="s-anim"></div><span id="s-anim-label"></span></div>
      </div>
    </div>`;
  const sync = () => {
    $$("#s-theme button", body).forEach(b => b.classList.toggle("on", (b.dataset.v === "dark") === settings.dark));
    $$("#s-accents .swatch", body).forEach(s => s.classList.toggle("on", s.dataset.v === settings.accent));
    $$("#s-walls .wthumb", body).forEach(w => w.classList.toggle("on", +w.dataset.v === settings.wall));
    $("#s-anim", body).classList.toggle("on", settings.anim);
    $("#s-anim-label", body).textContent = settings.anim ? "Activées" : "Désactivées";
  };
  $$("#s-theme button", body).forEach(b => b.addEventListener("click", () => { settings.dark = b.dataset.v === "dark"; applySettings(); sync(); }));
  const acc = $("#s-accents", body);
  [["#3b82f6", "Bleu"], ["#8b5cf6", "Violet"], ["#14b8a6", "Turquoise"], ["#f97316", "Orange"]].forEach(([c, n]) => {
    const s = document.createElement("div");
    s.className = "swatch"; s.style.background = c; s.dataset.v = c; s.title = n;
    s.addEventListener("click", () => { settings.accent = c; applySettings(); sync(); });
    acc.appendChild(s);
  });
  $$("#s-walls .wthumb", body).forEach(w => w.addEventListener("click", () => { settings.wall = +w.dataset.v; applySettings(); sync(); }));
  $("#s-anim", body).addEventListener("click", () => { settings.anim = !settings.anim; applySettings(); sync(); });
  sync();
}
function applySettings() {
  document.body.classList.toggle("light", !settings.dark);
  document.body.classList.toggle("no-anim", !settings.anim);
  document.body.dataset.wall = settings.wall;
  document.documentElement.style.setProperty("--accent", settings.accent);
}

/* --- À propos --- */
function buildAbout(body) {
  body.innerHTML = `
    <div class="about">
      <svg class="logo"><use href="#i-logo"/></svg>
      <h2>Powscrate OS</h2>
      <div class="ver">Prototype — aperçu web</div>
      <div class="spec">Démo dans le navigateur<br>Terminal et fichiers simulés<br>Bureau natif développé en C</div>
      <div class="tag">Léger. Rapide. Beau.</div>
      <div class="spec">Démarrage et consommation du système non encore mesurés.</div>
    </div>`;
}

/* ---------------- Toasts ---------------- */
let toastTimer;
function toast(title, text) {
  const t = $("#toast");
  $("b", t).textContent = title;
  $("span", t).textContent = text;
  t.classList.add("show");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove("show"), 3600);
}

/* ---------------- Menu contextuel ---------------- */
const ctx = $("#ctx");
document.addEventListener("contextmenu", e => {
  if (e.target.closest(".window") || e.target.closest("#taskbar") || e.target.closest("#start")) return;
  e.preventDefault();
  ctx.style.left = e.clientX + "px"; ctx.style.top = e.clientY + "px";
  ctx.classList.add("open");
});
document.addEventListener("click", e => {
  if (!e.target.closest("#ctx")) ctx.classList.remove("open");
  if (!e.target.closest("#start") && !e.target.closest("#tb-start")) toggleStart(false);
  if (!e.target.closest(".dicon")) $$(".dicon", desk).forEach(x => x.classList.remove("sel"));
});
$$("#ctx button").forEach(b => b.addEventListener("click", () => {
  ctx.classList.remove("open");
  if (b.dataset.act === "wall") { settings.wall = (settings.wall + 1) % 3; applySettings(); toast("Fond d'écran", "Fond d'écran modifié."); }
  if (b.dataset.act === "widgets") widgetsEl.classList.add("open");
  if (b.dataset.act === "about") openApp("about");
}));

/* ---------------- Clavier ---------------- */
document.addEventListener("keydown", e => {
  if (e.ctrlKey && e.code === "Space") { e.preventDefault(); toggleStart(); }
  if (e.key === "Meta") { e.preventDefault(); toggleStart(); }
  if (e.key === "Escape") { toggleStart(false); widgetsEl.classList.remove("open"); }
});

/* ---------------- Accueil ---------------- */
applySettings();
setTimeout(() => toast("Bienvenue sur Powscrate OS", "Ouvrez Flux avec Ctrl + Espace. Double-cliquez sur une icône pour lancer une application."), 600);
