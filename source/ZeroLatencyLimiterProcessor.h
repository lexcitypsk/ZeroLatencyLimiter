#pragma once

#include <atomic>

#include "public.sdk/source/vst/vstaudioeffect.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

//------------------------------------------------------------------------
// LimiterProcessor - true zero-latency peak limiter.
//
// Algorithm (no look-ahead, no delay):
//   * stereo-linked peak detection of the *current* sample,
//   * instantaneous attack (gain drops to ceiling/peak in the same sample),
//   * exponential release (default 60 ms),
//   * optional make-up gain after limiting,
//   * final safety clip at 0 dBFS.
// Because the gain is computed from the sample that is being output, the
// output never exceeds the threshold and no buffering/latency is required.
//------------------------------------------------------------------------
class LimiterProcessor : public AudioEffect
{
public:
    LimiterProcessor();
    ~LimiterProcessor() override;

    tresult PLUGIN_API initialize(FUnknown* context) override;
    tresult PLUGIN_API terminate() override;

    tresult PLUGIN_API process(ProcessData& data) override;
    tresult PLUGIN_API setProcessing(TBool state) override;

    tresult PLUGIN_API setState(IBStream* state) override;
    tresult PLUGIN_API getState(IBStream* state) override;

    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* inputs, int32 numIns,
                                          SpeakerArrangement* outputs, int32 numOuts) override;

    tresult PLUGIN_API setActive(TBool state) override;

    // Zero latency and no tail.
    uint32 PLUGIN_API getLatencySamples() override { return 0; }
    uint32 PLUGIN_API getTailSamples() override { return kNoTail; }

private:
    void updateCoefficients();

    // Parameters (normalized 0..1, as delivered by the host).
    float valueBypass = 0.0f;
    float valueThresh = 0.9f; // -6 dB
    float valueMakeUp = 0.0f;

    // Derived, linear values.
    float threshLin = 0.5f;
    float makeUpLin = 1.0f;

    // Limiter state.
    float gain = 1.0f;          // current linear gain, in [0, 1]
    float makeupSmooth = 1.0f;  // smoothed make-up gain
    float releaseCoeff = 0.0f;  // per-sample release coefficient
    float makeupCoeff = 0.0f;   // per-sample make-up smoothing coefficient

    // Meter smoothing (display only).
    float meterDb = 0.0f;

    bool bypass = false;
};

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
