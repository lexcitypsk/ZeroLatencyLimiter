# Zero Latency Limiter (VST3 + AU)

Минималистичный лимитер для macOS и Windows с **настоящей нулевой задержкой**.
Подходит для записи, трекинга и живой работы в сессии — там, где лимитер с look-ahead добавляет задержку и мешает играть.

Форматы: **VST3** (macOS + Windows) и **AU** (macOS).  
Разработчик (vendor в DAW): **CDXXXVI**.

## Скачать / Download

* **macOS:** [`ZeroLatencyLimiter-1.0.0.dmg`](https://github.com/lexcitypsk/ZeroLatencyLimiter/releases/download/v1.0.0/ZeroLatencyLimiter-1.0.0.dmg) — VST3 + Audio Unit.
* **Windows:** [`ZeroLatencyLimiter-1.0.0-windows-x64-setup.exe`](https://github.com/lexcitypsk/ZeroLatencyLimiter/releases/download/v1.0.0/ZeroLatencyLimiter-1.0.0-windows-x64-setup.exe) — VST3 x64, обычный установщик (exe).

> На Windows запускается **.exe**-установщик. Файлы `build-installer.sh`, `Fix Gatekeeper.command` и `.dmg` — это macOS; на Windows они не открываются.

## Характеристики

- **Задержка 0 сэмплов** — плагин не использует look-ahead буфер и сообщает хосту нулевую задержку.
- **Без хвоста (no tail)** — обработка заканчивается вместе с сигналом.
- **Стерео-линк** — лимитирование считается по общему пику стереопары, чтобы не смещать стереообраз.
- **Мгновенная атака, плавное восстановление** — пики ограничиваются сразу, без щелчков и заметной «накачки».
- **Потолок на 0 dBFS** — выходной сигнал ограничивается безопасным потолком.
- **Make-Up Gain** — компенсация громкости после лимитирования (0…24 dB).
- **GR-метр** — отображение текущего gain reduction в реальном времени.
- **Bypass** — сравнение обработанного и исходного сигнала.
- **Нативный интерфейс**: `NSView` (Cocoa) на macOS, `HWND` (Win32, полностью собственный рендер на GDI+) на Windows — без сторонних UI-фреймворков.
- **Единый дизайн на обеих платформах** — общая палитра, шрифты и сетка редактора (`ZeroLatencyLimiterTheme.h`).
- **Универсальная сборка macOS**: `arm64` (Apple Silicon) + `x86_64` (Intel); Windows — x64.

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
- **Windows:** 10/11, 64-bit (VST3 x64)
- **Форматы:** AU (`aufx / zlim / ZLIM`), VST3
- **Архитектуры:** universal binary macOS (`x86_64` + `arm64`), x64 на Windows
- **DAW:** Logic Pro, Ableton Live 12 и другие хосты с поддержкой AU/VST3

## Установка

### macOS

Готовый установщик (DMG) собирается скриптом:

```bash
git clone https://github.com/lexcitypsk/ZeroLatencyLimiter.git
cd ZeroLatencyLimiter
./installer/build-installer.sh
```

Скрипт собирает плагины, устанавливает их в пользовательские папки и создаёт `installer/dist/ZeroLatencyLimiter-1.0.0.dmg`.

Ручная установка артефактов:

- `~/Library/Audio/Plug-Ins/VST3/ZeroLatencyLimiter.vst3`
- `~/Library/Audio/Plug-Ins/Components/ZeroLatencyLimiter.component`

AU-бандл самодостаточен (содержит встроенную копию VST3).

### Windows

1. Скачайте `ZeroLatencyLimiter-1.0.0-windows-x64-setup.exe` и запустите двойным щелчком — это обычный установщик Windows (Next → Next → Install), права администратора нужны для записи в общую папку VST3.
2. Плагин устанавливается в `C:\Program Files\Common Files\VST3\ZeroLatencyLimiter.vst3` и появляется в «Параметры → Приложения → Установленные приложения».
3. Удаление — там же, кнопкой «Удалить».
4. Требуется 64-битная Windows 10/11; 32-битные хосты VST3 x64 не загрузят.

Без прав администратора используйте zip-версию: распакуйте и запустите `portable-install.cmd` — плагин встанет в
`%LOCALAPPDATA%\Programs\Common\VST3` (пользовательская папка VST3, её сканируют Cubase, Studio One, REAPER, Bitwig, FL Studio, Live 11+ и другие).

Сборка установщика на Windows (нужны CMake 3.25+, Visual Studio 2022 и [NSIS 3](https://nsis.sourceforge.io)):

```powershell
git clone --recurse-submodules https://github.com/steinbergmedia/vst3sdk.git ..\vst3sdk
powershell -ExecutionPolicy Bypass -File installer\windows\build-windows.ps1
```

Результат — `installer\dist\ZeroLatencyLimiter-1.0.0-windows-x64-setup.exe` и zip-версия. Те же артефакты собирает GitHub Actions (`.github/workflows/windows.yml`) при пуше тега `v*`.

## Подключение в DAW

**Logic Pro**  
`Settings → Plug-In Manager → Reset & Rescan Selection`  
Путь в меню: `Audio Units → CDXXXVI / ZeroLatencyLimiter → Zero Latency Limiter`.

**Ableton Live 12**  
`Preferences → Plug-Ins → VST3 → Rescan`  
Плагин доступен в `Audio Effects` (поиск: «Zero Latency Limiter»).
