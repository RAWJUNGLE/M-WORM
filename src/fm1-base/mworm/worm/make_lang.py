#!/usr/bin/env python3
"""Generate worm_lang.h: EN->RU UI string dictionary for ft() (see lang_tr in worm_ui.c).

RU strings are emitted in the wfont 8-bit encoding (А-Я=128..159, а-я=160..191, Ё=192, ё=193),
one byte per char. Strings not in the dictionary render unchanged (English) in RU mode:
composite sprintf lines, preset names, codes/units and proper names stay as they are.
Run: python3 make_lang.py  (writes worm_lang.h next to itself)
"""
import os

# EN -> RU. Keep RU short: knob labels fit ~8 chars (FT11 adv 7px, 60px spacing),
# values ~7 chars, dest codes are composed at runtime and stay EN.
TR = {
    # --- values / common ---
    "ON": "ВКЛ", "OFF": "ВЫК", "YES": "ДА", "NO": "НЕТ", "Off": "Вык",
    "SIN": "СИН", "TRI": "ТРЕУГ", "SAW": "ПИЛА", "SQR": "КВАД", "PLS": "ИМП", "NOI": "ШУМ", "NOIS": "ШУМ",
    "SINE": "СИНУС",
    # --- screen titles ---
    "NOTE TRIG": "ШАГИ", "OSC": "ОСЦ", "AMP": "УСИЛ", "FLT": "ФИЛЬТР", "ENV": "ОГИБ",
    "PATTERN BANK": "БАНК ПАТТЕРНОВ", "PATTERN": "ПАТТЕРН", "SEQ PAGE": "СТР. СЕКВ.",
    "GRID EDIT": "РЕД. СЕТКИ", "SEQ PLAYBACK": "ВОСПР. СЕКВ.", "MICROTIMING": "МИКРОТАЙМ.",
    "MICRO TIMING": "МИКРОТАЙМ.", "SCALE": "ГАММА", "BPM / CLICK": "BPM / КЛИК",
    "TRACKS": "ДОРОЖКИ", "PRESETS": "ПРЕСЕТЫ", "ALGORITHM": "АЛГОРИТМ", "SAVE": "СОХРАНЕНИЕ",
    "ARPEGGIO": "АРПЕДЖИО", "EUCLID": "ЕВКЛИД", "LIVE": "ЛАЙВ", "SETTINGS": "НАСТРОЙКИ",
    "GRID SIZE": "РАЗМЕР СЕТКИ", "MACROS": "МАКРОСЫ", "LIVE SEQ": "ЛАЙВ СЕКВ.",
    "OSC1 ENV": "ОГИБ OSC1", "OSC2 ENV": "ОГИБ OSC2", "FREE ENV": "СВОБ. ОГИБ",
    "FX DELAY": "ЭФФ ЗАДЕРЖКА", "FX REVERB": "ЭФФ РЕВЕРБ", "FX CHORUS": "ЭФФ ХОРУС",
    "FLT1": "ФИЛЬТР 1", "FLT2": "ФИЛЬТР 2", "FLT1 ENV": "ФИЛЬТР 1 ОГИБ", "FLT2 ENV": "ФИЛЬТР 2 ОГИБ",
    "AMP SEND": "ПОСЫЛЫ", "TRANSIENT": "ТРАНЗИЕНТ", "ENV LINKS": "СВЯЗИ ОГИБ",
    "NOTE ON": "НОТА ВКЛ", "SEQ": "СЕКВ", "SEQ: BACK": "СЕКВ: НАЗАД",
    "ENV4 DEST": "ЦЕЛЬ ОГИБ4", "FM-DRUM": "ФМ - УДАРНЫЕ", "MD DRUM": "МД - УДАРНЫЕ", "MD DRUMS": "МД - УДАРНЫЕ",
    "FM ALGO": "FM АЛГО", "FM HARM": "FM ГАРМ", "FM OFFS": "FM СДВГ", "FM ENV A": "FM ОГИБ A",
    "FM ENV B": "FM ОГИБ B", "FM TRG A": "FM ТРИГ A", "FM TRG B": "FM ТРИГ B",
    # --- param names (worm.h) ---
    "ROOT": "КОРЕНЬ", "VEL": "ВЕЛ", "LEN": "ДЛИНА", "PROB": "ШАНС", "COND": "УСЛОВ",
    "PORTA": "ПОРТА", "ALGO": "АЛГО", "WAVE": "ВОЛНА", "TUNE": "СТРОЙ", "OCT": "ОКТ",
    "DETUNE": "РАССТР", "SUB": "САБ", "LEVEL": "УРОВЕНЬ", "WAVE2": "ВОЛНА2", "TUNE2": "СТРОЙ2",
    "OCT2": "ОКТ2", "DETUNE2": "РАССТР2", "SUB2": "САБ2", "LEVEL2": "УРОВЕНЬ2",
    "PITCH": "ВЫСОТА", "RAT A": "ОТН A", "RAT B": "ОТН B", "RAT C": "ОТН C",
    "FDBK": "ОБР.СВ", "OFS A": "СДВ A", "OFS B1": "СДВ B1", "OFS B2": "СДВ B2", "OFS C": "СДВ C",
    "HARM": "ГАРМ", "DEL A": "ЗАД A", "DEL B": "ЗАД B", "D/WET": "СУХ/МОК", "DIST": "ДИСТ",
    "PAN": "ПАН", "VOL": "ГРОМ", "DRIVE": "ДРАЙВ", "DELAY": "ЗАДЕРЖКА", "REVERB": "РЕВЕРБ",
    "CHORUS": "ХОРУС", "TIME": "ВРЕМЯ", "FILT": "ФИЛЬТР", "MIX": "МИКС", "SIZE": "РАЗМЕР",
    "DECAY": "СПАД", "DAMP": "ДЕМПФ", "RATE": "ЧАСТ", "DEPTH": "ГЛУБ", "TRANS": "ТРАНС",
    "CUTOFF": "ОТСЕЧ", "RESO": "РЕЗ", "TYPE": "ТИП", "DEST": "ЦЕЛЬ", "SPEED": "СКОР",
    "MODE": "РЕЖИМ", "SYNC": "СИНХ", "SLOPE": "НАКЛОН", "SMOOTH": "ПЛАВН", "SHIFT": "СДВИГ",
    "ATK": "АТК", "DEC": "СПД", "SUS": "СУС", "REL": "РЕЛ",
    "SCALE": "ГАММА", "CHORD": "АККОРД", "TRANSP": "ТРАНСП", "CLICK": "КЛИК",
    "SOUND": "ЗВУК", "QUANT": "КВАНТ", "DIR": "НАПР", "LENGTH": "ДЛИНА", "SWING": "СВИНГ",
    "PAGES": "СТРАН", "VIEW": "ВИД", "STEP": "ШАГ", "mTIME": "МИКРО",
    "ARPMOD": "АРП.РЕЖ", "ARPSPD": "АРП.СКОР", "ARPOCT": "АРП ОКТ", "ARPGAT": "АРП.ГЕЙТ",
    "CHAN": "КАНАЛ", "PROG": "ПРОГ", "BASE": "БАЗА", "PHASE": "ФАЗА",
    "RETRIG": "РЕТРИГ", "RETRIG OFF": "РЕТРИГ ВЫК",
    # --- worm_ui: titles, values, messages ---
    "ALG": "АЛГО", "ALGO": "АЛГО", "ALGO/K2: CHAIN": "АЛГО/K2: ЦЕПОЧКА",
    "AMP ENV": "AMP ОГИБ", "FLT ENV": "FLT ОГИБ", "ALL ENV": "ВСЕ ОГИБ",
    "ALWAYS ON": "ВСЕГДА ВКЛ", "BANK FULL": "БАНК ПОЛОН", "BANK SAVED": "БАНК СОХРАНЁН",
    "BEND": "БЕНД", "BY CHANNEL": "ПО КАНАЛАМ", "CANNOT MAP THIS": "НЕЛЬЗЯ ПРИВЯЗАТЬ",
    "CC NUMBERS": "CC НОМЕРА", "CC VALUES": "CC ЗНАЧЕНИЯ", "CC OFF": "CC ВЫК",
    "CHAIN": "ЦЕПОЧКА", "CHO": "ХОРУС", "CLEARED": "ОЧИЩЕНО", "COLOR": "ЦВЕТ",
    "COLOR SCHEME (SELECT KNOB)": "ЦВЕТНАЯ СХЕМА (SELECT)",
    "COMPLETE": "ГОТОВО", "COMPUTER (DEVICE)": "КОМПЬЮТЕР (УСТРОЙСТВО)",
    "COMPUTER IS CONNECTED": "ПОДКЛЮЧЁН КОМПЬЮТЕР", "CONNECTED": "ПОДКЛЮЧЕНО",
    "COPIED": "СКОПИРОВАНО", "PASTED": "ВСТАВЛЕНО", "COPY  PASTE  CLEAR": "КОПИЯ  ВСТАВКА  ОЧИСТКА",
    "DEV GONE": "НЕТ УСТРОЙСТВА", "DISK: NO AUDIO / MIDI": "ДИСК: НЕТ АУДИО / MIDI",
    "DLY": "ДИЛЕЙ", "DONE": "ГОТОВО", "EDIT: DONE": "ПРАВКА: ГОТОВО", "DRY ONLY": "СУХОЙ",
    "DRIFT": "ДРЕЙФ", "DUTY": "СКВАЖН", "EJECT, THEN SELECT AUDIO": "ИЗВЛЕКИТЕ, ВЫБЕРИТЕ АУДИО",
    "EMPTY SLOT": "ПУСТОЙ СЛОТ", "EXTERNAL (HOST)": "ВНЕШНИЙ (ХОСТ)",
    "FLASH WAITS FOR STOP": "ФЛЕШ ЖДЁТ ОСТАНОВКИ", "FLASH WRITE FAILED": "ОШИБКА ЗАПИСИ ФЛЕШ",
    "FRAME": "КАДР", "FOR THE SWITCH TIME; CHAIN": "ДО ПЕРЕКЛЮЧЕНИЯ; ЦЕПОЧКА",
    "FREQ": "ЧАСТ", "HOLD A STEP: P-LOCK": "УДЕРЖИВАЙТЕ ШАГ: P-LOCK",
    "HOLD CHORD: ARP > MIDI": "УДЕРЖ. АККОРД: ARP > MIDI", "HOLD KEYS: LIVE FX": "УДЕРЖАНИЕ: LIVE FX",
    "HOME: KEYS = MUTE T1-6 / M": "HOME: КЛАВИШИ = МЬЮТ T1-6",
    "HOST ON": "ХОСТ ВКЛ", "IN": "ВХОД", "IN ROUTE": "МАРШРУТ ВХОДА", "INDEX": "ИНДЕКС",
    "K3: ORDER": "K3: ПОРЯДОК", "KEY 16: CLEAR SLOT": "КЛАВИША 16: ОЧИСТИТЬ СЛОТ",
    "KEYS 1-6: SELECT SLOT": "КЛАВИШИ 1-6: ВЫБРАТЬ СЛОТ", "KEYS: PICK LFO": "КЛАВИШИ: ВЫБРАТЬ LFO",
    "KNOB: BIND PARAM": "РУЧКА: ПРИВЯЗАТЬ ПАРАМ.", "LATE": "ПОЗДНО", "LATER OCT+": "ПОЗЖЕ OCT+",
    "LIM": "ЛИМ", "LOOKING FOR DEVICE": "ИЩУ УСТРОЙСТВО", "LOST": "ПОТЕРЯНО",
    "MANUAL PATTERN CHANGE WAITS": "ЖДИТЕ КОНЦА ПАТТЕРНА", "MASS STORAGE": "USB ДИСК",
    "MAX": "МАКС", "MIDI FOUND": "MIDI НАЙДЕН", "MIDI IN (SELECT)": "MIDI ВХОД (SELECT)",
    "MIDI IN ROUTE (K4 = CH)": "МАРШРУТ MIDI ВХОДА", "K4 = CHANNEL": "K4 = КАНАЛ", "MIDI MIXER": "MIDI МИКШЕР",
    "MIDI OUT": "MIDI ВЫХОД", "MISS": "ПРОПУСК", "MUTED": "ЗАГЛУШЕНО",
    "MUTED WHEN USB": "ГЛУШИТЬ ПРИ USB", "MUTED: OFF WHILE A": "ТИХО ПРИ ПОДКЛЮЧЕНИИ",
"USB AUDIO UNAFFECTED": "USB АУДИО НЕ ЗАТРОНУТО",
    "NEW STEPS": "НОВЫЕ ШАГИ", "NO SPACE IN BANK": "НЕТ МЕСТА В БАНКЕ", "NOT MIDI DEV": "НЕ MIDI УСТРОЙСТВО",
    "NOTHING TO PASTE": "НЕЧЕГО ВСТАВЛЯТЬ", "OCT+ APPLY": "OCT+ ПРИМЕНИТЬ", "OCT+ LOAD": "OCT+ ЗАГРУЗИТЬ",
    "OCT+ PANIC": "OCT+ ПАНИКА", "OCT+ YES": "OCT+ ДА", "OCT- CANCEL": "OCT- ОТМЕНА",
    "OCT- EARLIER": "OCT- РАНЬШЕ", "OCT- NO": "OCT- НЕТ", "OCT-/+: TARGET TRACK": "OCT-/+: ДОРОЖКА-ЦЕЛЬ",
    "OFF: NEW PAGES EMPTY": "ВЫК: НОВЫЕ СТРАНИЦЫ ПУСТЫ", "ON:  COPY SEQUENCE TO": "ВКЛ: КОПИРОВАТЬ В",
    "     NEW PAGES": "     НОВЫЕ СТРАНИЦЫ", "ONE USB MODE AT A TIME": "ОДИН USB-РЕЖИМ ЗА РАЗ",
    "ORDER": "ПОРЯДОК", "OUT": "ВЫХОД", "OUTPUT": "ВЫХОД", "OUTPUT (SELECT KNOB)": "ВЫХОД (КРУТИЛКА SELECT)",
    "OVERWRITES SLOT": "ПЕРЕЗАПИСЫВАЕТ СЛОТ", "OVR": "ПЕРЕГР", "PAGE DUP (SELECT KNOB)": "ДУБЛЬ СТРАНИЦ (SELECT)",
    "PATCH": "ПАТЧ", "PATTERN SAVED": "ПАТТЕРН СОХРАНЁН", "PLAYS SOUND TRACK": "ЗВУК. ДОРОЖКА",
    "PORTAMENTO": "ПОРТАМ.", "POS": "ПОЗ", "PRESET SAVED": "ПРЕСЕТ СОХРАНЁН",
    "PRESET: BANK / PATTERN": "ПРЕСЕТ: БАНК / ПАТТЕРН", "PREVIEW NOW, OCT+ KEEPS": "ПРОСМОТР, OCT+ СОХРАНИТ",
    "SAVE AT STOP": "СОХР. ПРИ ОСТАНОВКЕ", "SAVE BANK": "СОХРАНИТЬ БАНК", "SAVE ERROR": "ОШИБКА СОХРАНЕНИЯ",
    "SAVE PATTERN": "СОХРАНИТЬ ПАТТЕРН", "SAVE: STORE": "SAVE: СОХРАНИТЬ", "SEL": "ВЫБ",
    "SELECT KNOB": "КРУТИЛКА SELECT", "SELECT/K1: SWITCH TIME": "SELECT/K1: ВРЕМЯ СМЕНЫ",
    "SELECTED TRACK": "ВЫБРАННАЯ ДОРОЖКА", "SEND": "ПОСЫЛ", "SEND CHORUS": "ПОСЫЛ ХОРУС",
    "SEND DELAY": "ПОСЫЛ ДИЛЕЙ", "SEND REVERB": "ПОСЫЛ РЕВЕРБ", "SET": "ТЕК.",
    "SHAPE": "ФОРМА", "SHAPER BYPASSED": "ШЕЙПЕР ВЫКЛЮЧЕН", "SLEW": "ПЛАВН.",
    "SPEAKER": "ДИНАМИК", "SPREAD": "РАЗБРОС", "STALL": "ЗАТОР", "STARTING": "ЗАПУСК",
    "STEP PRESET": "ПРЕСЕТ ШАГА", "STEPS TO THE NEXT PATTERN": "ШАГОВ ДО СЛЕД. ПАТТЕРНА",
    "SWITCH TIME": "СМЕНА", "TABLE": "ТАБЛИЦА", "TIMELINE": "ТАЙМЛАЙН",
    "TURN ENC: PICK PARAM": "КРУТИ РУЧКУ: ВЫБЕРИ ПАРАМ.", "UND": "НЕДО", "USED:": "ЗАНЯТО:",
    "WHITE KEY = TRACK": "БЕЛАЯ КЛАВИША = ДОРОЖКА", "XRUN": "СБОИ",
    "(SELECT KNOB)": "(КРУТИЛКА SELECT)", "+ USB AUDIO": "+ USB АУДИО",
    "AUDIO": "АУДИО", "AUDIO + MIDI": "АУДИО + MIDI", "AUDIO + USB MIDI": "АУДИО + USB MIDI",
    "USB AUDIO: ONE MODE": "USB АУДИО: ОДИН РЕЖИМ", "AT A TIME": "ЗА РАЗ",
    # --- value lists (worm_params.c) ---
    "CHR": "ХРОМ", "MAJ": "МАЖ", "MIN": "МИН", "DOR": "ДОР", "PHR": "ФРИГ", "LYD": "ЛИД",
    "PEN": "ПЕНТ", "OCT": "ОКТ", "5TH": "КВИНТ", "1BAR": "1 ТАКТ",
    "UP": "ВВЕРХ", "DOWN": "ВНИЗ", "UPDN": "ПИНГ", "RND": "РАНД",
    "FREE": "СВОБ", "HOLD": "УДЕРЖ", "ONE": "РАЗ", "HALF": "ПОЛ",
    "EXP": "ЭКСП", "RAMP": "РАМП", "FILL": "ФИЛЛ", "NEV": "НИКОГДА", "1ST": "1-Я",
    "CUT1": "ОТСЕЧ1", "CUT2": "ОТСЕЧ2", "RES1": "РЕЗ1", "RES2": "РЕЗ2", "FBMIX": "ОБР.СВ",
    # --- title-case labels (worm_params.c / FM / drum) ---
    "Attack": "Атака", "Decay": "Спад", "Delay": "Задержка", "End": "Конец", "Level": "Уровень",
    "Reset": "Сброс", "Trig": "Триг.", "Pitch": "Питч", "Position": "Позиция", "Release": "Релиз",
    "Resonance": "Резонанс", "Harmonics": "Гармоники", "Feedback": "Фидбэк", "Distortion": "Дисторшн",
    "Dry/Wet": "Сух/Мок", "Env amount": "Глубина", "Phase Reset": "Сброс", "Cutoff": "Отсечка",
    "Reverb": "Реверб", "Chorus": "Хорус", "Filter": "Фильтр", "Detune": "Детюн", "Octave": "Октава",
    "Model": "Модель", "Mix": "Микс", "Sub": "Саб", "Sustain": "Сустейн", "Table": "Таблица",
    "Tune": "Строй", "Volume": "Громкость", "Wave": "Волна", "Speed": "Скорость", "Depth": "Глубина",
    "A Attack": "A Атака", "A Decay": "A Спад", "A Delay": "A Задержка", "A End": "A Конец",
    "A Level": "A Уровень", "A Reset": "A Сброс", "A Trig": "A Триг.",
    "B Attack": "B Атака", "B Decay": "B Спад", "B Delay": "B Задержка", "B End": "B Конец",
    "B Level": "B Уровень", "B Reset": "B Сброс", "B Trig": "B Триг.",
    "AB Attack": "AB Атака", "AB Decay": "AB Спад", "AB Delay": "AB Задержка", "AB End": "AB Конец",
    "AB Level": "AB Уровень", "Pitch All": "Питч все", "Pitch all": "Питч все",
    "Pitch A and B2": "Питч A+B2", "Ratio A": "Отн. A", "Ratio B": "Отн. B", "Ratio C": "Отн. C",
    "Ratio All": "Отн. все", "Ratio A Offset": "Сдвиг A", "Ratio B1 Offset": "Сдвиг B1",
    "Ratio B2 Offset": "Сдвиг B2", "Ratio C Offset": "Сдвиг C",
    # --- dest names (worm_params.c) ---
    "O1ENV ATK": "O1 АТК", "O1ENV DEC": "O1 СПД", "O1ENV REL": "O1 РЕЛ", "O1ENV SUS": "O1 СУС",
    "O1ENV VOL": "O1 ГРОМ", "O1PIT": "O1 ВЫСОТА", "O2ENV ATK": "O2 АТК", "O2ENV DEC": "O2 СПД",
    "O2ENV REL": "O2 РЕЛ", "O2ENV SUS": "O2 СУС", "O2ENV VOL": "O2 ГРОМ", "O2PIT": "O2 ВЫСОТА",
    "F1ENV ATK": "F1 АТК", "F1ENV DEC": "F1 СПД", "F1ENV REL": "F1 РЕЛ", "F1ENV SUS": "F1 СУС",
    "F2ENV ATK": "F2 АТК", "F2ENV DEC": "F2 СПД", "F2ENV REL": "F2 РЕЛ", "F2ENV SUS": "F2 СУС",
    "OSC1 DETUNE": "OSC1 РАССТР", "OSC1 LEVEL": "OSC1 УРОВЕНЬ", "OSC1 OCT": "OSC1 ОКТ",
    "OSC1 PITCH": "OSC1 ВЫСОТА", "OSC1 POS": "OSC1 ПОЗИЦИЯ", "OSC1 SUB": "OSC1 САБ",
    "OSC1 TABLE": "OSC1 ТАБЛИЦА", "OSC1 TUNE": "OSC1 СТРОЙ", "OSC1 WAVE": "OSC1 ВОЛНА",
    "OSC2 DETUNE": "OSC2 РАССТР", "OSC2 LEVEL": "OSC2 УРОВЕНЬ", "OSC2 OCT": "OSC2 ОКТ",
    "OSC2 PITCH": "OSC2 ВЫСОТА", "OSC2 POS": "OSC2 ПОЗИЦИЯ", "OSC2 SUB": "OSC2 САБ",
    "OSC2 TABLE": "OSC2 ТАБЛИЦА", "OSC2 TUNE": "OSC2 СТРОЙ", "OSC2 WAVE": "OSC2 ВОЛНА",
    "FM1 FDBK": "FM1 ОБР.СВ", "FM1 I.ENV": "FM1 ОГИБ", "FM1 I.VEL": "FM1 ВЕЛ", "FM1 RATIO": "FM1 ОТН",
    "FM2 FDBK": "FM2 ОБР.СВ", "FM2 I.ENV": "FM2 ОГИБ", "FM2 I.VEL": "FM2 ВЕЛ", "FM2 RATIO": "FM2 ОТН",
    "ALL OSC PITCH": "ВСЕ ОСЦ ВЫСОТА",
    # --- drum / live / lfx / app ---
    "MODEL": "МОДЕЛЬ", "TONE": "ТОН", "CLIP": "КЛИП", "PEAK": "ПИК", "SNAP": "СНЭП",
    "BUMP": "БАМП", "SAT": "НАСЫЩ",
    "1 BAR": "1 ТАКТ", "2 BAR": "2 ТАКТА", "4 BAR": "4 ТАКТА", "8 BAR": "8 ТАКТОВ", "16 BAR": "16 ТАКТОВ",
    "2 PASS": "2 ПРОХ", "4 PASS": "4 ПРОХ", "PASS": "ПРОХОД", "ALL": "ВСЕ", "BEAT": "ДОЛЯ",
    "CUR": "ТЕКУЩ", "CRUSH": "КРАШ", "DUCK": "ДАК", "MIDI PAN": "MIDI ПАН", "MIDI VOL": "MIDI ГРОМ",
    "USED": "ИСПОЛ", "FREEZE": "ФРИЗ", "REVERSE": "РЕВЕРС", "TAPE": "ТЕЙП",
    "BANKS": "БАНКИ", "RELEASE TO FLASH": "ОТПУСТИ ДЛЯ ПРОШИВКИ", "UPDATE MODE": "ОБНОВЛЕНИЕ",
    "UPDATE MODE (HOME+SAVE)": "ОБНОВЛЕНИЕ (HOME+SAVE)", "USB DISK": "USB ДИСК", "USB READY": "USB ГОТОВ",
    "ARP NOTES ALSO GO TO": "АРПЕДЖИО ТАКЖЕ ИДЁТ В", "THE MIDI TRACK (CHAN)": "MIDI-ДОРОЖКУ (CHAN)",
    # --- round 2 (user corrections + algo/engine names) ---
    "VA": "ВА", "FM": "ФМ", "WT": "ТВ", "FD": "ФМД", "MD": "МД",
    "VIRTUAL ANALOG": "ВИРТУАЛЬНЫЙ АНАЛОГ", "WAVETABLE": "ТАБЛИЧНО ВОЛНОВОЙ",
    "FX": "ЭФФ", "LFO": "ЛФО", "CH": "КН", "GRID": "ДЛИНА",
    "MASTER   24BIT 48K": "МАСТЕР   24BIT 48K",
    "TRK 1-3  16BIT 44K": "ТРК 1-3  16BIT 44K",
    "TRK 4-6  16BIT 44K": "ТРК 4-6  16BIT 44K",
    "FX       16BIT 44K": "ЭФФ      16BIT 44K",
    "USB AUDIO": "USB АУДИО",
    # --- MIDI sync (GLO > SYNC) ---
    "MIDI SYNC (SELECT KNOB)": "MIDI СИНХ (SELECT)",
    "USB CLOCK + START/STOP": "USB ЧАСЫ + СТАРТ/СТОП",
    "FOLLOWING USB CLOCK": "СЛЕДУЮ USB ЧАСАМ",
    "SENDING USB CLOCK": "ШЛЮ USB ЧАСЫ",
}

# Whole-word tokens replaced inside composite (sprintf) strings when no exact match.
TOKENS = {
    "PATTERN": "ПАТТЕРН", "MASTER": "МАСТЕР", "AUDIO": "АУДИО", "BANK": "БАНК",
    "TRK": "ТРК", "CHAN": "КАНАЛ", "LFO": "ЛФО", "DEST": "ЦЕЛЬ", "GRID": "ДЛИНА",
    "FX": "ЭФФ", "CH": "КН", "VA": "ВА", "FM": "ФМ", "WT": "ТВ", "FD": "ФМД", "MD": "МД",
    "WAVETABLE": "ТАБЛИЧНО ВОЛНОВОЙ",
}

def cyr_code(ch):
    o = ord(ch)
    if 0x0410 <= o <= 0x042F: return 128 + (o - 0x0410)      # А-Я -> 128..159
    if 0x0430 <= o <= 0x044F: return 160 + (o - 0x0430)      # а-я -> 160..191
    if ch == "\u0401": return 192                            # Ё
    if ch == "\u0451": return 193                            # ё
    return None

def c_string(s):
    """C literal for s; Cyrillic bytes emitted as separate hex-escape segments (safe)."""
    parts = []
    run = ""
    def flush():
        nonlocal run
        if run:
            parts.append('"' + run.replace("\\", "\\\\").replace('"', '\\"') + '"')
            run = ""
    for ch in s:
        code = cyr_code(ch)
        if code is not None:
            flush()
            parts.append(f'"\\x{code:02x}"')
        else:
            run += ch
    flush()
    return " ".join(parts) if parts else '""'

def main():
    keys = sorted(TR)
    out = ["/* generated by make_lang.py: EN->RU UI dictionary for lang_tr() in worm_ui.c.",
           "   Sorted by EN for binary search. RU strings use the wfont 8-bit Cyrillic encoding. */"]
    out.append("static const char *const LANG_EN[]={")
    for k in keys:
        out.append('"%s",' % k.replace("\\", "\\\\").replace('"', '\\"'))
    out.append("};")
    out.append("static const char *const LANG_RU[]={")
    for k in keys:
        out.append(c_string(TR[k]) + ",")
    out.append("};")
    out.append("#define LANG_N %d" % len(keys))
    toks = sorted(TOKENS, key=lambda t: (-len(t), t))
    out.append("static const char *const TOK_EN[]={")
    for t in toks:
        out.append('"%s",' % t.replace("\\", "\\\\").replace('"', '\\"'))
    out.append("};")
    out.append("static const char *const TOK_RU[]={")
    for t in toks:
        out.append(c_string(TOKENS[t]) + ",")
    out.append("};")
    out.append("#define TOK_N %d" % len(toks))
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "worm_lang.h")
    open(path, "w").write("\n".join(out) + "\n")
    print(f"worm_lang.h: {len(keys)} entries")

if __name__ == "__main__":
    main()

