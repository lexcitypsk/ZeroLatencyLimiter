# Zero Latency Limiter (VST3 + AU)

Минималистичный лимитер для macOS с **настоящей нулевой задержкой**.
Подходит для записи, трекинга и живой работы в сессии — там, где лимитер с look-ahead добавляет задержку и мешает играть.

Форматы: **VST3** и **AU** (Audio Unit).  
Разработчик (vendor в DAW): **CDXXXVI**.

## Характеристики

- **Задержка 0 сэмплов** — плагин не использует look-ahead буфер и сообщает хосту нулевую задержку.
- **Без хвоста (no tail)** — обработка заканчивается вместе с сигналом.
- **Стерео-линк** — лимитирование считается по общему пику стереопары, чтобы не смещать стереообраз.
- **Мгновенная атака, плавное восстановление** — пики ограничиваются сразу, без щелчков и заметной «накачки».
- **Потолок на 0 dBFS** — выходной сигнал ограничивается безопасным потолком.
- **Make-Up Gain** — компенсация громкости после лимитирования (0…24 dB).
- **GR-метр** — отображение текущего gain reduction в реальном времени.
- **Bypass** — сравнение обработанного и исходного сигнала.
- **Нативный интерфейс macOS** (`NSView`), без сторонних UI-фреймворков.
- **Универсальная сборка**: `arm64` (Apple Silicon) + `x86_64` (Intel).

## Когда использовать

В Logic Pro есть два разных лимитера: обычный Limiter (с look-ahead и задержкой) и лимитер внутри Compressor (без look-ahead). Zero Latency Limiter ближе ко второму сценарию, но в виде отдельного простого плагина.

| | Logic Limiter | Limiter в Compressor | **Zero Latency Limiter** |
|---|---|---|---|
| Look-ahead | есть | нет | **нет** |
| Задержка в хосте | > 0 сэмплов | 0 | **0 сэмплов** |
| Хвост (tail) | есть | нет | **нет** |
| Типичное применение | мастеринг | живые треки, запись | живые треки, запись, мониторинг |

## Параметры

| Параметр | Тип | Диапазон | По умолчанию | Назначение |
|---|---|---|---|---|
| Bypass | кнопка | On/Off | Off | Пропускает исходный сигнал без обработки |
| Threshold | слайдер | −60…0 dBFS | −6 dB | Уровень, выше которого сигнал ограничивается |
| Make-Up Gain | слайдер | 0…24 dB | 0 dB | Подъём уровня после лимитирования |
| GR meter | индикатор | −60…0 dB | — | Показывает текущее ослабление сигнала |

## Управление

- **Ввод значения с клавиатуры.** Клик по числу справа от `THRESHOLD` или `MAKE-UP GAIN` открывает поле ввода: введите значение (`-12.5`, `-12,5`, `-12.5 dB`) и нажмите `Return` или кликните вне поля. `Esc` отменяет ввод. Значение за пределами диапазона автоматически прижимается к допустимой границе.
- **Точная подстройка стрелками.** Кликните по слайдеру, затем используйте `↑`/`→` для увеличения и `↓`/`←` для уменьшения значения с шагом **0.1 dB**. Изменение сразу отражается в интерфейсе и передаётся в хост.

## Совместимость

- **macOS:** 10.15+ (Intel), 11.0+ (Apple Silicon)
- **Форматы:** AU (`aufx / zlim / ZLIM`), VST3
- **Архитектуры:** universal binary (`x86_64` + `arm64`)
- **DAW:** Logic Pro, Ableton Live 12 и другие хосты с поддержкой AU/VST3

## Установка

Готовый установщик (DMG) собирается скриптом:

```bash
cd /Users/436d/Develop/ZeroLatencyLimiter
./installer/build-installer.sh
```

Скрипт собирает плагины, устанавливает их в пользовательские папки и создаёт `installer/dist/ZeroLatencyLimiter-1.0.0.dmg`.

Ручная установка артефактов:

- `~/Library/Audio/Plug-Ins/VST3/ZeroLatencyLimiter.vst3`
- `~/Library/Audio/Plug-Ins/Components/ZeroLatencyLimiter.component`

AU-бандл самодостаточен (содержит встроенную копию VST3).

## Подключение в DAW

**Logic Pro**  
`Settings → Plug-In Manager → Reset & Rescan Selection`  
Путь в меню: `Audio Units → CDXXXVI / ZeroLatencyLimiter → Zero Latency Limiter`.

**Ableton Live 12**  
`Preferences → Plug-Ins → VST3 → Rescan`  
Плагин доступен в `Audio Effects` (поиск: «Zero Latency Limiter»).

## Сборка из исходников

```bash
export SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk
cmake -B build-cmake -G "Unix Makefiles" \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_OSX_SYSROOT="$SDKROOT" \
      -DZLIM_MIN_MACOS=10.15 \
      -DSMTG_ENABLE_AUV2_BUILDS=ON .
cmake --build build-cmake --target ZeroLatencyLimiter ZeroLatencyLimiter_AU -j8
```

Требования: Steinberg VST3 SDK (локальный), CMake, Command Line Tools macOS. Для универсальной сборки и упаковки в DMG используйте `./installer/build-installer.sh`.
