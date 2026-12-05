#include "ZeroLatencyLimiterProcessor.h"
#include "ZeroLatencyLimiterIDs.h"
#include "base/source/fstreamer.h"

#include <algorithm>
#include <cmath>

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

namespace {

inline float dbToLin(float db)
{
    return std::pow(10.0f, db / 20.0f);
}

inline float linToDb(float lin)
{
    if (lin < 1.0e-6f)
        return -120.0f;
    return 20.0f * std::log10(lin);
}

} // namespace

//------------------------------------------------------------------------
LimiterProcessor::LimiterProcessor()
{
    setControllerClass(kZeroLatencyLimiterControllerFUID);
}

LimiterProcessor::~LimiterProcessor() {}

//------------------------------------------------------------------------
tresult PLUGIN_API LimiterProcessor::initialize(FUnknown* context)
{
    tresult result = AudioEffect::initialize(context);
    if (result == kResultTrue)
    {
        addAudioInput(STR16("Stereo In"), SpeakerArr::kStereo);
        addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo);
        updateCoefficients();
    }
    return result;
}

tresult PLUGIN_API LimiterProcessor::terminate()
{
    return AudioEffect::terminate();
}

tresult PLUGIN_API LimiterProcessor::setActive(TBool state)
{
    if (state)
    {
        gain = 1.0f;
        makeupSmooth = makeUpLin;
        meterDb = 0.0f;
        grMeterDb().store(0.0f, std::memory_order_relaxed);
    }
    return AudioEffect::setActive(state);
}

tresult PLUGIN_API LimiterProcessor::setBusArrangements(SpeakerArrangement* inputs, int32 numIns,
                                                         SpeakerArrangement* outputs, int32 numOuts)
{
    if (numIns == 1 && numOuts == 1 && inputs[0] == outputs[0])
        return AudioEffect::setBusArrangements(inputs, numIns, outputs, numOuts);
    return kResultFalse;
}

tresult PLUGIN_API LimiterProcessor::setProcessing(TBool state)
{
    if (state)
    {
        gain = 1.0f;
        makeupSmooth = makeUpLin;
    }
    return AudioEffect::setProcessing(state);
}

//------------------------------------------------------------------------
void LimiterProcessor::updateCoefficients()
{
    const float sampleRate = processSetup.sampleRate > 0.0 ? (float)processSetup.sampleRate : 48000.0f;

    // 60 ms release time constant.
    const float releaseSamples = 0.060f * sampleRate;
    releaseCoeff = 1.0f - std::exp(-1.0f / std::max(releaseSamples, 1.0f));

    // 20 ms make-up gain smoothing (avoids zipper noise while dragging).
    const float makeupSamples = 0.020f * sampleRate;
    makeupCoeff = 1.0f - std::exp(-1.0f / std::max(makeupSamples, 1.0f));

    threshLin = dbToLin(kThreshMinDb + (kThreshMaxDb - kThreshMinDb) * valueThresh);
    makeUpLin = dbToLin(kMakeUpMaxDb * valueMakeUp);
}

//------------------------------------------------------------------------
tresult PLUGIN_API LimiterProcessor::process(ProcessData& data)
{
    updateCoefficients();

    // ---- parameter changes (last point of each queue) -------------------
    if (data.inputParameterChanges)
    {
        const int32 numParamsChanged = data.inputParameterChanges->getParameterCount();
        for (int32 i = 0; i < numParamsChanged; ++i)
        {
            IParamValueQueue* queue = data.inputParameterChanges->getParameterData(i);
            if (!queue)
                continue;

            const int32 numPoints = queue->getPointCount();
            if (numPoints <= 0)
                continue;

            ParamValue value = 0.0;
            int32 sampleOffset = 0;
            if (queue->getPoint(numPoints - 1, sampleOffset, value) != kResultTrue)
                continue;

            switch (queue->getParameterId())
            {
                case kBypassId:
                    valueBypass = (float)value;
                    break;
                case kThreshId:
                    valueThresh = (float)value;
                    break;
                case kMakeUpId:
                    valueMakeUp = (float)value;
                    break;
                default:
                    break;
            }
        }
        bypass = valueBypass >= 0.5f;
        updateCoefficients();
    }

    if (data.numSamples <= 0 || data.numInputs == 0 || data.numOutputs == 0)
        return kResultTrue;

    const int32 numChannels = std::min(data.inputs[0].numChannels, data.outputs[0].numChannels);
    if (numChannels <= 0)
        return kResultTrue;

    // ---- bypass: pass the dry signal through ----------------------------
    if (bypass)
    {
        for (int32 ch = 0; ch < numChannels; ++ch)
        {
            const float* in = data.inputs[0].channelBuffers32[ch];
            float* out = data.outputs[0].channelBuffers32[ch];
            if (!out)
                continue;
            if (!in)
            {
                std::fill(out, out + data.numSamples, 0.0f);
                continue;
            }
            std::copy(in, in + data.numSamples, out);
        }
        meterDb = 0.0f;
        grMeterDb().store(0.0f, std::memory_order_relaxed);
        return kResultTrue;
    }

    // ---- limiter ---------------------------------------------------------
    float minGain = 1.0f;

    const int32 numSamples = data.numSamples;

    if (numChannels == 2)
    {
        const float* inL = data.inputs[0].channelBuffers32[0];
        const float* inR = data.inputs[0].channelBuffers32[1];
        float* outL = data.outputs[0].channelBuffers32[0];
        float* outR = data.outputs[0].channelBuffers32[1];

        if (!outL || !outR)
            return kResultTrue;

        for (int32 i = 0; i < numSamples; ++i)
        {
            const float l = inL ? inL[i] : 0.0f;
            const float r = inR ? inR[i] : 0.0f;

            // Stereo-linked peak of the *current* sample -> zero latency.
            const float peak = std::max(std::fabs(l), std::fabs(r));
            const float target = (peak > threshLin) ? (threshLin / peak) : 1.0f;

            if (target < gain)
                gain = target; // instantaneous attack
            else
                gain += (target - gain) * releaseCoeff;

            if (gain < minGain)
                minGain = gain;

            makeupSmooth += (makeUpLin - makeupSmooth) * makeupCoeff;
            const float g = gain * makeupSmooth;

            float yL = l * g;
            float yR = r * g;

            // Safety clip at 0 dBFS (make-up gain may push the signal up).
            yL = std::clamp(yL, -1.0f, 1.0f);
            yR = std::clamp(yR, -1.0f, 1.0f);

            outL[i] = yL;
            outR[i] = yR;
        }
    }
    else
    {
        const float* in = data.inputs[0].channelBuffers32[0];
        float* out = data.outputs[0].channelBuffers32[0];
        if (!out)
            return kResultTrue;

        for (int32 i = 0; i < numSamples; ++i)
        {
            const float x = in ? in[i] : 0.0f;
            const float peak = std::fabs(x);
            const float target = (peak > threshLin) ? (threshLin / peak) : 1.0f;

            if (target < gain)
                gain = target; // instantaneous attack
            else
                gain += (target - gain) * releaseCoeff;

            if (gain < minGain)
                minGain = gain;

            makeupSmooth += (makeUpLin - makeupSmooth) * makeupCoeff;
            out[i] = std::clamp(x * gain * makeupSmooth, -1.0f, 1.0f);
        }
    }

    // ---- meter -----------------------------------------------------------
    const float grDb = std::min(0.0f, linToDb(minGain));
    // Instant attack for the display, smooth recovery to 0.
    if (grDb < meterDb)
        meterDb = grDb;
    else
        meterDb += (grDb - meterDb) * 0.12f;
    grMeterDb().store(meterDb, std::memory_order_relaxed);

    return kResultTrue;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LimiterProcessor::setState(IBStream* state)
{
    if (!state)
        return kResultFalse;

    IBStreamer streamer(state, kLittleEndian);
    float value = 0.0f;

    if (!streamer.readFloat(value))
        return kResultFalse;
    valueThresh = std::clamp(value, 0.0f, 1.0f);

    if (!streamer.readFloat(value))
        return kResultFalse;
    valueMakeUp = std::clamp(value, 0.0f, 1.0f);

    int32 bypassValue = 0;
    if (streamer.readInt32(bypassValue))
        valueBypass = bypassValue ? 1.0f : 0.0f;

    bypass = valueBypass >= 0.5f;
    updateCoefficients();
    makeupSmooth = makeUpLin;
    return kResultTrue;
}

tresult PLUGIN_API LimiterProcessor::getState(IBStream* state)
{
    if (!state)
        return kResultFalse;

    IBStreamer streamer(state, kLittleEndian);
    streamer.writeFloat(valueThresh);
    streamer.writeFloat(valueMakeUp);
    streamer.writeInt32(valueBypass >= 0.5f ? 1 : 0);
    return kResultTrue;
}

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
