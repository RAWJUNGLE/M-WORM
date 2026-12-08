#!/usr/bin/env python3
"""Bring docs/MANUAL_RU.html and docs/MANUAL_EN.html to 1.5.

The pages are maintained as self-contained HTML: the text lives in the file and
the screenshots are inlined from screenshots/ as base64. This script adds the
1.5 sections (new UI, mutes, EUCLID, live record, copy/paste/clear, transient,
VU meters, drum LED fix), bumps the visible version and re-inlines every image.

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

CSS_EXTRA = (
    ".ver{display:inline-block;margin-top:18px;font:15px 'VT323',ui-monospace,monospace;"
    "letter-spacing:.12em;text-transform:uppercase;background:var(--acc);color:#fff;"
    "padding:3px 12px;border-radius:4px}\n"
)

RU = {
    "title": "M-WORM — руководство пользователя 1.5.10",
    "hero_old": "Руководство пользователя грувбокса на базе M-VAVE FM-1: синтез, секвенсор, эффекты, MIDI и USB.",
    "hero_new": "Руководство пользователя грувбокса на базе M-VAVE FM-1: шесть дорожек, синтез, секвенсор, эффекты, MIDI и USB.",
    "ver": "Версия 1.5.10 · 8 декабря 2026",
    "nav_old": '<a href="#cheat">Шпаргалка</a>',
    "nav_new": '<a href="#new1510">Что нового в 1.5.10</a><a href="#new159">Что нового в 1.5.9</a><a href="#new151">Что нового в 1.5.1</a><a href="#ui">Экран 1.5</a><a href="#cheat">Шпаргалка</a>',
    "nav159": '<a href="#new159">Что нового в 1.5.9</a>',
    "nav1510": '<a href="#new1510">Что нового в 1.5.10</a>',
    "cheat_old": '<kbd>OCT +/−</kbd><span>ДА / НЕТ</span></div></div>',
    "cheat_new": '<kbd>OCT +/−</kbd><span>ДА / НЕТ</span></div>'
                 '<div class="k"><kbd>REC 0.4 с</kbd><span>Live Record (запись налету)</span></div>'
                 '<div class="k"><kbd>OP6 · PIT · GLO2</kbd><span>Копировать · вставить · очистить</span></div>'
                 '</div>',
    "new_section": """<section id="new"><header><h2>Что нового в 1.5</h2><span class="tag">1.5</span></header>
<p>1.5 — большое обновление интерфейса и секвенсора. Звук, банки и пресеты совместимы с 1.4; идентификатор <code>FM-1_239300</code> и формат пакета не менялись.</p>
<ul>
<li><b>Новый интерфейс.</b> Все экраны перерисованы: белая шапка с названием и номером вкладки, рамка с графиком, четыре ручки с дугами, кольцо модуляции и подвал с банком, паттерном, страницами и картой дорожек.</li>
<li><b>MUTE на HOME + шаг.</b> Mute переехал на шаги: <b>1–6</b> — звуковые T1…T6, <b>13–16</b> — M4…M1. Карта дорожек в подвале показывает выбранную дорожку.</li>
<li><b>EUCLID пишет в шаги.</b> E.HITS / E.OFS / E.LIMIT сразу перезаписывают рисунок в шаги дорожки — он виден и правится в STEP SEQ. E.MUTE глушит дорожку, пока EUCLID включён.</li>
<li><b>Live Record.</b> Удержите <b>REC</b> ~0.4 с и отпустите — запись начнётся и останется включённой; <b>REC</b> мигает красным. Повторное нажатие <b>REC</b> или <b>PLAY/STOP</b> завершает запись.</li>
<li><b>Копирование, вставка, очистка.</b> Зажмите шаг, дорожку или паттерн и нажмите <b>OP6</b> (копировать), <b>PIT</b> (вставить) или <b>GLO2</b> (очистить).</li>
<li><b>TRANSIENT.</b> Шейпер следит за сигналом: подчёркивает атаку и приглушает сустейн, не разгоняя посылы в delay/reverb.</li>
<li><b>VU-метры AMP OUTPUT.</b> Живые уровни L/R после AMP с удержанием пика.</li>
<li><b>Ударные: индикация.</b> На FM-DRUM / MD кнопка ENV больше не горит (у ударных нет OSC-огибающих), EDIT работает как обычно.</li>
</ul>
<div class="note"><b>Совместимость</b>Паттерны, банки и пресеты 1.4 открываются без пересчёта: номера движков, DEST-цели и формат шага не менялись.</div>
</section>
""",
    "ui_section": """<section id="ui"><header><h2>Экран 1.5</h2><span class="tag">UI</span></header>
<p>Экран собран из одних и тех же частей на всех страницах, поэтому новая ручка или страница всегда на привычном месте.</p>
<table><tr><th>Часть</th><th>Что показывает</th></tr>
<tr><td><b>Шапка</b></td><td>Слева — название страницы, справа — номер вкладки (<code>1/4</code>, <code>F1</code>, <code>AUDIO 1/6</code>) и значок батареи.</td></tr>
<tr><td><b>Графика</b></td><td>Рамка под шапкой: форма волны, АЧХ фильтра, огибающая, кривая удара, VU и т.п.</td></tr>
<tr><td><b>Ручки K1–K4</b></td><td>Серая дуга — диапазон, белая толстая — текущее значение. Под ручкой подпись и значение. Списки (WAVE, TYPE, DEST) рисуются рамкой.</td></tr>
<tr><td><b>Кольцо модуляции</b></td><td>Внешнее кольцо вокруг ручки: белый участок — от базы до текущего значения, точка — где параметр сейчас. Сплошная точка — LFO, полая — FREE ENV.</td></tr>
<tr><td><b>Подвал</b></td><td>Банк и паттерн, BPM, страницы секвенсора (центр залит — есть данные, весь квадрат залит — текущая страница, черта — редактируемая) и карта дорожек.</td></tr></table>
<ul><li><b>Карта дорожек</b> в правом нижнем углу: <code>T1…T6</code> или <code>M1…M4</code>; выбранная дорожка залита, остальные — кольца.</li>
<li><b>P-lock:</b> белый квадратик слева над ручкой означает, что на зажатом шаге записан лок этого параметра.</li>
<li>Подтверждение — <kbd>OCT +</kbd>, отмена — <kbd>OCT −</kbd>. Ручки <b>SELECT / ALGO / PRESET</b> работают как раньше.</li></ul>
<div class="shots"><figure><img src="IMG" alt="02_AMP_tab1" width="240" height="240"><figcaption>AMP: шапка, график, ручки, VU и подвал</figcaption></figure><figure><img src="IMG" alt="00_NOTE_TRIG_tab1" width="240" height="240"><figcaption>NOTE TRIG: шаги, страницы и карта дорожек</figcaption></figure></div>
</section>
""",
    "rec_add": """<p><b>Live Record.</b> Удержите <kbd>REC</kbd> около 0.4 с и отпустите: секвенсор запустится, запись останется включённой, а кнопка <kbd>REC</kbd> будет мигать красным. Белые клавиши пишут ноты на лету. Повторное нажатие <kbd>REC</kbd> или <kbd>PLAY</kbd> (STOP) завершает запись; если вы пришли из STEP SEQ, устройство вернётся в него. На вкладке 3 NOTE TRIG параметр <b>QUANT</b> решает, выравнивать ли записанные ноты по шагу (<code>ON</code>) или сохранять сыгранный сдвиг (<code>OFF</code>).</p>
<p><b>Копирование шага.</b> В STEP SEQ зажмите шаг и нажмите <kbd>OP6</kbd> (F#4) — копировать, <kbd>PIT</kbd> (G#4) — вставить, <kbd>GLO2</kbd> (A#4) — очистить. Копируется весь шаг: нота, VEL/LEN/PROB/COND, микротайминг, RETRIG, аккорд и p-lock'и.</p>
<div class="shots"><figure><img src="IMG" alt="BONUS_COPY_STEP" width="240" height="240"><figcaption>COPIED: шаг скопирован</figcaption></figure><figure><img src="IMG" alt="BONUS_PASTE_STEP" width="240" height="240"><figcaption>PASTED: вставлен в другой шаг</figcaption></figure><figure><img src="IMG" alt="BONUS_CLEAR_STEP" width="240" height="240"><figcaption>CLEARED: шаг очищен</figcaption></figure></div>
""",
    "drums_add": """<p><b>Индикация:</b> на ударной дорожке кнопка <b>ENV</b> не горит — OSC-огибающих у FM-DRUM и MD нет. <b>EDIT</b> остаётся доступен: через него открываются Trig Condition и настройки шага. Это исправлено в 1.5 (раньше ENV могла гореть на ударной дорожке).</p>
""",
    "amp_add": """<p><b>TRANSIENT</b> (3-я вкладка AMP) — шейпер, который следит за сигналом, а не за таймером ноты. Быстрая (~1.5 мс) и медленная (~30 мс) огибающие сравниваются: на атаке громкость поднимается до +160 % от ручки, на сустейне опускается до −40 %. Работает только в сухом сигнале: посылы delay/reverb/chorus получают ровный уровень и не «звенят» ударом.</p>
<p><b>VU-метры OUTPUT</b> на первой вкладке AMP показывают живой уровень L/R <i>после</i> AMP (VOL и PAN, включая модуляцию). Шкала — −54…+3 дБ, яркая планка — удержанный пик, который плавно опускается. Ударные дорожки показывают VU так же, как остальные.</p>
""",
    "sel_add": """<p><b>Карта дорожек.</b> В правом нижнем углу подвала всегда видна карта: <code>T1…T6</code> для звуковых дорожек или <code>M1…M4</code> для MIDI. Выбранная дорожка залита, остальные — кольца; на экране TRACKS у заглушённой дорожки горит <b>M</b>, у звучащей — точка активности.</p>
<p><b>Копирование дорожки.</b> В TRACKS зажмите клавишу дорожки и нажмите <kbd>OP6</kbd> — копировать, <kbd>PIT</kbd> — вставить, <kbd>GLO2</kbd> — очистить. Копируется весь канал: патч, секвенция, настройки секвенсора и automation. Сообщения <code>COPIED / PASTED / CLEARED</code> подтверждают действие.</p>
<div class="shots"><figure><img src="IMG" alt="BONUS_MUTE_TRACKS" width="240" height="240"><figcaption>TRACKS: выбранная дорожка и два мьюта</figcaption></figure></div>
""",
    "seq_add": """<p><b>EUCLID пишет рисунок в шаги.</b> Вращение <b>E.HITS</b>, <b>E.OFS</b> или <b>E.LIMIT</b> сразу перезаписывает шаги дорожки по алгоритму Бьорклунда. Рисунок виден и правится в <b>STEP SEQ</b> (NOTE TRIG), а не применяется невидимо при воспроизведении. Длина рисунка — число страниц × 16 (до 128 шагов), поэтому EUCLID растягивается на всю секвенцию. <b>E.MUTE</b> глушит дорожку, пока EUCLID включён; при выходе рисунок остаётся в шагах.</p>
<p><b>Копирование паттерна.</b> В списке паттернов (<kbd>EDIT</kbd>) зажмите паттерн и нажмите <kbd>OP6</kbd> — копировать, <kbd>PIT</kbd> — вставить, <kbd>GLO2</kbd> — очистить. Вставка кладёт в выбранный слот весь паттерн: все дорожки, звук и FX.</p>
""",
    "glo_add159": """<p><b>IN ROUTE</b> (вкладка 8): свой входной канал каждому треку T1–T6 — OFF или 1–16, повторы запрещены. Белая клавиша выбирает трек, SELECT листает каналы, <b>OCT+</b> применяет, <b>OCT−</b> отменяет. По умолчанию <code>T1 = CH1 … T6 = CH6</code>; работает в режиме BY CHANNEL.</p>
""",
    "lfo_add159": """<p><b>DEPTH биполярная</b> (−127…+127): центр 0 — модуляции нет, влево — инверсия; по умолчанию 0, волна по умолчанию TRI. В свободном режиме SPEED внизу шкалы уходит экспонентой до 0.005 Гц (период 200 с) — супермедленные свипы.</p>
""",
    "fx_add159": """<p><b>Delay TIME</b>: значения 0–4 — деления от темпа (1/16…1/2), 5 и выше — свободное время 10 мс–0.5 с. Переключение sync/free — нажатием <kbd>HOME</kbd> на странице DELAY (без скачка времени). Эхо стерео (отскок L→R); <b>Reverb</b> — стерео (8 гребёнок), хвост затухает плавно в ноль.</p>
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
    "footer": "M-WORM 1.5.10 · 8 декабря 2026 · руководство пользователя",
}

EN = {
    "title": "M-WORM — User Manual 1.5.10",
    "hero_old": "User manual for the M-VAVE FM-1 groovebox: synthesis, sequencer, effects, MIDI and USB.",
    "hero_new": "User manual for the M-VAVE FM-1 groovebox: six tracks, synthesis, sequencer, effects, MIDI and USB.",
    "ver": "Version 1.5.10 · 8 December 2026",
    "nav_old": '<a href="#cheat">Shortcuts</a>',
    "nav_new": '<a href="#new1510">What\'s new in 1.5.10</a><a href="#new159">What\'s new in 1.5.9</a><a href="#new151">What\'s new in 1.5.1</a><a href="#ui">The 1.5 screen</a><a href="#cheat">Shortcuts</a>',
    "nav159": '<a href="#new159">What\'s new in 1.5.9</a>',
    "nav1510": '<a href="#new1510">What\'s new in 1.5.10</a>',
    "cheat_old": '<kbd>OCT +/−</kbd><span>YES / NO</span></div></div>',
    "cheat_new": '<kbd>OCT +/−</kbd><span>YES / NO</span></div>'
                 '<div class="k"><kbd>REC 0.4 s</kbd><span>Live Record</span></div>'
                 '<div class="k"><kbd>OP6 · PIT · GLO2</kbd><span>Copy · paste · clear</span></div>'
                 '</div>',
    "new_section": """<section id="new"><header><h2>What's new in 1.5</h2><span class="tag">1.5</span></header>
<p>1.5 is a large interface and sequencer update. Sound, banks and presets stay compatible with 1.4; the identity <code>FM-1_239300</code> and the package format are unchanged.</p>
<ul>
<li><b>New interface.</b> Every screen is redrawn: a white header with the page name and tab number, a graphic frame, four knobs with arcs, a modulation ring, and a footer with bank, pattern, pages and the track map.</li>
<li><b>MUTE on HOME + step.</b> Mute moved to the steps: <b>1–6</b> for audio tracks T1…T6, <b>13–16</b> for M4…M1. The track map in the footer shows the selected track.</li>
<li><b>EUCLID writes into the steps.</b> E.HITS / E.OFS / E.LIMIT immediately rewrite the track's steps, so the figure is visible and editable in STEP SEQ. E.MUTE gates the track while EUCLID is on.</li>
<li><b>Live Record.</b> Hold <b>REC</b> for ~0.4 s and release — recording starts and stays on; <b>REC</b> blinks red. Press <b>REC</b> again or <b>PLAY/STOP</b> to end it.</li>
<li><b>Copy, paste, clear.</b> Hold a step, a track or a pattern and press <b>OP6</b> (copy), <b>PIT</b> (paste) or <b>GLO2</b> (clear).</li>
<li><b>TRANSIENT.</b> The shaper follows the signal: it emphasises the attack and ducks the sustain without pushing the delay/reverb sends.</li>
<li><b>AMP OUTPUT VU meters.</b> Live L/R levels after AMP with peak hold.</li>
<li><b>Drums: button lights.</b> On FM-DRUM / MD the ENV button no longer lights (drum tracks have no OSC envelopes); EDIT works as usual.</li>
</ul>
<div class="note"><b>Compatibility</b>1.4 patterns, banks and presets load without conversion: engine numbers, DEST targets and the step format are unchanged.</div>
</section>
""",
    "ui_section": """<section id="ui"><header><h2>The 1.5 screen</h2><span class="tag">UI</span></header>
<p>Every page is built from the same parts, so a new knob or page is always where you expect it.</p>
<table><tr><th>Part</th><th>What it shows</th></tr>
<tr><td><b>Header</b></td><td>Page name on the left; tab number (<code>1/4</code>, <code>F1</code>, <code>AUDIO 1/6</code>) and battery icon on the right.</td></tr>
<tr><td><b>Graphic</b></td><td>The framed area below the header: waveform, filter response, envelope, drum decay curve, VU, etc.</td></tr>
<tr><td><b>Knobs K1–K4</b></td><td>Grey arc — range, thick white arc — current value. Label and value below. List parameters (WAVE, TYPE, DEST) are drawn as a box.</td></tr>
<tr><td><b>Modulation ring</b></td><td>Outer ring around a knob: the white part runs from the base to the current value, the dot marks where the parameter is now. Solid dot — LFO, hollow dot — FREE ENV.</td></tr>
<tr><td><b>Footer</b></td><td>Bank and pattern, BPM, sequencer pages (filled centre — has data, solid fill — current page, underline — edited page) and the track map.</td></tr></table>
<ul><li><b>Track map</b> in the bottom-right corner: <code>T1…T6</code> or <code>M1…M4</code>; the selected track is filled, the others are rings.</li>
<li><b>P-lock:</b> a small white square above a knob means that parameter is locked on the held step.</li>
<li>Confirm with <kbd>OCT +</kbd>, cancel with <kbd>OCT −</kbd>. <b>SELECT / ALGO / PRESET</b> work as before.</li></ul>
<div class="shots"><figure><img src="IMG" alt="02_AMP_tab1" width="240" height="240"><figcaption>AMP: header, graphic, knobs, VU and footer</figcaption></figure><figure><img src="IMG" alt="00_NOTE_TRIG_tab1" width="240" height="240"><figcaption>NOTE TRIG: steps, pages and track map</figcaption></figure></div>
</section>
""",
    "rec_add": """<p><b>Live Record.</b> Hold <kbd>REC</kbd> for about 0.4 s and release: the sequencer starts, recording stays on, and the <kbd>REC</kbd> button blinks red. The white keys record notes live. Press <kbd>REC</kbd> again or <kbd>PLAY</kbd> (STOP) to end recording; if you came from STEP SEQ, the device returns to it. On NOTE TRIG tab 3, <b>QUANT</b> decides whether recorded notes snap to the step (<code>ON</code>) or keep the played offset (<code>OFF</code>).</p>
<p><b>Copying a step.</b> In STEP SEQ hold a step and press <kbd>OP6</kbd> (F#4) to copy, <kbd>PIT</kbd> (G#4) to paste, <kbd>GLO2</kbd> (A#4) to clear. The whole step is copied: note, VEL/LEN/PROB/COND, microtiming, RETRIG, chord and p-locks.</p>
<div class="shots"><figure><img src="IMG" alt="BONUS_COPY_STEP" width="240" height="240"><figcaption>COPIED: step copied</figcaption></figure><figure><img src="IMG" alt="BONUS_PASTE_STEP" width="240" height="240"><figcaption>PASTED: inserted into another step</figcaption></figure><figure><img src="IMG" alt="BONUS_CLEAR_STEP" width="240" height="240"><figcaption>CLEARED: step cleared</figcaption></figure></div>
""",
    "drums_add": """<p><b>Button lights:</b> on a drum track the <b>ENV</b> button does not light up — FM-DRUM and MD have no OSC envelopes. <b>EDIT</b> stays available: it opens Trig Condition and the step settings. This was fixed in 1.5 (ENV could light on a drum track before).</p>
""",
    "amp_add": """<p><b>TRANSIENT</b> (AMP tab 3) follows the signal rather than a note-on timer. A fast (~1.5 ms) and a slow (~30 ms) envelope are compared: on an attack the gain rises to +160 % of the knob, on sustain it drops to −40 %. It works on the dry signal only: the delay/reverb/chorus sends get an even level and no longer ring with the hit.</p>
<p><b>OUTPUT VU meters</b> on AMP tab 1 show the live L/R level <i>after</i> AMP (VOL and PAN, including modulation). The scale is −54…+3 dB; the bright bar is the held peak, which falls back smoothly. Drum tracks show VU just like the others.</p>
""",
    "sel_add": """<p><b>Track map.</b> The bottom-right of the footer always shows the map: <code>T1…T6</code> for audio tracks or <code>M1…M4</code> for MIDI. The selected track is filled, the others are rings; on the TRACKS screen a muted track shows <b>M</b>, a sounding one a dot.</p>
<p><b>Copying a track.</b> In TRACKS hold a track key and press <kbd>OP6</kbd> to copy, <kbd>PIT</kbd> to paste, <kbd>GLO2</kbd> to clear. The whole channel is copied: patch, sequence, sequencer settings and automation. <code>COPIED / PASTED / CLEARED</code> confirms the action.</p>
<div class="shots"><figure><img src="IMG" alt="BONUS_MUTE_TRACKS" width="240" height="240"><figcaption>TRACKS: selected track and two mutes</figcaption></figure></div>
""",
    "seq_add": """<p><b>EUCLID writes into the steps.</b> Turning <b>E.HITS</b>, <b>E.OFS</b> or <b>E.LIMIT</b> immediately rewrites the track's steps with the Bjorklund figure. The figure is visible and editable in <b>STEP SEQ</b> (NOTE TRIG) instead of being applied invisibly during playback. Its length is pages × 16 (up to 128 steps), so EUCLID stretches across the whole sequence. <b>E.MUTE</b> gates the track while EUCLID is on; the figure stays in the steps when you leave EUCLID.</p>
<p><b>Copying a pattern.</b> In the pattern list (<kbd>EDIT</kbd>) hold a pattern and press <kbd>OP6</kbd> to copy, <kbd>PIT</kbd> to paste, <kbd>GLO2</kbd> to clear. Pasting puts the whole pattern into the selected slot: all tracks, sound and FX.</p>
""",
    "glo_add159": """<p><b>IN ROUTE</b> (tab 8): each of T1–T6 gets its own input channel — OFF or 1–16, no repeats. A white key selects the track, SELECT cycles channels, <b>OCT+</b> applies, <b>OCT−</b> cancels. Defaults to <code>T1 = CH1 … T6 = CH6</code>; BY CHANNEL mode only.</p>
""",
    "lfo_add159": """<p><b>DEPTH is bipolar</b> (−127…+127): center 0 = no modulation, left = inverted; defaults to 0, WAVE defaults to TRI. In free mode the bottom of SPEED is exponential down to 0.005 Hz (200 s period) for super-slow sweeps.</p>
""",
    "fx_add159": """<p><b>Delay TIME</b>: values 0–4 are tempo divisions (1/16…1/2), 5 and up is free time 10 ms–0.5 s. Press <kbd>HOME</kbd> on the DELAY page to toggle sync/free (no time jump). The echo bounces L→R in stereo; <b>Reverb</b> is stereo (8 combs) with a smoothly fading tail.</p>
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
    "footer": "M-WORM 1.5.10 · 8 December 2026 · user manual",
}

# Section id -> (text block, marker used to detect an earlier run)
ADDITIONS = [
    ("rec", "rec_add", "data-added=\"live-record\""),
    ("drums", "drums_add", "data-added=\"drum-led\""),
    ("amp", "amp_add", "data-added=\"transient-vu\""),
    ("sel", "sel_add", "data-added=\"track-map\""),
    ("seq", "seq_add", "data-added=\"euclid-steps\""),
    ("glo", "glo_add159", "data-added=\"in-route\""),
    ("lfo", "lfo_add159", "data-added=\"lfo-depth159\""),
    ("fx", "fx_add159", "data-added=\"delay-free159\""),
    ("env", "env_add1510", "data-added=\"link-screen\""),
]


RU["new151_section"] = """<section id="new151"><header><h2>Что нового в 1.5.1</h2><span class="tag">1.5.1</span></header><p>1.5.1 — выпуск исправлений поверх 1.5. Звук, банки и пресеты совместимы, идентификатор <code>FM-1_239300</code> и формат пакета не менялись.</p><ul><li><b>Стабильность MIDI.</b> Исправлено падение (исключение CPU) при START/STOP: USB MIDI перезаписывал регистр вызываемой функции.</li><li><b>Маршрутизация MIDI IN.</b> Входящие ноты идут по каналу: T1–T6 слушают каналы 1–6, MIDI-дорожки M1–M4 только передают. Вход не возвращается в MIDI OUT. Настройка GLO → MIDI IN, по умолчанию <code>BY CHANNEL</code>.</li><li><b>USB-хост.</b> Устройство, которое отвечает не сразу, опрашивается до четырёх раз; переполнение кольца MIDI IN восстанавливается; bulk-размер 512 в дескрипторе ограничивается до 64; отражённые события не зацикливаются.</li><li><b>Сохранение без щелчков.</b> Пока играет PLAY, SAVE, сохранение пресета и смена банка с несохранёнными правками ждут STOP — стирание флеша больше не рвёт USB-запись.</li><li><b>Ударные без щелчков.</b> FM-DRUM и MD: обратная связь модулятора усредняется (нет «тика» в начале удара), ретриг плавно переходит за ~0.7 мс.</li><li><b>Live Record.</b> Запись остаётся включённой после удержания <code>REC</code> и мигает; чёрные клавиши MONO/POLY в Live Record не листают страницы.</li><li><b>Вкладки.</b> AMP, ENV и LFO переключаются одинаково: удержание кнопки + белая клавиша; повторный клик страницы не листает.</li><li><b>Подсказки.</b> COPY/PASTE/CLEAR (<code>OP6</code> / <code>PIT</code> / <code>GLO2</code>) появляются после удержания шага ~0.4 с.</li></ul><div class="note"><b>Обновление</b>Прошивка ставится поверх 1.5 обычным способом; банки и паттерны сохраняются.</div></section>
"""
EN["new151_section"] = """<section id="new151"><header><h2>What's new in 1.5.1</h2><span class="tag">1.5.1</span></header><p>1.5.1 is a maintenance release on top of 1.5. Sound, banks and presets stay compatible; the identity <code>FM-1_239300</code> and the package format are unchanged.</p><ul><li><b>MIDI stability.</b> A crash (CPU exception) on START/STOP is fixed: USB MIDI clobbered a caller-saved register.</li><li><b>MIDI IN routing.</b> Incoming notes go by channel: T1–T6 listen on channels 1–6, MIDI tracks M1–M4 are output-only. Input is never echoed to MIDI OUT. The setting is GLO → MIDI IN, <code>BY CHANNEL</code> by default.</li><li><b>USB host.</b> A device that answers late is retried up to four times; MIDI IN ring overflow recovers; a bulk 512 descriptor is clamped to 64; mirrored events no longer loop.</li><li><b>Click-free saving.</b> While PLAY runs, SAVE, preset saving and a bank switch with unsaved edits wait for STOP — flash erase no longer tears the USB recording.</li><li><b>Click-free drums.</b> FM-DRUM and MD: modulator feedback is averaged (no "tick" at the start of a hit) and a retrigger glides over ~0.7 ms instead of stepping.</li><li><b>Live Record.</b> Recording stays latched after the <code>REC</code> hold and blinks; MONO/POLY black keys no longer page in Live Record.</li><li><b>Tabs.</b> AMP, ENV and LFO switch the same way: hold the button + a white key; a second click no longer pages.</li><li><b>Hints.</b> COPY/PASTE/CLEAR (<code>OP6</code> / <code>PIT</code> / <code>GLO2</code>) appears after a step is held for ~0.4 s.</li></ul><div class="note"><b>Updating</b>Flash 1.5.1 over 1.5 as usual; banks and patterns are kept.</div></section>
"""

RU["new159_section"] = """<section id="new159"><header><h2>Что нового в 1.5.9</h2><span class="tag">1.5.9</span></header><p>1.5.9 — выпуск поверх 1.5.1: стабильность, плотные паттерны, роутинг MIDI IN и звук. Формат пакета и identity <code>FM-1_239300</code> не менялись, банки и пресеты совместимы.</p><ul><li><b>Стабильность и данные.</b> Исправлена серия багов: краш при битом файле банка, переполнение кэша паттернов, потеря правок при отложенном пресете, запись флеша во время игры при смене банка энкодером, потеря LIVE-настроек, залипшие ноты.</li><li><b>Плотные паттерны.</b> Все 128 шагов на всех дорожках (включая MIDI) сохраняются полностью.</li><li><b>MIDI IN ROUTE.</b> Глобальные настройки, вкладка 8: свой входной канал каждому треку T1–T6 (OFF или 1–16, без повторов), режим BY CHANNEL.</li><li><b>Индикация модуляции.</b> Кольцо ручки видно по факту назначения; у списочных параметров — точка-маркер; FX-модуляция считается по всем дорожкам.</li><li><b>LFO / FREE ENV.</b> Глубина биполярная (−127…+127, центр 0), по умолчанию 0; волна по умолчанию TRI; свободная скорость — экспонента вниз до 0.005 Гц.</li><li><b>Свинг + ретриггер.</b> Роллы больше не режутся свингом.</li><li><b>Клавиатура и гамма.</b> В режиме синтезатора клавиши гаммы подсвечены LED, ноты вне гаммы не играют.</li><li><b>Реверб и дилей.</b> Стерео-реверб (8 гребёнок) с плавным затуханием хвоста; дилей — дробное время без зуммера, стерео-отскок и свободное TIME (HOME на странице DELAY).</li><li><b>Вейвтейбл.</b> Кубические морф кадров и интерполяция сэмплов; убрана постоянная составляющая в библиотечных таблицах.</li><li><b>Автоматизация.</b> До 128 точек на дорожку, плавные переходы между шагами.</li><li><b>Сайт.</b> Одна страница: выбор языка, мануал и прошивальщик с вшитой прошивкой.</li></ul><div class="note"><b>Обновление</b>Прошивка ставится поверх 1.5.1 обычным способом; банки, паттерны и пресеты сохраняются.</div></section>
"""

EN["new159_section"] = """<section id="new159"><header><h2>What's new in 1.5.9</h2><span class="tag">1.5.9</span></header><p>1.5.9 is a release on top of 1.5.1: stability, dense patterns, MIDI IN routing and sound. The package format and the identity <code>FM-1_239300</code> are unchanged, banks and presets stay compatible.</p><ul><li><b>Stability and data safety.</b> A batch of bugs is fixed: crash on a damaged bank file, pattern-cache overflow, lost edits in a deferred preset save, flash writes during playback on an encoder bank switch, lost LIVE settings, stuck notes.</li><li><b>Dense patterns.</b> All 128 steps on every track (MIDI tracks included) now save in full.</li><li><b>MIDI IN ROUTE.</b> Global settings, tab 8: each of T1–T6 gets its own input channel (OFF or 1–16, no repeats), BY CHANNEL mode.</li><li><b>Modulation indication.</b> The knob ring shows by assignment, list-type parameters get a marker dot, and FX modulation sums all tracks.</li><li><b>LFO / FREE ENV.</b> Depth is bipolar (−127…+127, center 0), defaults to 0; WAVE defaults to TRI; free speed is exponential down to 0.005 Hz.</li><li><b>Swing + retrigger.</b> Rolls are no longer cut by swing.</li><li><b>Keyboard and scale.</b> In synth mode, scale keys are LED-lit at their real positions and off-scale keys don't play.</li><li><b>Reverb and delay.</b> Stereo reverb (8 combs) with a smoothly fading tail; delay with fractional tap (no zipper), stereo bounce and free TIME (HOME on the DELAY page).</li><li><b>Wavetable.</b> Cubic frame morph and sample interpolation; DC removed from library tables.</li><li><b>Automation.</b> Up to 128 points per track, smooth transitions between steps.</li><li><b>Site.</b> One page: language choice, manual and a firmware installer with the package embedded.</li></ul><div class="note"><b>Updating</b>Flash 1.5.9 over 1.5.1 as usual; banks, patterns and presets are kept.</div></section>
"""

RU["new1510_section"] = """<section id="new1510"><header><h2>Что нового в 1.5.10</h2><span class="tag">1.5.10</span></header><p>1.5.10 — выпуск поверх 1.5.9. Формат пакета и identity <code>FM-1_239300</code> не менялись, банки и пресеты совместимы.</p><ul><li><b>Экран LINK.</b> Объединения огибающих/фильтров переехали с вкладки FLT на отдельный экран: двойной клик <kbd>ENV</kbd> открывает его, ручки <kbd>K1–K4</kbd> прямо на экране включают/отключают AMP ОГИБ / FLT ОГИБ / ФИЛЬТР / ВСЕ ОГИБ; одиночный клик ENV возвращает в меню огибающих.</li><li><b>Русский язык интерфейса.</b> GLO, вкладка 9 (LANG): ENGLISH (по умолчанию) / RUSSIAN; выбор запоминается. Шрифты упакованы без потери качества.</li><li><b>Подсветка гаммы на максимум.</b> В режиме синтезатора клавиши гаммы горят ярко (в 1.5.9 были тусклыми).</li></ul><div class="note"><b>Обновление</b>Прошивка ставится поверх 1.5.9 обычным способом; банки, паттерны и пресеты сохраняются.</div></section>
"""

EN["new1510_section"] = """<section id="new1510"><header><h2>What's new in 1.5.10</h2><span class="tag">1.5.10</span></header><p>1.5.10 is a release on top of 1.5.9. The package format and the identity <code>FM-1_239300</code> are unchanged, banks and presets stay compatible.</p><ul><li><b>LINK screen.</b> The envelope/filter links moved from the FLT tab to their own screen: double-click <kbd>ENV</kbd> to open it, knobs <kbd>K1–K4</kbd> right on the screen toggle AMP ENV / FLT ENV / FLT / ALL ENV; a single ENV press returns to the envelopes menu.</li><li><b>Russian UI language.</b> GLO tab 9 (LANG): ENGLISH (default) / RUSSIAN; the choice is remembered. Font glyphs are packed losslessly (same picture).</li><li><b>Full-brightness scale highlight.</b> In synth mode, scale keys now light at full brightness (they were dim in 1.5.9).</li></ul><div class="note"><b>Updating</b>Flash 1.5.10 over 1.5.9 as usual; banks, patterns and presets are kept.</div></section>
"""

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
    if text["hero_old"] in html:
        html = html.replace(text["hero_old"], text["hero_new"], 1)
    html = re.sub(r'<p class="ver">.*?</p>', f'<p class="ver">{text["ver"]}</p>', html, count=1)
    if 'class="ver"' not in html:
        html = html.replace('<div class="row">',
                            f'<p class="ver">{text["ver"]}</p><div class="row">', 1)

    # Navigation and CSS (idempotent: add the 1.5 links only once).
    if 'href="#new1510"' not in html:
        if 'href="#new159"' in html:
            html = html.replace('<a href="#new159">', text["nav1510"] + '<a href="#new159">', 1)
        elif 'href="#new151"' in html:
            html = html.replace('<a href="#new151">', text["nav1510"] + text["nav159"] + '<a href="#new151">', 1)
        elif text["nav_old"] in html:
            html = html.replace(text["nav_old"], text["nav_new"], 1)
    if ".ver{" not in html:
        html = html.replace("</style>", CSS_EXTRA + "</style>", 1)

    # Cheat sheet rows.
    if text["cheat_old"] in html:
        html = html.replace(text["cheat_old"], text["cheat_new"], 1)

    # 1.5.1 fixes, then the 1.5 sections, directly before the cheat sheet.
    if 'id="new151"' not in html:
        html = html.replace('<section id="new">', text["new151_section"] + '<section id="new">', 1)
    if 'id="new159"' not in html and 'id="new151"' in html:
        html = html.replace('<section id="new151">', text["new159_section"] + '<section id="new151">', 1)
    if 'id="new1510"' not in html and 'id="new159"' in html:
        html = html.replace('<section id="new159">', text["new1510_section"] + '<section id="new159">', 1)
    if 'id="new"' not in html:
        html = html.replace('<section id="cheat">', text["new_section"] + '<section id="cheat">', 1)
    if 'id="ui"' not in html:
        html = html.replace('<section id="cheat">', text["ui_section"] + '<section id="cheat">', 1)

    # 1.5.10 LINK: replace the short paragraph (already published) with the full subsection + screenshot.
    if 'data-added="link-screen"' in html and '27_LINK_tab1' not in html:
        blk = text["env_add1510"].replace("<p>", '<p data-added="link-screen">', 1)
        html = re.sub(r'<p data-added="link-screen">.*?</p>', lambda _m: blk, html, count=1, flags=re.S)

    if 'data-added="link-screen"' in html and ('направление не важно' in html or 'direction does not matter' in html):
        m = re.search(r'data-added="link-screen"', html)
        sec = html.rfind('<section', 0, m.start())
        h3 = html.find('<h3>', sec, m.start())
        start = h3 if h3 >= 0 else html.rfind('<p ', 0, m.start())
        end = html.find('</section>', m.start())
        blk = text["env_add1510"].replace("<p>", '<p data-added="link-screen">', 1)
        html = html[:start] + blk + html[end:]

    # Per-section 1.5 additions.
    for sid, key, marker in ADDITIONS:
        html = insert_in_section(html, sid, text[key], marker)

    # Footer page strip is steady now (no blinking playhead): fix the already-published wording.
    html = html.replace("бегунок мигает, черта — редактируемая", "весь квадрат залит — текущая страница, черта — редактируемая")
    html = html.replace("blinking playhead, underline — edited page", "solid fill — current page, underline — edited page")

    # 1.5.10 follow-ups: language bullet in What's new + LANG in the GLO paragraph (already-published HTML).
    if 'Язык интерфейса' not in html:
        html = html.replace('одиночный клик ENV возвращает в меню огибающих.</li>', 'одиночный клик ENV возвращает в меню огибающих.</li><li><b>Русский язык интерфейса.</b> GLO, вкладка 9 (LANG): ENGLISH (по умолчанию) / RUSSIAN; выбор запоминается. Шрифты упакованы без потери качества.</li>', 1)
    if 'interface language' not in html:
        html = html.replace('a single ENV press returns to the envelopes menu.</li>', 'a single ENV press returns to the envelopes menu.</li><li><b>Russian UI language.</b> GLO tab 9 (LANG): ENGLISH (default) / RUSSIAN; the choice is remembered. Font glyphs are packed losslessly (same picture).</li>', 1)
    if 'LANG</b> (вкладка 9)' not in html:
        html = html.replace('работает в режиме BY CHANNEL.</p>', 'работает в режиме BY CHANNEL.</p><p><b>LANG</b> (вкладка 9): язык интерфейса — ENGLISH (по умолчанию) / RUSSIAN; выбор SELECT, применение OCT+, запоминается.</p>', 1)
    if 'LANG</b> (tab 9)' not in html:
        html = html.replace('BY CHANNEL mode only.</p>', 'BY CHANNEL mode only.</p><p><b>LANG</b> (tab 9): UI language — ENGLISH (default) / RUSSIAN; SELECT picks, OCT+ applies, remembered.</p>', 1)

    # Footer.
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
