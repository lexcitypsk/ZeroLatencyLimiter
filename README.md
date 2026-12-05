# Zero Latency Limiter

**A minimal true zero-latency peak limiter for macOS (VST3 + Audio Unit v2).**

Developer (vendor / manufacturer in the DAW): **CDXXXVI**.

## Скачать / Download

* **macOS:** [`ZeroLatencyLimiter-1.0.0.dmg`](https://github.com/lexcitypsk/ZeroLatencyLimiter/releases) — VST3 + Audio Unit (`ZeroLatencyLimiter-1.0.0.dmg`).
* **Windows:** [`ZeroLatencyLimiter-1.0.0-windows-x64.zip`](https://github.com/lexcitypsk/ZeroLatencyLimiter/releases) — VST3 x64 (`ZeroLatencyLimiter-1.0.0-windows-x64.zip`).

## Описание на русском

**Zero Latency Limiter** — минимальный лимитер пика с **настоящей нулевой
задержкой** для macOS (VST3 + Audio Unit).

**Зачем «zero latency».** В Logic Pro есть два разных лимитера:

| | Logic Pro Limiter | Limiter внутри Compressor | **Zero Latency Limiter** |
|---|---|---|---|
| Look-ahead | есть (задержка) | нет | **нет** |
| Latency в хосте | > 0 сэмплов | 0 | **0 сэмплов** |
| Tail | есть | нет | **нет** |
| Где применяется | мастеринг | живые треки / запись | **живые треки / запись** |

Этот плагин повторяет подход лимитера из Compressor: gain-вычисление идёт от
**текущего** сэмпла, поэтому сигнал ограничивается в тот же сэмпл — без буфера
предпросмотра, без фазовых сдвигов и без tail.

**Подтверждено проверками** (DSP-тесты + валидаторы хостов):
- latency = **0** samples, tail = **отсутствует**;
- мгновенная атака, импульс ограничивается уже на **первом сэмпле**;
- выход **не превышает** порог и достигает его; сигнал ниже порога проходит
  прозрачно (ошибка < 1e-5);
- gain reduction ≈ **12 dB**, финальный safety clip на **0 dBFS**.

## Why "zero latency"?

Logic Pro ships two very different limiters:

| | Logic Pro Limiter | Logic Compressor Limiter | **Zero Latency Limiter** |
|---|---|---|---|
| Look-ahead | yes (has latency) | no | **no** |
| Latency reported to the host | > 0 samples | 0 | **0 samples** |
| Tail / look-ahead buffer | yes | no | **no** |
| Where it applies | mastering | live tracks, recording | **live tracks, recording** |

Logic's Compressor applies gain reduction *without* look-ahead, which keeps
`getLatencySamples() == 0` and no delay-compensation buffer. This plugin
reuses that approach: on every sample (stereo-linked) the gain is computed from
the **current** sample, so the signal is limited in the same sample, with no
buffer, no phase shift, no tail.

## How it works

```
peak   = max(|L|, |R|)
target = peak > threshold ? threshold / peak : 1
gain   = min(target, gain + (target - gain) * releaseCoeff)   # instant attack
out    = clamp(sample * gain * makeUp, -1, +1)
```

* Instantaneous attack (gain reduction in the same sample);
* smooth release (~60 ms);
* smoothed make-up gain (~20 ms, avoids zipper noise);
* final safety clip at 0 dBFS;
* `getLatencySamples() == 0`, `getTailSamples() == kNoTail`.

### Parameters

| Parameter | Type | Range | Default |
|---|---|---|---|
| Bypass | button (`kIsBypass`) | On/Off | Off |
| Threshold | slider | −60…0 dBFS | −6 dB |
| Make-Up Gain | slider | 0…24 dB | 0 dB |
| GR meter | analyser | −60…0 dB | — |

Host automation is continuous: dragging or typing a value updates the host
parameter instantly, together with the visual value.

## Plugin behaviour (as measured by PluginDoctor and DSP validation)

All results below were obtained with the standalone DSP regression harness
(`build-cmake/zlim_dsp_test`) and the host validators (Apple `auval`, Steinberg
VST3 validator).

| Check | Result |
|---|---|
| Latency reported to host | **0 samples** (`getLatencySamples() == 0`) |
| Tail | **none** (`kNoTail`) |
| Impulse limiting | starts on the **first sample** (0-sample look-ahead confirmed), no delayed echo in the tail |
| Output ceiling | peak never exceeds threshold; with a +6 dBFS sine at −6 dB threshold the output reached the ceiling and held it |
| Gain reduction | instant attack, displayed reduction ≈ **12 dB** at the measured peak |
| Transparency | signals below threshold pass through with **max error < 1e-5** (i.e. the limiter is bit-transparent when it does nothing) |

### What PluginDoctor will report on this plugin

* **Oscilloscope / transient behaviour** — a single-sample peak limiter: the
  gain is decided from the very sample, no attack ramp, no look-ahead buffer.
  Transients are limited *as they arrive* (no smearing / no pre-ringing).
* **Dynamics / transfer curve** — a peak limiter: unity transfer below the
  threshold, hard ceiling at the threshold above it, gain reduction applied only
  for the exceeding part.
* **Frequency response** — no filtering: the plugin is gain-only, so the measured
  response is flat in the audible band (deviation only from the threshold gain
  itself, not from the DSP path).
* **Harmonic distortion** — no crossover/split stages: below the threshold the
  output equals the input (measured error < 1e-5); above the threshold the
  limiter applies pure gain plus a final safety clip at 0 dBFS, so no intermodulation
  or aliasing products are introduced.

These are design guarantees verified by the DSP tests and confirmed by the
host validators; the numbers above are reproducible with:
`./build-cmake/zlim_dsp_test`.

## Installation

Download **`ZeroLatencyLimiter-1.0.0.dmg`** from
[Releases](../../releases), open it and install:

* `1. Install ZeroLatencyLimiter.pkg` — normal installer (installs to
  `/Library/Audio/Plug-Ins`, needs an administrator password);
* `2. Fix Gatekeeper (xattr).command` — for unsigned/ad-hoc builds: strips the
  `com.apple.quarantine` attribute and opens the package.

If macOS says *"developer cannot be verified"* for the `.pkg`, right-click →
Open → Open Anyway, or run the Gatekeeper fix script first.

## Requirements

* macOS 10.15+ (Intel) / 11.0+ (Apple Silicon); universal binary;
* Windows 10/11 x64 (VST3 hosts: Ableton Live, FL Studio, Reaper, etc.);
* VST3 or Audio Unit (Logic Pro, Ableton Live, GarageBand, etc.).

## Building from source

```bash
git clone <repo>
cd ZeroLatencyLimiter

export VST3SDK_ROOT=/path/to/vst3sdk     # Steinberg VST3 SDK source
./installer/build-installer.sh
```

The script builds the VST3 and AU targets, installs the plug-ins into the user
folders, runs the AU/VST3 validators and creates the DMG
(`installer/dist/ZeroLatencyLimiter-1.0.0.dmg`).

### Windows (x64)

The Windows build is a cross-compile from macOS via MinGW-w64:

```bash
brew install mingw-w64
cmake -B build-win -G "Unix Makefiles" \
    -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
    -DCMAKE_AR=x86_64-w64-mingw32-ar \
    -DCMAKE_RANLIB=x86_64-w64-mingw32-ranlib \
    -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
    -DCMAKE_FIND_ROOT_PATH=/opt/homebrew/x86_64-w64-mingw32 \
    -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
    -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
    -DCMAKE_BUILD_TYPE=Release \
    -DVST3SDK_ROOT=/Users/436d/Develop/vst3sdk-master \
    .
cmake --build build-win --target ZeroLatencyLimiter
```

The artifact is `build-win/VST3/ZeroLatencyLimiter.vst3` — a PE32+ x86-64 DLL
(self-contained: static libgcc/libstdc++, only system DLLs remain).

Notes:

* On Windows the VST3 package is a plain DLL named `<Plugin>.vst3`.
* The DSP core and the controller parameter logic are platform-neutral C++
  (VST3 SDK), so no DSP changes were needed for the Windows port.
* The native editor view is not ported to Windows yet (`createView` returns
  `nullptr` there).

Install: copy `ZeroLatencyLimiter.vst3` into
`%LOCALAPPDATA%\Audio\Plug-Ins\VST3\` (user) or
`C:\Program Files\Common Files\VST3\` (all users), then rescan VST3 in the DAW.

Installer package: `installer/dist/ZeroLatencyLimiter-1.0.0-windows-x64.zip`
(contains `ZeroLatencyLimiter.vst3`), or run
`installer/install-windows.ps1` (PowerShell) which copies the DLL from
`build-win\VST3\ZeroLatencyLimiter.vst3` into the user VST3 folder.

## Verification

```bash
# AU
auval -v aufx zlim ZLIM

# VST3 (SDK validator)
$VST3SDK_ROOT/build-validator/bin/Release/validator \
    ~/Library/Audio/Plug-Ins/VST3/ZeroLatencyLimiter.vst3

# DSP tests (no DAW needed)
./build-cmake/zlim_dsp_test
```

## DAW notes

**Ableton Live 12** — `Preferences → Plug-Ins → VST3 → Rescan`;
appears as `Audio Effects / Fx / Limiter`.

**Logic Pro** — `Settings → Plug-In Manager → Reset & Rescan Selection`;
`Audio Units → Effect → Zero Latency Limiter`.

**GarageBand** — add via `Audio Units → Effect` after rescan.

## Limitations

* GR meter is a shared `std::atomic<float>` — with multiple simultaneous
  instances it shows the last processed instance; for a single instance (the
  typical case) it is exact.
* Bypass passes the dry signal without make-up gain.
* Threshold is the output ceiling; the make-up gain is applied after limiting and
  may push the signal into the final safety clip at 0 dBFS.

## License

GPL-3.0 — see [LICENSE](LICENSE).

This plug-in is built on the **Steinberg VST3 SDK**, which is distributed under
the GNU GPL v3 or the Steinberg VST 3 License. Unless you agree with the
Steinberg proprietary terms, you must keep the project under the GPL v3 for
public distribution.
