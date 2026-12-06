#include "ZeroLatencyLimiterViewWin.h"
#include "ZeroLatencyLimiterIDs.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include <algorithm>
#include <commctrl.h>
#include <cstring>
#include <cstdio>

// VST3 SDK module entry (public.sdk/source/main/dllmain.cpp): HINSTANCE of this DLL.
extern HINSTANCE ghInst;

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

namespace {

const char kEditorClassName[] = "ZLimVstEditorWindow";
const int kCtrlBypass = 101;
const int kCtrlThreshSlider = 102;
const int kCtrlThreshEdit = 103;
const int kCtrlMakeUpSlider = 104;
const int kCtrlMakeUpEdit = 105;
const int kTimerId = 1;
const int kViewWidth = 380;
const int kViewHeight = 240;

using WndProcType = LRESULT (CALLBACK* )(HWND, UINT, WPARAM, LPARAM);

LRESULT CALLBACK ZlimEditorWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    LimiterViewWin* self = (LimiterViewWin*)GetWindowLongPtrA(hWnd, GWLP_USERDATA);
    if (self)
    {
        switch (msg)
        {
        case WM_CREATE:
            return self->ZlimOnCreate();
        case WM_COMMAND:
            // WM_COMMAND: LOWORD(wParam) = control id, HIWORD(wParam) = notification.
            return self->ZlimOnCommand((int)(wParam & 0xFFFF), (int)(wParam >> 16));
        case WM_ERASEBKGND:
            // The editor paints its own background; avoid flicker on the 30 ms
            // meter refresh.
            return 1;
        case WM_TIMER:
            if ((int)wParam == kTimerId)
            {
                self->ZlimHandleTimer();
                return 0;
            }
            break;
        case WM_PAINT:
            return self->ZlimOnPaint();
        case WM_SIZE:
            return self->ZlimOnSize((int)wParam, (int)lParam);
        case WM_DESTROY:
            KillTimer(hWnd, kTimerId);
            return DefWindowProcA(hWnd, msg, wParam, lParam);
        default:
            break;
        }
    }
    return DefWindowProcA(hWnd, msg, wParam, lParam);
}

bool registerEditorClass()
{
    static bool sClassRegistered = false;
    if (sClassRegistered)
        return true;

    // Trackbar is a common control: its window class is only registered once
    // comctl32 has been initialised for this module.
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = ZlimEditorWndProc;
    wc.hInstance = ghInst;
    wc.lpszClassName = kEditorClassName;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    if (!RegisterClassA(&wc))
        return false;
    sClassRegistered = true;
    return true;
}

} // namespace

//------------------------------------------------------------------------
LimiterViewWin::LimiterViewWin(EditController* pController)
    : fChild(nullptr)
    , fBypassBtn(nullptr)
    , fThreshSlider(nullptr)
    , fThreshEdit(nullptr)
    , fMakeUpSlider(nullptr)
    , fMakeUpEdit(nullptr)
    , fController(pController)
    , fRefCount(1.0f)
    , lastThreshSliderDb(0.0)
    , lastMakeUpSliderDb(0.0)
    , fFrame(nullptr)
{
}

LimiterViewWin::~LimiterViewWin()
{
    removed();
}

tresult PLUGIN_API LimiterViewWin::isPlatformTypeSupported(FIDString type)
{
    return (type && std::strcmp(type, "HWND") == 0) ? kResultTrue : kResultFalse;
}

tresult PLUGIN_API LimiterViewWin::attached(void* parent, FIDString type)
{
    if (!parent || !type || std::strcmp(type, "HWND") != 0)
        return kResultFalse;

    if (fChild)
        removed();

    HWND host = (HWND)parent;
    if (!registerEditorClass())
        return kResultFalse;

    fChild = CreateWindowExA(0, kEditorClassName, "Zero Latency Limiter",
                            WS_CHILD | WS_VISIBLE, 0, 0, kViewWidth, kViewHeight,
                            host, (HMENU)(intptr_t)100, ghInst, nullptr);
    if (!fChild)
        return kResultFalse;

    SetWindowLongPtrA(fChild, GWLP_USERDATA, (LONG_PTR)this);

    // Controls (children of the editor window).
    fBypassBtn = CreateWindowExA(0, "BUTTON", "Bypass",
                                (DWORD)(BS_AUTOCHECKBOX | BS_NOTIFY),
                                272, 12, 92, 26, fChild,
                                (HMENU)(intptr_t)kCtrlBypass, ghInst, nullptr);
    fThreshSlider = CreateWindowExA(0, "msctls_trackbar32", nullptr,
                                   (DWORD)(WS_CHILD | WS_VISIBLE | WS_TABSTOP),
                                   16, 84, 348, 22, fChild,
                                   (HMENU)(intptr_t)kCtrlThreshSlider, ghInst, nullptr);
    fThreshEdit = CreateWindowExA(0, "EDIT", "-6.0 dB",
                                 (DWORD)(WS_CHILD | WS_VISIBLE | ES_RIGHT),
                                 288, 66, 76, 15, fChild,
                                 (HMENU)(intptr_t)kCtrlThreshEdit, ghInst, nullptr);
    fMakeUpSlider = CreateWindowExA(0, "msctls_trackbar32", nullptr,
                                   (DWORD)(WS_CHILD | WS_VISIBLE | WS_TABSTOP),
                                   16, 138, 348, 22, fChild,
                                   (HMENU)(intptr_t)kCtrlMakeUpSlider, ghInst, nullptr);
    fMakeUpEdit = CreateWindowExA(0, "EDIT", "0.0 dB",
                                 (DWORD)(WS_CHILD | WS_VISIBLE | ES_RIGHT),
                                 288, 120, 76, 15, fChild,
                                 (HMENU)(intptr_t)kCtrlMakeUpEdit, ghInst, nullptr);

    // Threshold slider: -60..0 dB, default -6.
    SendMessage(fThreshSlider, TBM_SETRANGEMIN, TRUE, (int)kThreshMinDb);
    SendMessage(fThreshSlider, TBM_SETRANGEMAX, TRUE, (int)kThreshMaxDb);
    SendMessage(fThreshSlider, TBM_SETPOS, TRUE, (int)kThreshDefaultDb);

    // Make-up slider: 0..24 dB, default 0.
    SendMessage(fMakeUpSlider, TBM_SETRANGEMIN, TRUE, 0);
    SendMessage(fMakeUpSlider, TBM_SETRANGEMAX, TRUE, (int)kMakeUpMaxDb);
    SendMessage(fMakeUpSlider, TBM_SETPOS, TRUE, 0);

    SendMessage(fBypassBtn, BM_SETCHECK, (fController->getParamNormalized(kBypassId) >= 0.5f)
                              ? (INT_PTR)BST_CHECKED : (INT_PTR)BST_UNCHECKED, 0);

    SetTimer(fChild, kTimerId, 30, nullptr);

    return kResultTrue;
}

tresult PLUGIN_API LimiterViewWin::removed()
{
    KillTimer(fChild, kTimerId);
    if (fChild)
    {
        DestroyWindow(fChild);
        fChild = nullptr;
    }
    if (fBypassBtn) { DestroyWindow(fBypassBtn); fBypassBtn = nullptr; }
    if (fThreshSlider) { DestroyWindow(fThreshSlider); fThreshSlider = nullptr; }
    if (fThreshEdit) { DestroyWindow(fThreshEdit); fThreshEdit = nullptr; }
    if (fMakeUpSlider) { DestroyWindow(fMakeUpSlider); fMakeUpSlider = nullptr; }
    if (fMakeUpEdit) { DestroyWindow(fMakeUpEdit); fMakeUpEdit = nullptr; }
    return kResultTrue;
}

tresult PLUGIN_API LimiterViewWin::getSize(ViewRect* size)
{
    if (!size)
        return kResultFalse;
    size->left = 0;
    size->top = 0;
    size->right = kViewWidth;
    size->bottom = kViewHeight;
    return kResultTrue;
}

tresult PLUGIN_API LimiterViewWin::onSize(ViewRect* newSize)
{
    return kResultTrue;
}

tresult PLUGIN_API LimiterViewWin::queryInterface(const TUID _iid, void** obj)
{
    if (!obj)
        return kResultFalse;

    if (std::memcmp(_iid, FUnknown::iid, sizeof(TUID)) == 0 ||
        std::memcmp(_iid, IPlugView::iid, sizeof(TUID)) == 0)
    {
        addRef();
        *obj = static_cast<IPlugView*>(this);
        return kResultTrue;
    }

    *obj = nullptr;
    return kResultFalse;
}

uint32 PLUGIN_API LimiterViewWin::addRef()
{
    return (uint32)++fRefCount;
}

uint32 PLUGIN_API LimiterViewWin::release()
{
    const uint32 count = (uint32)fRefCount - 1;
    if (count == 0)
        delete this;
    return count;
}

// ------------------------------------------------------------------------
// Window proc handlers.
// ------------------------------------------------------------------------
LRESULT LimiterViewWin::ZlimOnCreate()
{
    return 0;
}

LRESULT LimiterViewWin::ZlimOnCommand(int id, int code)
{
    switch (id)
    {
        case kCtrlBypass:
            if (code == BN_CLICKED)
                ZlimPushBypass();
            break;
        case kCtrlThreshEdit:
            if (code == EN_KILLFOCUS)
                ZlimCommitThresholdEdit();
            break;
        case kCtrlMakeUpEdit:
            if (code == EN_KILLFOCUS)
                ZlimCommitMakeUpEdit();
            break;
    }
    return 0;
}

LRESULT LimiterViewWin::ZlimOnPaint()
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(fChild, &ps);
    if (hdc)
    {
        RECT rc;
        GetClientRect(fChild, &rc);

        HBRUSH bgBrush = (HBRUSH)CreateSolidBrush(RGB(30, 30, 34));
        FillRect(hdc, &rc, bgBrush);
        DeleteObject(bgBrush);

        RECT titleRect;
        titleRect.left = 16; titleRect.top = 12; titleRect.right = 244; titleRect.bottom = 18;
        DrawTextA(hdc, "ZERO LATENCY LIMITER", -1, &titleRect, DT_LEFT | DT_TOP | DT_SINGLELINE);

        RECT creditRect;
        creditRect.left = 196; creditRect.top = 12; creditRect.right = 360; creditRect.bottom = 18;
        DrawTextA(hdc, "by CDXXXVI", -1, &creditRect, DT_LEFT | DT_TOP | DT_SINGLELINE);

        RECT subtitleRect;
        subtitleRect.left = 16; subtitleRect.top = 32; subtitleRect.right = 320; subtitleRect.bottom = 14;
        DrawTextA(hdc, "NO LOOK-AHEAD - 0 SAMPLES LATENCY", -1, &subtitleRect,
                  DT_LEFT | DT_TOP | DT_SINGLELINE);

        RECT bypassRect;
        bypassRect.left = 272; bypassRect.top = 12; bypassRect.right = 364; bypassRect.bottom = 18;
        DrawTextA(hdc, "BYPASS", -1, &bypassRect, DT_LEFT | DT_TOP | DT_SINGLELINE);

        char buf[64];
        sprintf(buf, "%.1f dB", 0.0f);
        RECT grValueRect;
        grValueRect.left = 216; grValueRect.top = 176; grValueRect.right = 360; grValueRect.bottom = 15;
        DrawTextA(hdc, buf, -1, &grValueRect, DT_LEFT | DT_TOP | DT_SINGLELINE);

        RECT meter;
        meter.left = 16; meter.top = 196; meter.right = 364; meter.bottom = 222;
        HBRUSH meterBg = (HBRUSH)CreateSolidBrush(RGB(24, 24, 28));
        FillRect(hdc, &meter, meterBg);
        DeleteObject(meterBg);
        Rectangle(hdc, (int)meter.left, (int)meter.top, (int)meter.right, (int)meter.bottom);

        float grDb = grMeterDb().load(std::memory_order_relaxed);
        if (grDb > 0.0f) grDb = 0.0f;
        if (grDb < -60.0f) grDb = -60.0f;
        double amount = std::min(1.0, std::max(0.0, -((double)grDb) / 24.0));
        int barX = 18;
        int barW = (int)((double)(364 - 18) * amount);
        int barR = barX + barW;
        if (barW > 0)
        {
            int r = 240, g = 84, b = 77;
            if (grDb < -24.0f) { r = 61; g = 209; b = 122; }
            else if (grDb < -12.0f) { r = 245; g = 199; b = 89; }
            HBRUSH barBrush = (HBRUSH)CreateSolidBrush(RGB(r, g, b));
            RECT bar;
            bar.left = barX; bar.top = 198; bar.right = barR; bar.bottom = 220;
            FillRect(hdc, &bar, barBrush);
            DeleteObject(barBrush);
        }

        for (int db = 6; db < 24; db += 6)
        {
            int x = (int)(16 + (double(db) / 24.0) * (double)(364 - 16));
            RECT tick;
            tick.left = x; tick.top = 196; tick.right = x + 1; tick.bottom = 222;
            HBRUSH tickBrush = (HBRUSH)CreateSolidBrush((DWORD)0x999999);
            FillRect(hdc, &tick, tickBrush);
            DeleteObject(tickBrush);
        }

        EndPaint(fChild, &ps);
        return 0;
    }
    return 0;
}

LRESULT LimiterViewWin::ZlimOnSize(int cx, int cy)
{
    InvalidateRect(fChild, nullptr, TRUE);
    return 0;
}

void LimiterViewWin::ZlimHandleTimer()
{
    if (!fChild)
        return;
    ZlimSyncFromController();
    InvalidateRect(fChild, nullptr, TRUE);
}

void LimiterViewWin::ZlimSyncFromController()
{
    if (!fChild || !fController)
        return;

    float bypassNorm = fController->getParamNormalized(kBypassId);
    SendMessage(fBypassBtn, BM_SETCHECK,
                (bypassNorm >= 0.5f) ? (INT_PTR)BST_CHECKED : (INT_PTR)BST_UNCHECKED, 0);

    float threshNorm = fController->getParamNormalized(kThreshId);
    float makeUpNorm = fController->getParamNormalized(kMakeUpId);
    double threshDb = (double)kThreshMinDb + (double)(kThreshMaxDb - kThreshMinDb) * (double)threshNorm;
    double makeUpDb = (double)kMakeUpMaxDb * (double)makeUpNorm;

    double curThresh = (double)(long)SendMessage(fThreshSlider, TBM_GETPOS, TRUE, 0);
    if (curThresh != lastThreshSliderDb)
    {
        lastThreshSliderDb = curThresh;
        ZlimPushThreshold((float)curThresh);
    }
    double curMakeUp = (double)(long)SendMessage(fMakeUpSlider, TBM_GETPOS, TRUE, 0);
    if (curMakeUp != lastMakeUpSliderDb)
    {
        lastMakeUpSliderDb = curMakeUp;
        ZlimPushMakeUp((float)curMakeUp);
    }

    if (threshDb != lastThreshSliderDb)
    {
        lastThreshSliderDb = threshDb;
        SendMessage(fThreshSlider, TBM_SETPOS, TRUE, (int)threshDb);
    }
    if (makeUpDb != lastMakeUpSliderDb)
    {
        lastMakeUpSliderDb = makeUpDb;
        SendMessage(fMakeUpSlider, TBM_SETPOS, TRUE, (int)makeUpDb);
    }

    if (GetFocus() != fThreshEdit)
    {
        char buf[64];
        sprintf(buf, "%.1f dB", (double)threshDb);
        SendMessageA(fThreshEdit, WM_SETTEXT, 0, (LPARAM)buf);
    }
    if (GetFocus() != fMakeUpEdit)
    {
        char buf[64];
        sprintf(buf, "%.1f dB", (double)makeUpDb);
        SendMessageA(fMakeUpEdit, WM_SETTEXT, 0, (LPARAM)buf);
    }
}

void LimiterViewWin::ZlimPushBypass()
{
    int checked = (int)(long)SendMessage(fBypassBtn, BM_GETCHECK, 0, 0);
    float value = checked ? 1.0f : 0.0f;
    fController->beginEdit(kBypassId);
    fController->setParamNormalized(kBypassId, value);
    fController->performEdit(kBypassId, value);
    fController->endEdit(kBypassId);
}

void LimiterViewWin::ZlimPushThreshold(float db)
{
    float norm = (float)((db - (double)kThreshMinDb) / ((double)kThreshMaxDb - (double)kThreshMinDb));
    fController->beginEdit(kThreshId);
    fController->setParamNormalized(kThreshId, norm);
    fController->performEdit(kThreshId, norm);
    fController->endEdit(kThreshId);
}

void LimiterViewWin::ZlimPushMakeUp(float db)
{
    float norm = (float)((double)db / (double)kMakeUpMaxDb);
    fController->beginEdit(kMakeUpId);
    fController->setParamNormalized(kMakeUpId, norm);
    fController->performEdit(kMakeUpId, norm);
    fController->endEdit(kMakeUpId);
}

void LimiterViewWin::ZlimCommitThresholdEdit()
{
    char buf[64];
    GetWindowTextA(fThreshEdit, buf, 64);
    double db = 0.0;
    if (sscanf(buf, "%lf", &db) == 1)
    {
        db = std::min((double)kThreshMaxDb, std::max((double)kThreshMinDb, db));
        SendMessage(fThreshSlider, TBM_SETPOS, TRUE, (int)db);
        ZlimPushThreshold((float)db);
    }
}

void LimiterViewWin::ZlimCommitMakeUpEdit()
{
    char buf[64];
    GetWindowTextA(fMakeUpEdit, buf, 64);
    double db = 0.0;
    if (sscanf(buf, "%lf", &db) == 1)
    {
        db = std::min((double)kMakeUpMaxDb, std::max(0.0, db));
        SendMessage(fMakeUpSlider, TBM_SETPOS, TRUE, (int)db);
        ZlimPushMakeUp((float)db);
    }
}

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
