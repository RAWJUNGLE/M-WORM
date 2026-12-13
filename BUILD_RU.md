# Сборка прошивки M-WORM FM-1

Краткая инструкция: собрать пакет `m-worm.fwsc` и записать его на FM-1.

## 1. Что нужно

- Python 3.11+ и `Pillow` (генератор шрифта): `python3 -m pip install Pillow`
- **JieLi AC79 AIoT SDK** — только локальный checkout, в репозиторий не входит.
- **JieLi Linux x86-64 toolchain** (`JIELI_TOOLCHAIN`). На macOS сборка идёт в linux/amd64-контейнере, поэтому нужен Docker + colima.

## 2. Окружение

```sh
# macOS: поднять VM, если она ещё не запущена
colima start --vm-type vz --vz-rosetta --cpu 4 --memory 6

export AC79_SDK=~/fw-AC79_AIoT_SDK
export JIELI_TOOLCHAIN=/path/to/jieli-linux-toolchain
```

Пути поменяй под своё окружение.

## 3. Быстрая проверка без железа (host)

```sh
cd src/fm1-base
python3 tools/build.py mworm --host

# регрессии ядра
cd ../..
./scripts/run_core_tests.sh        # 58 PASS / 0 FAIL / 2 SKIP
```

Флаг `-ffp-contract=off` в тестах обязателен — без него компилятор сворачивает умножение со сложением и PCM-эталон расходится.

## 4. Сборка пакета для устройства

Обе версии сразу (из корня репозитория): `./scripts/build_fw.sh` — собирает `m-worm.fwsc` (без зеркала, с COMB) и `m-worm_MRR.fwsc` (зеркало, без COMB). Один пакет:

```sh
cd src/fm1-base
python3 tools/build.py mworm
```

Результат:

```text
src/fm1-base/mworm/build/m-worm.fwsc   # identity FM-1_239300
```

Контрольные числа (m-worm.fwsc, COMB, без зеркала): образ `578980 B`, RAM `.data+.bss` `98116 / 98304`, pool `340080 / 344064`. Зеркальный пакет (m-worm_MRR.fwsc, без COMB): образ `580472 B`, RAM `98148 / 98304`, pool `343632 / 344064`. Обе сборки проверены на устройстве; SHA256 (m-worm.fwsc) `57cf14033d7997f22dcf49c69af33b5f48200c20102b371c146fb0d5ec4b1a2e`, SHA256 (m-worm_MRR.fwsc) `cd0f7601246b6b2c30792e31690e20ff20c0052017e12b8fc39937b41f665a64`.

## 5. Прошивка

```sh
cd <корень репозитория>
./flash.sh --info
./flash.sh src/fm1-base/mworm/build/m-worm.fwsc
```

Первый запуск создаст `.flasher-venv` и поставит `mido` + `python-rtmidi`. Нужен data-кабель, FM-1 включён, другие MIDI-программы закрыты. Скрипт спрашивает подтверждение; `--yes` пропускает запрос.

## 6. Если что-то не так

- `python3 tools/build.py mworm --host` — самая быстрая проверка исходников без toolchain.
- `./flash.sh --info` — видит ли система FM-1.
- Стадия 1 прошивки может штатно писать «OTA-загрузчик не появился», стадия 2 — «FM-1 не вернулся после перезагрузки»; после этого выключи/включи питание и снова проверь `./flash.sh --info`.
- Протокол и инструменты прошивки менять нельзя: `mworm_flash.py`, `flash.sh`, `tools/build.py`, `web/fm1ota.js`, `web/fm1pkg.js`, `vendor/bsp/tools/*`.
