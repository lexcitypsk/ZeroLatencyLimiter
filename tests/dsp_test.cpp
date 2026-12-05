// Standalone DSP test for the zero-latency limiter core (no host needed).
#include "ZeroLatencyLimiterProcessor.h"
#include "ZeroLatencyLimiterIDs.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace Steinberg::Vst::ZeroLatencyLimiter;

namespace {

constexpr double kSampleRate = 48000.0;
constexpr int32 kBlockSize = 512;

int gFailures = 0;

void check(bool condition, const char* what)
{
    std::printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        ++gFailures;
}

void processBlock(LimiterProcessor& proc, const std::vector<float>& inL, const std::vector<float>& inR,
                  std::vector<float>& outL, std::vector<float>& outR)
{
    outL.assign(inL.size(), 0.0f);
    outR.assign(inR.size(), 0.0f);

    float* inChannels[2] = {const_cast<float*>(inL.data()), const_cast<float*>(inR.data())};
    float* outChannels[2] = {outL.data(), outR.data()};

    AudioBusBuffers input{};
    input.numChannels = 2;
    input.channelBuffers32 = inChannels;

    AudioBusBuffers output{};
    output.numChannels = 2;
    output.channelBuffers32 = outChannels;

    ProcessData data{};
    data.numSamples = (int32)inL.size();
    data.numInputs = 1;
    data.numOutputs = 1;
    data.inputs = &input;
    data.outputs = &output;

    proc.process(data);
}

} // namespace

int main()
{
    LimiterProcessor proc;
    proc.initialize(nullptr);

    ProcessSetup setup{};
    setup.processMode = kRealtime;
    setup.symbolicSampleSize = kSample32;
    setup.maxSamplesPerBlock = kBlockSize;
    setup.sampleRate = kSampleRate;
    proc.setupProcessing(setup);
    proc.setActive(true);
    proc.setProcessing(true);

    check(proc.getLatencySamples() == 0, "getLatencySamples() == 0");
    check(proc.getTailSamples() == kNoTail, "getTailSamples() == kNoTail");

    // --- 1. impulse: response must start on the very first sample ----------
    {
        std::vector<float> inL(kBlockSize, 0.0f), inR(kBlockSize, 0.0f);
        std::vector<float> outL, outR;
        inL[0] = 1.0f;
        inR[0] = 1.0f;

        processBlock(proc, inL, inR, outL, outR);

        const float ceiling = std::pow(10.0f, kThreshDefaultDb / 20.0f);
        check(std::fabs(outL[0] - ceiling) < 1.0e-4f, "impulse is limited on sample 0 (no look-ahead delay)");
        check(std::fabs(outL[1]) < 1.0e-6f && std::fabs(outL[2]) < 1.0e-6f, "no delayed impulse in the tail");
    }

    // --- 2. loud sine: output must never exceed the threshold --------------
    {
        proc.setActive(false);
        proc.setActive(true);

        std::vector<float> inL(kBlockSize), inR(kBlockSize);
        const float amplitude = std::pow(10.0f, 6.0f / 20.0f); // +6 dBFS
        for (int i = 0; i < kBlockSize; ++i)
        {
            const float s = amplitude * std::sin(2.0f * 3.14159265358979f * 1000.0f * i / (float)kSampleRate);
            inL[i] = s;
            inR[i] = s;
        }

        std::vector<float> outL, outR;
        processBlock(proc, inL, inR, outL, outR);

        float peak = 0.0f;
        for (float v : outL)
            peak = std::max(peak, std::fabs(v));

        const float ceiling = std::pow(10.0f, kThreshDefaultDb / 20.0f);
        check(peak <= ceiling + 1.0e-4f, "output peak never exceeds threshold");
        check(peak > ceiling * 0.98f, "output actually reaches the threshold (not over-attenuated)");

        const float gr = grMeterDb().load(std::memory_order_relaxed);
        check(gr < -10.0f && gr <= 0.0f, "GR meter shows roughly -12 dB");
        std::printf("      measured peak %.4f (ceiling %.4f), GR %.2f dB\n", peak, ceiling, gr);
    }

    // --- 3. quiet signal passes through unchanged (make-up = 0 dB) --------
    {
        proc.setActive(false);
        proc.setActive(true);

        std::vector<float> inL(kBlockSize), inR(kBlockSize);
        for (int i = 0; i < kBlockSize; ++i)
        {
            const float s = 0.1f * std::sin(2.0f * 3.14159265358979f * 440.0f * i / (float)kSampleRate);
            inL[i] = s;
            inR[i] = s;
        }

        std::vector<float> outL, outR;
        processBlock(proc, inL, inR, outL, outR);

        float maxError = 0.0f;
        for (int i = 0; i < kBlockSize; ++i)
            maxError = std::max(maxError, std::fabs(outL[i] - inL[i]));

        check(maxError < 1.0e-5f, "signal below threshold is transparent");
        std::printf("      max error %.8f\n", maxError);
    }

    std::printf("\n%s\n", gFailures == 0 ? "ALL DSP TESTS PASSED" : "DSP TESTS FAILED");
    return gFailures == 0 ? 0 : 1;
}
