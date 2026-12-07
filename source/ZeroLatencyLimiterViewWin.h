#pragma once

// NOMINMAX keeps windows.h from defining min/max macros over std::min/std::max.
// The editor itself uses the Unicode (W) Win32 APIs explicitly.
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <string>

#include "pluginterfaces/gui/iplugview.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

namespace Gdiplus { class Graphics; }

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

// Native Windows (HWND) implementation of the VST3 IPlugView editor.
// Mirrors the macOS NSView-based LimiterView: bypass button, threshold /
// make-up sliders with numeric value fields, GR meter. The whole editor is
// drawn in the window itself (no stock Win32 controls) from the shared
// tokens in ZeroLatencyLimiterTheme.h, so it matches the macOS look.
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

    // Window-proc handlers (public because the window procedure lives in an
    // anonymous namespace in the implementation file).
    LRESULT ZlimOnCreate();
    void ZlimOnPaint(HDC dc);
    void ZlimHandleTimer();
    void ZlimOnLButtonDown(int x, int y);
    void ZlimOnLButtonUp(int x, int y);
    void ZlimOnMouseMove(int x, int y);
    void ZlimOnKeyDown(WPARAM key);
    void ZlimOnChar(wchar_t ch);
    void ZlimOnFocusChanged(bool focused);

private:
    enum class Control
    {
        None,
        ThresholdSlider,
        MakeUpSlider,
        Bypass,
        ThresholdValue,
        MakeUpValue,
    };

    // Resources.
    void ZlimEnsureFonts();
    void ZlimReleaseFonts();
    bool ZlimStartGdiplus();
    void ZlimStopGdiplus();

    // Drawing: GDI+ for the shapes, GDI for the text (crisp ClearType).
    void ZlimDrawShapes(Gdiplus::Graphics& g, int width, int height);
    void ZlimDrawTexts(HDC hdc);

    // Value plumbing.
    void ZlimSyncFromController();
    void ZlimPushBypass();
    void ZlimPushThreshold(double db);
    void ZlimPushMakeUp(double db);

    // Editing of the numeric fields.
    void ZlimStartEditing(Control field);
    void ZlimCommitEditing();
    void ZlimCancelEditing();
    void ZlimInsertChar(wchar_t ch);

    // Interaction helpers.
    void ZlimSetSliderFromX(Control slider, int x);
    void ZlimNudgeSlider(Control slider, double delta);
    void ZlimRedraw();

    // Window / state.
    HWND fChild;
    EditController* fController;
    IPlugFrame* fFrame;
    float fRefCount;

    double fThreshDb;
    double fMakeUpDb;
    bool fBypassOn;

    Control fActiveControl;   // dragged slider or pressed button
    Control fFocusControl;    // last clicked control (keyboard target)

    bool fEditing;
    Control fEditingControl;  // ThresholdValue / MakeUpValue
    std::wstring fEditBuffer;
    size_t fEditCaret;
    bool fEditSelectAll;

    HFONT fFontTitle;
    HFONT fFontCredit;
    HFONT fFontSubtitle;
    HFONT fFontLabel;
    HFONT fFontValue;
    HFONT fFontButton;

    ULONG_PTR fGdiplusToken;
    bool fGdiplusReady;
};

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
