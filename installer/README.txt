Zero Latency Limiter v1.0.0  (developer: CDXXXVI)
==================================================

A minimal true zero-latency peak limiter (VST3 + Audio Unit) for macOS.

License: GPL-3.0 — see the project repository for the full text.
This plug-in is built on the Steinberg VST3 SDK (VST 3 / AU 3 development kit).

WHY "ZERO LATENCY"?
-------------------
Logic Pro's Limiter plug-in uses look-ahead and therefore reports latency to
the host. The limiter built into Logic's Compressor does not: it computes gain
reduction from the current sample, so it can be used on live input and stays
phase-aligned with other tracks.

This plug-in uses the same approach:
  * stereo-linked peak detection on the current sample,
  * instantaneous attack (gain reduction in the same sample),
  * smooth 60 ms release,
  * no look-ahead buffer, no delay compensation, no tail.
It reports 0 samples of latency and kNoTail to the host.

CONTROLS
--------
  Bypass       On/Off (dry passthrough when enabled)
  Threshold    -60 ... 0 dBFS, default -6 dB  (output ceiling)
  Make-Up Gain 0 ... 24 dB, default 0 dB
  GR meter     Gain reduction in dB

INSTALLATION
------------
In the disk image you will see two items:

  1. Install ZeroLatencyLimiter.pkg   — normal installer
  2. Fix Gatekeeper (xattr).command   — for unsigned/ad-hoc builds: strips the
                                        com.apple.quarantine attribute from the
                                        package and from the installed plug-ins,
                                        then opens the installer

If macOS says "developer cannot be verified" for the .pkg:
  * either right-click the .pkg -> Open -> Open Anyway,
  * or run "2. Fix Gatekeeper (xattr).command" first (right-click -> Open if macOS
    also blocks this script).

Manual equivalent:
  xattr -dr com.apple.quarantine ~/Downloads/ZeroLatencyLimiter-1.0.0.dmg
  sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/ZeroLatencyLimiter.vst3
  sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/Components/ZeroLatencyLimiter.component

1. Open the .pkg and follow the installer (it asks for an administrator
   password, because plug-ins are installed system-wide).
2. Plug-ins are installed for all users:
     /Library/Audio/Plug-Ins/VST3/ZeroLatencyLimiter.vst3
     /Library/Audio/Plug-Ins/Components/ZeroLatencyLimiter.component
3. Restart / rescan plug-ins in your DAW.

Ableton Live 12
  Preferences -> Plug-Ins -> VST3 -> Rescan
  The plug-in appears under Audio Effects / Fx / Limiter
  (search for "Zero Latency Limiter").

Logic Pro
  Settings -> Plug-In Manager -> Reset & Rescan Selection
  Audio Units -> Effect -> ZeroLatencyLimiter -> Zero Latency Limiter

Both plug-ins are universal binaries: macOS 10.15+ on Intel, 11.0+ on Apple Silicon.
The Audio Unit embeds its own copy of the VST3 and is self-contained.
