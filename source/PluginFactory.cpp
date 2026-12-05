// VST3 Plugin Factory entry point

#include "public.sdk/source/main/pluginfactory.h"
#include "ZeroLatencyLimiterIDs.h"
#include "ZeroLatencyLimiterProcessor.h"
#include "ZeroLatencyLimiterController.h"

// Static factory functions for plugin creation
static Steinberg::FUnknown* createProcessorInstance(void*) {
    return (Steinberg::FUnknown*)(void*)(new Steinberg::Vst::ZeroLatencyLimiter::LimiterProcessor());
}
static Steinberg::FUnknown* createControllerInstance(void*) {
    return (Steinberg::FUnknown*)(void*)(new Steinberg::Vst::ZeroLatencyLimiter::LimiterController());
}

#ifndef kVstVersionString
#define kVstVersionString "1.0.0"
#endif

BEGIN_FACTORY_DEF("CDXXXVI", 
                  "https://github.com/lexcitypsk/ZeroLatencyLimiter", 
                  "285435119+lexcitypsk@users.noreply.github.com")

    DEF_CLASS2(INLINE_UID_FROM_FUID(Steinberg::Vst::ZeroLatencyLimiter::kZeroLatencyLimiterProcessorFUID),
               PClassInfo::kManyInstances,
               kVstAudioEffectClass,
               "Zero Latency Limiter",
               Vst::kDistributable,
               "Fx/Limiter",
               kVstVersionString,
               kVstVersionString,
               createProcessorInstance)

    DEF_CLASS2(INLINE_UID_FROM_FUID(Steinberg::Vst::ZeroLatencyLimiter::kZeroLatencyLimiterControllerFUID),
               PClassInfo::kManyInstances,
               kVstComponentControllerClass,
               "Zero Latency Limiter Controller",
               0,
               "",
               kVstVersionString,
               kVstVersionString,
               createControllerInstance)

END_FACTORY
