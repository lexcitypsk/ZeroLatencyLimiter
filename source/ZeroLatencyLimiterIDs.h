#pragma once

#include <atomic>

#include "pluginterfaces/base/funknown.h"

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

//------------------------------------------------------------------------
// Parameter IDs
//------------------------------------------------------------------------
enum
{
    kBypassId = 'bpas',
    kThreshId = 'thld',
    kMakeUpId = 'mkup',
};

//------------------------------------------------------------------------
// FUIDs
//------------------------------------------------------------------------
static const FUID kZeroLatencyLimiterProcessorFUID = {0x8A0E3A4E, 0x5B0F4C2A, 0x9C1D5B6E, 0x7F8A9B0C};
static const FUID kZeroLatencyLimiterControllerFUID = {0x4B1F5A3E, 0x6C1A5D3B, 0xAD2E6C7F, 0x8A9B0C1D};

//------------------------------------------------------------------------
// Parameter ranges
//------------------------------------------------------------------------
inline constexpr float kThreshMinDb = -60.0f;
inline constexpr float kThreshMaxDb = 0.0f;
inline constexpr float kThreshDefaultDb = -6.0f;
inline constexpr float kMakeUpMaxDb = 24.0f;

//------------------------------------------------------------------------
// GR meter shared between the audio thread (processor) and the UI thread
// (view). The value is the current gain reduction in dB (<= 0).
//------------------------------------------------------------------------
inline std::atomic<float>& grMeterDb()
{
    static std::atomic<float> value{0.0f};
    return value;
}

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
