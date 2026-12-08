#include "ZeroLatencyLimiterViewWin.h"
#include "ZeroLatencyLimiterIDs.h"
#include "ZeroLatencyLimiterTheme.h"

#include "public.sdk/source/vst/vsteditcontroller.h"

#include <windowsx.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

// VST3 SDK module entry (public.sdk/source/main/dllmain.cpp): HINSTANCE of this DLL.
extern HINSTANCE ghInst;

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

namespace {

const wchar_t kEditorClassName[] = L"ZLimVstEditorWindow";
constexpr UINT_PTR kTimerId = 1;
constexpr UINT kTimerIntervalMs = 30;

// Font sizes in pixels at 96 dpi. They are chosen to match the point sizes in
// ZeroLatencyLimiterTheme.h, so Windows text has the same optical size as SF
// on macOS.
constexpr int kTitleFontPx    = 16;
constexpr int kCreditFontPx   = 12;
constexpr int kSubtitleFontPx = 11;
constexpr int kLabelFontPx    = 12;
constexpr int kValueFontPx    = 12;
constexpr int kButtonFontPx   = 14;

// Smallest sizes the header pair may shrink to when it has to fit next to
// the Bypass button.
constexpr int kTitleMinPx     = 13;
constexpr int kCreditMinPx    = 9;

// Title row: the name and the credit are laid out on one line that ends
// before the Bypass button (Segoe UI is wider than SF, so the nominal sizes
// are only a starting point).
constexpr wchar_t kTitleText[]  = L"ZERO LATENCY LIMITER";
constexpr wchar_t kCreditText[] = L"by CDXXXVI";
constexpr int kHeaderRightGap = 10; // clearance between credit and the button

constexpr int kHeaderRight = Theme::BypassX - kHeaderRightGap;
constexpr int kHeaderWidth = kHeaderRight - Theme::TitleX;

struct RectI
{
    int x, y, w, h;
};

const RectI kTitleRect        {Theme::TitleX, Theme::TitleY, 240, Theme::TitleHeight};
const RectI kSubtitleRect     {Theme::SubtitleX, Theme::SubtitleY, Theme::SubtitleWidth, Theme::SubtitleHeight};
const RectI kBypassRect       {Theme::BypassX, Theme::BypassY, Theme::BypassWidth, Theme::BypassHeight};
const RectI kThreshLabelRect  {Theme::LabelX, Theme::ThresholdLabelY, Theme::LabelWidth, Theme::LabelHeight};
const RectI kThreshValueRect  {Theme::ValueX, Theme::ThresholdLabelY, Theme::ValueWidth, Theme::ValueHeight};
const RectI kThreshSliderRect {Theme::SliderX, Theme::ThresholdSliderY, Theme::SliderWidth, Theme::SliderHeight};
const RectI kMakeUpLabelRect  {Theme::LabelX, Theme::MakeUpLabelY, Theme::LabelWidth, Theme::LabelHeight};
const RectI kMakeUpValueRect  {Theme::ValueX, Theme::MakeUpLabelY, Theme::ValueWidth, Theme::ValueHeight};
const RectI kMakeUpSliderRect {Theme::SliderX, Theme::MakeUpSliderY, Theme::SliderWidth, Theme::SliderHeight};
const RectI kGainLabelRect    {Theme::LabelX, Theme::GainLabelY, Theme::LabelWidth + 40, Theme::LabelHeight};
const RectI kGainValueRect    {Theme::GainValueX, Theme::GainLabelY, Theme::GainValueWidth, Theme::ValueHeight};
const RectI kMeterRect        {Theme::MeterX, Theme::MeterY, Theme::MeterWidth, Theme::MeterHeight};

bool contains(const RectI& r, int x, int y, int padX = 0, int padY = 0)
{
    return x >= r.x - padX && x <= r.x + r.w + padX &&
           y >= r.y - padY && y <= r.y + r.h + padY;
}

//------------------------------------------------------------------------
// Colour / geometry helpers
//------------------------------------------------------------------------
Gdiplus::Color gp(const Theme::Color& c)
{
    return Gdiplus::Color((BYTE)std::lround(c.a * 255.0f),
                          (BYTE)std::lround(c.r * 255.0f),
                          (BYTE)std::lround(c.g * 255.0f),
                          (BYTE)std::lround(c.b * 255.0f));
}

COLORREF cr(const Theme::Color& c)
{
    return RGB((BYTE)std::lround(c.r * 255.0f),
               (BYTE)std::lround(c.g * 255.0f),
               (BYTE)std::lround(c.b * 255.0f));
}

COLORREF blend(COLORREF back, COLORREF front, float amount)
{
    const float a = std::clamp(amount, 0.0f, 1.0f);
    const auto mix = [a](int b, int f) { return (BYTE)std::lround((float)b + ((float)f - (float)b) * a); };
    return RGB(mix(GetRValue(back), GetRValue(front)),
               mix(GetGValue(back), GetGValue(front)),
               mix(GetBValue(back), GetBValue(front)));
}

Gdiplus::RectF gprect(const RectI& r)
{
    return Gdiplus::RectF((Gdiplus::REAL)r.x, (Gdiplus::REAL)r.y, (Gdiplus::REAL)r.w, (Gdiplus::REAL)r.h);
}

void addRoundRect(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float radius)
{
    // Never let the corner diameter exceed the rectangle (tiny progress bars).
    const float diameter = std::min(radius * 2.0f, std::min(r.Width, r.Height));
    if (diameter <= 0.0f)
    {
        path.AddRectangle(r);
        return;
    }

    Gdiplus::RectF arc(r.X, r.Y, diameter, diameter);
    path.AddArc(arc, 180.0f, 90.0f);
    arc.X = r.GetRight() - diameter;
    path.AddArc(arc, 270.0f, 90.0f);
    arc.Y = r.GetBottom() - diameter;
    path.AddArc(arc, 0.0f, 90.0f);
    arc.X = r.X;
    path.AddArc(arc, 90.0f, 90.0f);
    path.CloseFigure();
}

void fillRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
                   const Gdiplus::Color& color)
{
    Gdiplus::GraphicsPath path;
    addRoundRect(path, r, radius);
    Gdiplus::SolidBrush brush(color);
    g.FillPath(&brush, &path);
}

void strokeRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
                     const Gdiplus::Color& color, float width = 1.0f)
{
    Gdiplus::GraphicsPath path;
    addRoundRect(path, r, radius);
    Gdiplus::Pen pen(color, width);
    g.DrawPath(&pen, &path);
}

void fillRoundRectWithBorder(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius,
                             const Gdiplus::Color& fill, const Gdiplus::Color& border)
{
    fillRoundRect(g, r, radius, fill);
    strokeRoundRect(g, r, radius, border);
}

//------------------------------------------------------------------------
// Text helpers (GDI for crisp ClearType text on top of the GDI+ shapes)
//------------------------------------------------------------------------
void drawText(HDC hdc, HFONT font, const Theme::Color& color, const wchar_t* text,
              const RectI& r, UINT align)
{
    if (!font || !text)
        return;

    HGDIOBJ oldFont = SelectObject(hdc, font);
    const int oldMode = SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, cr(color));

    // A little vertical slack so tall glyphs are never clipped; the visual
    // centre of the text stays exactly where the layout puts it.
    RECT rc{r.x, r.y - 1, r.x + r.w, r.y + r.h + 1};
    DrawTextW(hdc, text, -1, &rc, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | align);

    SetBkMode(hdc, oldMode);
    SelectObject(hdc, oldFont);
}

void measureText(HDC hdc, HFONT font, const std::wstring& text, SIZE* size)
{
    size->cx = 0;
    size->cy = 0;
    if (!font || text.empty())
        return;

    HGDIOBJ oldFont = SelectObject(hdc, font);
    GetTextExtentPoint32W(hdc, text.c_str(), (int)text.size(), size);
    SelectObject(hdc, oldFont);
}

HFONT createFont(int pixelHeight, int weight)
{
    return CreateFontW(-pixelHeight, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

// Width of a string in a given font, measured on a device context the caller
// owns (used at font-creation time to fit the header row).
int textWidth(HDC hdc, HFONT font, const wchar_t* text)
{
    if (!hdc || !font || !text)
        return 0;

    HGDIOBJ oldFont = SelectObject(hdc, font);
    SIZE size{};
    GetTextExtentPoint32W(hdc, text, (int)std::wcslen(text), &size);
    SelectObject(hdc, oldFont);
    return size.cx;
}

std::wstring formatDb(double value)
{
    wchar_t buffer[32];
    swprintf(buffer, 32, L"%.1f dB", value);
    return buffer;
}

// Accepts "-12.5", "-12,5", "-12.5 dB" and similar; rejects trailing junk that
// is not part of a number.
bool parseDb(const std::wstring& input, double* outValue)
{
    std::wstring cleaned;
    cleaned.reserve(input.size());
    for (const wchar_t ch : input)
    {
        if (ch >= L'0' && ch <= L'9')
            cleaned.push_back(ch);
        else if (ch == L',')
            cleaned.push_back(L'.');
        else if (ch == L'.' || ch == L'+')
            cleaned.push_back(ch);
        else if (ch == L'-' || ch == 0x2212)
        {
            if (cleaned.empty())
                cleaned.push_back(L'-');
        }
        // Everything else (spaces, "dB", letters) is ignored.
    }

    if (cleaned.empty())
        return false;

    wchar_t* end = nullptr;
    const double value = std::wcstod(cleaned.c_str(), &end);
    if (end == cleaned.c_str() || *end != 0)
        return false;

    *outValue = value;
    return true;
}

//------------------------------------------------------------------------
// One slider, shared by both parameters: 6 px rounded track, accent fill up to
// the knob, white 16 px knob.
//------------------------------------------------------------------------
void drawSlider(Gdiplus::Graphics& g, const RectI& r, double fraction)
{
    const float trackHeight = (float)Theme::SliderTrackHeight;
    const float knobRadius = Theme::SliderKnobDiameter / 2.0f;

    const Gdiplus::RectF track((Gdiplus::REAL)r.x,
                               (Gdiplus::REAL)(r.y + (r.h - Theme::SliderTrackHeight) / 2),
                               (Gdiplus::REAL)r.w,
                               (Gdiplus::REAL)Theme::SliderTrackHeight);

    fillRoundRect(g, track, trackHeight / 2.0f, gp(Theme::Track));

    const float centreX = track.X + knobRadius +
                          (float)fraction * (track.Width - 2.0f * knobRadius);
    const Gdiplus::RectF filled(track.X, track.Y, centreX - track.X, track.Height);
    if (filled.Width > 0.5f)
        fillRoundRect(g, filled, trackHeight / 2.0f, gp(Theme::Accent));

    strokeRoundRect(g, track, trackHeight / 2.0f, gp(Theme::TrackBorder));

    const float centreY = track.Y + track.Height / 2.0f;
    const Gdiplus::RectF knob(centreX - knobRadius, centreY - knobRadius,
                              knobRadius * 2.0f, knobRadius * 2.0f);
    Gdiplus::SolidBrush knobBrush(gp(Theme::Knob));
    g.FillEllipse(&knobBrush, knob);
    Gdiplus::Pen knobPen(gp(Theme::KnobBorder), 1.0f);
    g.DrawEllipse(&knobPen, knob);
}

} // namespace

//------------------------------------------------------------------------
LimiterViewWin::LimiterViewWin(EditController* pController)
    : fChild(nullptr)
    , fController(pController)
    , fFrame(nullptr)
    , fRefCount(1.0f)
    , fThreshDb(kThreshDefaultDb)
    , fMakeUpDb(0.0)
    , fBypassOn(false)
    , fActiveControl(Control::None)
    , fFocusControl(Control::None)
    , fEditing(false)
    , fEditingControl(Control::None)
    , fEditCaret(0)
    , fEditSelectAll(false)
    , fFontTitle(nullptr)
    , fFontCredit(nullptr)
    , fFontSubtitle(nullptr)
    , fFontLabel(nullptr)
    , fFontValue(nullptr)
    , fFontButton(nullptr)
    , fGdiplusToken(0)
    , fGdiplusReady(false)
{
}

LimiterViewWin::~LimiterViewWin()
{
    removed();
}

//------------------------------------------------------------------------
LRESULT CALLBACK ZlimEditorWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    LimiterViewWin* self = (LimiterViewWin*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    if (!self)
    {
        if (msg == WM_CREATE)
        {
            const CREATESTRUCTW* cs = (const CREATESTRUCTW*)lParam;
            self = (LimiterViewWin*)cs->lpCreateParams;
            if (self)
            {
                SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)self);
                return self->ZlimOnCreate();
            }
        }
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hWnd, &ps);
        self->ZlimOnPaint(dc);
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_TIMER:
        if (wParam == kTimerId)
        {
            self->ZlimHandleTimer();
            return 0;
        }
        break;

    case WM_LBUTTONDOWN:
        SetFocus(hWnd);
        self->ZlimOnLButtonDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_LBUTTONUP:
        self->ZlimOnLButtonUp(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_MOUSEMOVE:
        if (wParam & MK_LBUTTON)
            self->ZlimOnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_KEYDOWN:
        self->ZlimOnKeyDown(wParam);
        return 0;

    case WM_CHAR:
        self->ZlimOnChar((wchar_t)wParam);
        return 0;

    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS | DLGC_WANTTAB;

    case WM_SETFOCUS:
        self->ZlimOnFocusChanged(true);
        return 0;

    case WM_KILLFOCUS:
        self->ZlimOnFocusChanged(false);
        return 0;

    case WM_SIZE:
        InvalidateRect(hWnd, nullptr, FALSE);
        return 0;

    case WM_DESTROY:
        KillTimer(hWnd, kTimerId);
        break;

    default:
        break;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

bool registerEditorClass()
{
    static bool sRegistered = false;
    if (sRegistered)
        return true;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = ZlimEditorWndProc;
    wc.hInstance = ghInst;
    wc.lpszClassName = kEditorClassName;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    if (!RegisterClassExW(&wc))
        return false;

    sRegistered = true;
    return true;
}

//------------------------------------------------------------------------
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

    if (!registerEditorClass() || !ZlimStartGdiplus())
        return kResultFalse;

    ZlimEnsureFonts();

    fChild = CreateWindowExW(0, kEditorClassName, L"Zero Latency Limiter",
                             WS_CHILD | WS_VISIBLE, 0, 0,
                             Theme::EditorWidth, Theme::EditorHeight,
                             (HWND)parent, nullptr, ghInst, this);
    if (!fChild)
    {
        ZlimStopGdiplus();
        return kResultFalse;
    }

    if (fController)
    {
        fThreshDb = (double)kThreshMinDb +
                    ((double)kThreshMaxDb - (double)kThreshMinDb) *
                        (double)fController->getParamNormalized(kThreshId);
        fMakeUpDb = (double)kMakeUpMaxDb * (double)fController->getParamNormalized(kMakeUpId);
        fBypassOn = fController->getParamNormalized(kBypassId) >= 0.5f;
    }

    SetTimer(fChild, kTimerId, kTimerIntervalMs, nullptr);
    return kResultTrue;
}

tresult PLUGIN_API LimiterViewWin::removed()
{
    if (fActiveControl != Control::None && fChild && GetCapture() == fChild)
        ReleaseCapture();

    fActiveControl = Control::None;
    fFocusControl = Control::None;
    fEditing = false;
    fEditingControl = Control::None;
    fEditBuffer.clear();
    fEditSelectAll = false;

    if (fChild)
    {
        KillTimer(fChild, kTimerId);
        DestroyWindow(fChild);
        fChild = nullptr;
    }

    ZlimReleaseFonts();
    ZlimStopGdiplus();
    return kResultTrue;
}

tresult PLUGIN_API LimiterViewWin::getSize(ViewRect* size)
{
    if (!size)
        return kResultFalse;
    size->left = 0;
    size->top = 0;
    size->right = Theme::EditorWidth;
    size->bottom = Theme::EditorHeight;
    return kResultTrue;
}

tresult PLUGIN_API LimiterViewWin::onSize(ViewRect* newSize)
{
    (void)newSize;
    if (fChild)
        InvalidateRect(fChild, nullptr, FALSE);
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
    const uint32 count = (uint32)(--fRefCount);
    if (count == 0)
        delete this;
    return count;
}

//------------------------------------------------------------------------
// Resources
//------------------------------------------------------------------------
LRESULT LimiterViewWin::ZlimOnCreate()
{
    return 0;
}

void LimiterViewWin::ZlimEnsureFonts()
{
    if (fFontTitle)
        return;

    // The title and the author credit share the header row that ends just
    // before the Bypass button. Segoe UI is wider than SF, so at the nominal
    // size the credit used to slide underneath the button; shrink the pair
    // (credit first, then the title) until the row fits.
    int titlePx = kTitleFontPx;
    int creditPx = kCreditFontPx;
    HFONT titleFont = createFont(titlePx, FW_SEMIBOLD);
    HFONT creditFont = createFont(creditPx, FW_MEDIUM);

    HDC dc = GetDC(nullptr);
    if (dc)
    {
        while (titleFont && creditFont &&
               textWidth(dc, titleFont, kTitleText) + Theme::CreditGap +
                       textWidth(dc, creditFont, kCreditText) >
                   kHeaderWidth)
        {
            if (creditPx > kCreditMinPx)
            {
                DeleteObject(creditFont);
                creditFont = createFont(--creditPx, FW_MEDIUM);
            }
            else if (titlePx > kTitleMinPx)
            {
                DeleteObject(titleFont);
                titleFont = createFont(--titlePx, FW_SEMIBOLD);
            }
            else
            {
                break;
            }
        }
        ReleaseDC(nullptr, dc);
    }

    fFontTitle = titleFont;
    fFontCredit = creditFont;
    fFontSubtitle = createFont(kSubtitleFontPx, FW_NORMAL);
    fFontLabel = createFont(kLabelFontPx, FW_SEMIBOLD);
    fFontValue = createFont(kValueFontPx, FW_MEDIUM);
    fFontButton = createFont(kButtonFontPx, FW_MEDIUM);
}

void LimiterViewWin::ZlimReleaseFonts()
{
    for (HFONT* font : {&fFontTitle, &fFontCredit, &fFontSubtitle,
                        &fFontLabel, &fFontValue, &fFontButton})
    {
        if (*font)
        {
            DeleteObject(*font);
            *font = nullptr;
        }
    }
}

bool LimiterViewWin::ZlimStartGdiplus()
{
    if (fGdiplusReady)
        return true;

    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&fGdiplusToken, &input, nullptr) != Gdiplus::Ok)
        return false;

    fGdiplusReady = true;
    return true;
}

void LimiterViewWin::ZlimStopGdiplus()
{
    if (!fGdiplusReady)
        return;

    Gdiplus::GdiplusShutdown(fGdiplusToken);
    fGdiplusToken = 0;
    fGdiplusReady = false;
}

//------------------------------------------------------------------------
// Painting
//------------------------------------------------------------------------
void LimiterViewWin::ZlimRedraw()
{
    if (fChild)
        InvalidateRect(fChild, nullptr, FALSE);
}

void LimiterViewWin::ZlimOnPaint(HDC dc)
{
    if (!fChild || !fGdiplusReady)
        return;

    RECT client{};
    GetClientRect(fChild, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0)
        return;

    HDC memDc = CreateCompatibleDC(dc);
    if (!memDc)
        return;

    HBITMAP bitmap = CreateCompatibleBitmap(dc, width, height);
    if (!bitmap)
    {
        DeleteDC(memDc);
        return;
    }

    HGDIOBJ oldBitmap = SelectObject(memDc, bitmap);

    {
        Gdiplus::Graphics graphics(memDc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        graphics.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
        ZlimDrawShapes(graphics, width, height);
    }

    // GDI text on top of the GDI+ shapes: crisp and the metrics are exact.
    ZlimDrawTexts(memDc);

    BitBlt(dc, 0, 0, width, height, memDc, 0, 0, SRCCOPY);

    SelectObject(memDc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memDc);
}

void LimiterViewWin::ZlimDrawShapes(Gdiplus::Graphics& g, int width, int height)
{
    (void)width;
    (void)height;

    g.Clear(gp(Theme::Background));

    // ---- Bypass -------------------------------------------------------
    {
        const Gdiplus::Color fill = fBypassOn ? gp(Theme::Accent) : gp(Theme::ButtonFill);
        fillRoundRectWithBorder(g, gprect(kBypassRect), (float)Theme::BypassRadius,
                                fill, gp(Theme::ButtonBorder));
    }

    // ---- Sliders ------------------------------------------------------
    {
        const double threshRange = (double)kThreshMaxDb - (double)kThreshMinDb;
        const double threshFraction = threshRange > 0.0
                                          ? (fThreshDb - (double)kThreshMinDb) / threshRange
                                          : 0.0;
        drawSlider(g, kThreshSliderRect, std::clamp(threshFraction, 0.0, 1.0));

        const double makeUpFraction = kMakeUpMaxDb > 0.0f ? fMakeUpDb / (double)kMakeUpMaxDb : 0.0;
        drawSlider(g, kMakeUpSliderRect, std::clamp(makeUpFraction, 0.0, 1.0));
    }

    // ---- Value field being edited -------------------------------------
    if (fEditing)
    {
        const RectI& base = (fEditingControl == Control::ThresholdValue)
                                ? kThreshValueRect
                                : kMakeUpValueRect;
        const RectI box{base.x - 6, base.y - 3, base.w + 8, base.h + 6};
        fillRoundRect(g, gprect(box), 4.0f, gp(Theme::FieldEditFill));
    }

    // ---- Gain reduction meter ----------------------------------------
    {
        const Gdiplus::RectF meter = gprect(kMeterRect);
        fillRoundRect(g, meter, (float)Theme::MeterRadius, gp(Theme::MeterBackground));

        float grDb = grMeterDb().load(std::memory_order_relaxed);
        grDb = std::clamp(grDb, -60.0f, 0.0f);
        const float amount = std::clamp(-grDb / Theme::MeterScaleDb, 0.0f, 1.0f);

        if (amount > 0.001f)
        {
            const Gdiplus::RectF inner(meter.X + 2.0f, meter.Y + 2.0f,
                                       meter.Width - 4.0f, meter.Height - 4.0f);
            Gdiplus::GraphicsPath clip;
            addRoundRect(clip, inner, 2.5f);

            const Gdiplus::GraphicsState state = g.Save();
            g.SetClip(&clip);

            Gdiplus::LinearGradientBrush gradient(inner, gp(Theme::MeterGreen),
                                                  gp(Theme::MeterRed),
                                                  Gdiplus::LinearGradientModeHorizontal);
            const Gdiplus::Color stops[3] = {gp(Theme::MeterGreen), gp(Theme::MeterAmber),
                                             gp(Theme::MeterRed)};
            const Gdiplus::REAL positions[3] = {0.0f, 0.5f, 1.0f};
            gradient.SetInterpolationColors(stops, positions, 3);

            const Gdiplus::RectF bar(inner.X, inner.Y, inner.Width * amount, inner.Height);
            if (bar.Width > 0.1f)
                g.FillRectangle(&gradient, bar);

            g.Restore(state);
        }

        for (int db = 6; db < (int)Theme::MeterScaleDb; db += 6)
        {
            const Gdiplus::REAL x = meter.X + meter.Width * ((Gdiplus::REAL)db / Theme::MeterScaleDb);
            Gdiplus::SolidBrush tick(gp(Theme::MeterTick));
            g.FillRectangle(&tick, x, meter.Y + 3.0f, 1.0f, meter.Height - 6.0f);
        }

        strokeRoundRect(g, meter, (float)Theme::MeterRadius, gp(Theme::MeterBorder));

        // Dim the meter while bypassed, exactly like the macOS view's alpha.
        if (fBypassOn)
        {
            const Gdiplus::Color background = gp(Theme::Background);
            const Gdiplus::Color dim((BYTE)std::lround((1.0f - Theme::MeterBypassedAlpha) * 255.0f),
                                     background.GetR(), background.GetG(), background.GetB());
            fillRoundRect(g, meter, (float)Theme::MeterRadius, dim);
        }
    }
}

void LimiterViewWin::ZlimDrawTexts(HDC hdc)
{
    // Title, then the credit right after the measured title width. The credit
    // is clipped to the space left of the Bypass button, so even a host that
    // substitutes a much wider font can never draw it over the button.
    SIZE titleSize{};
    measureText(hdc, fFontTitle, kTitleText, &titleSize);
    drawText(hdc, fFontTitle, Theme::TextPrimary, kTitleText, kTitleRect, DT_LEFT);

    const int creditX = kTitleRect.x + titleSize.cx + Theme::CreditGap;
    const RectI creditRect{creditX, Theme::TitleY,
                           std::max(0, kHeaderRight - creditX), Theme::CreditHeight};
    drawText(hdc, fFontCredit, Theme::TextMuted, kCreditText, creditRect,
             DT_LEFT | DT_END_ELLIPSIS);

    drawText(hdc, fFontSubtitle, Theme::TextSubtle,
             L"NO LOOK-AHEAD \u00B7 0 SAMPLES LATENCY", kSubtitleRect, DT_LEFT);

    drawText(hdc, fFontButton, fBypassOn ? Theme::TextPrimary : Theme::ButtonText,
             L"Bypass", kBypassRect, DT_CENTER);

    drawText(hdc, fFontLabel, Theme::TextMuted, L"THRESHOLD", kThreshLabelRect, DT_LEFT);
    drawText(hdc, fFontLabel, Theme::TextMuted, L"MAKE-UP GAIN", kMakeUpLabelRect, DT_LEFT);
    drawText(hdc, fFontLabel, Theme::TextMuted, L"GAIN REDUCTION", kGainLabelRect, DT_LEFT);

    // Numeric value field, with inline editing (caret + selection).
    const auto drawValue = [&](const RectI& rect, const std::wstring& text, bool editing)
    {
        SIZE full{};
        measureText(hdc, fFontValue, text, &full);
        const int right = rect.x + rect.w;

        if (editing && fEditSelectAll && full.cx > 0)
        {
            const COLORREF selection = blend(cr(Theme::Background), cr(Theme::Accent), 0.35f);
            HBRUSH brush = CreateSolidBrush(selection);
            RECT sel{right - full.cx - 1, rect.y + 2, right + 1, rect.y + rect.h - 2};
            FillRect(hdc, &sel, brush);
            DeleteObject(brush);
        }

        drawText(hdc, fFontValue, Theme::TextPrimary, text.c_str(), rect, DT_RIGHT);

        if (editing && GetFocus() == fChild && ((GetTickCount() / 500) & 1) == 0)
        {
            SIZE prefix{};
            measureText(hdc, fFontValue, text.substr(0, fEditCaret), &prefix);
            const int caretX = right - full.cx + prefix.cx;
            if (caretX >= rect.x && caretX <= rect.x + rect.w + 2)
            {
                HPEN pen = CreatePen(PS_SOLID, 1, cr(Theme::TextPrimary));
                HGDIOBJ oldPen = SelectObject(hdc, pen);
                MoveToEx(hdc, caretX, rect.y + 2, nullptr);
                LineTo(hdc, caretX, rect.y + rect.h - 2);
                SelectObject(hdc, oldPen);
                DeleteObject(pen);
            }
        }
    };

    if (fEditing && fEditingControl == Control::ThresholdValue)
        drawValue(kThreshValueRect, fEditBuffer, true);
    else
        drawValue(kThreshValueRect, formatDb(fThreshDb), false);

    if (fEditing && fEditingControl == Control::MakeUpValue)
        drawValue(kMakeUpValueRect, fEditBuffer, true);
    else
        drawValue(kMakeUpValueRect, formatDb(fMakeUpDb), false);

    float grDb = grMeterDb().load(std::memory_order_relaxed);
    grDb = std::clamp(grDb, -60.0f, 0.0f);
    drawValue(kGainValueRect, formatDb(grDb > -0.05f ? 0.0 : (double)grDb), false);
}

//------------------------------------------------------------------------
// Timer / parameter synchronisation
//------------------------------------------------------------------------
void LimiterViewWin::ZlimHandleTimer()
{
    if (!fChild)
        return;

    ZlimSyncFromController();
    InvalidateRect(fChild, nullptr, FALSE);
}

void LimiterViewWin::ZlimSyncFromController()
{
    if (!fChild || !fController)
        return;

    fBypassOn = fController->getParamNormalized(kBypassId) >= 0.5f;

    if (fActiveControl != Control::ThresholdSlider &&
        !(fEditing && fEditingControl == Control::ThresholdValue))
    {
        fThreshDb = (double)kThreshMinDb +
                    ((double)kThreshMaxDb - (double)kThreshMinDb) *
                        (double)fController->getParamNormalized(kThreshId);
    }

    if (fActiveControl != Control::MakeUpSlider &&
        !(fEditing && fEditingControl == Control::MakeUpValue))
    {
        fMakeUpDb = (double)kMakeUpMaxDb * (double)fController->getParamNormalized(kMakeUpId);
    }
}

void LimiterViewWin::ZlimPushBypass()
{
    if (!fController)
        return;

    const float value = fBypassOn ? 1.0f : 0.0f;
    fController->beginEdit(kBypassId);
    fController->setParamNormalized(kBypassId, value);
    fController->performEdit(kBypassId, value);
    fController->endEdit(kBypassId);
}

void LimiterViewWin::ZlimPushThreshold(double db)
{
    if (!fController)
        return;

    const double range = (double)kThreshMaxDb - (double)kThreshMinDb;
    const float norm = range > 0.0 ? (float)((db - (double)kThreshMinDb) / range) : 0.0f;
    fController->beginEdit(kThreshId);
    fController->setParamNormalized(kThreshId, norm);
    fController->performEdit(kThreshId, norm);
    fController->endEdit(kThreshId);
}

void LimiterViewWin::ZlimPushMakeUp(double db)
{
    if (!fController)
        return;

    const float norm = kMakeUpMaxDb > 0.0f ? (float)(db / (double)kMakeUpMaxDb) : 0.0f;
    fController->beginEdit(kMakeUpId);
    fController->setParamNormalized(kMakeUpId, norm);
    fController->performEdit(kMakeUpId, norm);
    fController->endEdit(kMakeUpId);
}

//------------------------------------------------------------------------
// Editing
//------------------------------------------------------------------------
void LimiterViewWin::ZlimStartEditing(Control field)
{
    if (fEditing)
    {
        if (fEditingControl == field)
            return;
        ZlimCommitEditing();
    }

    fEditing = true;
    fEditingControl = field;
    fActiveControl = Control::None;
    fFocusControl = field;
    fEditBuffer = formatDb(field == Control::ThresholdValue ? fThreshDb : fMakeUpDb);
    fEditCaret = fEditBuffer.size();
    fEditSelectAll = true;
    ZlimRedraw();
}

void LimiterViewWin::ZlimCommitEditing()
{
    if (!fEditing)
        return;

    const Control field = fEditingControl;
    double value = 0.0;
    const bool parsed = parseDb(fEditBuffer, &value);

    if (field == Control::ThresholdValue)
    {
        value = parsed ? value : fThreshDb;
        value = std::clamp(value, (double)kThreshMinDb, (double)kThreshMaxDb);
        fThreshDb = value;
        if (parsed)
            ZlimPushThreshold(value);
    }
    else if (field == Control::MakeUpValue)
    {
        value = parsed ? value : fMakeUpDb;
        value = std::clamp(value, 0.0, (double)kMakeUpMaxDb);
        fMakeUpDb = value;
        if (parsed)
            ZlimPushMakeUp(value);
    }

    fEditing = false;
    fEditingControl = Control::None;
    fEditBuffer.clear();
    fEditSelectAll = false;
    ZlimRedraw();
}

void LimiterViewWin::ZlimCancelEditing()
{
    if (!fEditing)
        return;

    fEditing = false;
    fEditingControl = Control::None;
    fEditBuffer.clear();
    fEditSelectAll = false;
    ZlimRedraw();
}

void LimiterViewWin::ZlimInsertChar(wchar_t ch)
{
    if (!fEditing)
        return;

    if (fEditSelectAll)
    {
        fEditBuffer.clear();
        fEditCaret = 0;
        fEditSelectAll = false;
    }

    if (fEditCaret > fEditBuffer.size())
        fEditCaret = fEditBuffer.size();

    constexpr size_t kMaxEditLength = 12;
    if (fEditBuffer.size() >= kMaxEditLength)
        return;

    fEditBuffer.insert(fEditBuffer.begin() + (std::ptrdiff_t)fEditCaret, ch);
    ++fEditCaret;
    ZlimRedraw();
}

//------------------------------------------------------------------------
// Interaction
//------------------------------------------------------------------------
void LimiterViewWin::ZlimOnLButtonDown(int x, int y)
{
    // Clicking outside an active edit commits the typed value.
    if (fEditing)
    {
        const RectI& editingRect = (fEditingControl == Control::ThresholdValue)
                                       ? kThreshValueRect
                                       : kMakeUpValueRect;
        if (!contains(editingRect, x, y, 4, 3))
            ZlimCommitEditing();
    }

    if (contains(kBypassRect, x, y))
    {
        fFocusControl = Control::Bypass;
        fActiveControl = Control::Bypass;
        fBypassOn = !fBypassOn;
        ZlimPushBypass();
        ZlimRedraw();
        return;
    }

    if (contains(kThreshValueRect, x, y, 4, 3))
    {
        ZlimStartEditing(Control::ThresholdValue);
        return;
    }

    if (contains(kMakeUpValueRect, x, y, 4, 3))
    {
        ZlimStartEditing(Control::MakeUpValue);
        return;
    }

    if (contains(kThreshSliderRect, x, y))
    {
        fFocusControl = Control::ThresholdSlider;
        fActiveControl = Control::ThresholdSlider;
        SetCapture(fChild);
        ZlimSetSliderFromX(Control::ThresholdSlider, x);
        return;
    }

    if (contains(kMakeUpSliderRect, x, y))
    {
        fFocusControl = Control::MakeUpSlider;
        fActiveControl = Control::MakeUpSlider;
        SetCapture(fChild);
        ZlimSetSliderFromX(Control::MakeUpSlider, x);
        return;
    }

    fFocusControl = Control::None;
    ZlimRedraw();
}

void LimiterViewWin::ZlimOnLButtonUp(int x, int y)
{
    (void)x;
    (void)y;

    if (fActiveControl != Control::None)
    {
        if (fChild && GetCapture() == fChild)
            ReleaseCapture();
        fActiveControl = Control::None;
        ZlimRedraw();
    }
}

void LimiterViewWin::ZlimOnMouseMove(int x, int y)
{
    (void)y;

    if (fActiveControl == Control::ThresholdSlider)
        ZlimSetSliderFromX(Control::ThresholdSlider, x);
    else if (fActiveControl == Control::MakeUpSlider)
        ZlimSetSliderFromX(Control::MakeUpSlider, x);
}

void LimiterViewWin::ZlimSetSliderFromX(Control slider, int x)
{
    const RectI& rect = (slider == Control::ThresholdSlider) ? kThreshSliderRect : kMakeUpSliderRect;
    const double knobRadius = Theme::SliderKnobDiameter / 2.0;
    const double travel = (double)rect.w - 2.0 * knobRadius;

    double fraction = travel > 0.0 ? ((double)x - ((double)rect.x + knobRadius)) / travel : 0.0;
    fraction = std::clamp(fraction, 0.0, 1.0);

    if (slider == Control::ThresholdSlider)
    {
        const double value = (double)kThreshMinDb +
                             fraction * ((double)kThreshMaxDb - (double)kThreshMinDb);
        if (std::fabs(value - fThreshDb) < 0.0001)
            return;
        fThreshDb = value;
        ZlimPushThreshold(value);
    }
    else
    {
        const double value = fraction * (double)kMakeUpMaxDb;
        if (std::fabs(value - fMakeUpDb) < 0.0001)
            return;
        fMakeUpDb = value;
        ZlimPushMakeUp(value);
    }

    ZlimRedraw();
}

void LimiterViewWin::ZlimNudgeSlider(Control slider, double delta)
{
    if (slider == Control::ThresholdSlider)
    {
        const double value = std::clamp(fThreshDb + delta, (double)kThreshMinDb,
                                        (double)kThreshMaxDb);
        if (value == fThreshDb)
            return;
        fThreshDb = value;
        ZlimPushThreshold(value);
    }
    else if (slider == Control::MakeUpSlider)
    {
        const double value = std::clamp(fMakeUpDb + delta, 0.0, (double)kMakeUpMaxDb);
        if (value == fMakeUpDb)
            return;
        fMakeUpDb = value;
        ZlimPushMakeUp(value);
    }

    ZlimRedraw();
}

void LimiterViewWin::ZlimOnKeyDown(WPARAM key)
{
    if (fEditing)
    {
        switch (key)
        {
        case VK_RETURN:
            ZlimCommitEditing();
            return;

        case VK_ESCAPE:
            ZlimCancelEditing();
            return;

        case VK_TAB:
            ZlimCommitEditing();
            return;

        case VK_BACK:
            if (fEditSelectAll)
            {
                fEditBuffer.clear();
                fEditCaret = 0;
                fEditSelectAll = false;
            }
            else if (fEditCaret > 0)
            {
                fEditBuffer.erase(fEditBuffer.begin() + (std::ptrdiff_t)(fEditCaret - 1));
                --fEditCaret;
            }
            ZlimRedraw();
            return;

        case VK_DELETE:
            if (fEditSelectAll)
            {
                fEditBuffer.clear();
                fEditCaret = 0;
                fEditSelectAll = false;
            }
            else if (fEditCaret < fEditBuffer.size())
            {
                fEditBuffer.erase(fEditBuffer.begin() + (std::ptrdiff_t)fEditCaret);
            }
            ZlimRedraw();
            return;

        case VK_LEFT:
            fEditCaret = fEditSelectAll ? 0 : (fEditCaret > 0 ? fEditCaret - 1 : 0);
            fEditSelectAll = false;
            ZlimRedraw();
            return;

        case VK_RIGHT:
            fEditCaret = fEditSelectAll ? fEditBuffer.size()
                                        : std::min(fEditCaret + 1, fEditBuffer.size());
            fEditSelectAll = false;
            ZlimRedraw();
            return;

        case VK_HOME:
            fEditCaret = 0;
            fEditSelectAll = false;
            ZlimRedraw();
            return;

        case VK_END:
            fEditCaret = fEditBuffer.size();
            fEditSelectAll = false;
            ZlimRedraw();
            return;

        default:
            return;
        }
    }

    if (fFocusControl == Control::Bypass && key == VK_SPACE)
    {
        fBypassOn = !fBypassOn;
        ZlimPushBypass();
        ZlimRedraw();
        return;
    }

    if (fFocusControl != Control::ThresholdSlider && fFocusControl != Control::MakeUpSlider)
        return;

    double delta = 0.0;
    switch (key)
    {
    case VK_UP:
    case VK_RIGHT:
        delta = 0.1;
        break;
    case VK_DOWN:
    case VK_LEFT:
        delta = -0.1;
        break;
    case VK_PRIOR:
        delta = 1.0;
        break;
    case VK_NEXT:
        delta = -1.0;
        break;
    default:
        return;
    }

    ZlimNudgeSlider(fFocusControl, delta);
}

void LimiterViewWin::ZlimOnChar(wchar_t ch)
{
    if (!fEditing || ch < 32 || ch == 127)
        return;

    ZlimInsertChar(ch);
}

void LimiterViewWin::ZlimOnFocusChanged(bool focused)
{
    if (!focused)
        ZlimCommitEditing();
    ZlimRedraw();
}

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
