#!/usr/bin/env python3
"""Fill the identity fields of the CMake-generated VST3 Info.plist.

Usage: fix_vst3_plist.py <bundle> [minimum macOS version]
"""
import plistlib
import sys
from pathlib import Path

bundle = Path(sys.argv[1])
min_macos = sys.argv[2] if len(sys.argv) > 2 else "10.15"
plist_path = bundle / "Contents" / "Info.plist"

with plist_path.open("rb") as f:
    info = plistlib.load(f)

info["CFBundlePackageType"] = "BNDL"
info["CFBundleIdentifier"] = "com.cdxxxvi.zerolatencylimiter"
info["CFBundleName"] = "ZeroLatencyLimiter"
info["CFBundleDisplayName"] = "Zero Latency Limiter"
info["CFBundleVersion"] = "1.0.0"
info["CFBundleShortVersionString"] = "1.0.0"
info["LSMinimumSystemVersion"] = min_macos

with plist_path.open("wb") as f:
    plistlib.dump(info, f)

print(f"Info.plist updated: {plist_path} (min macOS {min_macos})")
