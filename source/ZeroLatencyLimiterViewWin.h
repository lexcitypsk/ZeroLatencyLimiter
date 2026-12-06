#pragma once

// The editor is deliberately ANSI-only (Win32 A APIs): VST3 hosts build with
// UNICODE defined, and the SDK headers would otherwise pull in the W variants.
// NOMINMAX keeps windows.h from defining min/max macros over std::min/std::max.
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "pluginterfaces/gui/iplugview.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

// Native Windows (HWND) implementation of the VST3 IPlugView editor.
// Mirrors the macOS NSView-based LimiterView: bypass button, threshold /
// make-up sliders with numeric value fields, GR meter.
class LimiterViewWin : public IPlugView
{
public:
    explicit LimiterViewWin(EditController* pController);
    ~LimiterViewWin();

    tresult PLUGIN_API isPlatformTypeSupported(FIDString type) override;
    tresult PLUGIN_API attached(void* parent, FIDString type) override;
    tresult PLUGIN_API removed() override;
    tresult PLUGIN_API onWheel(float distance) override { return kResultFalse; }
    tresult PLUGIN_API onKeyDown(char16 key, int16 keyCode, int16 modifiers) override { return kResultFalse; }
    tresult PLUGIN_API onKeyUp(char16 key, int16 keyCode, int16 modifiers) override { return kResultFalse; }
    tresult PLUGIN_API getSize(ViewRect* size) override;
    tresult PLUGIN_API onSize(ViewRect* newSize) override;
    tresult PLUGIN_API onFocus(TBool state) override { return kResultTrue; }
    tresult PLUGIN_API setFrame(IPlugFrame* frame) override { fFrame = frame; return kResultTrue; }
    tresult PLUGIN_API canResize() override { return kResultFalse; }
    tresult PLUGIN_API checkSizeConstraint(ViewRect* rect) override { return kResultFalse; }

    tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override;
    uint32 PLUGIN_API addRef() override;
    uint32 PLUGIN_API release() override;

    // Internal window-proc handlers.
    LRESULT ZlimOnCreate();
    LRESULT ZlimOnCommand(int id, int code);
    LRESULT ZlimOnPaint();
    LRESULT ZlimOnSize(int cx, int cy);
    void ZlimHandleTimer();
    void ZlimSyncFromController();
    void ZlimPushBypass();
    void ZlimPushThreshold(float db);
    void ZlimPushMakeUp(float db);
    void ZlimCommitThresholdEdit();
    void ZlimCommitMakeUpEdit();

    // Window / control handles.
    HWND fChild;
    HWND fBypassBtn;
    HWND fThreshSlider;
    HWND fThreshEdit;
    HWND fMakeUpSlider;
    HWND fMakeUpEdit;

    // Parameter controller.
    EditController* fController;

    // Refcount state.
    float fRefCount;

    // Last values applied to / read from the sliders (UI <-> controller sync).
    double lastThreshSliderDb;
    double lastMakeUpSliderDb;

    // Frame handle (unused for HWND, kept for interface completeness).
    IPlugFrame* fFrame;
};

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
