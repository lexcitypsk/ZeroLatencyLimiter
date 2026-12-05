#include "ZeroLatencyLimiterController.h"
#include "ZeroLatencyLimiterView.h"
#include "ZeroLatencyLimiterIDs.h"
#include "base/source/fstreamer.h"
#include <cstring>

#if defined(_WIN32)
#include "ZeroLatencyLimiterViewWin.h"
#endif

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

tresult PLUGIN_API LimiterController::initialize(FUnknown* context)
{
    tresult res = EditController::initialize(context);
    if (res == kResultTrue)
    {
        // Bypass parameter (button)
        parameters.addParameter(new Parameter(
            STR16("Bypass"), kBypassId, nullptr,
            0.0, 1,
            ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass,
            kRootUnitId, nullptr));

        // Threshold parameter
        parameters.addParameter(new RangeParameter(
            STR16("Threshold"), kThreshId, STR16("dB"),
            kThreshMinDb, kThreshMaxDb, kThreshDefaultDb,
            0, ParameterInfo::kCanAutomate, kRootUnitId, nullptr));

        // MakeUp Gain parameter
        parameters.addParameter(new RangeParameter(
            STR16("MakeUpGain"), kMakeUpId, STR16("dB"),
            0.0, kMakeUpMaxDb, 0.0,
            0, ParameterInfo::kCanAutomate, kRootUnitId, nullptr));
    }
    return res;
}

tresult PLUGIN_API LimiterController::terminate()
{
    return EditController::terminate();
}

tresult PLUGIN_API LimiterController::setState(IBStream* state)
{
    if (!state)
        return kResultFalse;

    IBStreamer streamer(state, kLittleEndian);
    float value = 0;

    if (streamer.readFloat(value) == false)
        return kResultFalse;
    if (auto* param = getParameterObject(kThreshId))
        param->setNormalized(value);

    if (streamer.readFloat(value) == false)
        return kResultFalse;
    if (auto* param = getParameterObject(kMakeUpId))
        param->setNormalized(value);

    int32 bypassValue = 0;
    if (streamer.readInt32(bypassValue) == false)
    {
        // Old version - continue
    }
    if (auto* param = getParameterObject(kBypassId))
        param->setNormalized(bypassValue > 0.5f ? 1.0f : 0.0f);

    return kResultTrue;
}

tresult PLUGIN_API LimiterController::getState(IBStream* state)
{
    if (!state)
        return kResultFalse;

    IBStreamer streamer(state, kLittleEndian);
    float value = 0;

    if (auto* param = getParameterObject(kThreshId))
        streamer.writeFloat(param->getNormalized());

    if (auto* param = getParameterObject(kMakeUpId))
        streamer.writeFloat(param->getNormalized());

    int32 bypassValue = 0;
    if (auto* param = getParameterObject(kBypassId))
        bypassValue = param->getNormalized() >= 0.5f ? 1 : 0;
    streamer.writeInt32(bypassValue);

    return kResultTrue;
}

IPlugView* PLUGIN_API LimiterController::createView(FIDString name)
{
    if (name && strcmp(name, "editor") == 0)
    {
#if defined(_WIN32)
        // Windows: native editor view via HWND.
        return new LimiterViewWin(this);
#else
        return new LimiterView(this);
#endif
    }
    return nullptr;
}

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
