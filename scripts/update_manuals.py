#!/usr/bin/env python3
"""Bring docs/MANUAL_RU.html and docs/MANUAL_EN.html to 1.5.

The pages are maintained as self-contained HTML: the text lives in the file and
the screenshots are inlined from screenshots/ as base64. This script adds the
1.5 additions inside the existing sections (new UI, mutes, EUCLID, live record,
copy/paste/clear, transient, VU meters, drum LED fix), bumps the visible version
and re-inlines every image.

Owner's rules (AGENTS.md): release-notes sections ("What's new in X" /
"Что нового в X") are BANNED in the manuals — this script strips any such
section and nav link it finds. The #ui section ("Экран 1.5" / "The 1.5 screen")
was removed by the owner (duplicated info) and is stripped here too; the cheat
sheet (#cheat) is the first section.

    scripts/update_manuals.py

Safe to run again: text is inserted only when its marker is missing, and the
image inliner always rebuilds the data URI from screenshots/.
"""
import base64
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
SHOTS = ROOT / "screenshots"

CSS_EXTRA = ".ver{margin-top:18px;font-weight:700;color:#000}\ntable.keys{width:100%;border-collapse:separate;border-spacing:0 6px;margin:4px 0 14px}table.keys td{padding:7px 12px;background:var(--code);border:0}table.keys td:first-child{width:210px;border-radius:8px 0 0 8px;white-space:nowrap}table.keys td:last-child{border-radius:0 8px 8px 0;font-size:15px}table.keys kbd{font-size:.95em}\nsection header{justify-content:flex-start}section header h2{margin-left:12px}\n@page{margin:12mm}\n@media print{body{background:#fff}nav{display:none}.hero{background:#fff;color:#000;border-bottom:2px solid #000}.hero img{display:block}.hero h1 span{color:#000}.wrap{display:block;max-width:none}section{break-inside:auto;border:0;padding:0 0 10px;margin:0 0 16px;background:transparent}h2,h3{break-after:avoid}p,li{orphans:3;widows:3}figure,.shots,table.keys{break-inside:avoid}.shots img{width:100%;height:auto}img{max-width:100%}}\n"

RU = {
    "title": "M-WORM — руководство пользователя 1.6.2",
    "hero_old": "Руководство пользователя грувбокса на базе M-VAVE FM-1: синтез, секвенсор, эффекты, MIDI и USB.",
    "hero_new": "",
    "ver": "Версия 1.6.2 · 24 декабря 2026",
    "nav_old": '<a href="#cheat">Шпаргалка</a>',
    "nav_new": '<a href="#cheat">Шпаргалка</a>',
    # Cheat sheet body (owner rewrite, 2026-12-16): full section content after the header.
    # apply() rewrites the whole #cheat body from this block every run, so edit HERE, not in the HTML.
    "cheat_html": """<p>При включении устройство работает как синтезатор: ноты играют с белых клавиш, секвенсор молчит. Короткое нажатие <kbd>REC</kbd> открывает редактирование секвенсора; в целом логика работы повторяет Elektron Digitone.</p>
<h3>Редакторы звука</h3>
<table class="keys">
<tr><td><kbd>OP1</kbd></td><td>Редактор ноты (ШАГИ)</td></tr>
<tr><td><kbd>OP2</kbd></td><td>Осциллятор / алгоритм</td></tr>
<tr><td><kbd>OP3</kbd></td><td>Усилитель (+ Sends)</td></tr>
<tr><td><kbd>OP4</kbd></td><td>Фильтр</td></tr>
<tr><td><kbd>ENV</kbd></td><td>Огибающие усилителей</td></tr>
<tr><td><kbd>LFO</kbd></td><td>4 ЛФО на канал</td></tr>
<tr><td><kbd>FX</kbd></td><td>Редактор эффектов (Delay · Reverb · Chorus)</td></tr>
</table>
<h3>Секвенсор и дорожки</h3>
<table class="keys">
<tr><td><kbd>REC</kbd></td><td>Режим редактирования секвенсора</td></tr>
<tr><td><kbd>SEL</kbd></td><td>Выбор дорожки</td></tr>
<tr><td><kbd>ARP</kbd></td><td>Редактор арпеджиатора</td></tr>
<tr><td><kbd>SEQ</kbd></td><td>Редактор секвенсора</td></tr>
<tr><td><kbd>EDIT</kbd></td><td>Вне REC: коротко — паттерн, удержание 2 с — банк; в REC — Trig Condition</td></tr>
</table>
<h3>Сохранение и глобальное</h3>
<table class="keys">
<tr><td><kbd>SAVE</kbd></td><td>Сохранить паттерн · удержание — пресет · GLO + SAVE — банк</td></tr>
<tr><td><kbd>GLO</kbd></td><td>Настройки (удержание — страницы на белых клавишах)</td></tr>
<tr><td><kbd>HOME+PLAY</kbd></td><td>Темп и метроном</td></tr>
</table>
<h3>Действия одной кнопкой</h3>
<table class="keys">
<tr><td><kbd>OCT +/−</kbd></td><td>ДА / НЕТ</td></tr>
<tr><td><kbd>REC (удержание, не в режиме секвенсора)</kbd></td><td>Запись на лету</td></tr>
<tr><td><kbd>OP6</kbd></td><td>Копировать</td></tr>
<tr><td><kbd>PIT</kbd></td><td>Вставить</td></tr>
<tr><td><kbd>GLO2</kbd></td><td>Очистить</td></tr>
<tr><td><kbd>HOME+шаг</kbd></td><td>MUTE дорожки</td></tr>
</table>
<p>Четыре энкодера K1–K4 управляют параметрами, показанными на экране. Подтверждение — <kbd>OCT +</kbd>, отмена — <kbd>OCT −</kbd>.</p>""",
    # #rec body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    # #osc body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "osc_html": """<p><kbd>OP2</kbd> открывает редактирование осциллятора. Ручкой <b>ALGORITHM</b> (энкодер SELECT) выбирается движок — устройство предлагает подтвердить действие: <kbd>OCT +</kbd> — ДА, <kbd>OCT −</kbd> — НЕТ.</p>
<div class="shots"><figure><img alt="17_ALGORITHM_tab1" width="240" height="240"><figcaption>Выбор алгоритма: Virtual Analog · FM · Wavetable · FM-DRUM · MD</figcaption></figure><figure><img alt="01_OSC_tab1" width="240" height="240"><figcaption>OSC1 VA, страница 1/4</figcaption></figure></div>
<h3>VA — виртуальный аналог</h3>
<ul>
<li><b>K1</b> — тип волны (SIN, TRI, SAW, SQR, PLS, NOI).</li>
<li><b>K2</b> — ширина импульса PW; ручка появляется только у волны PLS (у остальных волн её нет).</li>
<li><b>K3</b> — строй (TUNE).</li>
<li><b>K4</b> — октава (OCT).</li>
</ul>
<p>Удержание <kbd>OP2</kbd> + белая клавиша переключает страницы. У VA их четыре: страницы 1–2 — OSC1, страницы 3–4 — OSC2 тем же набором ручек.</p>
<div class="shots"><figure><img alt="01_OSC_tab1" width="240" height="240"><figcaption>Страница 1 — OSC1: WAVE · PW · TUNE · OCT</figcaption></figure><figure><img alt="01_OSC_tab2" width="240" height="240"><figcaption>Страница 2 — OSC1 доп.: DETUNE · SUB · PITCH · LEVEL</figcaption></figure><figure><img alt="01_OSC_tab3" width="240" height="240"><figcaption>Страница 3 — OSC2: WAVE · PW · TUNE · OCT</figcaption></figure><figure><img alt="01_OSC_tab4" width="240" height="240"><figcaption>Страница 4 — OSC2 доп.: DETUNE · SUB · PITCH · LEVEL</figcaption></figure></div>
<p><b>Вторая страница</b> — дополнительные настройки того же осциллятора:</p>
<ul>
<li><b>K1</b> DETUNE — расстройка.</li>
<li><b>K2</b> SUB — саб-осциллятор.</li>
<li><b>K3</b> PITCH — высота.</li>
<li><b>K4</b> LEVEL — уровень.</li>
</ul>
<h3>FM</h3>
<p>FM построен на алгоритме Elektron Digitone и работает приблизительно так же. Вместо двух осцилляторов здесь четыре оператора — <b>C</b> (несущий), <b>A</b>, <b>B1</b> и <b>B2</b> (модуляторы); алгоритм задаёт, кто кого модулирует и кто выходит в звук. Страниц семь.</p>
<div class="shots"><figure><img alt="09_FM_tab1" width="240" height="240"><figcaption>FM, страница 1/7: ALGO · RAT C · RAT A · RAT B</figcaption></figure></div>
<p><b>Страница 1 (FM ALGO).</b> Операторы C, A и B1/B2 стоят на фиксированных частотах относительно ноты:</p>
<ul>
<li><b>K1</b> ALGO — алгоритм FM (1–8): топология операторов, кто кого модулирует.</li>
<li><b>K2</b> RAT C — соотношение несущего оператора C.</li>
<li><b>K3</b> RAT A — соотношение оператора A.</li>
<li><b>K4</b> RAT B — пара соотношений операторов B1:B2.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab2" width="240" height="240"><figcaption>Страница 2/7: HARM · DTUN · FDBK · MIX</figcaption></figure></div>
<p><b>Страница 2 (FM HARM).</b></p>
<ul>
<li><b>K1</b> HARM — гармоники: минус — форма волны несущего C, плюс — операторов A и B1; от чистого синуса в центре через пилу (справа) и прямоугольник к «колоколу» (слева).</li>
<li><b>K2</b> DTUN — расстройка операторов A и B2 (до ~64 едва заметна, дальше сильнее).</li>
<li><b>K3</b> FDBK — обратная связь оператора с FDBK по алгоритму.</li>
<li><b>K4</b> MIX — кроссфейд между выходами X и Y (на экране — пара чисел, например 60:40).</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab3" width="240" height="240"><figcaption>Страница 3/7: OFS C · OFS A · OF B1 · OF B2</figcaption></figure></div>
<p><b>Страница 3 (FM OFFS).</b> Тонкие смещения соотношений (шаг 1/16) для «нелинейной» настройки тембра поверх RAT:</p>
<ul>
<li><b>K1</b> OFS C — смещение соотношения C.</li>
<li><b>K2</b> OFS A — смещение соотношения A.</li>
<li><b>K3</b> OF B1 — смещение соотношения B1.</li>
<li><b>K4</b> OF B2 — смещение соотношения B2.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab4" width="240" height="240"><figcaption>Страница 4/7: ATK A · DEC A · END A · LEV A</figcaption></figure></div>
<p><b>Страница 4 (FM ENV A)</b> — огибающая оператора A:</p>
<ul>
<li><b>K1</b> ATK A — атака.</li>
<li><b>K2</b> DEC A — спад.</li>
<li><b>K3</b> END A — конечный уровень.</li>
<li><b>K4</b> LEV A — уровень оператора A.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab5" width="240" height="240"><figcaption>Страница 5/7: ATK B · DEC B · END B · LEV B</figcaption></figure></div>
<p><b>Страница 5 (FM ENV B)</b> — огибающая оператора B тем же набором. У оператора C огибающей нет — он несущий:</p>
<ul>
<li><b>K1</b> ATK B — атака.</li>
<li><b>K2</b> DEC B — спад.</li>
<li><b>K3</b> END B — конечный уровень.</li>
<li><b>K4</b> LEV B — морфит уровень B1↔B2: до 43 растёт B1, 43–85 — кроссфейд, дальше только B2.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab6" width="240" height="240"><figcaption>Страница 6/7: DEL A · TRG A · RST A · PHRT</figcaption></figure></div>
<p><b>Страница 6 (FM TRG A).</b> Триггеры оператора A:</p>
<ul>
<li><b>K1</b> DEL A — задержка запуска.</li>
<li><b>K2</b> TRG A — режим огибающей: ON — triggered (атака → спад в END сразу), OFF — gated (sustain на уровне LEV, спад в END после отпускания ноты).</li>
<li><b>K3</b> RST A — сброс огибающей при ретриггере: ON — с нуля, OFF — атака от текущего уровня.</li>
<li><b>K4</b> PHRT — сброс фазы при триггере: OFF / ALL / C / AB / A+B2.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab7" width="240" height="240"><figcaption>Страница 7/7: DEL B · TRG B · RST B</figcaption></figure></div>
<p><b>Страница 7 (FM TRG B).</b> Триггеры оператора B:</p>
<ul>
<li><b>K1</b> DEL B — задержка запуска.</li>
<li><b>K2</b> TRG B — режим огибающей: ON — triggered (атака → спад в END сразу), OFF — gated (sustain на уровне LEV, спад в END после отпускания ноты).</li>
<li><b>K3</b> RST B — сброс огибающей при ретриггере: ON — с нуля, OFF — атака от текущего уровня.</li>
</ul>
<h3>WT — табличная волна</h3>
<div class="shots"><figure><img alt="01_OSC_WT_tab1" width="240" height="240"><figcaption>WT, страница 1 (OSC1): TABLE · POS · TUNE · OCT (пунктир — исходная форма)</figcaption></figure></div>
<p>Таблично-волновой движок: осциллятор читает записанные кадры волны, а не синтезирует форму на лету. Страниц две: страница 1 — OSC1, страница 2 — OSC2, набор ручек тот же.</p>
<ul>
<li><b>K1</b> TABLE — таблица волны.</li>
<li><b>K2</b> POS — позиция внутри таблицы.</li>
<li><b>K3</b> TUNE — строй.</li>
<li><b>K4</b> OCT — октава.</li>
</ul>
<p>Таблицы делятся на два вида. У <b>MAIN</b> в таблице 64 кадра: POS показывает номер кадра (например, 32/64) — вы листаете кадры по порядку. У <b>USER/LIB</b> кадр один (записанный цикл): POS работает как BEND в процентах — изгиб формы внутри цикла. Исходная форма на экране рисуется пунктиром, текущая — сплошной линией.</p>
""",
    "drums_html": """<p>Ударный движок занимает дорожку целиком. Страниц три; на каждой свои четыре ручки <b>K1–K4</b> (нумерация ручек на экране одна и та же на любой странице). Удержание <kbd>OP2</kbd> + белая клавиша переключает страницы, подписи ручек меняются под выбранную модель; вверху экрана — имя движка, модель и кривая спада с подписью DECAY. <b>K1</b> на стр. 1 — MODEL: смена загружает заводские значения ручек (с зажатым шагом — p-lock без загрузки). Ниже каждая модель показана всеми тремя страницами.</p>
<p><b>FM-DRUM</b> — двухоператорный ФМ с обратной связью, 7 моделей. Общие: <b>DEC</b> — спад, <b>TUNE</b> — строй ±12, <b>HPF</b> — ФВЧ (OFF…12 кГц).</p>
<div class="shots"><figure><img alt="drum_fd_bd_tab1" width="240" height="240"><figcaption>BD, страница 1/3</figcaption></figure></div>
<p><b>BD — бочка, стр. 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — частота тона</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> MFRQ — частота модулятора</li></ul>
<div class="shots"><figure><img alt="drum_fd_bd_tab2" width="240" height="240"><figcaption>BD, страница 2/3</figcaption></figure></div>
<p><b>BD, стр. 2:</b></p>
<ul><li><b>K1</b> MDPT — глубина модуляции</li><li><b>K2</b> MDEC — спад модулятора</li><li><b>K3</b> MFB — ОС модулятора</li><li><b>K4</b> FENV — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_fd_bd_tab3" width="240" height="240"><figcaption>BD, страница 3/3</figcaption></figure></div>
<p><b>BD, стр. 3:</b></p>
<ul><li><b>K1</b> FDEC — спад питча</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_sd_tab1" width="240" height="240"><figcaption>SD, страница 1/3</figcaption></figure></div>
<p><b>SD — малый барабан, стр. 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — частота тона</li><li><b>K3</b> DEC — спад тона</li><li><b>K4</b> MFRQ — частота модулятора</li></ul>
<div class="shots"><figure><img alt="drum_fd_sd_tab2" width="240" height="240"><figcaption>SD, страница 2/3</figcaption></figure></div>
<p><b>SD, стр. 2:</b></p>
<ul><li><b>K1</b> MDPT — глубина модуляции</li><li><b>K2</b> MDEC — спад модулятора</li><li><b>K3</b> NOIS — шум</li><li><b>K4</b> NDEC — спад шума</li></ul>
<div class="shots"><figure><img alt="drum_fd_sd_tab3" width="240" height="240"><figcaption>SD, страница 3/3</figcaption></figure></div>
<p><b>SD, стр. 3:</b></p>
<ul><li><b>K1</b> NHPF — ФВЧ шума</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_tom_tab1" width="240" height="240"><figcaption>TOM, страница 1/3</figcaption></figure></div>
<p><b>TOM — том, стр. 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — частота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> MFRQ — частота модулятора</li></ul>
<div class="shots"><figure><img alt="drum_fd_tom_tab2" width="240" height="240"><figcaption>TOM, страница 2/3</figcaption></figure></div>
<p><b>TOM, стр. 2:</b></p>
<ul><li><b>K1</b> MDPT — глубина</li><li><b>K2</b> MDEC — спад модулятора</li><li><b>K3</b> FENV — питч на атаке</li><li><b>K4</b> FDEC — спад питча</li></ul>
<div class="shots"><figure><img alt="drum_fd_tom_tab3" width="240" height="240"><figcaption>TOM, страница 3/3</figcaption></figure></div>
<p><b>TOM, стр. 3:</b></p>
<ul><li><b>K1</b> PHAS — фаза старта</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_clap_tab1" width="240" height="240"><figcaption>CLAP, страница 1/3</figcaption></figure></div>
<p><b>CLAP — хлопок, стр. 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — частота</li><li><b>K3</b> MFRQ — частота модулятора</li><li><b>K4</b> MDPT — глубина</li></ul>
<div class="shots"><figure><img alt="drum_fd_clap_tab2" width="240" height="240"><figcaption>CLAP, страница 2/3</figcaption></figure></div>
<p><b>CLAP, стр. 2:</b></p>
<ul><li><b>K1</b> MDEC — спад модулятора</li><li><b>K2</b> PDEC — спад ударов</li><li><b>K3</b> DEC — спад последнего (кривая на экране)</li><li><b>K4</b> NUM — число ударов 1–6</li></ul>
<div class="shots"><figure><img alt="drum_fd_clap_tab3" width="240" height="240"><figcaption>CLAP, страница 3/3</figcaption></figure></div>
<p><b>CLAP, стр. 3:</b></p>
<ul><li><b>K1</b> SPRD — интервал</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_rim_tab1" width="240" height="240"><figcaption>RIM, страница 1/3</figcaption></figure></div>
<p><b>RIM — обод, стр. 1</b> (две ноты A и B):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FRQB — частота B</li><li><b>K3</b> DECB — спад B</li><li><b>K4</b> MDPB — глубина B</li></ul>
<div class="shots"><figure><img alt="drum_fd_rim_tab2" width="240" height="240"><figcaption>RIM, страница 2/3</figcaption></figure></div>
<p><b>RIM, стр. 2:</b></p>
<ul><li><b>K1</b> FRQA — частота A</li><li><b>K2</b> DECA — спад A (кривая на экране)</li><li><b>K3</b> MDPA — глубина A</li><li><b>K4</b> LEVA — уровень A</li></ul>
<div class="shots"><figure><img alt="drum_fd_rim_tab3" width="240" height="240"><figcaption>RIM, страница 3/3</figcaption></figure></div>
<p><b>RIM, стр. 3:</b></p>
<ul><li><b>K1</b> MDEC — спад модулятора</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_cowb_tab1" width="240" height="240"><figcaption>COWB, страница 1/3</figcaption></figure></div>
<p><b>COWB — ковбелл, стр. 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — частота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> MFRQ — частота модулятора</li></ul>
<div class="shots"><figure><img alt="drum_fd_cowb_tab2" width="240" height="240"><figcaption>COWB, страница 2/3</figcaption></figure></div>
<p><b>COWB, стр. 2:</b></p>
<ul><li><b>K1</b> MDPT — глубина</li><li><b>K2</b> MDEC — спад модулятора</li><li><b>K3</b> FB — ОС несущих</li><li><b>K4</b> SHRP — звонкость</li></ul>
<div class="shots"><figure><img alt="drum_fd_cowb_tab3" width="240" height="240"><figcaption>COWB, страница 3/3</figcaption></figure></div>
<p><b>COWB, стр. 3:</b></p>
<ul><li><b>K1</b> DETN — расстройка</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_cymb_tab1" width="240" height="240"><figcaption>CYMB, страница 1/3</figcaption></figure></div>
<p><b>CYMB — тарелка, стр. 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — частота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> MFRQ — частота модулятора</li></ul>
<div class="shots"><figure><img alt="drum_fd_cymb_tab2" width="240" height="240"><figcaption>CYMB, страница 2/3</figcaption></figure></div>
<p><b>CYMB, стр. 2:</b></p>
<ul><li><b>K1</b> MDPT — глубина</li><li><b>K2</b> MDEC — спад модулятора</li><li><b>K3</b> FB — ОС несущих</li><li><b>K4</b> SAT — насыщение</li></ul>
<div class="shots"><figure><img alt="drum_fd_cymb_tab3" width="240" height="240"><figcaption>CYMB, страница 3/3</figcaption></figure></div>
<p><b>CYMB, стр. 3</b> (ФВЧ двухзвенный):</p>
<ul><li><b>K1</b> SPRD — расстройка пар</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<p><b>MD</b> — 12 моделей в духе Elektron Machinedrum TRX / TR-808. Общие: <b>DEC</b> — спад, <b>TUNE</b> — строй ±12, <b>HPF</b> — ФВЧ, <b>CLIP</b> — клиппинг.</p>
<div class="shots"><figure><img alt="drum_md_bd_tab1" width="240" height="240"><figcaption>MD BD, страница 1/3</figcaption></figure></div>
<p><b>MD BD — бочка, стр. 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — высота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> RAMP — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_bd_tab2" width="240" height="240"><figcaption>MD BD, страница 2/3</figcaption></figure></div>
<p><b>MD BD, стр. 2:</b></p>
<ul><li><b>K1</b> RDEC — спад питча</li><li><b>K2</b> STRT — шум на атаке</li><li><b>K3</b> NOIS — шум</li><li><b>K4</b> HARM — гармоники</li></ul>
<div class="shots"><figure><img alt="drum_md_bd_tab3" width="240" height="240"><figcaption>MD BD, страница 3/3</figcaption></figure></div>
<p><b>MD BD, стр. 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_sd_tab1" width="240" height="240"><figcaption>MD SD, страница 1/3</figcaption></figure></div>
<p><b>MD SD — малый барабан, стр. 1</b> (тон-синтез):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — высота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> SNAP — щелчок на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_sd_tab2" width="240" height="240"><figcaption>MD SD, страница 2/3</figcaption></figure></div>
<p><b>MD SD, стр. 2:</b></p>
<ul><li><b>K1</b> NOIS — шум</li><li><b>K2</b> TONE — баланс синусов</li><li><b>K3</b> TUNE — октава 2-го синуса</li><li><b>K4</b> BUMP — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_sd_tab3" width="240" height="240"><figcaption>MD SD, страница 3/3</figcaption></figure></div>
<p><b>MD SD, стр. 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_xt_tab1" width="240" height="240"><figcaption>MD XT, страница 1/3</figcaption></figure></div>
<p><b>MD XT — том, стр. 1</b> (тон-синтез):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — высота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> SNAP — щелчок на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_xt_tab2" width="240" height="240"><figcaption>MD XT, страница 2/3</figcaption></figure></div>
<p><b>MD XT, стр. 2:</b></p>
<ul><li><b>K1</b> NOIS — шум</li><li><b>K2</b> TONE — баланс синусов</li><li><b>K3</b> TUNE — октава 2-го синуса</li><li><b>K4</b> BUMP — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_xt_tab3" width="240" height="240"><figcaption>MD XT, страница 3/3</figcaption></figure></div>
<p><b>MD XT, стр. 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_xc_tab1" width="240" height="240"><figcaption>MD XC, страница 1/3</figcaption></figure></div>
<p><b>MD XC — том, стр. 1</b> (тон-синтез):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — высота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> SNAP — щелчок на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_xc_tab2" width="240" height="240"><figcaption>MD XC, страница 2/3</figcaption></figure></div>
<p><b>MD XC, стр. 2:</b></p>
<ul><li><b>K1</b> NOIS — шум</li><li><b>K2</b> TONE — баланс синусов</li><li><b>K3</b> TUNE — октава 2-го синуса</li><li><b>K4</b> BUMP — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_xc_tab3" width="240" height="240"><figcaption>MD XC, страница 3/3</figcaption></figure></div>
<p><b>MD XC, стр. 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_rs_tab1" width="240" height="240"><figcaption>MD RS, страница 1/3</figcaption></figure></div>
<p><b>MD RS — римшот, стр. 1</b> (тон-синтез):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — высота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> SNAP — щелчок на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_rs_tab2" width="240" height="240"><figcaption>MD RS, страница 2/3</figcaption></figure></div>
<p><b>MD RS, стр. 2:</b></p>
<ul><li><b>K1</b> NOIS — шум</li><li><b>K2</b> TONE — баланс синусов</li><li><b>K3</b> TUNE — октава 2-го синуса</li><li><b>K4</b> BUMP — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_rs_tab3" width="240" height="240"><figcaption>MD RS, страница 3/3</figcaption></figure></div>
<p><b>MD RS, стр. 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cp_tab1" width="240" height="240"><figcaption>MD CP, страница 1/3</figcaption></figure></div>
<p><b>MD CP — клап-металл, стр. 1</b> (металл/шум):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — интервал всплесков</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> LFP — ФНЧ металла</li></ul>
<div class="shots"><figure><img alt="drum_md_cp_tab2" width="240" height="240"><figcaption>MD CP, страница 2/3</figcaption></figure></div>
<p><b>MD CP, стр. 2:</b></p>
<ul><li><b>K1</b> HPF — ФВЧ шума</li><li><b>K2</b> PEAK — резонанс ФНЧ</li><li><b>K3</b> MTAL — металл/шум</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_cp_tab3" width="240" height="240"><figcaption>MD CP, страница 3/3</figcaption></figure></div>
<p><b>MD CP, стр. 3:</b></p>
<ul><li><b>K1</b> — нет</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cl_tab1" width="240" height="240"><figcaption>MD CL, страница 1/3</figcaption></figure></div>
<p><b>MD CL — клаве, стр. 1</b> (тон-синтез):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — высота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> SNAP — щелчок на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_cl_tab2" width="240" height="240"><figcaption>MD CL, страница 2/3</figcaption></figure></div>
<p><b>MD CL, стр. 2:</b></p>
<ul><li><b>K1</b> NOIS — шум</li><li><b>K2</b> TONE — баланс синусов</li><li><b>K3</b> TUNE — октава 2-го синуса</li><li><b>K4</b> BUMP — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_cl_tab3" width="240" height="240"><figcaption>MD CL, страница 3/3</figcaption></figure></div>
<p><b>MD CL, стр. 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cb_tab1" width="240" height="240"><figcaption>MD CB, страница 1/3</figcaption></figure></div>
<p><b>MD CB — ковбелл, стр. 1</b> (тон-синтез):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — высота</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> SNAP — щелчок на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_cb_tab2" width="240" height="240"><figcaption>MD CB, страница 2/3</figcaption></figure></div>
<p><b>MD CB, стр. 2:</b></p>
<ul><li><b>K1</b> NOIS — шум</li><li><b>K2</b> TONE — баланс синусов</li><li><b>K3</b> TUNE — октава 2-го синуса</li><li><b>K4</b> BUMP — питч на атаке</li></ul>
<div class="shots"><figure><img alt="drum_md_cb_tab3" width="240" height="240"><figcaption>MD CB, страница 3/3</figcaption></figure></div>
<p><b>MD CB, стр. 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_ch_tab1" width="240" height="240"><figcaption>MD CH, страница 1/3</figcaption></figure></div>
<p><b>MD CH — закрытый хэт, стр. 1</b> (металл/шум):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — пауза перед ударом</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> LFP — ФНЧ металла</li></ul>
<div class="shots"><figure><img alt="drum_md_ch_tab2" width="240" height="240"><figcaption>MD CH, страница 2/3</figcaption></figure></div>
<p><b>MD CH, стр. 2:</b></p>
<ul><li><b>K1</b> HPF — ФВЧ шума</li><li><b>K2</b> PEAK — резонанс ФНЧ</li><li><b>K3</b> MTAL — металл/шум</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_ch_tab3" width="240" height="240"><figcaption>MD CH, страница 3/3</figcaption></figure></div>
<p><b>MD CH, стр. 3:</b></p>
<ul><li><b>K1</b> — нет</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_oh_tab1" width="240" height="240"><figcaption>MD OH, страница 1/3</figcaption></figure></div>
<p><b>MD OH — открытый хэт, стр. 1</b> (металл/шум):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — пауза перед ударом</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> LFP — ФНЧ металла</li></ul>
<div class="shots"><figure><img alt="drum_md_oh_tab2" width="240" height="240"><figcaption>MD OH, страница 2/3</figcaption></figure></div>
<p><b>MD OH, стр. 2:</b></p>
<ul><li><b>K1</b> HPF — ФВЧ шума</li><li><b>K2</b> PEAK — резонанс ФНЧ</li><li><b>K3</b> MTAL — металл/шум</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_oh_tab3" width="240" height="240"><figcaption>MD OH, страница 3/3</figcaption></figure></div>
<p><b>MD OH, стр. 3:</b></p>
<ul><li><b>K1</b> — нет</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cy_tab1" width="240" height="240"><figcaption>MD CY, страница 1/3</figcaption></figure></div>
<p><b>MD CY — тарелка, стр. 1</b> (металл/шум):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — пауза перед ударом</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> LFP — ФНЧ металла</li></ul>
<div class="shots"><figure><img alt="drum_md_cy_tab2" width="240" height="240"><figcaption>MD CY, страница 2/3</figcaption></figure></div>
<p><b>MD CY, стр. 2:</b></p>
<ul><li><b>K1</b> HPF — ФВЧ шума</li><li><b>K2</b> PEAK — резонанс ФНЧ</li><li><b>K3</b> MTAL — металл/шум</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_cy_tab3" width="240" height="240"><figcaption>MD CY, страница 3/3</figcaption></figure></div>
<p><b>MD CY, стр. 3:</b></p>
<ul><li><b>K1</b> — нет</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_ma_tab1" width="240" height="240"><figcaption>MD MA, страница 1/3</figcaption></figure></div>
<p><b>MD MA — металлофон, стр. 1</b> (металл/шум):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — интервал всплесков</li><li><b>K3</b> DEC — спад</li><li><b>K4</b> LFP — ФНЧ металла</li></ul>
<div class="shots"><figure><img alt="drum_md_ma_tab2" width="240" height="240"><figcaption>MD MA, страница 2/3</figcaption></figure></div>
<p><b>MD MA, стр. 2:</b></p>
<ul><li><b>K1</b> HPF — ФВЧ шума</li><li><b>K2</b> PEAK — резонанс ФНЧ</li><li><b>K3</b> MTAL — металл/шум</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_ma_tab3" width="240" height="240"><figcaption>MD MA, страница 3/3</figcaption></figure></div>
<p><b>MD MA, стр. 3:</b></p>
<ul><li><b>K1</b> — нет</li><li><b>K2</b> — нет</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
""",
    # #amp body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "amp_html": """<p><kbd>OP3</kbd> открывает экран «Усилитель» (усилитель дорожки). Страницы переключаются удержанием <kbd>OP3</kbd> + белая клавиша.</p>
<h3>Страница 1 — AMP</h3>
<div class="shots"><figure><img alt="02_AMP_tab1" width="240" height="240"><figcaption>AMP: передаточная кривая слева, OUTPUT VU справа</figcaption></figure></div>
<ul>
<li><b>K1</b> — D/W (<code>D/WET</code>): микс сухой сигнал / дисторшн.</li>
<li><b>K2</b> — тип дисторшна (DIST): OFF · OVR · DIST · FUZZ. Удерживая <kbd>HOME</kbd>, K2 становится DRIVE — глубина обработки.</li>
<li><b>K3</b> — PAN.</li>
<li><b>K4</b> — VOL.</li>
</ul>
<p>Слева на экране — передаточная кривая (серая прямая — без обработки). Справа — <b>/output VU</b>: живой уровень L/R <i>после</i> AMP (VOL и PAN, включая модуляцию). Шкала — −54…+3 дБ; яркая планка — удержанный пик, который плавно опускается, серый след — промежуточный уровень. Ударные дорожки показывают VU так же, как остальные.</p>
<h3>Страница 2 — SENDS</h3>
<div class="shots"><figure><img alt="02_AMP_tab2" width="240" height="240"><figcaption>SENDS: толщина линии — уровень посыла</figcaption></figure></div>
<ul>
<li><b>K1</b> — SEND DELAY.</li>
<li><b>K2</b> — SEND REVERB.</li>
<li><b>K3</b> — SEND CHORUS.</li>
</ul>
<p>На экране — схема: дорожка слева, посылы в эффекты справа (толщина линии = уровень). Посылы берутся <b>после фейдера канала</b>: уровень 0 на экране TRACKS (SEL) глушит и эффекты.</p>
<h3>Страница 3 — TRANSIENT</h3>
<div class="shots"><figure><img alt="02_AMP_tab3" width="240" height="240"><figcaption>TRANSIENT: удар до (серая заливка) и после шейпера (белая линия)</figcaption></figure></div>
<p><b>K1</b> — TRANSIENT. Шейпер следит за сигналом, а не за таймером ноты: быстрая (~1.5 мс) и медленная (~30 мс) огибающие сравниваются — на атаке громкость поднимается до +160 % от ручки, на сустейне опускается до −40 %. Работает только в сухом сигнале: посылы delay/reverb/chorus получают ровный уровень и не «звенят» ударом.</p>""",
    # #bpm body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "bpm_html": """<p><kbd>HOME</kbd> + <kbd>PLAY</kbd> открывает экран темпа.</p>
<div class="shots"><figure><img alt="14_BPM_CLICK_tab1" width="240" height="240"><figcaption>Экран BPM: счётчики сверху, темп внизу</figcaption></figure></div>
<p>Темп — ручка <b>SELECT</b> (40–300 BPM, шаг 0,5). Внизу по центру крупно — текущий BPM; над ним четыре квадратика — доля такта (заполненный квадрат = текущая четверть).</p>
<p>Метроном включается ручками внизу этого же экрана:</p>
<ul>
<li><b>K1</b> CLICK — вкл/выкл (OFF/ON).</li>
<li><b>K2</b> VOL — громкость клика.</li>
<li><b>K3</b> PRE — предтакт: OFF или 1BAR (один такт клика перед игрой).</li>
<li><b>K4</b> SOUND — звук клика (CLK).</li>
</ul>
<p>Цифры вверху — диагностика, по ним видно, где устройство задыхается:</p>
<ul>
<li><b>CPU %</b> — загрузка аудио-рендера.</li>
<li><b>XRUN</b> — срывы дедлайна рендера.</li>
<li><b>MAX мкс</b> — самый долгий блок рендера; подсвечивается при &gt;4000.</li>
<li><b>UND / MISS</b> — опустошения USB-кольца и пропуски пакетов; MISS подсвечивается при &gt;0.</li>
<li><b>LIM дБ</b> — насколько мастер-лимитер сейчас сжимает сигнал.</li>
<li><b>OVR / LATE / STALL</b> — USB-кольцо: переполнение / поздний блок / хост перестал читать; &gt;0 = потеря кадров.</li>
</ul>""",
    # #flt body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "flt_html": """<p><kbd>OP4</kbd> открывает фильтр. У каждого осциллятора свой фильтр, огибающая и усилитель. Страницы переключаются удержанием <kbd>OP4</kbd> + белая клавиша.</p>
<div class="shots"><figure><img alt="03_FLT_tab1" width="240" height="240"><figcaption>Страница 1 — фильтр OSC1 (F1)</figcaption></figure></div>
<p><b>Страница 1 — F1 (OSC1).</b></p>
<ul>
<li><b>K1</b> CUTOFF — частота среза.</li>
<li><b>K2</b> RESO — резонанс.</li>
<li><b>K3</b> TYPE — тип: OFF · LP · HP · BP (и COMB в прошивке без зеркала).</li>
<li><b>K4</b> ENV — глубина огибающей; при зажатом <kbd>HOME</kbd> K4 — микс сухого и обработанного (D/WET).</li>
</ul>
<div class="shots"><figure><img alt="03_FLT_tab2" width="240" height="240"><figcaption>Страница 2 — фильтр OSC2 (F2)</figcaption></figure></div>
<p><b>Страница 2 — F2 (OSC2).</b> Те же четыре ручки для второго осциллятора.</p>
<div class="shots"><figure><img alt="03_FLT_tab3" width="240" height="240"><figcaption>Страница 3 — огибающая фильтра 1 (E1)</figcaption></figure></div>
<p><b>Страница 3 — огибающая фильтра 1 (E1), ADSR.</b> С зажатым <kbd>HOME</kbd> ручки становятся DRIVE / PAN / VOL огибающей.</p>
<div class="shots"><figure><img alt="03_FLT_tab4" width="240" height="240"><figcaption>Страница 4 — огибающая фильтра 2 (E2)</figcaption></figure></div>
<p><b>Страница 4 — огибающая фильтра 2 (E2), ADSR.</b> С зажатым <kbd>HOME</kbd> — DRIVE / PAN / VOL огибающей.</p>
<h3>Типы фильтра</h3>
<p>Тип выбирается ручкой <b>K3</b>; на экране видна АЧХ. Кадры ниже сняты при одинаковых CUTOFF и RESO — чтобы было видно форму каждого типа.</p>
<div class="shots"><figure><img alt="flt_type_off" width="240" height="240"></figure></div>
<p><b>OFF — фильтра нет.</b> Сигнал проходит как есть.</p>
<div class="shots"><figure><img alt="flt_type_lp" width="240" height="240"></figure></div>
<p><b>LP — низкочастотный.</b> Пропускает всё ниже CUTOFF, выше — режет. Чем ниже CUTOFF, тем темнее звук.</p>
<div class="shots"><figure><img alt="flt_type_hp" width="240" height="240"></figure></div>
<p><b>HP — высокочастотный.</b> Режет всё ниже CUTOFF, пропускает выше. Убирает грязь и басовый мусор.</p>
<div class="shots"><figure><img alt="flt_type_bp" width="240" height="240"></figure></div>
<p><b>BP — полосовой.</b> Пропускает только полосу вокруг CUTOFF — гудящий, «телефонный» тембр.</p>
<div class="shots"><figure><img alt="flt_type_comb" width="240" height="240"></figure></div>
<p><b>COMB — гребёнчатый.</b> Только в прошивке <code>m-worm.fwsc</code> (без зеркала): CUTOFF задаёт период гребёнки (высоту тона, от ~344 Гц), RESO — обратную связь и звон; огибающая фильтра ведёт высоту так же, как частоту у LP/HP/BP. В зеркальной прошивке <code>m-worm_MRR.fwsc</code> типа COMB нет — там OFF/LP/HP/BP.</p>
<p>Ударные дорожки (FM-DRUM / MD DRUM): фильтров нет — <kbd>OP4</kbd> не открывается и не горит на HOME, сигнал идёт сразу в Усилитель.</p>""",
    # #env body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "env_html": """<p><kbd>ENV</kbd> открывает огибающие — они отвечают за то, как громкость ноты меняется со временем. На канал есть две обычные огибающие — по одной на каждый осциллятор, — и третья, назначаемая: её можно повесить на любой параметр (например, на срез фильтра, чтобы фильтр «открывался» вместе с нотой). Страницы переключаются удержанием <kbd>ENV</kbd> + белая клавиша.</p>
<div class="shots"><figure><img alt="05_ENV_tab1" width="240" height="240"></figure></div>
<p><b>Огибающая первого осциллятора.</b></p>
<ul>
<li><b>K1</b> ATK — атака: как быстро нота набирает громкость.</li>
<li><b>K2</b> DEC — спад: как быстро падает до рабочего уровня.</li>
<li><b>K3</b> SUS — сустейн: рабочий уровень, пока клавиша зажата.</li>
<li><b>K4</b> REL — отпускание: как быстро стихает после отпускания клавиши.</li>
</ul>
<p>С зажатым <kbd>HOME</kbd> те же ручки становятся DRIVE / PAN / VOL самой огибающей.</p>
<div class="shots"><figure><img alt="05_ENV_tab2" width="240" height="240"></figure></div>
<p><b>Огибающая второго осциллятора.</b> Тот же набор из четырёх ручек.</p>
<div class="shots"><figure><img alt="05_ENV_tab3" width="240" height="240"></figure></div>
<p><b>Назначаемая огибающая.</b> С зажатым <kbd>HOME</kbd> <b>K1</b> DEST выбирает, какой параметр она двигает, <b>K2</b> DEPTH — насколько сильно (в обе стороны от центра). Без HOME на этой странице — обычный ADSR, как у остальных.</p>
<h3>LINK — когда огибающие едут вместе</h3>
<p>Иногда вторую огибающую не нужно настраивать отдельно — проще заставить её повторять первую. Для этого есть экран LINK. Открывается он двойным коротким нажатием <kbd>ENV</kbd> (первый клик приводит в меню огибающих, второй подряд — сразу на LINK). Выход — обычный клик <kbd>ENV</kbd> или любая другая кнопка меню. Долгое удержание <kbd>ENV</kbd> по-прежнему листает страницы огибающих — LINK срабатывает только от двух коротких тапов подряд.</p>
<div class="shots"><figure><img alt="27_LINK_tab1" width="240" height="240"></figure></div>
<p>Ручки K1–K4 — обычные ручки с упорами: покрутили по часовой до конца — <b>ON</b>, против часовой до конца — <b>OFF</b>; на упоре энкодер крутится вхолостую и ничего не меняет. Полная белая дуга — объединение включено, пустая серая — выключено.</p>
<ul>
<li><b>K1 · AMP ENV</b> — громкость второго осциллятора повторяет огибающую первого: атака, спад, сустейн и отпускание берутся у первой огибающей, а собственные настройки второй на звук не влияют.</li>
<li><b>K2 · FLT ENV</b> — огибающая второго фильтра повторяет огибающую первого фильтра (её атака, спад, сустейн и отпускание).</li>
<li><b>K3 · FLT</b> — второй фильтр целиком повторяет первый: срез, резонанс, тип, микс и глубина огибающей берутся от первого фильтра, ручки второй страницы на звук не влияют. При этом сама огибающая второго фильтра остаётся своей — пока не включены K2 или K4.</li>
<li><b>K4 · ALL ENV</b> — все четыре огибающие (обе осцилляторные и обе фильтровые) едут по значениям огибающей первого осциллятора. Работает вместо K1 и K2: при включённом K4 огибающие фильтров следуют за первой осцилляторной, а не за первой фильтровой.</li>
</ul>
<p>Настройки «ведомых» огибающих не стираются и не сбрасываются — они просто игнорируются, пока объединение включено. Ведущие (первая огибающая и первый фильтр) работают как обычно. Назначаемая огибающая объединений не касается. Состояние хранится вместе с паттерном и переживает сохранение и перезагрузку; в старых банках, сохранённых до LINK, всё выключено. Экран доступен только на обычных звуковых дорожках: на ударных (FM-DRUM / MD DRUM) и MIDI-дорожках кнопка ENV неактивна.</p>""",
    # #lfo body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "lfo_html": """<p><kbd>LFO</kbd> открывает редактор пошаговой модуляции: 4 ЛФО на канал, у каждого свои ручки и свой параметр-цель. Кнопка <kbd>LFO</kbd> сама по себе ничего не листает. Удерживайте <kbd>LFO</kbd> — на белых клавишах подсветится, какой ЛФО выбран; повторное нажатие выбирает ЛФО 1–4.</p>
<div class="shots"><figure><img alt="04_LFO_tab1" width="240" height="240"></figure></div>
<p><b>Один ЛФО (на экране — первый).</b> Остальные три настраиваются точно так же.</p>
<ul>
<li><b>K1</b> DEST — параметр-цель.</li>
<li><b>K2</b> SPEED — скорость.</li>
<li><b>K3</b> DEPTH — глубина; биполярная (−127…+127): центр 0 — модуляции нет, влево — инверсия.</li>
<li><b>K4</b> WAVE — форма: TRI · SIN · SQR · SAW · RND · EXP · RAMP · TDS.</li>
</ul>
<div class="shots"><figure><img alt="lfo_dest_list" width="240" height="240"></figure></div>
<p><b>Выбор цели (DEST).</b> Покрутите K1 — откроется список всех параметров устройства; выбор подтверждается сам, через секунду после остановки. У FM-движка и ударных список свой.</p>
<div class="shots"><figure><img alt="lfo_home_modesync" width="240" height="240"></figure></div>
<p><b>Режим и синхронизация.</b> Зажмите <kbd>HOME</kbd> на странице ЛФО — ручки сменятся на дополнительные:</p>
<ul>
<li><b>K1</b> MODE — режим работы: FREE (крутится свободно), HOLD (держит последнее значение, пока не сработает триггер), ONE (один цикл и стоп), HALF (полцикла и стоп).</li>
<li><b>K2</b> SYNC — синхронизация с темпом (OFF/ON). При включённой SYNC ручка SPEED справа становится делениями: 1/16 · 1/8 · 1/4 · 1/2 · 1/1 · 2/1 · 4/1.</li>
<li><b>K3</b> SPEED — та же скорость, что K2 на главной странице; четвёртой ручки здесь нет.</li>
</ul>
<p>В свободном режиме (SYNC выкл.) внизу шкалы SPEED уходит экспонентой до 0,005 Гц (период 200 с) — супермедленные свипы.</p>
<div class="shots"><figure><img alt="lfo_tds_main" width="240" height="240"></figure></div>
<p><b>Волна TDS</b> (Mutable Instruments Tides). Выберите TDS ручкой K4 — на главной странице SPEED при этом называется <b>FREQ</b>. Зажмите <kbd>HOME</kbd> — появятся свои ручки TDS:</p>
<div class="shots"><figure><img alt="lfo_tds_home" width="240" height="240"></figure></div>
<ul>
<li><b>K2</b> SLOPE — наклон подъёма/спада волны.</li>
<li><b>K3</b> SMOOTH — сглаживание формы (острее/мягче углы).</li>
<li><b>K4</b> SHIFT — сдвиг всей формы вверх/вниз.</li>
</ul>
<p>MODE при этом остаётся первой ручкой, как на обычном HOME-экране.</p>
<div class="shots"><figure><img alt="lfo_map" width="240" height="240"></figure></div>
<p><b>Быстрое назначение с любой страницы.</b> Удерживайте <kbd>LFO</kbd> в любом меню (кроме самого редактора ЛФО): экран не переключается, сверху появляется баннер «LFO MAP». Белые клавиши выбирают, какой ЛФО привязывать (занятые подсвечены), а ручка любого параметра в текущем меню привязывает его к выбранному ЛФО — назначение применяется сразу. В баннере перечислены уже занятые ЛФО и видна последняя привязка («LFO1 &gt; OSC1 WAVE»).</p>
<div class="shots"><figure><img alt="04_LFO_tab2" width="240" height="240"></figure><figure><img alt="04_LFO_tab3" width="240" height="240"></figure><figure><img alt="04_LFO_tab4" width="240" height="240"></figure></div>
<p>ЛФО 2, 3 и 4 — тем же набором ручек, что и первый (выбор — удержанием LFO + белая клавиша).</p>""",
    # #fx body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "fx_html": """<p><kbd>FX</kbd> открывает редактор эффектов: 3 страницы — дилей, реверб, хорус. Страницы переключаются удержанием <kbd>FX</kbd> + белая клавиша.</p>
<div class="shots"><figure><img alt="06_FX_tab1" width="240" height="240"><figcaption>Страница 1 — DELAY</figcaption></figure></div>
<p><b>Страница 1 — DELAY.</b></p>
<ul>
<li><b>K1</b> TIME — время дилея: значения 0–9 — деления от темпа (1/16, 1/12T, 1/16., 1/8, 1/6T, 1/8., 1/4, 1/2T, 1/4., 1/2), 10 и выше — свободное время 10 мс–0,5 с. Переключение sync/free — <kbd>HOME</kbd> на странице DELAY (без скачка времени). Длинные деления не складываются: кольцо ~1 с, на 120 BPM 1/4 = 0,5 с, 1/2 = 1,0 с.</li>
<li><b>K2</b> FDBK — обратная связь.</li>
<li><b>K3</b> FILT — фильтр в цепи обратной связи.</li>
<li><b>K4</b> MIX — уровень эха.</li>
</ul>
<p>Эхо стерео, пинг-понг: ОС берётся с дальнего (правого) отвода, повторы чередуют стороны L/R. Переключения TIME — с кроссфейдом отводов, без щелчка.</p>
<div class="shots"><figure><img alt="06_FX_tab2" width="240" height="240"><figcaption>Страница 2 — REVERB</figcaption></figure></div>
<p><b>Страница 2 — REVERB.</b></p>
<ul>
<li><b>K1</b> SIZE — размер помещения.</li>
<li><b>K2</b> DECAY — время затухания.</li>
<li><b>K3</b> DAMP — затухание высоких частот (темнее/ярче).</li>
<li><b>K4</b> MIX — уровень реверба.</li>
</ul>
<p>Реверб стерео (8 гребёнок), хвост затухает плавно в ноль.</p>
<div class="shots"><figure><img alt="06_FX_tab3" width="240" height="240"><figcaption>Страница 3 — CHORUS</figcaption></figure></div>
<p><b>Страница 3 — CHORUS.</b></p>
<ul>
<li><b>K1</b> RATE — скорость модуляции.</li>
<li><b>K2</b> DEPTH — глубина модуляции.</li>
<li><b>K3</b> DELAY — базовая задержка линии.</li>
<li><b>K4</b> MIX — уровень хоруса.</li>
</ul>""",
    # #sel body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "sel_html": """<p><kbd>SEL</kbd> открывает экран TRACKS (повторное нажатие закрывает). Белые клавиши <b>1–6</b> выбирают звуковые дорожки T1…T6, <b>13–16</b> — MIDI-дорожки M4…M1.</p>
<div class="shots"><figure><img alt="15_TRACKS_tab1" width="240" height="240"><figcaption>TRACKS: дорожки, уровни, мьюты</figcaption></figure></div>
<p>На экране — все 6 звуковых и 4 MIDI-дорожки: слева имя и движок, в середине мини-секвенция текущей страницы с бегунком, справа уровень и индикатор мьюта/активности. Выбранная дорожка залита, остальные — кольца; у заглушённой горит <b>M</b>, у звучащей — точка активности.</p>
<ul>
<li><b>Громкость канала:</b> на экране TRACKS выберите канал и крутите энкодер <b>SELECT</b>; то же — на экране «Усилитель» (OP3, K4 VOL).</li>
<li><b>MUTE:</b> удерживайте <kbd>HOME</kbd> и нажмите шаг — <b>1–6</b> для T1…T6, <b>13–16</b> для M4…M1.</li>
</ul>
<p>В правом нижнем углу подвала всегда видна карта: <code>T1…T6</code> для звуковых дорожек или <code>M1…M4</code> для MIDI. Выбранная дорожка залита, остальные — кольца; светодиоды шагов показывают дорожки: выбранная дышит, заглушённая горит тускло, остальные — ярко.</p>
<div class="shots"><figure><img alt="BONUS_MUTE_TRACKS" width="240" height="240"><figcaption>TRACKS: выбранная дорожка и мьюты</figcaption></figure></div>
<p><b>Копирование дорожки.</b> В TRACKS зажмите клавишу дорожки и нажмите <kbd>OP6</kbd> — копировать, <kbd>PIT</kbd> — вставить, <kbd>GLO2</kbd> — очистить. Копируется весь канал: патч, секвенция, настройки секвенсора и automation. Сообщения <code>COPIED / PASTED / CLEARED</code> подтверждают действие.</p>""",
    # #arp body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "arp_html": """<p><kbd>ARP</kbd> открывает арпеджиатор. Он работает для внутреннего звука и для выхода MIDI.</p>
<div class="shots"><figure><img alt="19_ARPEGGIO_tab1" width="240" height="240"><figcaption>Страница 1 — MODE / OCT</figcaption></figure></div>
<p><b>Страница 1.</b></p>
<ul>
<li><b>K1</b> MODE — режим: OFF · UP · DOWN · UPDN · RND.</li>
<li><b>K2</b> SPEED — скорость арпеджио (деления от темпа).</li>
<li><b>K3</b> OCT — октавы (1–4).</li>
<li><b>K4</b> GATE — длина нот арпеджио.</li>
</ul>
<div class="shots"><figure><img alt="19_ARPEGGIO_tab2" width="240" height="240"><figcaption>Страница 2 — ARP &gt; MIDI</figcaption></figure></div>
<p><b>Страница 2.</b></p>
<ul>
<li><b>K1</b> QUANT — квантизация арпеджио по сетке.</li>
<li><b>K2</b> TO MIDI — ноты арпеджио уходят также на выбранную MIDI-дорожку (OFF / M1…M4).</li>
</ul>
<p>На MIDI-дорожке арпеджиатор свой: MODE / SPEED / OCT / GATE и CHAN; удерживаемый аккорд превращается в арпеджио на выход.</p>""",
    # #save body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "save_html": """<p><kbd>EDIT</kbd> открывает выбор: короткое нажатие — паттерны (A01…A16), удержание 2 с — банки (A…H). Выбор — белыми клавишами, как страницы; экран сам закрывается через 10 с бездействия.</p>
<div class="shots"><figure><img alt="08_PATTERN_tab1" width="240" height="240"><figcaption>Список паттернов (EDIT — коротко)</figcaption></figure></div>
<p><b>Паттерн.</b> Кнопка <kbd>SAVE</kbd> в любом месте открывает диалог сохранения (номер паттерна, сколько дорожек и шагов, занято/пусто, MEM n/16); <kbd>OCT +</kbd> — ДА, <kbd>OCT −</kbd> — НЕТ.</p>
<div class="shots"><figure><img alt="BONUS_SAVE_PATTERN_YES" width="240" height="240"><figcaption>Сохранение паттерна: YES</figcaption></figure></div>
<p><b>Банк.</b> <kbd>GLO</kbd> + <kbd>SAVE</kbd> — диалог сохранения всего банка (буква банка, сколько паттернов занято).</p>
<div class="shots"><figure><img alt="07_PATTERN_BANK_tab1" width="240" height="240"><figcaption>Банки паттернов (удержание EDIT)</figcaption></figure></div>
<div class="shots"><figure><img alt="BONUS_SAVE_BANK_NO" width="240" height="240"><figcaption>Сохранение банка: NO</figcaption></figure></div>
<p><b>Пресет.</b> Удерживайте <kbd>SAVE</kbd> 2 с в любом режиме — звук текущей дорожки уйдёт в выбранный пресет, без диалога.</p>
<div class="shots"><figure><img alt="16_PRESETS_tab1" width="240" height="240"><figcaption>Пресеты: список</figcaption></figure></div>
<p>Во время игры сохранение откладывается до STOP (на экране — SAVE AT STOP).</p>""",
    # #glo body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "glo_html": """<p><kbd>GLO</kbd> открывает глобальные настройки. Выбор — ручка <b>SELECT</b>, применение — <kbd>OCT +</kbd>, отмена — <kbd>OCT −</kbd>; подвал подсказывает («SELECT KNOB» / «OCT+ APPLY»). Страницы переключаются удержанием <kbd>GLO</kbd> + белая клавиша. Всего 10 страниц.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab1" width="240" height="240"><figcaption>Страница 1 — AUDIO: USB-аудиовыход</figcaption></figure></div>
<p><b>Страница 1 — AUDIO.</b> USB-аудиовыход (один режим за раз):</p>
<ul>
<li><b>MASTER</b> — 24 bit / 48 000 Гц.</li>
<li><b>TRK 1–3</b> — 16 bit / 44 100 Гц.</li>
<li><b>TRK 4–6</b> — 16 bit / 44 100 Гц.</li>
<li><b>FX</b> — 16 bit / 44 100 Гц.</li>
</ul>
<div class="shots"><figure><img alt="22_SETTINGS_tab2" width="240" height="240"><figcaption>Страница 2 — MIDI: режим USB-MIDI</figcaption></figure></div>
<p><b>Страница 2 — MIDI.</b> Режим USB-MIDI: <b>COMPUTER (DEVICE)</b> — FM-1 как USB-устройство, или <b>EXTERNAL (HOST)</b> — FM-1 как USB-хост для внешних MIDI-клавиатур и синтезаторов. В режиме хоста экран показывает состояние подключения; <kbd>OCT +</kbd> здесь — PANIC (All Notes Off на MIDI-дорожках).</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab3" width="240" height="240"><figcaption>Страница 3 — SPEAKER</figcaption></figure></div>
<p><b>Страница 3 — SPEAKER.</b> Динамик/наушники: <b>ALWAYS ON</b> (по умолчанию) или <b>MUTED WHEN USB</b> — при активном подключении к компьютеру динамик и наушники отключаются, USB-аудио не затрагивается; после отключения USB снова работают.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab4" width="240" height="240"><figcaption>Страница 4 — USB: режим</figcaption></figure></div>
<p><b>Страница 4 — USB.</b> Режим порта: <b>MASS STORAGE</b> (диск: перенос, правка и сохранение паттернов и банков в утилите <code>mworm_tool.html</code>) или <b>AUDIO + MIDI</b> (по умолчанию). Один режим за раз.</p>
<div class="note warn"><b>Важно</b>По умолчанию режим USB — <b>AUDIO + MIDI</b>. Обязательно переключите обратно с MASS STORAGE на AUDIO + MIDI: иначе не будут работать USB Audio и MIDI, а также станет невозможна прошивка и обновление устройства!</div>
<div class="shots"><figure><img alt="22_SETTINGS_tab5_COLOR_DG1" width="240" height="240"><figcaption>Страница 5 — COLOR: DIGITONE</figcaption></figure><figure><img alt="22_SETTINGS_tab5_COLOR_DG2" width="240" height="240"><figcaption>COLOR: DG2</figcaption></figure><figure><img alt="22_SETTINGS_tab5_COLOR_MD" width="240" height="240"><figcaption>COLOR: Machinedrum</figcaption></figure><figure><img alt="22_SETTINGS_tab5_COLOR_MM" width="240" height="240"><figcaption>COLOR: Monomachine</figcaption></figure></div>
<p><b>Страница 5 — COLOR.</b> Цветовые схемы экрана: DIGITONE (DG1/DG2), Machinedrum, Monomachine. Схема видна сразу (превью), <kbd>OCT +</kbd> сохраняет, <kbd>OCT −</kbd> возвращает прежнюю; выбор запоминается в проекте.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab6_SEQ" width="240" height="240"><figcaption>Страница 6 — SEQ Page Dup</figcaption></figure></div>
<p><b>Страница 6 — SEQ (Page Dup).</b> <b>OFF</b> (по умолчанию): новые страницы SEQ пустые. <b>ON</b>: копирует 1–2 исходные страницы по кругу на новые (до 8), включая шаги, p-lock'и и automation; если уже 3+ разных страниц, новые остаются пустыми.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab7_MIDIIN" width="240" height="240"><figcaption>Страница 7 — MIDI IN</figcaption></figure></div>
<p><b>Страница 7 — MIDI IN.</b> Маршрутизация входящих нот: <b>BY CHANNEL</b> (по умолчанию) — T1–T6 слушают каналы 1–6, а M1–M4 только передают; <b>SELECTED TRACK</b> — всё играет на выбранной дорожке.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab8_INROUTE" width="240" height="240"><figcaption>Страница 8 — IN ROUTE</figcaption></figure></div>
<p><b>Страница 8 — IN ROUTE.</b> Свой входной канал каждому треку T1–T6 — OFF или 1–16, повторы запрещены. Белая клавиша выбирает трек, ручка <b>K4</b> листает каналы, <kbd>OCT +</kbd> применяет, <kbd>OCT −</kbd> отменяет. По умолчанию <code>T1 = CH1 … T6 = CH6</code>; работает в режиме BY CHANNEL.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab9_LANG" width="240" height="240"><figcaption>Страница 9 — LANG</figcaption></figure></div>
<p><b>Страница 9 — LANG.</b> Язык интерфейса — ENGLISH (по умолчанию) / RUSSIAN; выбор SELECT, применение OCT+, запоминается.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab10_SYNC" width="240" height="240"><figcaption>Страница 10 — SYNC</figcaption></figure></div>
<p><b>Страница 10 — MIDI SYNC.</b> синхронизация по USB MIDI-часам и транспорту. OFF (по умолчанию) — часы не шлются и не принимаются. ON — автоматический мастер/ведомый: без внешних часов FM-1 сам шлёт часы 24 PPQN и START/STOP (PLAY/STOP); как только приходят внешние часы, FM-1 становится ведомым — темп следует за ними, свои часы не шлются, START начинает игру с начала, STOP останавливает, CONTINUE продолжает с текущего места. Внешний транспорт обратно в USB не возвращается. Если внешние часы пропадают дольше чем на полсекунды, FM-1 снова становится мастером. Подсказка на странице показывает режим: USB CLOCK + START/STOP (выключено), SENDING USB CLOCK (мастер), FOLLOWING USB CLOCK (ведомый). Выбор — ручкой SELECT, применение OCT+, настройка запоминается.</p>""",
    # #midi body (owner rewrite, 2026-12-16): whole section content after the header; apply() rewrites it.
    "midi_html": """<p>На MIDI-дорожке экраны OP2/OP3 дают MIDI OUT и CC. Вход на дорожку — по каналу (см. GLO &gt; MIDI IN / IN ROUTE).</p>
<div class="shots"><figure><img alt="23_MIDI_tab1" width="240" height="240"><figcaption>MIDI OUT: канал и программа</figcaption></figure></div>
<p><b>MIDI OUT, страница 1.</b> Сетка каналов 1–16 (выбранный залит), ниже — <b>PROGRAM</b> и <b>BANK MSB / LSB</b>. Ручка SELECT на этой дорожке листает каналы.</p>
<div class="shots"><figure><img alt="23_MIDI_tab2" width="240" height="240"><figcaption>MIDI OUT, страница 2 (микшер)</figcaption></figure></div>
<p><b>MIDI OUT, страница 2 — микшер.</b></p>
<ul>
<li><b>K1</b> VOL — CC7.</li>
<li><b>K2</b> PAN — CC10.</li>
<li><b>K3</b> номер CC (выбор слота).</li>
<li><b>K4</b> MUTE — мьют дорожки.</li>
</ul>
<div class="shots"><figure><img alt="24_CC_tab1" width="240" height="240"><figcaption>CC: четыре лейна, живые значения</figcaption></figure></div>
<p><b>CC, страница 1 — значения.</b> Четыре свободных CC-лейна: столбцы показывают живые значения, под ними — номера CC (или OFF).</p>
<div class="shots"><figure><img alt="24_CC_tab2" width="240" height="240"><figcaption>CC: номера контроллеров</figcaption></figure></div>
<p><b>CC, страница 2 — номера.</b> Те же четыре лейна: номера CC для каждого слота.</p>""",
    "rec_html": """<p>При первом включении устройство уже в режиме синтезатора — это режим по умолчанию: клавиши играют ноты, секвенсор молчит. Чтобы записывать то, что вы играете, сначала задайте размер секвенции кнопкой <kbd>SEQ</kbd>.</p>
<h3>Страница SEQ PAGE</h3>
<div class="shots"><figure><img alt="09_SEQ_PAGE_tab1" width="240" height="240"><figcaption>SEQ PAGE: Pages · View · Length · Dir</figcaption></figure></div>
<ul>
<li><b>PAGES</b> — количество страниц. Одна страница = 16 шагов, максимум 8 страниц = 128 шагов.</li>
<li><b>VIEW</b> — страница, которая видна и редактируется сейчас.</li>
<li><b>LENGTH</b> — длина секвенции в шагах (1–128): можно сократить или удлинить внутри страниц.</li>
<li><b>DIR</b> — направление: вперёд (&gt;&gt;), назад (&lt;&lt;), маятник/пинг-понг (&lt;&gt;) и случайно (??).</li>
</ul>
<p>Нажмите <kbd>HOME</kbd> на странице SEQ PAGE — откроется EUCLID, ещё раз <kbd>HOME</kbd> — GRID SIZE (полиметр: своя длина и скорость у каждой дорожки).</p>
<div class="shots"><figure><img alt="20_EUCLID_tab1" width="240" height="240"><figcaption>EUCLID (HOME на SEQ PAGE)</figcaption></figure><figure><img alt="26_GRID_SIZE_tab1" width="240" height="240"><figcaption>GRID SIZE (повторный HOME): GRID · SPEED · PAGES · SWING</figcaption></figure></div>
<h3>Запись на лету (Live Record)</h3>
<p>После настройки секвенсора удержите <kbd>REC</kbd> около 0.4 с и отпустите: секвенсор запустится, запись останется включённой, а кнопка <kbd>REC</kbd> будет мигать красным. Белые клавиши пишут ноты на лету; ручки звуковых параметров пишут automation на текущий шаг. Повторное нажатие <kbd>REC</kbd> или <kbd>PLAY</kbd> (стоп) завершает запись; если вы пришли из редактора шагов, устройство вернётся в него. На вкладке 3 ШАГИ параметр <b>REC QUANT</b> решает, выравнивать ли записанные ноты по шагу (<code>ON</code>) или сохранять сыгранный сдвиг (<code>OFF</code>).</p>
<h3>Редактирование шагов</h3>
<p>Короткое нажатие <kbd>REC</kbd> открывает редактор секвенсора. Шаг ставится белой клавишей, чёрные клавиши — функциональные. Зажмите шаг и покрутите параметр — значение запишется в этот шаг (P-lock). Зажмите шаг и нажимайте <kbd>OCT +</kbd>/<kbd>OCT −</kbd> — сдвиг шага по времени (микротайминг).</p>
<p>Кнопки <kbd>MONO</kbd>/<kbd>POLY</kbd> быстро листают страницы: MONO — страница назад, POLY — вперёд (работает и при зажатом шаге). Внизу экрана страницы подсвечиваются маленькими квадратиками: полный квадрат — страница играет сейчас, точка в квадрате — на странице есть данные, черта под квадратом — страница редактируется; по квадратикам видно, где бегунок секвенсора.</p>
<div class="shots"><figure><img alt="12_MICROTIMING_tab1" width="240" height="240"><figcaption>Микротайминг шага</figcaption></figure><figure><img alt="BONUS_MICROTIMING_OVERVIEW" width="240" height="240"><figcaption>Обзор всех микротаймингов страницы (NOTE TRIG + HOME)</figcaption></figure></div>
<p>Чтобы увидеть все микротайминги на текущей странице, откройте NOTE TRIG (<kbd>OP1</kbd>) и зажмите <kbd>HOME</kbd>.</p>
<p><kbd>OP1</kbd> включает редактор шага (NOTE TRIG). Удержание <kbd>OP1</kbd> показывает 3 страницы:</p>
<div class="shots"><figure><img alt="00_NOTE_TRIG_tab1" width="240" height="240"><figcaption>ШАГИ, страница 1/3</figcaption></figure><figure><img alt="00_NOTE_TRIG_tab2" width="240" height="240"><figcaption>Страница 2/3: триггеры фильтра и ЛФО, портаменто</figcaption></figure><figure><img alt="01_note_trig_3" width="240" height="240"><figcaption>Страница 3/3: гамма, корень, квантизация записи, транспонирование</figcaption></figure></div>
<ul>
<li><b>Страница 1</b> — нота шага. <b>K1</b> — ROOT (корневая нота; удерживайте шаг и крутите K1), <b>K2</b> — VEL (velocity), <b>K3</b> — LEN (длина ноты), <b>K4</b> — PROB (шанс проигрывания).</li>
<li><b>Страница 2</b> — триггеры фильтра и ЛФО (вкл/выкл) и портаменто.</li>
<li><b>Страница 3</b> — SCALE (гамма), ROOT (корневая нота гаммы), REC QUANT (квантизация записи), TRANSP (транспонирование секвенции).</li>
</ul>
<p><kbd>EDIT</kbd> в редакторе шагов открывает дополнительное меню: RETRIG и Trig Condition.</p>
<div class="shots"><figure><img alt="04_note_trig_edit" width="240" height="240"><figcaption>EDIT: ретриггер и Trig Condition</figcaption></figure></div>
<h3>Копирование шага</h3>
<p>В редакторе шагов зажмите шаг и нажмите <kbd>OP6</kbd> (F#4) — копировать, <kbd>PIT</kbd> (G#4) — вставить, <kbd>GLO2</kbd> (A#4) — очистить. Копируется весь шаг: нота, VEL/LEN/PROB/COND, микротайминг, RETRIG, аккорд и p-lock'и.</p>
<div class="shots"><figure><img alt="BONUS_COPY_STEP" width="240" height="240"><figcaption>COPIED: шаг скопирован</figcaption></figure><figure><img alt="BONUS_PASTE_STEP" width="240" height="240"><figcaption>PASTED: вставлен в другой шаг</figcaption></figure><figure><img alt="BONUS_CLEAR_STEP" width="240" height="240"><figcaption>CLEARED: шаг очищен</figcaption></figure></div>""",
    "drums_add": """<p><b>Индикация:</b> на ударной дорожке кнопка <b>ENV</b> не горит — OSC-огибающих у FM-DRUM и MD нет. <b>EDIT</b> остаётся доступен: через него открываются Trig Condition и настройки шага. Это исправлено в 1.5 (раньше ENV могла гореть на ударной дорожке).</p>
""",
    "amp_add": """<p><b>TRANSIENT</b> (3-я вкладка AMP) — шейпер, который следит за сигналом, а не за таймером ноты. Быстрая (~1.5 мс) и медленная (~30 мс) огибающие сравниваются: на атаке громкость поднимается до +160 % от ручки, на сустейне опускается до −40 %. Работает только в сухом сигнале: посылы delay/reverb/chorus получают ровный уровень и не «звенят» ударом.</p>
<p><b>VU-метры OUTPUT</b> на первой вкладке AMP показывают живой уровень L/R <i>после</i> AMP (VOL и PAN, включая модуляцию). Шкала — −54…+3 дБ, яркая планка — удержанный пик, который плавно опускается. Ударные дорожки показывают VU так же, как остальные.</p>
""",
    "sel_add": """<p><b>Карта дорожек.</b> В правом нижнем углу подвала всегда видна карта: <code>T1…T6</code> для звуковых дорожек или <code>M1…M4</code> для MIDI. Выбранная дорожка залита, остальные — кольца; на экране TRACKS у заглушённой дорожки горит <b>M</b>, у звучащей — точка активности.</p>
<p><b>Копирование дорожки.</b> В TRACKS зажмите клавишу дорожки и нажмите <kbd>OP6</kbd> — копировать, <kbd>PIT</kbd> — вставить, <kbd>GLO2</kbd> — очистить. Копируется весь канал: патч, секвенция, настройки секвенсора и automation. Сообщения <code>COPIED / PASTED / CLEARED</code> подтверждают действие.</p>
<div class="shots"><figure><img src="IMG" alt="BONUS_MUTE_TRACKS" width="240" height="240"><figcaption>TRACKS: выбранная дорожка и два мьюта</figcaption></figure></div>
""",
    "glo_add159": """<p><b>IN ROUTE</b> (вкладка 8): свой входной канал каждому треку T1–T6 — OFF или 1–16, повторы запрещены. Белая клавиша выбирает трек, ручка K4 листает каналы, <b>OCT+</b> применяет, <b>OCT−</b> отменяет. По умолчанию <code>T1 = CH1 … T6 = CH6</code>; работает в режиме BY CHANNEL.</p>
""",
    "comb_add16": """<p><b>COMB</b> (только прошивка <code>m-worm.fwsc</code>, без зеркала): гребёнчатый фильтр. <b>CUTOFF</b> задаёт период гребёнки (высоту тона, от ~344 Гц), <b>RESO</b> — обратную связь и звон; огибающая фильтра ведёт высоту так же, как частоту у LP/HP/BP. В зеркальной прошивке <code>m-worm_MRR.fwsc</code> типа COMB нет — там OFF/LP/HP/BP.</p>
""",
    "flt_shots16": """<div class="shots" data-added="flt-shots16"><figure><img alt="flt_type_off" width="240" height="240"><figcaption>Тип OFF — фильтра нет</figcaption></figure><figure><img alt="flt_type_lp" width="240" height="240"><figcaption>LP — низкочастотный</figcaption></figure><figure><img alt="flt_type_hp" width="240" height="240"><figcaption>HP — высокочастотный</figcaption></figure><figure><img alt="flt_type_bp" width="240" height="240"><figcaption>BP — полосовой</figcaption></figure><figure><img alt="flt_type_comb" width="240" height="240"><figcaption>COMB — гребёнка (только m-worm.fwsc)</figcaption></figure></div>
""",
    "lfo_add159": """<p><b>DEPTH биполярная</b> (−127…+127): центр 0 — модуляции нет, влево — инверсия; по умолчанию 0, волна по умолчанию TRI. В свободном режиме SPEED внизу шкалы уходит экспонентой до 0.005 Гц (период 200 с) — супермедленные свипы.</p>
""",
    "fx_add159": """<p><b>Delay TIME</b>: значения 0–9 — деления от темпа (1/16, 1/12T, 1/16., 1/8, 1/6T, 1/8., 1/4, 1/2T, 1/4., 1/2), 10 и выше — свободное время 10 мс–0.5 с. Переключение sync/free — нажатием <kbd>HOME</kbd> на странице DELAY (без скачка времени). Эхо стерео (отскок L→R); <b>Reverb</b> — стерео (8 гребёнок), хвост затухает плавно в ноль.</p>
""",
    "env_add1510": """<h3>Экран объединений LINK</h3>
<p><b>Вход и выход.</b> Двойной короткий клик <kbd>ENV</kbd> открывает экран <b>ENV LINKS</b> (первый клик приводит в меню огибающих). Выход — одиночный клик <kbd>ENV</kbd> обратно в меню огибающих или любая другая кнопка меню. Долгое удержание <kbd>ENV</kbd> по-прежнему листает страницы OSC1 / OSC2 / FREE: LINK открывается только после двух коротких тапов подряд.</p>
<p><b>Управление.</b> Каждая ручка <kbd>K1–K4</kbd> ведёт себя как обычная ручка с упорами: по часовой стрелке — <b>ON</b> до конца, против — <b>OFF</b> до конца; на упоре энкодер крутится вхолостую, состояние не меняется. Полная белая дуга — объединение включено, пустая серая — выключено.</p>
<div class="shots"><figure><img src="IMG" alt="27_LINK_tab1" width="240" height="240"><figcaption>СВЯЗИ ОГИБ: K1 AMP ОГИБ и K3 ФИЛЬТР включены, K2 FLT ОГИБ и K4 ВСЕ ОГИБ выключены</figcaption></figure></div>
<p><b>Что с чем объединяется:</b></p>
<ul>
<li><b>K1 · AMP ОГИБ</b> — огибающая усиления OSC2 (<b>E3</b>) едет по ADSR огибающей OSC1 (<b>E0</b>): АТК / СПД / СУС / РЕЛ берутся от E0, собственные значения E3 на звук не влияют.</li>
<li><b>K2 · FLT ОГИБ</b> — огибающая фильтра 2 (<b>E2</b>) едет по ADSR огибающей фильтра 1 (<b>E1</b>).</li>
<li><b>K3 · ФИЛЬТР</b> — второй фильтр целиком повторяет первый: СРЕЗ, РЕЗ, ТИП, СУХ/МОК и глубина огибающей берутся от F1; ручки страницы F2 при включённом линке на звук не влияют. Огибающая, качающая F2, при этом остаётся своей (E2), пока не включён K2 или K4.</li>
<li><b>K4 · ВСЕ ОГИБ</b> — все четыре ADSR (E0–E3) едут по значениям E0. Имеет приоритет над K1/K2: при включённом ALL ENV огибающие фильтров следуют за E0, а не за E1.</li>
</ul>
<p><b>Нюансы.</b> Ведомые настройки не удаляются — просто игнорируются, пока линк включён; ведущие (E0, E1, F1) работают как обычно. FREE ENV (E4) линки не затрагивают. Состояние хранится в записи паттерна и переживает SAVE/перезагрузку; в старых банках без линков всё выключено. Экран доступен только на обычных звуковых дорожках: на ударных (FM-DRUM / MD) и MIDI-дорожках кнопка ENV неактивна.</p>
""",
    "footer": "M-WORM 1.6.2 · 24 декабря 2026 · руководство пользователя",
}

EN = {
    "title": "M-WORM — User Manual 1.6.2",
    "hero_old": "User manual for the M-VAVE FM-1 groovebox: synthesis, sequencer, effects, MIDI and USB.",
    "hero_new": "",
    "ver": "Version 1.6.2 · 24 December 2026",
    "nav_old": '<a href="#cheat">Shortcuts</a>',
    "nav_new": '<a href="#cheat">Shortcuts</a>',
    # Cheat sheet body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "cheat_html": """<p>On power-up the device works as a synthesizer: notes play from the white keys, the sequencer is silent. A short <kbd>REC</kbd> press opens sequencer editing; overall the workflow follows the Elektron Digitone.</p>
<h3>Sound editors</h3>
<table class="keys">
<tr><td><kbd>OP1</kbd></td><td>Note editor (STEPS)</td></tr>
<tr><td><kbd>OP2</kbd></td><td>Oscillator / algorithm</td></tr>
<tr><td><kbd>OP3</kbd></td><td>Amplifier (+ Sends)</td></tr>
<tr><td><kbd>OP4</kbd></td><td>Filter</td></tr>
<tr><td><kbd>ENV</kbd></td><td>Amplifier envelopes</td></tr>
<tr><td><kbd>LFO</kbd></td><td>4 LFO per track</td></tr>
<tr><td><kbd>FX</kbd></td><td>Effects editor (Delay · Reverb · Chorus)</td></tr>
</table>
<h3>Sequencer &amp; tracks</h3>
<table class="keys">
<tr><td><kbd>REC</kbd></td><td>Sequencer edit mode</td></tr>
<tr><td><kbd>SEL</kbd></td><td>Track select</td></tr>
<tr><td><kbd>ARP</kbd></td><td>Arpeggiator editor</td></tr>
<tr><td><kbd>SEQ</kbd></td><td>Sequencer editor</td></tr>
<tr><td><kbd>EDIT</kbd></td><td>Outside REC: tap — pattern, hold 2 s — bank; in REC — Trig Condition</td></tr>
</table>
<h3>Save &amp; global</h3>
<table class="keys">
<tr><td><kbd>SAVE</kbd></td><td>Save pattern · hold — preset · GLO + SAVE — bank</td></tr>
<tr><td><kbd>GLO</kbd></td><td>Settings (hold — pages on the white keys)</td></tr>
<tr><td><kbd>HOME+PLAY</kbd></td><td>Tempo &amp; metronome</td></tr>
</table>
<h3>One-button actions</h3>
<table class="keys">
<tr><td><kbd>OCT +/−</kbd></td><td>YES / NO</td></tr>
<tr><td><kbd>REC (hold, outside sequencer mode)</kbd></td><td>Live Record</td></tr>
<tr><td><kbd>OP6</kbd></td><td>Copy</td></tr>
<tr><td><kbd>PIT</kbd></td><td>Paste</td></tr>
<tr><td><kbd>GLO2</kbd></td><td>Clear</td></tr>
<tr><td><kbd>HOME+step</kbd></td><td>MUTE track</td></tr>
</table>
<p>The four K1–K4 encoders control the parameters shown on the screen. Confirm — <kbd>OCT +</kbd>, cancel — <kbd>OCT −</kbd>.</p>""",
    # #rec body (owner rewrite, 2026-12-16), mirror of the RU block above.
    # #osc body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "osc_html": """<p><kbd>OP2</kbd> opens the oscillator editor. The <b>ALGORITHM</b> knob (SELECT encoder) picks the engine — the device asks you to confirm: <kbd>OCT +</kbd> — YES, <kbd>OCT −</kbd> — NO.</p>
<div class="shots"><figure><img alt="17_ALGORITHM_tab1" width="240" height="240"><figcaption>Algorithm picker: Virtual Analog · FM · Wavetable · FM-DRUM · MD</figcaption></figure><figure><img alt="01_OSC_tab1" width="240" height="240"><figcaption>OSC1 VA, page 1/4</figcaption></figure></div>
<h3>VA — virtual analog</h3>
<ul>
<li><b>K1</b> — wave type (SIN, TRI, SAW, SQR, PLS, NOI).</li>
<li><b>K2</b> — pulse width PW; the knob only appears for the PLS wave (other waves have none).</li>
<li><b>K3</b> — tune (TUNE).</li>
<li><b>K4</b> — octave (OCT).</li>
</ul>
<p>Hold <kbd>OP2</kbd> + a white key to switch pages. VA has four: pages 1–2 are OSC1, pages 3–4 are OSC2 with the same knobs.</p>
<div class="shots"><figure><img alt="01_OSC_tab1" width="240" height="240"><figcaption>Page 1 — OSC1: WAVE · PW · TUNE · OCT</figcaption></figure><figure><img alt="01_OSC_tab2" width="240" height="240"><figcaption>Page 2 — OSC1 extra: DETUNE · SUB · PITCH · LEVEL</figcaption></figure><figure><img alt="01_OSC_tab3" width="240" height="240"><figcaption>Page 3 — OSC2: WAVE · PW · TUNE · OCT</figcaption></figure><figure><img alt="01_OSC_tab4" width="240" height="240"><figcaption>Page 4 — OSC2 extra: DETUNE · SUB · PITCH · LEVEL</figcaption></figure></div>
<p><b>Page 2</b> — the same oscillator's extra settings:</p>
<ul>
<li><b>K1</b> DETUNE — detune.</li>
<li><b>K2</b> SUB — sub-oscillator.</li>
<li><b>K3</b> PITCH — pitch.</li>
<li><b>K4</b> LEVEL — level.</li>
</ul>
<h3>FM</h3>
<p>FM is built on the Elektron Digitone algorithm and works approximately the same way. Instead of two oscillators there are four operators — <b>C</b> (carrier), <b>A</b>, <b>B1</b> and <b>B2</b> (modulators); the algorithm defines who modulates whom and what reaches the output. Seven pages.</p>
<div class="shots"><figure><img alt="09_FM_tab1" width="240" height="240"><figcaption>FM page 1/7: ALGO · RAT C · RAT A · RAT B</figcaption></figure></div>
<p><b>Page 1 (FM ALGO).</b> Operators C, A and B1/B2 sit at fixed ratios to the note:</p>
<ul>
<li><b>K1</b> ALGO — the FM algorithm (1–8): the operator topology, who modulates whom.</li>
<li><b>K2</b> RAT C — the carrier C ratio.</li>
<li><b>K3</b> RAT A — the operator A ratio.</li>
<li><b>K4</b> RAT B — the B1:B2 ratio pair.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab2" width="240" height="240"><figcaption>Page 2/7: HARM · DTUN · FDBK · MIX</figcaption></figure></div>
<p><b>Page 2 (FM HARM).</b></p>
<ul>
<li><b>K1</b> HARM — harmonics: minus shapes carrier C, plus shapes operators A and B1; from a pure sine at centre through saw (right) and square to a “bell” (left).</li>
<li><b>K2</b> DTUN — detunes operators A and B2 (barely audible up to ~64, stronger above).</li>
<li><b>K3</b> FDBK — feedback of the algorithm's FDBK operator.</li>
<li><b>K4</b> MIX — a crossfade between outputs X and Y (shown as a pair, e.g. 60:40).</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab3" width="240" height="240"><figcaption>Page 3/7: OFS C · OFS A · OF B1 · OF B2</figcaption></figure></div>
<p><b>Page 3 (FM OFFS).</b> Fine ratio offsets (1/16 steps) for “nonlinear” timbre tweaks on top of RAT:</p>
<ul>
<li><b>K1</b> OFS C — the C ratio offset.</li>
<li><b>K2</b> OFS A — the A ratio offset.</li>
<li><b>K3</b> OF B1 — the B1 ratio offset.</li>
<li><b>K4</b> OF B2 — the B2 ratio offset.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab4" width="240" height="240"><figcaption>Page 4/7: ATK A · DEC A · END A · LEV A</figcaption></figure></div>
<p><b>Page 4 (FM ENV A)</b> — the operator A envelope:</p>
<ul>
<li><b>K1</b> ATK A — attack.</li>
<li><b>K2</b> DEC A — decay.</li>
<li><b>K3</b> END A — end level.</li>
<li><b>K4</b> LEV A — operator A level.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab5" width="240" height="240"><figcaption>Page 5/7: ATK B · DEC B · END B · LEV B</figcaption></figure></div>
<p><b>Page 5 (FM ENV B)</b> — the operator B envelope, same knobs. Carrier C has no envelope:</p>
<ul>
<li><b>K1</b> ATK B — attack.</li>
<li><b>K2</b> DEC B — decay.</li>
<li><b>K3</b> END B — end level.</li>
<li><b>K4</b> LEV B — morphs the B1↔B2 level: B1 rises to 43, 43–85 crossfade, then B2 only.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab6" width="240" height="240"><figcaption>Page 6/7: DEL A · TRG A · RST A · PHRT</figcaption></figure></div>
<p><b>Page 6 (FM TRG A).</b> Operator A triggers:</p>
<ul>
<li><b>K1</b> DEL A — trigger delay.</li>
<li><b>K2</b> TRG A — envelope mode: ON — triggered (attack → decay to END right away), OFF — gated (sustain at LEV, decay to END after note-off).</li>
<li><b>K3</b> RST A — envelope reset on retrigger: ON — from zero, OFF — attack from the current level.</li>
<li><b>K4</b> PHRT — phase reset on trigger: OFF / ALL / C / AB / A+B2.</li>
</ul>
<div class="shots"><figure><img alt="09_FM_tab7" width="240" height="240"><figcaption>Page 7/7: DEL B · TRG B · RST B</figcaption></figure></div>
<p><b>Page 7 (FM TRG B).</b> Operator B triggers:</p>
<ul>
<li><b>K1</b> DEL B — trigger delay.</li>
<li><b>K2</b> TRG B — envelope mode: ON — triggered (attack → decay to END right away), OFF — gated (sustain at LEV, decay to END after note-off).</li>
<li><b>K3</b> RST B — envelope reset on retrigger: ON — from zero, OFF — attack from the current level.</li>
</ul>
<h3>WT — wavetable</h3>
<div class="shots"><figure><img alt="01_OSC_WT_tab1" width="240" height="240"><figcaption>WT page 1 (OSC1): TABLE · POS · TUNE · OCT (dashed = source shape)</figcaption></figure></div>
<p>The wavetable engine: the oscillator reads recorded wave frames instead of synthesising the shape on the fly. Two pages: page 1 — OSC1, page 2 — OSC2, same knobs.</p>
<ul>
<li><b>K1</b> TABLE — the wave table.</li>
<li><b>K2</b> POS — position inside the table.</li>
<li><b>K3</b> TUNE — tune.</li>
<li><b>K4</b> OCT — octave.</li>
</ul>
<p>Tables come in two kinds. <b>MAIN</b> holds 64 frames: POS shows the frame number (e.g. 32/64) — you step through the frames in order. <b>USER/LIB</b> holds a single recorded cycle: POS works as BEND in percent — bending the shape inside the cycle. The source shape is drawn dashed, the current one solid.</p>
""",
    "drums_html": """<p>A drum engine takes over the whole track. Three pages; each page has its own four knobs <b>K1–K4</b> (the on-screen numbering is the same on every page). Hold <kbd>OP2</kbd> + a white key to switch pages; knob labels follow the model, and the top of the screen shows the engine, model and decay curve labelled DECAY. <b>K1</b> on page 1 is MODEL: changing it loads factory knob values (with a step held — a p-lock without loading). Every model is shown with all three pages below.</p>
<p><b>FM-DRUM</b> — two-operator FM with feedback, 7 models. Shared: <b>DEC</b> — decay, <b>TUNE</b> — ±12 semitones, <b>HPF</b> — high-pass (OFF…12 kHz).</p>
<div class="shots"><figure><img alt="drum_fd_bd_tab1" width="240" height="240"><figcaption>BD page 1/3</figcaption></figure></div>
<p><b>BD — kick, page 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — tone frequency</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> MFRQ — modulator frequency</li></ul>
<div class="shots"><figure><img alt="drum_fd_bd_tab2" width="240" height="240"><figcaption>BD page 2/3</figcaption></figure></div>
<p><b>BD, page 2:</b></p>
<ul><li><b>K1</b> MDPT — modulation depth</li><li><b>K2</b> MDEC — modulator decay</li><li><b>K3</b> MFB — modulator feedback</li><li><b>K4</b> FENV — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_fd_bd_tab3" width="240" height="240"><figcaption>BD page 3/3</figcaption></figure></div>
<p><b>BD, page 3:</b></p>
<ul><li><b>K1</b> FDEC — pitch decay</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_sd_tab1" width="240" height="240"><figcaption>SD page 1/3</figcaption></figure></div>
<p><b>SD — snare, page 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — tone frequency</li><li><b>K3</b> DEC — tone decay</li><li><b>K4</b> MFRQ — modulator frequency</li></ul>
<div class="shots"><figure><img alt="drum_fd_sd_tab2" width="240" height="240"><figcaption>SD page 2/3</figcaption></figure></div>
<p><b>SD, page 2:</b></p>
<ul><li><b>K1</b> MDPT — depth</li><li><b>K2</b> MDEC — modulator decay</li><li><b>K3</b> NOIS — noise</li><li><b>K4</b> NDEC — noise decay</li></ul>
<div class="shots"><figure><img alt="drum_fd_sd_tab3" width="240" height="240"><figcaption>SD page 3/3</figcaption></figure></div>
<p><b>SD, page 3:</b></p>
<ul><li><b>K1</b> NHPF — noise high-pass</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_tom_tab1" width="240" height="240"><figcaption>TOM page 1/3</figcaption></figure></div>
<p><b>TOM, page 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — frequency</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> MFRQ — modulator frequency</li></ul>
<div class="shots"><figure><img alt="drum_fd_tom_tab2" width="240" height="240"><figcaption>TOM page 2/3</figcaption></figure></div>
<p><b>TOM, page 2:</b></p>
<ul><li><b>K1</b> MDPT — depth</li><li><b>K2</b> MDEC — modulator decay</li><li><b>K3</b> FENV — attack pitch</li><li><b>K4</b> FDEC — pitch decay</li></ul>
<div class="shots"><figure><img alt="drum_fd_tom_tab3" width="240" height="240"><figcaption>TOM page 3/3</figcaption></figure></div>
<p><b>TOM, page 3:</b></p>
<ul><li><b>K1</b> PHAS — start phase</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_clap_tab1" width="240" height="240"><figcaption>CLAP page 1/3</figcaption></figure></div>
<p><b>CLAP, page 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — frequency</li><li><b>K3</b> MFRQ — modulator frequency</li><li><b>K4</b> MDPT — depth</li></ul>
<div class="shots"><figure><img alt="drum_fd_clap_tab2" width="240" height="240"><figcaption>CLAP page 2/3</figcaption></figure></div>
<p><b>CLAP, page 2:</b></p>
<ul><li><b>K1</b> MDEC — modulator decay</li><li><b>K2</b> PDEC — burst decay</li><li><b>K3</b> DEC — last-burst decay (screen curve)</li><li><b>K4</b> NUM — bursts 1–6</li></ul>
<div class="shots"><figure><img alt="drum_fd_clap_tab3" width="240" height="240"><figcaption>CLAP page 3/3</figcaption></figure></div>
<p><b>CLAP, page 3:</b></p>
<ul><li><b>K1</b> SPRD — spacing</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_rim_tab1" width="240" height="240"><figcaption>RIM page 1/3</figcaption></figure></div>
<p><b>RIM — rimshot, page 1</b> (two notes A and B):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FRQB — B frequency</li><li><b>K3</b> DECB — B decay</li><li><b>K4</b> MDPB — B depth</li></ul>
<div class="shots"><figure><img alt="drum_fd_rim_tab2" width="240" height="240"><figcaption>RIM page 2/3</figcaption></figure></div>
<p><b>RIM, page 2:</b></p>
<ul><li><b>K1</b> FRQA — A frequency</li><li><b>K2</b> DECA — A decay (screen curve)</li><li><b>K3</b> MDPA — A depth</li><li><b>K4</b> LEVA — A level</li></ul>
<div class="shots"><figure><img alt="drum_fd_rim_tab3" width="240" height="240"><figcaption>RIM page 3/3</figcaption></figure></div>
<p><b>RIM, page 3:</b></p>
<ul><li><b>K1</b> MDEC — modulator decay</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_cowb_tab1" width="240" height="240"><figcaption>COWB page 1/3</figcaption></figure></div>
<p><b>COWB — cowbell, page 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — frequency</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> MFRQ — modulator frequency</li></ul>
<div class="shots"><figure><img alt="drum_fd_cowb_tab2" width="240" height="240"><figcaption>COWB page 2/3</figcaption></figure></div>
<p><b>COWB, page 2:</b></p>
<ul><li><b>K1</b> MDPT — depth</li><li><b>K2</b> MDEC — modulator decay</li><li><b>K3</b> FB — carrier feedback</li><li><b>K4</b> SHRP — sharpness</li></ul>
<div class="shots"><figure><img alt="drum_fd_cowb_tab3" width="240" height="240"><figcaption>COWB page 3/3</figcaption></figure></div>
<p><b>COWB, page 3:</b></p>
<ul><li><b>K1</b> DETN — detune</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_fd_cymb_tab1" width="240" height="240"><figcaption>CYMB page 1/3</figcaption></figure></div>
<p><b>CYMB — cymbal, page 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> FREQ — frequency</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> MFRQ — modulator frequency</li></ul>
<div class="shots"><figure><img alt="drum_fd_cymb_tab2" width="240" height="240"><figcaption>CYMB page 2/3</figcaption></figure></div>
<p><b>CYMB, page 2:</b></p>
<ul><li><b>K1</b> MDPT — depth</li><li><b>K2</b> MDEC — modulator decay</li><li><b>K3</b> FB — carrier feedback</li><li><b>K4</b> SAT — saturation</li></ul>
<div class="shots"><figure><img alt="drum_fd_cymb_tab3" width="240" height="240"><figcaption>CYMB page 3/3</figcaption></figure></div>
<p><b>CYMB, page 3</b> (two-pole high-pass):</p>
<ul><li><b>K1</b> SPRD — pair detune</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<p><b>MD</b> — 12 models in the spirit of the Elektron Machinedrum TRX / TR-808. Shared: <b>DEC</b> — decay, <b>TUNE</b> — ±12 semitones, <b>HPF</b> — high-pass, <b>CLIP</b> — clipping.</p>
<div class="shots"><figure><img alt="drum_md_bd_tab1" width="240" height="240"><figcaption>MD BD page 1/3</figcaption></figure></div>
<p><b>MD BD — kick, page 1:</b></p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — pitch</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> RAMP — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_md_bd_tab2" width="240" height="240"><figcaption>MD BD page 2/3</figcaption></figure></div>
<p><b>MD BD, page 2:</b></p>
<ul><li><b>K1</b> RDEC — pitch decay</li><li><b>K2</b> STRT — attack noise</li><li><b>K3</b> NOIS — noise</li><li><b>K4</b> HARM — harmonics</li></ul>
<div class="shots"><figure><img alt="drum_md_bd_tab3" width="240" height="240"><figcaption>MD BD page 3/3</figcaption></figure></div>
<p><b>MD BD, page 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_sd_tab1" width="240" height="240"><figcaption>MD SD page 1/3</figcaption></figure></div>
<p><b>MD SD — snare, page 1</b> (tone synth):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — pitch</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> SNAP — attack click</li></ul>
<div class="shots"><figure><img alt="drum_md_sd_tab2" width="240" height="240"><figcaption>MD SD page 2/3</figcaption></figure></div>
<p><b>MD SD, page 2:</b></p>
<ul><li><b>K1</b> NOIS — noise</li><li><b>K2</b> TONE — sine balance</li><li><b>K3</b> TUNE — 2nd-sine octave</li><li><b>K4</b> BUMP — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_md_sd_tab3" width="240" height="240"><figcaption>MD SD page 3/3</figcaption></figure></div>
<p><b>MD SD, page 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_xt_tab1" width="240" height="240"><figcaption>MD XT page 1/3</figcaption></figure></div>
<p><b>MD XT — tom, page 1</b> (tone synth):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — pitch</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> SNAP — attack click</li></ul>
<div class="shots"><figure><img alt="drum_md_xt_tab2" width="240" height="240"><figcaption>MD XT page 2/3</figcaption></figure></div>
<p><b>MD XT, page 2:</b></p>
<ul><li><b>K1</b> NOIS — noise</li><li><b>K2</b> TONE — sine balance</li><li><b>K3</b> TUNE — 2nd-sine octave</li><li><b>K4</b> BUMP — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_md_xt_tab3" width="240" height="240"><figcaption>MD XT page 3/3</figcaption></figure></div>
<p><b>MD XT, page 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_xc_tab1" width="240" height="240"><figcaption>MD XC page 1/3</figcaption></figure></div>
<p><b>MD XC — tom, page 1</b> (tone synth):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — pitch</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> SNAP — attack click</li></ul>
<div class="shots"><figure><img alt="drum_md_xc_tab2" width="240" height="240"><figcaption>MD XC page 2/3</figcaption></figure></div>
<p><b>MD XC, page 2:</b></p>
<ul><li><b>K1</b> NOIS — noise</li><li><b>K2</b> TONE — sine balance</li><li><b>K3</b> TUNE — 2nd-sine octave</li><li><b>K4</b> BUMP — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_md_xc_tab3" width="240" height="240"><figcaption>MD XC page 3/3</figcaption></figure></div>
<p><b>MD XC, page 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_rs_tab1" width="240" height="240"><figcaption>MD RS page 1/3</figcaption></figure></div>
<p><b>MD RS — rimshot, page 1</b> (tone synth):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — pitch</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> SNAP — attack click</li></ul>
<div class="shots"><figure><img alt="drum_md_rs_tab2" width="240" height="240"><figcaption>MD RS page 2/3</figcaption></figure></div>
<p><b>MD RS, page 2:</b></p>
<ul><li><b>K1</b> NOIS — noise</li><li><b>K2</b> TONE — sine balance</li><li><b>K3</b> TUNE — 2nd-sine octave</li><li><b>K4</b> BUMP — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_md_rs_tab3" width="240" height="240"><figcaption>MD RS page 3/3</figcaption></figure></div>
<p><b>MD RS, page 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cp_tab1" width="240" height="240"><figcaption>MD CP page 1/3</figcaption></figure></div>
<p><b>MD CP — clap-metal, page 1</b> (metal/noise):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — burst spacing</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> LFP — metal low-pass</li></ul>
<div class="shots"><figure><img alt="drum_md_cp_tab2" width="240" height="240"><figcaption>MD CP page 2/3</figcaption></figure></div>
<p><b>MD CP, page 2:</b></p>
<ul><li><b>K1</b> HPF — noise high-pass</li><li><b>K2</b> PEAK — low-pass resonance</li><li><b>K3</b> MTAL — metal/noise</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_cp_tab3" width="240" height="240"><figcaption>MD CP page 3/3</figcaption></figure></div>
<p><b>MD CP, page 3:</b></p>
<ul><li><b>K1</b> — none</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cl_tab1" width="240" height="240"><figcaption>MD CL page 1/3</figcaption></figure></div>
<p><b>MD CL — clave, page 1</b> (tone synth):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — pitch</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> SNAP — attack click</li></ul>
<div class="shots"><figure><img alt="drum_md_cl_tab2" width="240" height="240"><figcaption>MD CL page 2/3</figcaption></figure></div>
<p><b>MD CL, page 2:</b></p>
<ul><li><b>K1</b> NOIS — noise</li><li><b>K2</b> TONE — sine balance</li><li><b>K3</b> TUNE — 2nd-sine octave</li><li><b>K4</b> BUMP — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_md_cl_tab3" width="240" height="240"><figcaption>MD CL page 3/3</figcaption></figure></div>
<p><b>MD CL, page 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cb_tab1" width="240" height="240"><figcaption>MD CB page 1/3</figcaption></figure></div>
<p><b>MD CB — cowbell, page 1</b> (tone synth):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> PTCH — pitch</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> SNAP — attack click</li></ul>
<div class="shots"><figure><img alt="drum_md_cb_tab2" width="240" height="240"><figcaption>MD CB page 2/3</figcaption></figure></div>
<p><b>MD CB, page 2:</b></p>
<ul><li><b>K1</b> NOIS — noise</li><li><b>K2</b> TONE — sine balance</li><li><b>K3</b> TUNE — 2nd-sine octave</li><li><b>K4</b> BUMP — attack pitch</li></ul>
<div class="shots"><figure><img alt="drum_md_cb_tab3" width="240" height="240"><figcaption>MD CB page 3/3</figcaption></figure></div>
<p><b>MD CB, page 3:</b></p>
<ul><li><b>K1</b> CLIP</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_ch_tab1" width="240" height="240"><figcaption>MD CH page 1/3</figcaption></figure></div>
<p><b>MD CH — closed hat, page 1</b> (metal/noise):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — pre-hit pause</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> LFP — metal low-pass</li></ul>
<div class="shots"><figure><img alt="drum_md_ch_tab2" width="240" height="240"><figcaption>MD CH page 2/3</figcaption></figure></div>
<p><b>MD CH, page 2:</b></p>
<ul><li><b>K1</b> HPF — noise high-pass</li><li><b>K2</b> PEAK — low-pass resonance</li><li><b>K3</b> MTAL — metal/noise</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_ch_tab3" width="240" height="240"><figcaption>MD CH page 3/3</figcaption></figure></div>
<p><b>MD CH, page 3:</b></p>
<ul><li><b>K1</b> — none</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_oh_tab1" width="240" height="240"><figcaption>MD OH page 1/3</figcaption></figure></div>
<p><b>MD OH — open hat, page 1</b> (metal/noise):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — pre-hit pause</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> LFP — metal low-pass</li></ul>
<div class="shots"><figure><img alt="drum_md_oh_tab2" width="240" height="240"><figcaption>MD OH page 2/3</figcaption></figure></div>
<p><b>MD OH, page 2:</b></p>
<ul><li><b>K1</b> HPF — noise high-pass</li><li><b>K2</b> PEAK — low-pass resonance</li><li><b>K3</b> MTAL — metal/noise</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_oh_tab3" width="240" height="240"><figcaption>MD OH page 3/3</figcaption></figure></div>
<p><b>MD OH, page 3:</b></p>
<ul><li><b>K1</b> — none</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_cy_tab1" width="240" height="240"><figcaption>MD CY page 1/3</figcaption></figure></div>
<p><b>MD CY — cymbal, page 1</b> (metal/noise):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — pre-hit pause</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> LFP — metal low-pass</li></ul>
<div class="shots"><figure><img alt="drum_md_cy_tab2" width="240" height="240"><figcaption>MD CY page 2/3</figcaption></figure></div>
<p><b>MD CY, page 2:</b></p>
<ul><li><b>K1</b> HPF — noise high-pass</li><li><b>K2</b> PEAK — low-pass resonance</li><li><b>K3</b> MTAL — metal/noise</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_cy_tab3" width="240" height="240"><figcaption>MD CY page 3/3</figcaption></figure></div>
<p><b>MD CY, page 3:</b></p>
<ul><li><b>K1</b> — none</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
<div class="shots"><figure><img alt="drum_md_ma_tab1" width="240" height="240"><figcaption>MD MA page 1/3</figcaption></figure></div>
<p><b>MD MA — metal plate, page 1</b> (metal/noise):</p>
<ul><li><b>K1</b> MODEL</li><li><b>K2</b> GAP — burst spacing</li><li><b>K3</b> DEC — decay</li><li><b>K4</b> LFP — metal low-pass</li></ul>
<div class="shots"><figure><img alt="drum_md_ma_tab2" width="240" height="240"><figcaption>MD MA page 2/3</figcaption></figure></div>
<p><b>MD MA, page 2:</b></p>
<ul><li><b>K1</b> HPF — noise high-pass</li><li><b>K2</b> PEAK — low-pass resonance</li><li><b>K3</b> MTAL — metal/noise</li><li><b>K4</b> CLIP</li></ul>
<div class="shots"><figure><img alt="drum_md_ma_tab3" width="240" height="240"><figcaption>MD MA page 3/3</figcaption></figure></div>
<p><b>MD MA, page 3:</b></p>
<ul><li><b>K1</b> — none</li><li><b>K2</b> — none</li><li><b>K3</b> HPF</li><li><b>K4</b> TUNE</li></ul>
""",
    # #amp body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "amp_html": """<p><kbd>OP3</kbd> opens the AMP screen (the track amplifier). Switch pages by holding <kbd>OP3</kbd> + a white key.</p>
<h3>Page 1 — AMP</h3>
<div class="shots"><figure><img alt="02_AMP_tab1" width="240" height="240"><figcaption>AMP: transfer curve on the left, OUTPUT VU on the right</figcaption></figure></div>
<ul>
<li><b>K1</b> — D/W (<code>D/WET</code>): dry / distortion mix.</li>
<li><b>K2</b> — distortion type (DIST): OFF · OVR · DIST · FUZZ. Holding <kbd>HOME</kbd> turns K2 into DRIVE — the amount of processing.</li>
<li><b>K3</b> — PAN.</li>
<li><b>K4</b> — VOL.</li>
</ul>
<p>The transfer curve is on the left (the grey straight line is no processing). On the right are the <b>OUTPUT VU meters</b>: the live L/R level <i>after</i> AMP (VOL and PAN, including modulation). The scale is −54…+3 dB; the bright bar is the held peak, which falls back smoothly, the grey trail is the intermediate level. Drum tracks show VU just like the others.</p>
<h3>Page 2 — SENDS</h3>
<div class="shots"><figure><img alt="02_AMP_tab2" width="240" height="240"><figcaption>SENDS: line thickness follows the send level</figcaption></figure></div>
<ul>
<li><b>K1</b> — SEND DELAY.</li>
<li><b>K2</b> — SEND REVERB.</li>
<li><b>K3</b> — SEND CHORUS.</li>
</ul>
<p>The screen draws the routing: the track on the left, the sends to the effects on the right (line thickness = level). Sends are tapped <b>after the channel fader</b>: level 0 on the TRACKS screen (SEL) mutes the effects too.</p>
<h3>Page 3 — TRANSIENT</h3>
<div class="shots"><figure><img alt="02_AMP_tab3" width="240" height="240"><figcaption>TRANSIENT: the hit before (grey fill) and after the shaper (white line)</figcaption></figure></div>
<p><b>K1</b> — TRANSIENT. The shaper follows the signal rather than a note-on timer: a fast (~1.5 ms) and a slow (~30 ms) envelope are compared — on an attack the gain rises to +160 % of the knob, on sustain it drops to −40 %. It works on the dry signal only: the delay/reverb/chorus sends get an even level and no longer ring with the hit.</p>""",
    # #bpm body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "bpm_html": """<p><kbd>HOME</kbd> + <kbd>PLAY</kbd> opens the tempo screen.</p>
<div class="shots"><figure><img alt="14_BPM_CLICK_tab1" width="240" height="240"><figcaption>Tempo screen: counters on top, BPM below</figcaption></figure></div>
<p>Tempo is the <b>SELECT</b> knob (40–300 BPM, 0.5 steps). The current BPM is shown large at the bottom centre; above it, four squares mark the beat (the filled square = the current quarter).</p>
<p>The metronome is set with the knobs at the bottom of this same screen:</p>
<ul>
<li><b>K1</b> CLICK — on/off (OFF/ON).</li>
<li><b>K2</b> VOL — click volume.</li>
<li><b>K3</b> PRE — count-in: OFF or 1BAR (one bar of clicks before playback).</li>
<li><b>K4</b> SOUND — click sound (CLK).</li>
</ul>
<p>The numbers on top are diagnostics — they show where the device is struggling:</p>
<ul>
<li><b>CPU %</b> — audio render load.</li>
<li><b>XRUN</b> — missed render deadlines.</li>
<li><b>MAX µs</b> — the longest render block; highlighted over 4000.</li>
<li><b>UND / MISS</b> — USB ring underruns and missed packets; MISS highlights over 0.</li>
<li><b>LIM dB</b> — how much the master limiter is currently compressing.</li>
<li><b>OVR / LATE / STALL</b> — the USB ring: overflows / late blocks / host stopped reading; over 0 = lost frames.</li>
</ul>""",
    # #flt body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "flt_html": """<p><kbd>OP4</kbd> opens the filter. Each oscillator has its own filter, envelope and amplifier. Switch pages by holding <kbd>OP4</kbd> + a white key.</p>
<div class="shots"><figure><img alt="03_FLT_tab1" width="240" height="240"><figcaption>Page 1 — the OSC1 filter (F1)</figcaption></figure></div>
<p><b>Page 1 — F1 (OSC1).</b></p>
<ul>
<li><b>K1</b> CUTOFF — cutoff frequency.</li>
<li><b>K2</b> RESO — resonance.</li>
<li><b>K3</b> TYPE — OFF · LP · HP · BP (plus COMB in the no-mirror firmware).</li>
<li><b>K4</b> ENV — envelope amount; holding <kbd>HOME</kbd> turns K4 into the dry/wet mix (D/WET).</li>
</ul>
<div class="shots"><figure><img alt="03_FLT_tab2" width="240" height="240"><figcaption>Page 2 — the OSC2 filter (F2)</figcaption></figure></div>
<p><b>Page 2 — F2 (OSC2).</b> The same four knobs for the second oscillator.</p>
<div class="shots"><figure><img alt="03_FLT_tab3" width="240" height="240"><figcaption>Page 3 — filter-1 envelope (E1)</figcaption></figure></div>
<p><b>Page 3 — filter-1 envelope (E1), ADSR.</b> Holding <kbd>HOME</kbd> turns the knobs into the envelope's DRIVE / PAN / VOL.</p>
<div class="shots"><figure><img alt="03_FLT_tab4" width="240" height="240"><figcaption>Page 4 — filter-2 envelope (E2)</figcaption></figure></div>
<p><b>Page 4 — filter-2 envelope (E2), ADSR.</b> Holding <kbd>HOME</kbd> — the envelope's DRIVE / PAN / VOL.</p>
<h3>Filter types</h3>
<p>The type is picked with <b>K3</b>; the response curve is drawn on screen. The frames below share the same CUTOFF and RESO — so you can see each type's shape.</p>
<div class="shots"><figure><img alt="flt_type_off" width="240" height="240"></figure></div>
<p><b>OFF — no filter.</b> The signal passes as-is.</p>
<div class="shots"><figure><img alt="flt_type_lp" width="240" height="240"></figure></div>
<p><b>LP — low-pass.</b> Passes everything below CUTOFF, cuts above. The lower the CUTOFF, the darker the sound.</p>
<div class="shots"><figure><img alt="flt_type_hp" width="240" height="240"></figure></div>
<p><b>HP — high-pass.</b> Cuts everything below CUTOFF, passes above. Removes mud and low rumble.</p>
<div class="shots"><figure><img alt="flt_type_bp" width="240" height="240"></figure></div>
<p><b>BP — band-pass.</b> Passes only a band around CUTOFF — a resonant, “telephone” tone.</p>
<div class="shots"><figure><img alt="flt_type_comb" width="240" height="240"></figure></div>
<p><b>COMB — comb filter.</b> Only in the <code>m-worm.fwsc</code> package (no screen mirror): CUTOFF sets the comb period (pitch, from ~344 Hz up), RESO sets the feedback ring; the filter envelope sweeps the pitch just like it sweeps cutoff on LP/HP/BP. The mirror package <code>m-worm_MRR.fwsc</code> has no COMB type — OFF/LP/HP/BP only.</p>
<p>Drum tracks (FM-DRUM / MD DRUM): no filters — <kbd>OP4</kbd> does not open and is not lit on HOME, the signal goes straight to the Amplifier.</p>""",
    # #env body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "env_html": """<p><kbd>ENV</kbd> opens the envelopes — they shape how a note's volume moves over time. Per track there are two regular envelopes, one for each oscillator, plus a third assignable one you can hang on any parameter (for example the filter cutoff, so the filter “opens” together with the note). Switch pages by holding <kbd>ENV</kbd> + a white key.</p>
<div class="shots"><figure><img alt="05_ENV_tab1" width="240" height="240"></figure></div>
<p><b>First oscillator's envelope.</b></p>
<ul>
<li><b>K1</b> ATK — attack: how fast the note reaches full volume.</li>
<li><b>K2</b> DEC — decay: how fast it falls to the sustain level.</li>
<li><b>K3</b> SUS — sustain: the level while the key is held.</li>
<li><b>K4</b> REL — release: how fast it fades after the key is let go.</li>
</ul>
<p>Holding <kbd>HOME</kbd> turns the same knobs into the envelope's DRIVE / PAN / VOL.</p>
<div class="shots"><figure><img alt="05_ENV_tab2" width="240" height="240"></figure></div>
<p><b>Second oscillator's envelope.</b> The same four knobs.</p>
<div class="shots"><figure><img alt="05_ENV_tab3" width="240" height="240"></figure></div>
<p><b>The assignable envelope.</b> Holding <kbd>HOME</kbd>, <b>K1</b> DEST picks which parameter it moves, <b>K2</b> DEPTH sets how strongly (bipolar, either way from centre). Without HOME this page shows its ordinary ADSR, like the others.</p>
<h3>LINK — when envelopes move together</h3>
<p>Sometimes the second envelope does not need its own settings — it is easier to make it copy the first one. That is what the LINK screen is for. Double-tap <kbd>ENV</kbd> (two short taps) to open it: the first tap lands you in the envelopes menu, the second tap in a row goes straight to LINK. Leave with a single <kbd>ENV</kbd> press (back to the envelopes menu) or any other menu button. Holding <kbd>ENV</kbd> still pages through the envelopes — LINK only opens from two short taps in a row.</p>
<div class="shots"><figure><img alt="27_LINK_tab1" width="240" height="240"></figure></div>
<p>The K1–K4 knobs behave like ordinary knobs with endstops: turn clockwise all the way for <b>ON</b>, counterclockwise all the way for <b>OFF</b>; at the endstop the encoder just spins freely and changes nothing. A full white arc means the link is on, an empty grey arc means off.</p>
<ul>
<li><b>K1 · AMP ENV</b> — the second oscillator's volume envelope copies the first one's: attack, decay, sustain and release all come from the first envelope, and the second envelope's own settings stop affecting the sound.</li>
<li><b>K2 · FLT ENV</b> — the second filter's envelope copies the first filter's envelope (its attack, decay, sustain and release).</li>
<li><b>K3 · FLT</b> — the second filter copies the first filter as a whole: cutoff, resonance, type, mix and envelope amount all come from the first filter, so the second filter's page knobs stop affecting the sound. The envelope driving the second filter stays its own, unless K2 or K4 is on.</li>
<li><b>K4 · ALL ENV</b> — all four envelopes (both oscillator and both filter ones) follow the first oscillator envelope's settings. It overrides K1 and K2: with K4 on, the filter envelopes follow the first oscillator envelope instead of the first filter envelope.</li>
</ul>
<p>The “following” envelopes' settings are not erased — they are simply ignored while the link is on. The leaders (the first envelope and the first filter) keep working as usual. The assignable envelope is not affected by links. The state is stored with the pattern and survives saving and reboot; in banks saved before LINK existed, everything is off. The screen is available on regular audio tracks only: on FM-DRUM / MD DRUM and MIDI tracks the ENV button is inactive.</p>""",
    # #lfo body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "lfo_html": """<p><kbd>LFO</kbd> opens the LFO editor: 4 LFOs per track, each with its own knobs and its own target parameter. The <kbd>LFO</kbd> button itself pages nothing. Hold <kbd>LFO</kbd> and the white keys light up to show which LFO is selected; pressing again picks LFO 1–4.</p>
<div class="shots"><figure><img alt="04_LFO_tab1" width="240" height="240"></figure></div>
<p><b>One LFO (the first one is on screen).</b> The other three are set up exactly the same way.</p>
<ul>
<li><b>K1</b> DEST — the target parameter.</li>
<li><b>K2</b> SPEED — speed.</li>
<li><b>K3</b> DEPTH — amount; bipolar (−127…+127): centre 0 = no modulation, left = inverted.</li>
<li><b>K4</b> WAVE — shape: TRI · SIN · SQR · SAW · RND · EXP · RAMP · TDS.</li>
</ul>
<div class="shots"><figure><img alt="lfo_dest_list" width="240" height="240"></figure></div>
<p><b>Picking the target (DEST).</b> Turn K1 and a list of every device parameter opens; the choice confirms itself a second after you stop. The FM and drum engines have their own lists.</p>
<div class="shots"><figure><img alt="lfo_home_modesync" width="240" height="240"></figure></div>
<p><b>Run mode and sync.</b> Hold <kbd>HOME</kbd> on the LFO page — the knobs swap to the extra set:</p>
<ul>
<li><b>K1</b> MODE — run mode: FREE (runs freely), HOLD (holds its last value until retriggered), ONE (one cycle, then stops), HALF (half a cycle, then stops).</li>
<li><b>K2</b> SYNC — tempo sync (OFF/ON). With SYNC on, the SPEED knob on the right steps through divisions: 1/16 · 1/8 · 1/4 · 1/2 · 1/1 · 2/1 · 4/1.</li>
<li><b>K3</b> SPEED — the same speed as K2 on the main page; there is no fourth knob here.</li>
</ul>
<p>In free mode (SYNC off) the bottom of SPEED is exponential down to 0.005 Hz (200 s period) for super-slow sweeps.</p>
<div class="shots"><figure><img alt="lfo_tds_main" width="240" height="240"></figure></div>
<p><b>The TDS wave</b> (Mutable Instruments Tides). Pick TDS with K4 — on the main page SPEED is then labelled <b>FREQ</b>. Hold <kbd>HOME</kbd> and the TDS knobs appear:</p>
<div class="shots"><figure><img alt="lfo_tds_home" width="240" height="240"></figure></div>
<ul>
<li><b>K2</b> SLOPE — the rise/fall tilt of the wave.</li>
<li><b>K3</b> SMOOTH — shape smoothing (sharper/softer corners).</li>
<li><b>K4</b> SHIFT — shifts the whole shape up/down.</li>
</ul>
<p>MODE stays the first knob, just like on the regular HOME page.</p>
<div class="shots"><figure><img alt="lfo_map" width="240" height="240"></figure></div>
<p><b>Quick assignment from any page.</b> Hold <kbd>LFO</kbd> in any menu (except the LFO editor itself): the screen does not switch, an “LFO MAP” banner appears on top. The white keys pick which LFO to bind (busy ones are lit), and turning any parameter knob in the current menu binds it to that LFO — the assignment applies immediately. The banner lists the LFOs already in use and shows the last binding (“LFO1 &gt; OSC1 WAVE”).</p>
<div class="shots"><figure><img alt="04_LFO_tab2" width="240" height="240"></figure><figure><img alt="04_LFO_tab3" width="240" height="240"></figure><figure><img alt="04_LFO_tab4" width="240" height="240"></figure></div>
<p>LFOs 2, 3 and 4 use the same knob set as the first (pick them with hold-LFO + white key).</p>""",
    # #fx body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "fx_html": """<p><kbd>FX</kbd> opens the effects editor: 3 pages — delay, reverb, chorus. Switch pages by holding <kbd>FX</kbd> + a white key.</p>
<div class="shots"><figure><img alt="06_FX_tab1" width="240" height="240"><figcaption>Page 1 — DELAY</figcaption></figure></div>
<p><b>Page 1 — DELAY.</b></p>
<ul>
<li><b>K1</b> TIME — delay time: values 0–9 are tempo divisions (1/16, 1/12T, 1/16., 1/8, 1/6T, 1/8., 1/4, 1/2T, 1/4., 1/2), 10 and up is free time 10 ms–0.5 s. Press <kbd>HOME</kbd> on the DELAY page to toggle sync/free (no time jump). Long divisions do not fold: the ring is ~1 s, so at 120 BPM 1/4 = 0.5 s and 1/2 = 1.0 s.</li>
<li><b>K2</b> FDBK — feedback.</li>
<li><b>K3</b> FILT — the feedback-loop filter.</li>
<li><b>K4</b> MIX — echo level.</li>
</ul>
<p>The echo is stereo ping-pong: feedback is taken from the far (right) tap, so repeats bounce L/R. TIME changes crossfade the taps — no clicks.</p>
<div class="shots"><figure><img alt="06_FX_tab2" width="240" height="240"><figcaption>Page 2 — REVERB</figcaption></figure></div>
<p><b>Page 2 — REVERB.</b></p>
<ul>
<li><b>K1</b> SIZE — room size.</li>
<li><b>K2</b> DECAY — decay time.</li>
<li><b>K3</b> DAMP — high-frequency damping (darker/brighter).</li>
<li><b>K4</b> MIX — reverb level.</li>
</ul>
<p>The reverb is stereo (8 combs) with a smoothly fading tail.</p>
<div class="shots"><figure><img alt="06_FX_tab3" width="240" height="240"><figcaption>Page 3 — CHORUS</figcaption></figure></div>
<p><b>Page 3 — CHORUS.</b></p>
<ul>
<li><b>K1</b> RATE — modulation rate.</li>
<li><b>K2</b> DEPTH — modulation depth.</li>
<li><b>K3</b> DELAY — base line delay.</li>
<li><b>K4</b> MIX — chorus level.</li>
</ul>""",
    # #sel body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "sel_html": """<p><kbd>SEL</kbd> opens the TRACKS screen (press again to close). White keys <b>1–6</b> select audio tracks T1…T6, <b>13–16</b> select MIDI tracks M4…M1.</p>
<div class="shots"><figure><img alt="15_TRACKS_tab1" width="240" height="240"><figcaption>TRACKS: tracks, levels, mutes</figcaption></figure></div>
<p>The screen shows all 6 audio and 4 MIDI tracks: name and engine on the left, the current page's mini-sequence with the playhead in the middle, level and mute/activity on the right. The selected track is filled, the others are rings; a muted track shows <b>M</b>, a sounding one a dot.</p>
<ul>
<li><b>Track level:</b> on the TRACKS screen select a track and turn the <b>SELECT</b> encoder; the same on the Amplifier screen (OP3, K4 VOL).</li>
<li><b>MUTE:</b> hold <kbd>HOME</kbd> and press a step — <b>1–6</b> for T1…T6, <b>13–16</b> for M4…M1.</li>
</ul>
<p>The bottom-right of the footer always shows the map: <code>T1…T6</code> for audio tracks or <code>M1…M4</code> for MIDI. The selected track is filled, the others are rings; the step LEDs show the tracks: the selected one breathes, a muted one is dim, the rest are bright.</p>
<div class="shots"><figure><img alt="BONUS_MUTE_TRACKS" width="240" height="240"><figcaption>TRACKS: selected track and mutes</figcaption></figure></div>
<p><b>Copying a track.</b> In TRACKS hold a track key and press <kbd>OP6</kbd> to copy, <kbd>PIT</kbd> to paste, <kbd>GLO2</kbd> to clear. The whole channel is copied: patch, sequence, sequencer settings and automation. <code>COPIED / PASTED / CLEARED</code> confirms the action.</p>""",
    # #arp body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "arp_html": """<p><kbd>ARP</kbd> opens the arpeggiator. It works for the internal sound and for MIDI out.</p>
<div class="shots"><figure><img alt="19_ARPEGGIO_tab1" width="240" height="240"><figcaption>Page 1 — MODE / OCT</figcaption></figure></div>
<p><b>Page 1.</b></p>
<ul>
<li><b>K1</b> MODE — OFF · UP · DOWN · UPDN · RND.</li>
<li><b>K2</b> SPEED — arpeggio speed (tempo divisions).</li>
<li><b>K3</b> OCT — octaves (1–4).</li>
<li><b>K4</b> GATE — arpeggio note length.</li>
</ul>
<div class="shots"><figure><img alt="19_ARPEGGIO_tab2" width="240" height="240"><figcaption>Page 2 — ARP &gt; MIDI</figcaption></figure></div>
<p><b>Page 2.</b></p>
<ul>
<li><b>K1</b> QUANT — arpeggio grid quantize.</li>
<li><b>K2</b> TO MIDI — arpeggio notes also go to the chosen MIDI track (OFF / M1…M4).</li>
</ul>
<p>On a MIDI track the arpeggiator is separate: MODE / SPEED / OCT / GATE plus CHAN; a held chord becomes an arpeggio on the output.</p>""",
    # #save body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "save_html": """<p><kbd>EDIT</kbd> opens the picker: a tap — patterns (A01…A16), a 2 s hold — banks (A…H). Pick with the white keys, like pages; the screen closes itself after 10 s idle.</p>
<div class="shots"><figure><img alt="08_PATTERN_tab1" width="240" height="240"><figcaption>Pattern list (EDIT tap)</figcaption></figure></div>
<p><b>Pattern.</b> <kbd>SAVE</kbd> anywhere opens the save dialog (pattern number, how many tracks and steps, occupied/empty, MEM n/16); <kbd>OCT +</kbd> — YES, <kbd>OCT −</kbd> — NO.</p>
<div class="shots"><figure><img alt="BONUS_SAVE_PATTERN_YES" width="240" height="240"><figcaption>Saving a pattern: YES</figcaption></figure></div>
<p><b>Bank.</b> <kbd>GLO</kbd> + <kbd>SAVE</kbd> — the whole-bank save dialog (bank letter, how many patterns used).</p>
<div class="shots"><figure><img alt="07_PATTERN_BANK_tab1" width="240" height="240"><figcaption>Pattern banks (EDIT hold)</figcaption></figure></div>
<div class="shots"><figure><img alt="BONUS_SAVE_BANK_NO" width="240" height="240"><figcaption>Saving a bank: NO</figcaption></figure></div>
<p><b>Preset.</b> Hold <kbd>SAVE</kbd> for 2 s anywhere — the current track's sound goes to the chosen preset, no dialog.</p>
<div class="shots"><figure><img alt="16_PRESETS_tab1" width="240" height="240"><figcaption>Presets: the list</figcaption></figure></div>
<p>While playing, saving is deferred until STOP (the screen says SAVE AT STOP).</p>""",
    # #glo body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "glo_html": """<p><kbd>GLO</kbd> opens the global settings. Pick with the <b>SELECT</b> knob, apply with <kbd>OCT +</kbd>, cancel with <kbd>OCT −</kbd>; the footer hints (“SELECT KNOB” / “OCT+ APPLY”). Switch pages by holding <kbd>GLO</kbd> + a white key. Ten pages in total.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab1" width="240" height="240"><figcaption>Page 1 — AUDIO: USB audio out</figcaption></figure></div>
<p><b>Page 1 — AUDIO.</b> The USB audio output (one mode at a time):</p>
<ul>
<li><b>MASTER</b> — 24 bit / 48,000 Hz.</li>
<li><b>TRK 1–3</b> — 16 bit / 44,100 Hz.</li>
<li><b>TRK 4–6</b> — 16 bit / 44,100 Hz.</li>
<li><b>FX</b> — 16 bit / 44,100 Hz.</li>
</ul>
<div class="shots"><figure><img alt="22_SETTINGS_tab2" width="240" height="240"><figcaption>Page 2 — MIDI: USB-MIDI mode</figcaption></figure></div>
<p><b>Page 2 — MIDI.</b> USB-MIDI mode: <b>COMPUTER (DEVICE)</b> — the FM-1 as a USB device, or <b>EXTERNAL (HOST)</b> — the FM-1 as a USB host for external MIDI keyboards and synths. In host mode the screen shows the connection state; <kbd>OCT +</kbd> here is PANIC (All Notes Off on the MIDI tracks).</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab3" width="240" height="240"><figcaption>Page 3 — SPEAKER</figcaption></figure></div>
<p><b>Page 3 — SPEAKER.</b> Speaker/headphones: <b>ALWAYS ON</b> (default) or <b>MUTED WHEN USB</b> — with an active computer connection the speaker and headphones mute, USB audio is unaffected; unplugging USB brings them back.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab4" width="240" height="240"><figcaption>Page 4 — USB: mode</figcaption></figure></div>
<p><b>Page 4 — USB.</b> Port mode: <b>MASS STORAGE</b> (a disk: transfer, edit and save patterns and banks in the <code>mworm_tool.html</code> utility) or <b>AUDIO + MIDI</b> (default). One mode at a time.</p>
<div class="note warn"><b>Important</b>USB mode is <b>AUDIO + MIDI</b> by default. Always switch back from MASS STORAGE to AUDIO + MIDI: otherwise USB Audio and MIDI stop working, and the device can no longer be flashed or updated!</div>
<div class="shots"><figure><img alt="22_SETTINGS_tab5_COLOR_DG1" width="240" height="240"><figcaption>Page 5 — COLOR: DIGITONE</figcaption></figure><figure><img alt="22_SETTINGS_tab5_COLOR_DG2" width="240" height="240"><figcaption>COLOR: DG2</figcaption></figure><figure><img alt="22_SETTINGS_tab5_COLOR_MD" width="240" height="240"><figcaption>COLOR: Machinedrum</figcaption></figure><figure><img alt="22_SETTINGS_tab5_COLOR_MM" width="240" height="240"><figcaption>COLOR: Monomachine</figcaption></figure></div>
<p><b>Page 5 — COLOR.</b> Screen colour schemes: DIGITONE (DG1/DG2), Machinedrum, Monomachine. The scheme previews live, <kbd>OCT +</kbd> keeps it, <kbd>OCT −</kbd> restores the previous one; the choice is remembered in the project.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab6_SEQ" width="240" height="240"><figcaption>Page 6 — SEQ Page Dup</figcaption></figure></div>
<p><b>Page 6 — SEQ (Page Dup).</b> <b>OFF</b> (default): new SEQ pages are empty. <b>ON</b>: copies the 1–2 source pages cyclically into the new ones (up to 8), including steps, p-locks and automation; with 3+ different pages the new ones stay empty.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab7_MIDIIN" width="240" height="240"><figcaption>Page 7 — MIDI IN</figcaption></figure></div>
<p><b>Page 7 — MIDI IN.</b> Incoming-note routing: <b>BY CHANNEL</b> (default) — T1–T6 listen on channels 1–6 and M1–M4 are output-only; <b>SELECTED TRACK</b> — everything plays on the selected track.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab8_INROUTE" width="240" height="240"><figcaption>Page 8 — IN ROUTE</figcaption></figure></div>
<p><b>Page 8 — IN ROUTE.</b> Each of T1–T6 gets its own input channel — OFF or 1–16, no repeats. A white key selects the track, the <b>K4</b> knob cycles channels, <kbd>OCT +</kbd> applies, <kbd>OCT −</kbd> cancels. Defaults to <code>T1 = CH1 … T6 = CH6</code>; BY CHANNEL mode only.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab9_LANG" width="240" height="240"><figcaption>Page 9 — LANG</figcaption></figure></div>
<p><b>Page 9 — LANG.</b> Interface language — ENGLISH (default) / RUSSIAN; SELECT picks, OCT+ applies, remembered.</p>
<div class="shots"><figure><img alt="22_SETTINGS_tab10_SYNC" width="240" height="240"><figcaption>Page 10 — SYNC</figcaption></figure></div>
<p><b>Page 10 — MIDI SYNC.</b> sync to USB MIDI clock and transport. OFF (default) — no clock is sent or followed. ON — automatic master/slave: with no external clock the FM-1 itself sends 24 PPQN clock pulses plus START/STOP (PLAY/STOP); as soon as an external clock arrives, the FM-1 becomes the slave — its tempo follows the external clock, it stops sending its own, START starts playback from the beginning, STOP stops, CONTINUE resumes from the current position. External transport is never echoed back to USB. If the external clock disappears for over half a second, the FM-1 becomes master again. The hint on the page shows the mode: USB CLOCK + START/STOP (off), SENDING USB CLOCK (master), FOLLOWING USB CLOCK (slave). SELECT chooses, OCT+ applies, the setting is remembered.</p>""",
    # #midi body (owner rewrite, 2026-12-16), mirror of the RU block above.
    "midi_html": """<p>On a MIDI track, OP2/OP3 give MIDI OUT and CC. Input reaches the track by channel (see GLO &gt; MIDI IN / IN ROUTE).</p>
<div class="shots"><figure><img alt="23_MIDI_tab1" width="240" height="240"><figcaption>MIDI OUT: channel and program</figcaption></figure></div>
<p><b>MIDI OUT, page 1.</b> The 1–16 channel grid (selected filled in), below it <b>PROGRAM</b> and <b>BANK MSB / LSB</b>. The SELECT knob on this track cycles channels.</p>
<div class="shots"><figure><img alt="23_MIDI_tab2" width="240" height="240"><figcaption>MIDI OUT, page 2 (mixer)</figcaption></figure></div>
<p><b>MIDI OUT, page 2 — mixer.</b></p>
<ul>
<li><b>K1</b> VOL — CC7.</li>
<li><b>K2</b> PAN — CC10.</li>
<li><b>K3</b> CC number (slot pick).</li>
<li><b>K4</b> MUTE — track mute.</li>
</ul>
<div class="shots"><figure><img alt="24_CC_tab1" width="240" height="240"><figcaption>CC: four lanes, live values</figcaption></figure></div>
<p><b>CC, page 1 — values.</b> Four free CC lanes: the bars show live values, the numbers under them are the CC numbers (or OFF).</p>
<div class="shots"><figure><img alt="24_CC_tab2" width="240" height="240"><figcaption>CC: controller numbers</figcaption></figure></div>
<p><b>CC, page 2 — numbers.</b> The same four lanes: the CC number for each slot.</p>""",
    "rec_html": """<p>On first power-up the device is already in synthesizer mode — that is the default: the keys play notes, the sequencer is silent. To record what you play, first set the sequence size with <kbd>SEQ</kbd>.</p>
<h3>SEQ PAGE page</h3>
<div class="shots"><figure><img alt="09_SEQ_PAGE_tab1" width="240" height="240"><figcaption>SEQ PAGE: Pages · View · Length · Dir</figcaption></figure></div>
<ul>
<li><b>PAGES</b> — the number of pages. One page = 16 steps, maximum 8 pages = 128 steps.</li>
<li><b>VIEW</b> — the page currently shown and edited.</li>
<li><b>LENGTH</b> — sequence length in steps (1–128): shorten or extend inside the pages.</li>
<li><b>DIR</b> — direction: forward (&gt;&gt;), backward (&lt;&lt;), pendulum/ping-pong (&lt;&gt;) and random (??).</li>
</ul>
<p>Press <kbd>HOME</kbd> on the SEQ PAGE page to open EUCLID, press <kbd>HOME</kbd> again for GRID SIZE (polymeter: each track has its own length and speed).</p>
<div class="shots"><figure><img alt="20_EUCLID_tab1" width="240" height="240"><figcaption>EUCLID (HOME on SEQ PAGE)</figcaption></figure><figure><img alt="26_GRID_SIZE_tab1" width="240" height="240"><figcaption>GRID SIZE (second HOME): GRID · SPEED · PAGES · SWING</figcaption></figure></div>
<h3>Live Record</h3>
<p>Once the sequencer is set up, hold <kbd>REC</kbd> for about 0.4 s and release: the sequencer starts, recording stays on, and the <kbd>REC</kbd> button blinks red. The white keys record notes live; the sound knobs record automation onto the current step. Press <kbd>REC</kbd> again or <kbd>PLAY</kbd> (stop) to end recording; if you came from the step editor, the device returns to it. On STEPS page 3, <b>REC QUANT</b> decides whether recorded notes snap to the step (<code>ON</code>) or keep the played offset (<code>OFF</code>).</p>
<h3>Editing steps</h3>
<p>A short <kbd>REC</kbd> press opens the sequencer editor. A step is set with a white key; the black keys are function keys. Hold a step and turn a parameter — the value is written into that step (P-lock). Hold a step and press <kbd>OCT +</kbd>/<kbd>OCT −</kbd> — the step is nudged in time (microtiming).</p>
<p>The <kbd>MONO</kbd>/<kbd>POLY</kbd> keys flip pages quickly: MONO — previous page, POLY — next (works even while a step is held). The pages are shown at the bottom of the screen as small squares: a full square is the page playing now, a dot inside means the page has data, an underline marks the page being edited — the squares show where the sequencer cursor is.</p>
<div class="shots"><figure><img alt="12_MICROTIMING_tab1" width="240" height="240"><figcaption>Step microtiming</figcaption></figure><figure><img alt="BONUS_MICROTIMING_OVERVIEW" width="240" height="240"><figcaption>Overview of all page microtimings (NOTE TRIG + HOME)</figcaption></figure></div>
<p>To see all microtimings on the current page, open NOTE TRIG (<kbd>OP1</kbd>) and hold <kbd>HOME</kbd>.</p>
<p><kbd>OP1</kbd> opens the step editor (NOTE TRIG). Holding <kbd>OP1</kbd> shows 3 pages:</p>
<div class="shots"><figure><img alt="00_NOTE_TRIG_tab1" width="240" height="240"><figcaption>NOTE TRIG page 1/3</figcaption></figure><figure><img alt="00_NOTE_TRIG_tab2" width="240" height="240"><figcaption>Page 2/3: filter and LFO triggers, portamento</figcaption></figure><figure><img alt="01_note_trig_3" width="240" height="240"><figcaption>Page 3/3: scale, root, record quantize, transpose</figcaption></figure></div>
<ul>
<li><b>Page 1</b> — the step note. <b>K1</b> — ROOT (hold a step and turn K1), <b>K2</b> — VEL (velocity), <b>K3</b> — LEN (note length), <b>K4</b> — PROB (play probability).</li>
<li><b>Page 2</b> — filter and LFO triggers (on/off) and portamento.</li>
<li><b>Page 3</b> — SCALE, ROOT (scale root), REC QUANT (record quantize), TRANSP (sequence transpose).</li>
</ul>
<p><kbd>EDIT</kbd> in the step editor opens the extra menu: RETRIG and Trig Condition.</p>
<div class="shots"><figure><img alt="04_note_trig_edit" width="240" height="240"><figcaption>EDIT: retrigger and Trig Condition</figcaption></figure></div>
<h3>Copying a step</h3>
<p>In the step editor hold a step and press <kbd>OP6</kbd> (F#4) to copy, <kbd>PIT</kbd> (G#4) to paste, <kbd>GLO2</kbd> (A#4) to clear. The whole step is copied: note, VEL/LEN/PROB/COND, microtiming, RETRIG, chord and p-locks.</p>
<div class="shots"><figure><img alt="BONUS_COPY_STEP" width="240" height="240"><figcaption>COPIED: step copied</figcaption></figure><figure><img alt="BONUS_PASTE_STEP" width="240" height="240"><figcaption>PASTED: inserted into another step</figcaption></figure><figure><img alt="BONUS_CLEAR_STEP" width="240" height="240"><figcaption>CLEARED: step cleared</figcaption></figure></div>""",
    "drums_add": """<p><b>Button lights:</b> on a drum track the <b>ENV</b> button does not light up — FM-DRUM and MD have no OSC envelopes. <b>EDIT</b> stays available: it opens Trig Condition and the step settings. This was fixed in 1.5 (ENV could light on a drum track before).</p>
""",
    "amp_add": """<p><b>TRANSIENT</b> (AMP tab 3) follows the signal rather than a note-on timer. A fast (~1.5 ms) and a slow (~30 ms) envelope are compared: on an attack the gain rises to +160 % of the knob, on sustain it drops to −40 %. It works on the dry signal only: the delay/reverb/chorus sends get an even level and no longer ring with the hit.</p>
<p><b>OUTPUT VU meters</b> on AMP tab 1 show the live L/R level <i>after</i> AMP (VOL and PAN, including modulation). The scale is −54…+3 dB; the bright bar is the held peak, which falls back smoothly. Drum tracks show VU just like the others.</p>
""",
    "sel_add": """<p><b>Track map.</b> The bottom-right of the footer always shows the map: <code>T1…T6</code> for audio tracks or <code>M1…M4</code> for MIDI. The selected track is filled, the others are rings; on the TRACKS screen a muted track shows <b>M</b>, a sounding one a dot.</p>
<p><b>Copying a track.</b> In TRACKS hold a track key and press <kbd>OP6</kbd> to copy, <kbd>PIT</kbd> to paste, <kbd>GLO2</kbd> to clear. The whole channel is copied: patch, sequence, sequencer settings and automation. <code>COPIED / PASTED / CLEARED</code> confirms the action.</p>
<div class="shots"><figure><img src="IMG" alt="BONUS_MUTE_TRACKS" width="240" height="240"><figcaption>TRACKS: selected track and two mutes</figcaption></figure></div>
""",
    "glo_add159": """<p><b>IN ROUTE</b> (tab 8): each of T1–T6 gets its own input channel — OFF or 1–16, no repeats. A white key selects the track, the K4 knob cycles channels, <b>OCT+</b> applies, <b>OCT−</b> cancels. Defaults to <code>T1 = CH1 … T6 = CH6</code>; BY CHANNEL mode only.</p>
""",
    "comb_add16": """<p><b>COMB</b> (only in the <code>m-worm.fwsc</code> package, no screen mirror): a comb filter. <b>CUTOFF</b> sets the comb period (pitch, from ~344 Hz up), <b>RESO</b> sets the feedback ring; the filter envelope sweeps the pitch just like it sweeps cutoff on LP/HP/BP. The mirror package <code>m-worm_MRR.fwsc</code> has no COMB type — OFF/LP/HP/BP only.</p>
""",
    "flt_shots16": """<div class="shots" data-added="flt-shots16"><figure><img alt="flt_type_off" width="240" height="240"><figcaption>OFF — no filter</figcaption></figure><figure><img alt="flt_type_lp" width="240" height="240"><figcaption>LP — low-pass</figcaption></figure><figure><img alt="flt_type_hp" width="240" height="240"><figcaption>HP — high-pass</figcaption></figure><figure><img alt="flt_type_bp" width="240" height="240"><figcaption>BP — band-pass</figcaption></figure><figure><img alt="flt_type_comb" width="240" height="240"><figcaption>COMB — comb filter (m-worm.fwsc only)</figcaption></figure></div>
""",
    "lfo_add159": """<p><b>DEPTH is bipolar</b> (−127…+127): center 0 = no modulation, left = inverted; defaults to 0, WAVE defaults to TRI. In free mode the bottom of SPEED is exponential down to 0.005 Hz (200 s period) for super-slow sweeps.</p>
""",
    "fx_add159": """<p><b>Delay TIME</b>: values 0–9 are tempo divisions (1/16, 1/12T, 1/16., 1/8, 1/6T, 1/8., 1/4, 1/2T, 1/4., 1/2), 10 and up is free time 10 ms–0.5 s. Press <kbd>HOME</kbd> on the DELAY page to toggle sync/free (no time jump). The echo bounces L→R in stereo; <b>Reverb</b> is stereo (8 combs) with a smoothly fading tail.</p>
""",
    "env_add1510": """<h3>The LINK screen</h3>
<p><b>Entry and exit.</b> Double-click <kbd>ENV</kbd> (two short taps) to open the <b>ENV LINKS</b> screen — the first tap lands you in the envelopes menu. To leave, press <kbd>ENV</kbd> once to return to the envelopes menu, or use any other menu button. Holding <kbd>ENV</kbd> still pages through OSC1 / OSC2 / FREE: LINK opens only after two short taps in a row.</p>
<p><b>Controls.</b> Each knob <kbd>K1–K4</kbd> behaves like a regular knob with endstops: clockwise drives it to <b>ON</b>, counterclockwise to <b>OFF</b>; at the endstop the encoder turns freely without changing anything. A full white arc means the link is on, an empty grey arc means off.</p>
<div class="shots"><figure><img src="IMG" alt="27_LINK_tab1" width="240" height="240"><figcaption>ENV LINKS: K1 AMP ENV and K3 FLT are on, K2 FLT ENV and K4 ALL ENV are off</figcaption></figure></div>
<p><b>What links to what:</b></p>
<ul>
<li><b>K1 · AMP ENV</b> — the OSC2 amplifier envelope (<b>E3</b>) follows the OSC1 envelope (<b>E0</b>): ATK / DEC / SUS / REL come from E0, E3's own values no longer affect the sound.</li>
<li><b>K2 · FLT ENV</b> — the filter-2 envelope (<b>E2</b>) follows the filter-1 envelope (<b>E1</b>) ADSR.</li>
<li><b>K3 · FLT</b> — the second filter copies the first as a whole: CUTOFF, RESO, TYPE, D/WET and ENV amount all come from F1, so the F2 page knobs stop affecting the sound while the link is on. The envelope driving F2 stays its own (E2) unless K2 or K4 is on.</li>
<li><b>K4 · ALL ENV</b> — all four ADSRs (E0–E3) follow E0's values. It takes priority over K1/K2: with ALL ENV on, the filter envelopes follow E0 instead of E1.</li>
</ul>
<p><b>Notes.</b> Follower settings are not erased — they are simply ignored while the link is on; the leaders (E0, E1, F1) keep working as usual. FREE ENV (E4) is unaffected. The state lives in the pattern record and survives SAVE/reboot; banks saved before links have them all off. The screen is available on regular audio tracks only: on FM-DRUM / MD and MIDI tracks the ENV button is inactive.</p>
""",
    "footer": "M-WORM 1.6.2 · 24 December 2026 · user manual",
}

# Section id -> (text block, marker used to detect an earlier run)

RU["sync_add"] = """<p><b>Страница 10 — MIDI SYNC.</b> синхронизация по USB MIDI-часам и транспорту. OFF (по умолчанию) — часы не шлются и не принимаются. ON — автоматический мастер/ведомый: без внешних часов FM-1 сам шлёт часы 24 PPQN и START/STOP (PLAY/STOP); как только приходят внешние часы, FM-1 становится ведомым — темп следует за ними, свои часы не шлются, START начинает игру с начала, STOP останавливает, CONTINUE продолжает с текущего места. Внешний транспорт обратно в USB не возвращается. Если внешние часы пропадают дольше чем на полсекунды, FM-1 снова становится мастером. Подсказка на странице показывает режим: USB CLOCK + START/STOP (выключено), SENDING USB CLOCK (мастер), FOLLOWING USB CLOCK (ведомый). Выбор — ручкой SELECT, применение OCT+, настройка запоминается.</p>
"""
EN["sync_add"] = """<p><b>Page 10 — MIDI SYNC.</b> sync to USB MIDI clock and transport. OFF (default) — no clock is sent or followed. ON — automatic master/slave: with no external clock the FM-1 itself sends 24 PPQN clock pulses plus START/STOP (PLAY/STOP); as soon as an external clock arrives, the FM-1 becomes the slave — its tempo follows the external clock, it stops sending its own, START starts playback from the beginning, STOP stops, CONTINUE resumes from the current position. External transport is never echoed back to USB. If the external clock disappears for over half a second, the FM-1 becomes master again. The hint on the page shows the mode: USB CLOCK + START/STOP (off), SENDING USB CLOCK (master), FOLLOWING USB CLOCK (slave). SELECT chooses, OCT+ applies, the setting is remembered.</p>
"""

ADDITIONS = []  # all sections now rewritten wholesale via *_html blocks (2026-12-16)







def section_bounds(html: str, sid: str):
    start = html.find(f'<section id="{sid}">')
    if start < 0:
        raise SystemExit(f"missing section #{sid}")
    after = html.find('<section id="', start + 1)
    end_main = html.find("</main>", start)
    stop = min(x for x in (after, end_main) if x >= 0)
    return start, stop


def insert_in_section(html: str, sid: str, block: str, marker: str) -> str:
    if marker in html:
        return html
    start, stop = section_bounds(html, sid)
    close = html.rfind("</section>", start, stop)
    if close < 0:
        raise SystemExit(f"section #{sid} has no closing tag")
    block = block.replace("<p>", f"<p {marker}>", 1)
    return html[:close] + block + html[close:]


def inline_images(html: str, ru: bool = False) -> str:
    def repl(m):
        tag = m.group(0)
        alt = re.search(r'alt="([^"]*)"', tag)
        if not alt:
            return tag
        name = alt.group(1)
        candidates = ([SHOTS / "ru" / f"{name}.png", SHOTS / "ru" / name] if ru else []) + [SHOTS / name, SHOTS / f"{name}.png"]
        src = next((p for p in candidates if p.is_file()), None)
        if src is None:
            raise SystemExit(f"missing screenshot for alt={name!r}")
        data = base64.b64encode(src.read_bytes()).decode()
        if re.search(r'src="[^"]*"', tag):
            tag = re.sub(r'src="[^"]*"', f'src="data:image/png;base64,{data}"', tag)
        else:
            tag = tag.replace("<img", f'<img src="data:image/png;base64,{data}"', 1)
        return tag

    return re.sub(r"<img[^>]*>", repl, html)


def apply(path: Path, text: dict) -> None:
    html = path.read_text()
    html = re.sub(r"data:image/png;base64,[^\"]+", "IMG", html)

    # Title, hero paragraph and version badge.
    html = re.sub(r"<title>.*?</title>", f"<title>{text['title']}</title>", html, count=1)
    # Hero lead paragraph removed entirely (owner: redundant info).
    for _h in ("Руководство пользователя грувбокса на базе M-VAVE FM-1: синтез, секвенсор, эффекты, MIDI и USB.",
               "Руководство пользователя грувбокса на базе M-VAVE FM-1: шесть дорожек, синтез, секвенсор, эффекты, MIDI и USB.",
               "User manual for the M-VAVE FM-1 groovebox: synthesis, sequencer, effects, MIDI and USB.",
               "User manual for the M-VAVE FM-1 groovebox: six tracks, synthesis, sequencer, effects, MIDI and USB."):
        html = re.sub(r'<p[^>]*>\s*' + re.escape(_h) + r'\s*</p>', '', html, count=1)
    if text["hero_old"] in html:
        html = html.replace(text["hero_old"], text["hero_new"], 1)
    html = re.sub(r'<p class="ver">.*?</p>', f'<p class="ver">{text["ver"]}</p>', html, count=1)
    if 'class="ver"' not in html:
        html = html.replace('<div class="row">',
                            f'<p class="ver">{text["ver"]}</p><div class="row">', 1)
    # Hero shots (owner, 2026-12-16): WT, EUCLID, COMB filter.
    html = re.sub(r'<div class="row">.*?</div>', '<div class="row">' + ''.join(
        f'<img src="IMG" alt="{_a}" width="180" height="180">' for _a in
        ("01_OSC_WT_tab1", "20_EUCLID_tab1", "flt_type_comb")) + '</div>', html, count=1, flags=re.S)


    # Navigation and CSS. Owner's rule (AGENTS.md): "What's new" sections are banned in the
    # manuals — strip their links and sections from the HTML if an older build left them.
    for sid in ("new1510", "new159", "new151", "new", "ui", "seq"):
        html = re.sub(r'<a href="#%s">[^<]*</a>' % sid, "", html)
        html = re.sub(r'<section id="%s">.*?</section>' % sid, "", html, flags=re.S)
    if 'href="#ui"' not in html and text["nav_old"] in html:
        html = html.replace(text["nav_old"], text["nav_new"], 1)
    if "header h2{margin-left" not in html:
        html = html.replace("</style>", CSS_EXTRA + "</style>", 1)
    # Button-next-to-title must win over any earlier section-header rule in the file.
    html = re.sub(r'<style id="hdrbtn">.*?</style>', '', html, flags=re.S)
    html = html.replace("</head>", '<style id="hdrbtn">section header{justify-content:flex-start}section header h2{margin-left:12px}</style></head>', 1)

    # Cheat sheet: owner rewrite — the whole #cheat body comes from text["cheat_html"] (header kept).
    _cs, _ce = section_bounds(html, "cheat")
    _ch = html.find("</header>", _cs, _ce)
    if _ch < 0:
        raise SystemExit("cheat section has no header")
    html = html[:_ch + len("</header>")] + text["cheat_html"] + html[html.rfind("</section>", _cs, _ce):]

    # #drums is a standalone last section (owner, 2026-12-16): create it after #midi if missing,
    # move it to the very end if it sits elsewhere, and add its nav link at the end.
    _ms, _me = section_bounds(html, "midi")
    _mc = html.rfind("</section>", _ms, _me)
    _drum_h2 = "Ударные движки: FM и MD DRUM" if "руководство" in text["title"] else "Drum engines: FM and MD DRUM"
    _drum_sec = None
    _di = html.find('<section id="drums">')
    if _di >= 0:
        _de2 = html.find("</section>", _di)
        _drum_sec = html[_di:_de2 + len("</section>")]
        html = html[:_di] + html[_de2 + len("</section>"):]
        _ms, _me = section_bounds(html, "midi")
        _mc = html.rfind("</section>", _ms, _me)
    if _drum_sec is None:
        _drum_sec = f'<section id="drums"><header><h2>{_drum_h2}</h2><span class=tag>OP2</span></header></section>'
    _dh2 = _drum_sec.find("</header>")
    _drum_sec = _drum_sec[:_dh2 + len("</header>")] + text["drums_html"] + "</section>"
    html = html[:_mc + len("</section>")] + _drum_sec + html[_mc + len("</section>"):]
    if 'href="#drums"' not in html:
        _nav_end = html.find("</nav>")
        html = html[:_nav_end] + f'<a href="#drums">{_drum_h2}</a>' + html[_nav_end:]

    # Owner rewrites (2026-12-16): whole bodies from text[<sid>_html].
    for _sid, _key in (("amp", "amp_html"), ("bpm", "bpm_html"), ("flt", "flt_html"), ("env", "env_html"), ("lfo", "lfo_html"), ("fx", "fx_html"), ("sel", "sel_html"), ("arp", "arp_html"), ("save", "save_html"), ("glo", "glo_html"), ("midi", "midi_html")):
        _ds, _de = section_bounds(html, _sid)
        _dh = html.find("</header>", _ds, _de)
        if _dh < 0:
            raise SystemExit(f"{_sid} section has no header")
        html = html[:_dh + len("</header>")] + text[_key] + html[html.rfind("</section>", _ds, _de):]

    # Oscillator section: owner rewrite — the whole #osc body comes from text["osc_html"] (header kept).
    _os, _oe = section_bounds(html, "osc")
    _oh = html.find("</header>", _os, _oe)
    if _oh < 0:
        raise SystemExit("osc section has no header")
    html = html[:_oh + len("</header>")] + text["osc_html"] + html[html.rfind("</section>", _os, _oe):]

    # Step sequencer section: owner rewrite — the whole #rec body comes from text["rec_html"] (header kept).
    _rs, _re = section_bounds(html, "rec")
    _rh = html.find("</header>", _rs, _re)
    if _rh < 0:
        raise SystemExit("rec section has no header")
    html = html[:_rh + len("</header>")] + text["rec_html"] + html[html.rfind("</section>", _rs, _re):]

    # The #ui ("Экран 1.5" / "The 1.5 screen") section is gone for good (owner: duplicated info);
    # it is stripped above together with the banned changelog sections. The cheat sheet is first.


    # Owner wording (2026-12-16): the amplifier is spelled out — no "УСИЛ" abbreviation.
    html = html.replace("сигнал идёт сразу в УСИЛ", "сигнал идёт сразу в Усилитель")
    html = html.replace("на экране УСИЛ (<kbd>OP3</kbd>)", "на экране «Усилитель» (<kbd>OP3</kbd>)")
    html = html.replace("signal goes straight to AMP", "signal goes straight to the Amplifier")

    # No figcaptions anywhere (owner, 2026-12-16): screenshots stand without text labels.
    html = re.sub(r'<figcaption>.*?</figcaption>', '', html, flags=re.S)

    # Per-section 1.5 additions.
    for sid, key, marker in ADDITIONS:
        html = insert_in_section(html, sid, text[key], marker)

    # Footer page strip is steady now (no blinking playhead): fix the already-published wording.
    html = html.replace("бегунок мигает, черта — редактируемая", "весь квадрат залит — текущая страница, черта — редактируемая")
    html = html.replace("blinking playhead, underline — edited page", "solid fill — current page, underline — edited page")

    # Section headers (owner, 2026-12-16): the button tag goes BEFORE the title.
    def _hdr_swap(m):
        return f'<span class="tag tagbtn">{m.group(2)}</span><h2>{m.group(1)}</h2>'
    html = re.sub(r'<h2>(.*?)</h2><span class="?tag"?>(.*?)</span>', _hdr_swap, html)

    # IN ROUTE: канал строки меняет K4, не SELECT (формулировка в уже опубликованном HTML).
    html = html.replace("SELECT листает каналы", "ручка K4 листает каналы", 1)
    html = html.replace("SELECT cycles channels", "the K4 knob cycles channels", 1)

    # Version badge: plain bold black text (was white VT323 on the accent background — pale).
    html = html.replace(".ver{display:inline-block;margin-top:18px;font:15px 'VT323',ui-monospace,monospace;letter-spacing:.12em;text-transform:uppercase;background:var(--acc);color:#fff;padding:3px 12px;border-radius:4px}",
                        ".ver{margin-top:18px;font-weight:700;color:#000}", 1)

    # Delay TIME divisions extended with dotted/triplet (published wording fix).
    html = html.replace("значения 0–8 — деления от темпа (1/16, 1/12T, 1/8, 1/6T, 3/16, 1/4, 1/2T, 3/8, 1/2), 9 и выше — свободное время 10 мс–0.5 с.",
                        "значения 0–9 — деления от темпа (1/16, 1/12T, 1/16., 1/8, 1/6T, 1/8., 1/4, 1/2T, 1/4., 1/2), 10 и выше — свободное время 10 мс–0.5 с.", 1)
    html = html.replace("values 0–8 are tempo divisions (1/16, 1/12T, 1/8, 1/6T, 3/16, 1/4, 1/2T, 3/8, 1/2), 9 and up is free time 10 ms–0.5 s.",
                        "values 0–9 are tempo divisions (1/16, 1/12T, 1/16., 1/8, 1/6T, 1/8., 1/4, 1/2T, 1/4., 1/2), 10 and up is free time 10 ms–0.5 s.", 1)

    # Footer.
    # Acknowledgements (owner, 2026-12-16): last section before the footer, both languages.
    if "Большая благодарность за помощь" not in html and "Special thanks for your help" not in html:
        if "руководство" in text["footer"]:
            _ack = ('<section id="thanks"><header><span class="tag tagbtn">THANKS</span><h2>Благодарности</h2></header>'
                    '<p>Большая благодарность за помощь:</p><ul>'
                    '<li>Иван Белый</li><li>Тимур Нутфуллин</li><li>Александр Крашенинников</li>'
                    '<li>Дмитрий Муравьев</li><li>Артемий Палыч</li></ul></section>')
        else:
            _ack = ('<section id="thanks"><header><span class="tag tagbtn">THANKS</span><h2>Acknowledgements</h2></header>'
                    '<p>Special thanks for your help to:</p><ul>'
                    '<li>Ivan Bely</li><li>Timur Nutfullin</li><li>Alexander Krasheninnikov</li>'
                    '<li>Dmitry Muravyov</li><li>Artemy Palych</li></ul></section>')
        # Insert before the footer when one exists, else before </main>.
        _fi = html.find("<footer>")
        if _fi >= 0:
            html = html[:_fi] + _ack + html[_fi:]
        elif "</main>" in html:
            html = html.replace("</main>", _ack + "</main>", 1)
        else:
            html = html.replace("</body>", _ack + "</body>", 1)
    html = re.sub(r"<footer>.*?</footer>", f"<footer>{text['footer']}</footer>", html, count=1)
    if "<footer>" not in html:
        html = html.replace("</main>", f"<footer>{text['footer']}</footer></main>", 1)

    html = inline_images(html, ru=path.name == "MANUAL_RU.html")
    path.write_text(html)
    print(f"{path}: {len(html)} bytes")


def main() -> None:
    apply(DOCS / "MANUAL_RU.html", RU)
    apply(DOCS / "MANUAL_EN.html", EN)


if __name__ == "__main__":
    main()
