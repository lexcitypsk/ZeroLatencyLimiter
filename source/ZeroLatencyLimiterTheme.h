#pragma once

//------------------------------------------------------------------------
// Shared look-and-feel for the Zero Latency Limiter editor.
//
// The macOS (NSView / AppKit) and Windows (HWND / GDI+) editors both render
// from these tokens, so the plugin has one visual concept everywhere:
// the same background, palette, type scale and layout metrics.
//------------------------------------------------------------------------

namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {
namespace Theme {

struct Color
{
    float r, g, b, a;
};

//------------------------------------------------------------------------
// Palette (sRGB, 0..1)
//------------------------------------------------------------------------
inline constexpr Color Background      {0.110f, 0.110f, 0.122f, 1.000f}; // #1C1C1F
inline constexpr Color TextPrimary     {1.000f, 1.000f, 1.000f, 1.000f};
inline constexpr Color TextMuted       {0.620f, 0.620f, 0.680f, 1.000f}; // #9E9EAD
inline constexpr Color TextSubtle      {0.600f, 0.600f, 0.640f, 1.000f}; // #9999A3

inline constexpr Color Accent          {0.040f, 0.518f, 1.000f, 1.000f}; // #0A84FF

// Slider (matches the macOS track: a dark rail with an accent fill and a
// white knob)
inline constexpr Color Track           {0.075f, 0.075f, 0.082f, 1.000f};
inline constexpr Color TrackBorder     {1.000f, 1.000f, 1.000f, 0.060f};
inline constexpr Color Knob            {1.000f, 1.000f, 1.000f, 1.000f};
inline constexpr Color KnobBorder      {0.000f, 0.000f, 0.000f, 0.260f};

// Bypass button: the light Aqua "rounded" bezel; accent + white text when on.
inline constexpr Color ButtonFill      {0.906f, 0.906f, 0.918f, 1.000f};
inline constexpr Color ButtonBorder    {0.000f, 0.000f, 0.000f, 0.180f};
inline constexpr Color ButtonText      {0.110f, 0.110f, 0.122f, 1.000f};

// Value field while typing (same fill the macOS field editor uses)
inline constexpr Color FieldEditFill   {0.170f, 0.170f, 0.190f, 1.000f};

// Gain-reduction meter
inline constexpr Color MeterBackground {0.050f, 0.050f, 0.060f, 1.000f};
inline constexpr Color MeterBorder     {1.000f, 1.000f, 1.000f, 0.120f};
inline constexpr Color MeterTick       {1.000f, 1.000f, 1.000f, 0.180f};
inline constexpr Color MeterGreen      {0.240f, 0.820f, 0.480f, 1.000f};
inline constexpr Color MeterAmber      {0.960f, 0.780f, 0.250f, 1.000f};
inline constexpr Color MeterRed        {0.940f, 0.330f, 0.300f, 1.000f};

//------------------------------------------------------------------------
// Type scale: points on macOS, pixels (at 96 dpi) on Windows.
// Each platform uses its own system UI face: SF on macOS, Segoe UI on Windows.
//------------------------------------------------------------------------
inline constexpr float TitleSize    = 13.0f;
inline constexpr float CreditSize   = 10.0f;
inline constexpr float SubtitleSize = 9.5f;
inline constexpr float LabelSize    = 10.0f;
inline constexpr float ValueSize    = 10.0f;
inline constexpr float ButtonSize   = 11.0f;

//------------------------------------------------------------------------
// Layout (logical pixels; the editor has a fixed size)
//------------------------------------------------------------------------
inline constexpr int EditorWidth  = 380;
inline constexpr int EditorHeight = 240;
inline constexpr int Margin       = 16;
inline constexpr int ContentWidth = 348;

inline constexpr int TitleX = 16, TitleY = 12, TitleHeight = 18;
inline constexpr int CreditGap = 7, CreditHeight = 18;
inline constexpr int SubtitleX = 16, SubtitleY = 32;
inline constexpr int SubtitleWidth = 260, SubtitleHeight = 14;

inline constexpr int BypassX = 272, BypassY = 12;
inline constexpr int BypassWidth = 92, BypassHeight = 26, BypassRadius = 6;

inline constexpr int LabelX = 16, LabelWidth = 160, LabelHeight = 15;
inline constexpr int ValueX = 288, ValueWidth = 76, ValueHeight = 15;

inline constexpr int ThresholdLabelY = 66, ThresholdSliderY = 84;
inline constexpr int MakeUpLabelY = 120, MakeUpSliderY = 138;
inline constexpr int GainLabelY = 176, GainValueX = 268, GainValueWidth = 96;

inline constexpr int SliderX = 16, SliderWidth = 348, SliderHeight = 22;
inline constexpr int SliderTrackHeight = 6, SliderKnobDiameter = 16;

inline constexpr int MeterX = 16, MeterY = 196;
inline constexpr int MeterWidth = 348, MeterHeight = 26, MeterRadius = 4;
inline constexpr float MeterScaleDb = 24.0f;
inline constexpr float MeterBypassedAlpha = 0.35f;

} // namespace Theme
} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
