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

CSS_EXTRA = ".ver{margin-top:18px;font-weight:700;color:#000}\n"

RU = {
    "title": "M-WORM — руководство пользователя 1.6.1",
    "hero_old": "Руководство пользователя грувбокса на базе M-VAVE FM-1: синтез, секвенсор, эффекты, MIDI и USB.",
    "hero_new": "",
    "ver": "Версия 1.6.1 · 14 декабря 2026",
    "nav_old": '<a href="#cheat">Шпаргалка</a>',
    "nav_new": '<a href="#cheat">Шпаргалка</a>',
    "cheat_old": '<kbd>OCT +/−</kbd><span>ДА / НЕТ</span></div></div>',
    "cheat_new": '<kbd>OCT +/−</kbd><span>ДА / НЕТ</span></div>'
                 '<div class="k"><kbd>REC 0.4 с</kbd><span>Live Record (запись налету)</span></div>'
                 '<div class="k"><kbd>OP6 · PIT · GLO2</kbd><span>Копировать · вставить · очистить</span></div>'
                 '</div>',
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
    "footer": "M-WORM 1.6.1 · 14 декабря 2026 · руководство пользователя",
}

EN = {
    "title": "M-WORM — User Manual 1.6.1",
    "hero_old": "User manual for the M-VAVE FM-1 groovebox: synthesis, sequencer, effects, MIDI and USB.",
    "hero_new": "",
    "ver": "Version 1.6.1 · 14 December 2026",
    "nav_old": '<a href="#cheat">Shortcuts</a>',
    "nav_new": '<a href="#cheat">Shortcuts</a>',
    "cheat_old": '<kbd>OCT +/−</kbd><span>YES / NO</span></div></div>',
    "cheat_new": '<kbd>OCT +/−</kbd><span>YES / NO</span></div>'
                 '<div class="k"><kbd>REC 0.4 s</kbd><span>Live Record</span></div>'
                 '<div class="k"><kbd>OP6 · PIT · GLO2</kbd><span>Copy · paste · clear</span></div>'
                 '</div>',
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
    "footer": "M-WORM 1.6.1 · 14 December 2026 · user manual",
}

# Section id -> (text block, marker used to detect an earlier run)

RU["sync_add"] = """<p><b>MIDI SYNC</b> (вкладка 10): синхронизация по USB MIDI-часам и транспорту. OFF (по умолчанию) — часы не шлются и не принимаются. ON — автоматический мастер/ведомый: без внешних часов FM-1 сам шлёт часы 24 PPQN и START/STOP (PLAY/STOP); как только приходят внешние часы, FM-1 становится ведомым — темп следует за ними, свои часы не шлются, START начинает игру с начала, STOP останавливает, CONTINUE продолжает с текущего места. Внешний транспорт обратно в USB не возвращается. Если внешние часы пропадают дольше чем на полсекунды, FM-1 снова становится мастером. Подсказка на вкладке показывает режим: USB CLOCK + START/STOP (выключено), SENDING USB CLOCK (мастер), FOLLOWING USB CLOCK (ведомый). Выбор — ручкой SELECT, применение OCT+, настройка запоминается.</p>
"""
EN["sync_add"] = """<p><b>MIDI SYNC</b> (tab 10): sync to USB MIDI clock and transport. OFF (default) — no clock is sent or followed. ON — automatic master/slave: with no external clock the FM-1 itself sends 24 PPQN clock pulses plus START/STOP (PLAY/STOP); as soon as an external clock arrives, the FM-1 becomes the slave — its tempo follows the external clock, it stops sending its own, START starts playback from the beginning, STOP stops, CONTINUE resumes from the current position. External transport is never echoed back to USB. If the external clock disappears for over half a second, the FM-1 becomes master again. The hint on the tab shows the mode: USB CLOCK + START/STOP (off), SENDING USB CLOCK (master), FOLLOWING USB CLOCK (slave). SELECT chooses, OCT+ applies, the setting is remembered.</p>
"""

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
    ("glo", "sync_add", "data-added=\"midi-sync\""),
    ("flt", "comb_add16", "data-added=\"comb16\""),
    ("flt", "flt_shots16", "data-added=\"flt-shots16\""),
]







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

    # Navigation and CSS. Owner's rule (AGENTS.md): "What's new" sections are banned in the
    # manuals — strip their links and sections from the HTML if an older build left them.
    for sid in ("new1510", "new159", "new151", "new", "ui"):
        html = re.sub(r'<a href="#%s">[^<]*</a>' % sid, "", html)
        html = re.sub(r'<section id="%s">.*?</section>' % sid, "", html, flags=re.S)
    if 'href="#ui"' not in html and text["nav_old"] in html:
        html = html.replace(text["nav_old"], text["nav_new"], 1)
    if ".ver{" not in html:
        html = html.replace("</style>", CSS_EXTRA + "</style>", 1)

    # Cheat sheet rows.
    if text["cheat_old"] in html:
        html = html.replace(text["cheat_old"], text["cheat_new"], 1)

    # The #ui ("Экран 1.5" / "The 1.5 screen") section is gone for good (owner: duplicated info);
    # it is stripped above together with the banned changelog sections. The cheat sheet is first.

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

    # 1.5.10 follow-up: LANG in the GLO paragraph (already-published HTML).
    if 'LANG</b> (вкладка 9)' not in html:
        html = html.replace('работает в режиме BY CHANNEL.</p>', 'работает в режиме BY CHANNEL.</p><p><b>LANG</b> (вкладка 9): язык интерфейса — ENGLISH (по умолчанию) / RUSSIAN; выбор SELECT, применение OCT+, запоминается.</p>', 1)
    if 'LANG</b> (tab 9)' not in html:
        html = html.replace('BY CHANNEL mode only.</p>', 'BY CHANNEL mode only.</p><p><b>LANG</b> (tab 9): UI language — ENGLISH (default) / RUSSIAN; SELECT picks, OCT+ applies, remembered.</p>', 1)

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
