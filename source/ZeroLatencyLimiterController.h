#pragma once

#include "public.sdk/source/vst/vsteditcontroller.h"
#include "ZeroLatencyLimiterIDs.h"

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

class LimiterController : public EditController
{
public:
    LimiterController() {}
    ~LimiterController() {}

    // Creation
    tresult PLUGIN_API initialize(FUnknown* context) override;
    tresult PLUGIN_API terminate() override;

    // State
    tresult PLUGIN_API setState(IBStream* state) override;
    tresult PLUGIN_API getState(IBStream* state) override;

    // UI - create custom editor view
    IPlugView* PLUGIN_API createView(FIDString name) override;

    // Current gain reduction in dB (<= 0) for the editor's meter.
    float getGrMeterDb() const { return ZeroLatencyLimiter::grMeterDb().load(std::memory_order_relaxed); }
};

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
