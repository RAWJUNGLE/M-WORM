#!/usr/bin/env python3
"""Build docs/index.html: one file with a language choice (RU/EN), then two tabs --
the manual (iframe) and a firmware installer that flashes the embedded 1.5.1 package
itself over Web MIDI. The flashing libraries (web/fm1ports.js, fm1pkg.js, fm1ota.js)
are inlined verbatim (module syntax stripped, exactly as tools/make_site.py does);
nothing in them is changed. The package bytes come from the repository root m-worm.fwsc.
"""
import base64
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WEB = ROOT / "src" / "fm1-base" / "web"

PRODUCT = "FM-1_239300"
VERSION = "1.5.10"


def strip_module(src):
    """an ES module's text as plain script: no export, no import (to inline it in a page)"""
    src = re.sub(r"^export\s+", "", src, flags=re.M)
    return re.sub(r"^import .*?;\n", "", src, flags=re.M)


TEMPLATE = r"""<!doctype html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>M-WORM %%VERSION%%</title>
<link href="https://fonts.googleapis.com/css2?family=VT323&display=swap" rel="stylesheet">
<style>
:root{--bg:#0e0e0d;--bar:#151514;--card:#171716;--line:#2c2b27;--fg:#ecebe4;--mut:#9a988d;
  --acc:#e5f21c;--acc-d:rgba(229,242,28,.13);--bad:#ff7a5c;--ok:#7ee08a;
  --mono:ui-monospace,"SF Mono",Menlo,Consolas,monospace}
@media (prefers-color-scheme:light){
  :root{--bg:#f4f1ea;--bar:#fff;--card:#fff;--line:#d9d5c8;--fg:#1d1d1b;--mut:#6b6a63;
    --acc:#d9480f;--acc-d:rgba(217,72,15,.12);--bad:#b3261e;--ok:#1e7a34}}
*{box-sizing:border-box}
html,body{height:100%}
body{margin:0;background:var(--bg);color:var(--fg);height:100vh;height:100dvh;display:flex;flex-direction:column;
  font:16px/1.6 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;-webkit-font-smoothing:antialiased}
[hidden]{display:none!important}
a{color:inherit}
/* language choice */
#chooser{flex:1;display:grid;place-items:center;padding:24px;text-align:center}
#chooser h1{font:400 clamp(56px,14vw,110px)/1 'VT323',var(--mono);letter-spacing:.05em;margin:0 0 14px}
#chooser h1 span{color:var(--acc)}
#chooser p{color:var(--mut);margin:0 0 26px}
#chooser .langs{display:flex;gap:14px;justify-content:center;flex-wrap:wrap}
.big{appearance:none;cursor:pointer;font:inherit;font-weight:700;font-size:18px;min-width:190px;
  padding:16px 26px;border-radius:12px;border:1px solid var(--line);background:var(--card);color:var(--fg);transition:.15s}
.big:hover{border-color:var(--acc);background:var(--acc-d)}
#chooser .ver{margin-top:26px;font:400 12px/1 var(--mono);color:var(--mut);letter-spacing:.08em}
/* app bar */
.bar{flex:0 0 auto;display:flex;align-items:center;gap:16px;flex-wrap:wrap;
  padding:10px 16px;background:var(--bar);border-bottom:1px solid var(--line)}
.brand{font:400 24px/1 'VT323',var(--mono);letter-spacing:.04em;text-decoration:none}
.brand b{color:var(--acc);font-weight:400}
.brand small{font:400 11px/1 var(--mono);color:var(--mut);margin-left:6px}
.tabs{display:flex;gap:6px}
.tabs button{appearance:none;cursor:pointer;font:inherit;font-weight:600;padding:8px 16px;
  border-radius:8px;border:1px solid var(--line);background:transparent;color:var(--mut);transition:.15s}
.tabs button:hover{color:var(--fg)}
.tabs button.on{background:var(--acc-d);border-color:var(--acc);color:var(--acc)}
.spacer{flex:1 1 auto}
.langback{appearance:none;cursor:pointer;font:400 12px/1 var(--mono);color:var(--mut);
  background:none;border:0;border-bottom:1px solid transparent;padding:3px 0}
.langback:hover{color:var(--acc);border-color:currentColor}
.view{flex:1 1 auto;min-height:0;position:relative}
iframe.view-frame{position:absolute;inset:0;width:100%;height:100%;border:0;background:#fff}
/* flasher */
.scroll{position:absolute;inset:0;overflow:auto}
.flash-inner{max-width:620px;margin:0 auto;padding:36px 20px 60px}
.flash-inner h2{font-size:24px;margin:0 0 14px}
.flash-inner p{margin:0 0 14px}
.small{font-size:14px;color:var(--mut)}
#go{font:inherit;font-weight:700;font-size:17px;background:var(--acc);color:#101010;border:0;
  border-radius:999px;padding:13px 34px;cursor:pointer;margin:8px 0 4px}
#go:disabled{opacity:.45;cursor:default}
progress{width:100%;height:10px;margin:18px 0 6px;accent-color:var(--acc)}
#status{margin:6px 0;min-height:1.6em}
#alert{color:var(--bad);font-weight:600}
#log{color:var(--mut);font:12px/1.5 var(--mono);white-space:pre-wrap;max-height:180px;overflow:auto;
  border:1px solid var(--line);border-radius:8px;padding:10px 12px;background:var(--card)}
#log:empty{display:none}
.plain{background:none;border:0;color:var(--acc);font:inherit;cursor:pointer;padding:2px 6px;text-decoration:underline}
dialog{background:var(--card);color:var(--fg);border:1px solid var(--line);border-radius:14px;
  max-width:440px;padding:26px 28px}
dialog::backdrop{background:rgba(0,0,0,.55)}
dialog h3{margin:0 0 12px;font-size:19px}
dialog .row{display:flex;justify-content:flex-end;gap:10px;margin-top:22px}
dialog button{font:inherit;font-weight:700;border-radius:999px;padding:10px 22px;cursor:pointer;
  border:1px solid var(--line);background:transparent;color:var(--fg)}
dialog button.primary{background:var(--acc);border-color:var(--acc);color:#101010}
@media (max-width:640px){.bar{gap:10px;padding:8px 10px}.brand{font-size:20px}.brand small{display:none}}
</style>
</head>
<body>

<!-- language choice -->
<section id="chooser">
  <div>
    <h1>M<span>-</span>WORM</h1>
    <p data-t="choose">Выберите язык / Choose your language</p>
    <div class="langs">
      <button type="button" class="big" id="pick-ru" lang="ru">Русский</button>
      <button type="button" class="big" id="pick-en" lang="en">English</button>
    </div>
    <div class="ver">M-WORM %%VERSION%% · %%PRODUCT%%</div>
  </div>
</section>

<!-- app: two tabs -->
<div id="app" hidden style="display:flex;flex-direction:column;flex:1;min-height:0">
  <header class="bar">
    <a class="brand" href="#" onclick="return false">M<b>-</b>WORM<small>%%VERSION%%</small></a>
    <nav class="tabs" aria-label="M-WORM">
      <button type="button" data-tab="manual" id="tab-manual">Руководство</button>
      <button type="button" data-tab="flash" id="tab-flash">Прошивка</button>
    </nav>
    <span class="spacer"></span>
    <button type="button" class="langback" id="langback">Русский · English</button>
  </header>

  <main class="view" id="view-manual">
    <iframe class="view-frame" id="manual-frame" title="M-WORM manual" src="about:blank"
      allow="midi; fullscreen" loading="lazy"></iframe>
  </main>

  <main class="view" id="view-flash" hidden>
    <div class="scroll"><div class="flash-inner">
      <h2 id="f-title">Прошивка M-WORM 1.5.1</h2>
      <p id="f-intro">Подключите FM-1 по USB (нужен кабель для данных) и нажмите «Установить».
        Работает в Chrome или Edge; браузер один раз спросит разрешение на MIDI — разрешите его.</p>
      <p class="small" id="f-direct">Кабель подключайте напрямую к компьютеру, без хабов и адаптеров.</p>
      <p class="small" id="f-warn"><b>Не отключайте USB во время записи.</b></p>
      <p><button type="button" id="go" disabled>Установить</button></p>
      <label class="sr" for="bar" style="position:absolute;left:-9999px">Progress</label>
      <progress id="bar" max="100" value="0"></progress>
      <p id="status" role="status"></p>
      <p id="alert" role="alert"></p>
      <pre id="log"></pre>
      <div id="portpick" hidden>
        <h3 id="f-pickh">FM-1 под другим именем?</h3>
        <p class="small" id="f-pickwhy">Страница сама опрашивает только порты с обычными именами FM-1.
          Если ваш FM-1 в списке ниже — нажмите «Пробовать».</p>
        <ul id="portlist" class="small"></ul>
        <p id="pickstatus" role="status"></p>
      </div>
      <p class="small" id="f-pkg">%%PRODUCT%% · %%VERSION%%</p>
    </div></div>
  </main>
</div>

<dialog id="confirm" aria-labelledby="confirmh">
  <h3 id="confirmh">Установить M-WORM 1.5.1?</h3>
  <p id="confirmt">Прошивка в FM-1 будет заменена. Сохранённые паттерны и пресеты могут
    быть потеряны — сначала сохраните важное. Не отключайте кабель, пока страница не напишет «Готово».</p>
  <div class="row">
    <button type="button" id="confirmno">Отмена</button>
    <button type="button" class="primary" id="confirmgo">Установить</button>
  </div>
</dialog>

<script type="text/plain" id="fwsc-b64">%%B64%%</script>
<script>
/*__LIB__*/
</script>
<script>
(function(){
"use strict";
var PRODUCT = "%%PRODUCT%%", VERSION = "%%VERSION%%", SHA256 = "%%SHA256%%";
var STR = {
  ru: {
    manual: "Руководство", flash: "Прошивка",
    "f-title": "Прошивка M-WORM " + VERSION,
    "f-intro": "Подключите FM-1 по USB (нужен кабель для данных) и нажмите «Установить». Работает в Chrome или Edge; браузер один раз спросит разрешение на MIDI — разрешите его.",
    "f-direct": "Кабель подключайте напрямую к компьютеру, без хабов и адаптеров.",
    "f-warn": "<b>Не отключайте USB во время записи.</b>",
    go: "Установить",
    "f-pickh": "FM-1 под другим именем?",
    "f-pickwhy": "Страница сама опрашивает только порты с обычными именами FM-1. Если ваш FM-1 в списке ниже — нажмите «Пробовать».",
    confirmh: "Установить M-WORM " + VERSION + "?",
    confirmt: "Прошивка в FM-1 будет заменена. Сохранённые паттерны и пресеты могут быть потеряны — сначала сохраните важное. Не отключайте кабель, пока страница не напишет «Готово».",
    confirmno: "Отмена", confirmgo: "Установить",
    "f-pkg": PRODUCT + " · прошивка " + VERSION + " уже в этой странице — скачивать файл не нужно",
    start: "Запуск обновления…", verify: "Проверка", loader: "Загрузчик устройства…",
    write: "Запись прошивки", reboot: "Перезапуск", done: "Готово. FM-1 перезапущен с прошивкой " + PRODUCT + ".",
    notfound: "FM-1 не найден. Проверьте кабель (нужен кабель для данных), закройте другие приложения и вкладки, которые используют MIDI, и нажмите «Установить» ещё раз.",
    noloader: "Не появился загрузчик обновления. Переподключите USB и нажмите «Установить» ещё раз (устройство остаётся в режиме обновления до конца).",
    lost: "Связь с устройством потеряна. Переподключите USB и нажмите «Установить» ещё раз.",
    stopped: "Запись остановилась. Переподключите USB и нажмите «Установить» ещё раз.",
    noreturn: "Устройство не вернулось после записи. Выключите и включите FM-1.",
    mismatch: "Прошивка записана, но устройство сообщило другой идентификатор: ",
    model: "Это не то устройство: ",
    denied: "Нет доступа к MIDI. Разрешите доступ к MIDI в браузере и нажмите «Установить» ещё раз.",
    nomidi: "Этот браузер не поддерживает Web MIDI. Используйте Chrome или Edge на компьютере.",
    badpkg: "Встроенный пакет повреждён.",
    error: "Ошибка: ",
    leave: "Идёт запись прошивки. Дождитесь конца или закройте вкладку после остановки.",
    tryport: "Пробовать", pickwait: "Опрос порта…",
    picknone: "Порт {port} не ответил как FM-1.",
    pickok: "Порт {port}: это {id}. Теперь нажмите «Установить».",
    pickempty: "Других портов не видно."
  },
  en: {
    manual: "Manual", flash: "Firmware",
    "f-title": "Install M-WORM " + VERSION,
    "f-intro": "Connect the FM-1 by USB (a data cable) and press Install. It works in Chrome or Edge; the browser asks once to allow MIDI: allow it.",
    "f-direct": "Connect the USB cable directly to the computer, without hubs or adapters.",
    "f-warn": "<b>Do not unplug the USB cable while writing.</b>",
    go: "Install",
    "f-pickh": "Is the FM-1 under another name?",
    "f-pickwhy": "This page only asks ports with the usual FM-1 names by itself. If your FM-1 is in the list below, press Try.",
    confirmh: "Install M-WORM " + VERSION + "?",
    confirmt: "The firmware in the FM-1 will be replaced. Saved patterns and presets may be lost - save anything important first. Do not unplug the cable until the page says Done.",
    confirmno: "Cancel", confirmgo: "Install",
    "f-pkg": PRODUCT + " - firmware " + VERSION + " is embedded in this page, no file to download",
    start: "Starting the update…", verify: "Verifying", loader: "Device loader…",
    write: "Writing firmware", reboot: "Restarting",
    done: "Done. The FM-1 has restarted with firmware " + PRODUCT + ".",
    notfound: "FM-1 not found. Check the USB cable (a data cable), close other apps and browser tabs that use MIDI, and press Install again.",
    noloader: "The update loader did not appear. Replug the USB cable and press Install again (the device stays in update mode until it is finished).",
    lost: "The connection to the device was lost. Replug the USB cable and press Install again.",
    stopped: "Writing stopped. Replug the USB cable and press Install again.",
    noreturn: "The device did not come back after writing. Power-cycle the FM-1.",
    mismatch: "Written, but the device reports a different identity: ",
    model: "This is not the right device: ",
    denied: "No MIDI access. Allow MIDI in the browser and press Install again.",
    nomidi: "This browser has no Web MIDI. Use Chrome or Edge on a desktop.",
    badpkg: "The embedded package is damaged.",
    error: "Error: ",
    leave: "Firmware writing is in progress. Wait for it to finish.",
    tryport: "Try", pickwait: "Asking the port…",
    picknone: "Port {port} did not answer as an FM-1.",
    pickok: "Port {port}: this is {id}. Now press Install.",
    pickempty: "No other ports are visible."
  }
};
var MANUAL_SRC = { ru: "MANUAL_RU.html", en: "MANUAL_EN.html" };
var state = { lang: null, tab: "manual" };
var $ = function(id){ return document.getElementById(id); };
function t(k){ var s = STR[state.lang] || STR.ru; return (k in s) ? s[k] : k; }

function parseHash(){
  var h = (location.hash || "").replace(/^#\/?/, "").split("/");
  var lang = (h[0] === "ru" || h[0] === "en") ? h[0] : null;
  var tab = (h[1] === "manual" || h[1] === "flash") ? h[1] : null;
  if (lang) state.lang = lang;
  if (tab) state.tab = tab;
}
function render(push){
  var hasLang = !!state.lang;
  $("chooser").hidden = hasLang;
  $("app").hidden = !hasLang;
  if (!hasLang) { if (push) history.replaceState(null, "", "#"); return; }
  document.documentElement.lang = state.lang;
  document.title = "M-WORM " + VERSION + " - " + t(state.tab === "flash" ? "flash" : "manual");
  $("tab-manual").textContent = t("manual");
  $("tab-flash").textContent = t("flash");
  $("tab-manual").classList.toggle("on", state.tab === "manual");
  $("tab-flash").classList.toggle("on", state.tab === "flash");
  $("view-manual").hidden = state.tab !== "manual";
  $("view-flash").hidden = state.tab !== "flash";
  var frame = $("manual-frame"), src = MANUAL_SRC[state.lang];
  if (frame.getAttribute("src") !== src) frame.setAttribute("src", src);
  var ids = ["f-title","f-intro","f-direct","f-pickh","f-pickwhy","confirmh","confirmt","confirmno","confirmgo","f-pkg"];
  ids.forEach(function(id){ var el = $(id); if (el) el.innerHTML = t(id); });
  $("f-warn").innerHTML = t("f-warn");
  if (!$("go").disabled || !image) $("go").textContent = t("go");
  if (push) history.replaceState(null, "", "#" + state.lang + "/" + state.tab);
}
function go(lang, tab){
  if (lang) state.lang = lang;
  if (tab) state.tab = tab;
  render(true);
}
$("pick-ru").addEventListener("click", function(){ go("ru", state.tab); });
$("pick-en").addEventListener("click", function(){ go("en", state.tab); });
$("langback").addEventListener("click", function(){ state.lang = null; render(true); });
$("tab-manual").addEventListener("click", function(){ go(null, "manual"); });
$("tab-flash").addEventListener("click", function(){ go(null, "flash"); });
window.addEventListener("hashchange", function(){ parseHash(); render(false); });

/* ---- the flasher: libraries above (fm1ports/fm1pkg/fm1ota, verbatim) ---- */
var image = null, writing = false;
function say(text){ $("status").textContent = text; }
function sayK(k, extra){ say(t(k) + (extra ? " " + extra : "")); }
function sayPct(k, pct){ say(t(k) + " " + Math.round(pct) + "%"); }
function log(s){ var el = $("log"); el.textContent += s + "\n"; el.scrollTop = el.scrollHeight; }
window.addEventListener("beforeunload", function(e){ if (writing){ e.preventDefault(); e.returnValue = t("leave"); } });

(function loadPkg(){
  try {
    if (!window.productOf || !window.logicalImage) { sayK("badpkg"); return; }
    var b64 = $("fwsc-b64").textContent.replace(/\s+/g, "");
    var bin = atob(b64), pkg = new Uint8Array(bin.length);
    for (var i = 0; i < bin.length; i++) pkg[i] = bin.charCodeAt(i);
    if (productOf(pkg) !== PRODUCT){ sayK("badpkg"); return; }
    image = logicalImage(pkg);
    checkUfw(image);
    $("go").disabled = false;
    $("go").textContent = t("go");
    say("M-WORM " + VERSION + " · " + PRODUCT);
  } catch (e){ sayK("badpkg"); }
})();

/* ports the user picked although their names are none of the usual ones (Try) */
var PICKED = "fm1-ports", picked = [];
try { picked = JSON.parse(localStorage.getItem(PICKED) || "[]").filter(function(x){ return typeof x === "string"; }); } catch (_) {}
function updater(midi, lg){ var up = new Updater(midi, lg); picked.forEach(function(n){ up.allow(n); }); return up; }
function remember(names){
  var add = (names || []).filter(function(n){ return picked.indexOf(n) < 0; });
  if (!add.length) return;
  picked.push.apply(picked, add);
  try { localStorage.setItem(PICKED, JSON.stringify(picked)); } catch (_) {}
}
function showPorts(midi){
  var up = updater(midi);
  var names = up.ports().filter(function(n){ return !up.askable(n); });
  var list = $("portlist");
  list.replaceChildren.apply(list, names.map(function(n){
    var li = document.createElement("li");
    var b = document.createElement("button");
    b.type = "button"; b.className = "plain"; b.textContent = t("tryport");
    b.setAttribute("aria-label", t("tryport") + ": " + n);
    b.addEventListener("click", function(){ tryPort(midi, n, b); });
    li.appendChild(document.createTextNode(n + " "));
    li.appendChild(b);
    return li;
  }));
  if (!names.length){ var li = document.createElement("li"); li.textContent = t("pickempty"); list.appendChild(li); }
  $("portpick").hidden = false;
}
async function tryPort(midi, name, button){
  if (writing) return;
  button.disabled = true;
  $("pickstatus").textContent = t("pickwait");
  var id = null;
  try { id = await updater(midi).probe(name); } catch (_) {}
  button.disabled = false;
  if (!id){ $("pickstatus").textContent = t("picknone").replace("{port}", name); return; }
  if (picked.indexOf(name) < 0) picked.push(name);
  try { localStorage.setItem(PICKED, JSON.stringify(picked)); } catch (_) {}
  showPorts(midi);
  $("pickstatus").textContent = t("pickok").replace("{port}", name).replace("{id}", id.text);
}

function confirmed(){
  var d = $("confirm");
  d.returnValue = "";
  if (typeof d.showModal === "function") d.showModal();
  else return Promise.resolve(window.confirm(t("confirmh")));
  return new Promise(function(r){ d.addEventListener("close", function(){ r(d.returnValue === "go"); }, { once: true }); });
}
$("confirmgo").addEventListener("click", function(){ $("confirm").returnValue = "go"; $("confirm").close(); });
$("confirmno").addEventListener("click", function(){ $("confirm").returnValue = ""; $("confirm").close(); });

async function run(){
  if (!image || writing) return;
  if (!(await confirmed())) return;
  $("alert").textContent = "";
  if (!navigator.requestMIDIAccess){ sayK("nomidi"); return; }
  var midi;
  try { midi = await navigator.requestMIDIAccess({ sysex: true }); }
  catch (e){ sayK("denied"); return; }
  writing = true;
  $("portpick").hidden = true;
  $("go").disabled = true;
  $("log").textContent = "";
  var up = null;
  try {
    up = updater(midi, log);
    var ent = ufwEntries(image), fl = ent[0], ldr = ent[100];
    var CHECK = 0x400 + 0x400 + (ldr ? ldr.len - 0x20 : 0);
    var WRITE = fl && fl.len > 0x4000 && fl.len <= 0x100000 ? 0x400 + 0x20 + fl.len + (fl.len - 0x4000) : image.length;
    var total = CHECK + WRITE;
    var step = function(k, a, b){
      log(k + " " + (a == null ? "" : a));
      if (k === "start") sayK("start");
      else if (k === "verify"){ $("bar").value = (Math.min(b, CHECK) / total) * 100; sayPct("verify", $("bar").value); }
      else if (k === "loader") sayK("loader");
      else if (k === "write"){ $("bar").value = Math.min(99, ((CHECK + b) / total) * 100); sayPct("write", $("bar").value); }
      else if (k === "reboot") sayK("reboot");
      else if (k === "done"){ $("bar").value = 100; sayK("done"); }
    };
    var ota = await up.find(function(id){ return /^ota-/i.test(id.model); });
    if (ota){
      ota.link.close();
      var done = await up.resume(image, step, PRODUCT);
      if (!done) sayK("stopped");
    } else {
      await up.install(image, PRODUCT, step, SHA256);
    }
  } catch (e){
    var code = e && e.code;
    if (code === "open" && e.detail)
      $("alert").textContent = e.detail;
    else if (["notfound","noloader","lost","stopped","noreturn","mismatch","model"].indexOf(code) >= 0)
      $("alert").textContent = t(code) + (e.detail || (e.message || "")) + ""; 
    else
      $("alert").textContent = t("error") + (e && e.message);
    log(String((e && e.stack) || e));
    if (code === "notfound") showPorts(midi);
  } finally {
    remember(up ? up.answered : []);
    writing = false;
    $("go").disabled = !image;
  }
}
$("go").addEventListener("click", run);

parseHash();
render(true);
if (!state.lang) document.title = "M-WORM " + VERSION;
})();
</script>
</body>
</html>
"""


def main():
    pkg_path = ROOT / "m-worm.fwsc"
    raw = pkg_path.read_bytes()
    sha = hashlib.sha256(raw).hexdigest()
    if sha != "014c7f0c15c936e769bc76be07bb9a36de9228025269ac15b78f7da070f5b270":
        print(f"warning: {pkg_path} sha256 is {sha}, expected the 1.5.1 package", file=sys.stderr)
    lib = "\n".join(strip_module((WEB / f).read_text(encoding="utf-8"))
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    if "</script" in lib.lower():
        raise SystemExit("library contains </script>: cannot inline verbatim")
    html = (TEMPLATE
            .replace("/*__LIB__*/", lib)
            .replace("%%PRODUCT%%", PRODUCT)
            .replace("%%VERSION%%", VERSION)
            .replace("%%SHA256%%", sha)
            .replace("%%B64%%", base64.b64encode(raw).decode()))
    for tok in ("%%", "__LIB__"):
        if tok in html:
            raise SystemExit(f"unreplaced token {tok!r} left in output")
    out = ROOT / "docs" / "index.html"
    out.write_text(html, encoding="utf-8")
    print(f"{out}: {len(html)} bytes (package {len(raw)} B, sha256 {sha[:12]}…)")


if __name__ == "__main__":
    main()
