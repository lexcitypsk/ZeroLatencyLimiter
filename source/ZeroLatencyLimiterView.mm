#import <Cocoa/Cocoa.h>
#include "ZeroLatencyLimiterView.h"
#include "ZeroLatencyLimiterIDs.h"
#include "ZeroLatencyLimiterTheme.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace Steinberg::Vst::ZeroLatencyLimiter;

// Shared design tokens -> AppKit colour.
static NSColor* ZLIColor(Theme::Color c)
{
    return [NSColor colorWithSRGBRed:c.r green:c.g blue:c.b alpha:c.a];
}

//------------------------------------------------------------------------
// GR meter view
//------------------------------------------------------------------------
@interface ZLIGRMeterView : NSView
@property (nonatomic) float grDb;
@end

@implementation ZLIGRMeterView

- (BOOL)isFlipped { return YES; }

- (void)setGrDb:(float)value
{
    _grDb = value;
    [self setNeedsDisplay:YES];
}

- (void)drawRect:(NSRect)dirtyRect
{
    const NSRect bounds = self.bounds;
    const CGFloat radius = Theme::MeterRadius;

    // Background
    NSBezierPath* background = [NSBezierPath bezierPathWithRoundedRect:bounds xRadius:radius yRadius:radius];
    [ZLIColor(Theme::MeterBackground) setFill];
    [background fill];

    // Bar
    const CGFloat scaleDb = Theme::MeterScaleDb;
    CGFloat amount = -_grDb / scaleDb;
    amount = MAX(0.0, MIN(1.0, amount));

    if (amount > 0.001)
    {
        NSRect bar = NSInsetRect(bounds, 2.0, 2.0);
        bar.size.width *= amount;

        NSBezierPath* clip = [NSBezierPath bezierPathWithRoundedRect:bar xRadius:2.5 yRadius:2.5];
        [clip addClip];

        NSGradient* gradient = [[NSGradient alloc] initWithColors:@[
            ZLIColor(Theme::MeterGreen),
            ZLIColor(Theme::MeterAmber),
            ZLIColor(Theme::MeterRed)
        ]];
        [gradient drawInRect:bar angle:0.0];
    }

    // Scale ticks (6 / 12 / 18 dB)
    [ZLIColor(Theme::MeterTick) setFill];
    for (int db = 6; db < (int)Theme::MeterScaleDb; db += 6)
    {
        CGFloat x = bounds.size.width * ((CGFloat)db / scaleDb);
        NSRectFill(NSMakeRect(x, 3.0, 1.0, bounds.size.height - 6.0));
    }

    // Border
    [ZLIColor(Theme::MeterBorder) setStroke];
    [background setLineWidth:1.0];
    [background stroke];
}

@end

//------------------------------------------------------------------------
// Numeric value label: a click turns it into a text field so an exact value
// can be typed. Return commits, Escape cancels, clicking elsewhere commits.
//------------------------------------------------------------------------
@interface ZLIValueField : NSTextField
@end

@implementation ZLIValueField

- (void)mouseDown:(NSEvent*)event
{
    (void)event;

    [self setEditable:YES];
    [self setSelectable:YES];
    [self setDrawsBackground:YES];
    [self setBackgroundColor:ZLIColor(Theme::FieldEditFill)];
    [self setFocusRingType:NSFocusRingTypeNone];

    if ([[self window] makeFirstResponder:self])
    {
        // Preselect the old value so typing replaces it.
        NSText* editor = [self currentEditor];
        [editor selectAll:nil];
    }
}

@end

//------------------------------------------------------------------------
// Slider with keyboard support: click it once, then the arrow keys nudge the
// value by 0.1 (up/right = more, down/left = less).
//------------------------------------------------------------------------
@interface ZLIArrowSlider : NSSlider
@end

@implementation ZLIArrowSlider

- (BOOL)acceptsFirstResponder { return YES; }

- (void)mouseDown:(NSEvent*)event
{
    [[self window] makeFirstResponder:self];
    [super mouseDown:event];
}

- (void)keyDown:(NSEvent*)event
{
    NSString* key = [event charactersIgnoringModifiers];
    if ([key length] == 1)
    {
        const unichar c = [key characterAtIndex:0];
        double delta = 0.0;
        if (c == NSUpArrowFunctionKey || c == NSRightArrowFunctionKey)
            delta = 0.1;
        else if (c == NSDownArrowFunctionKey || c == NSLeftArrowFunctionKey)
            delta = -0.1;

        if (delta != 0.0)
        {
            double value = [self doubleValue] + delta;
            value = MIN(MAX(value, [self minValue]), [self maxValue]);
            [self setDoubleValue:value];
            [self sendAction:[self action] to:[self target]];
            return;
        }
    }
    [super keyDown:event];
}

@end

//------------------------------------------------------------------------
// Main editor view
//------------------------------------------------------------------------
@interface ZLIMainView : NSView <NSTextFieldDelegate>
{
    NSButton* bypassButton;
    ZLIArrowSlider* threshSlider;
    ZLIArrowSlider* makeUpSlider;
    ZLIValueField* threshValue;
    ZLIValueField* makeUpValue;
    NSTextField* grValue;
    ZLIGRMeterView* grMeter;
    EditController* controller;
    NSTimer* refreshTimer;
}
- (id)initWithFrame:(NSRect)frame controller:(EditController*)c;
- (NSTextField*)labelWithFrame:(NSRect)frame
                          text:(NSString*)text
                          size:(CGFloat)size
                        weight:(NSFontWeight)weight
                         color:(NSColor*)color;
- (ZLIValueField*)valueFieldWithFrame:(NSRect)frame text:(NSString*)text;
@end

@implementation ZLIMainView

- (id)initWithFrame:(NSRect)frame controller:(EditController*)c
{
    self = [super initWithFrame:frame];
    if (self)
    {
        controller = c;
        [self setWantsLayer:YES];
        self.layer.backgroundColor = [ZLIColor(Theme::Background) CGColor];

        // Title
        NSTextField* title = [self labelWithFrame:NSMakeRect(Theme::TitleX, Theme::TitleY, 240, Theme::TitleHeight)
                                            text:@"ZERO LATENCY LIMITER"
                                            size:Theme::TitleSize
                                           weight:NSFontWeightSemibold
                                            color:ZLIColor(Theme::TextPrimary)];
        [self addSubview:title];

        // Author credit, on the title line right after the name.
        const CGFloat titleWidth = [title.stringValue sizeWithAttributes:@{NSFontAttributeName: [title font]}].width;
        NSTextField* credit = [self labelWithFrame:NSMakeRect(Theme::TitleX + titleWidth + Theme::CreditGap, Theme::TitleY, 88, Theme::CreditHeight)
                                            text:@"by CDXXXVI"
                                            size:Theme::CreditSize
                                           weight:NSFontWeightMedium
                                            color:ZLIColor(Theme::TextMuted)];
        [self addSubview:credit];

        NSTextField* subtitle = [self labelWithFrame:NSMakeRect(Theme::SubtitleX, Theme::SubtitleY, Theme::SubtitleWidth, Theme::SubtitleHeight)
                                               text:@"NO LOOK-AHEAD · 0 SAMPLES LATENCY"
                                               size:Theme::SubtitleSize
                                              weight:NSFontWeightRegular
                                               color:ZLIColor(Theme::TextSubtle)];
        [self addSubview:subtitle];

        // Bypass
        bypassButton = [[NSButton alloc] initWithFrame:NSMakeRect(Theme::BypassX, Theme::BypassY, Theme::BypassWidth, Theme::BypassHeight)];
        [bypassButton setTitle:@"Bypass"];
        [bypassButton setButtonType:NSButtonTypePushOnPushOff];
        [bypassButton setBezelStyle:NSBezelStyleRounded];
        [bypassButton setFont:[NSFont systemFontOfSize:Theme::ButtonSize weight:NSFontWeightMedium]];
        [bypassButton setTarget:self];
        [bypassButton setAction:@selector(onBypass:)];
        [bypassButton setAccessibilityLabel:@"Bypass"];
        [self addSubview:bypassButton];

        // ---- Threshold --------------------------------------------------
        [self addSubview:[self labelWithFrame:NSMakeRect(Theme::LabelX, Theme::ThresholdLabelY, Theme::LabelWidth, Theme::LabelHeight)
                                        text:@"THRESHOLD"
                                        size:Theme::LabelSize
                                       weight:NSFontWeightSemibold
                                        color:ZLIColor(Theme::TextMuted)]];

        threshValue = [self valueFieldWithFrame:NSMakeRect(Theme::ValueX, Theme::ThresholdLabelY, Theme::ValueWidth, Theme::ValueHeight)
                                           text:@"-6.0 dB"];
        [threshValue setAccessibilityLabel:@"Threshold value, click to type"];
        [self addSubview:threshValue];

        threshSlider = [[ZLIArrowSlider alloc] initWithFrame:NSMakeRect(Theme::SliderX, Theme::ThresholdSliderY, Theme::SliderWidth, Theme::SliderHeight)];
        [threshSlider setMinValue:kThreshMinDb];
        [threshSlider setMaxValue:kThreshMaxDb];
        [threshSlider setDoubleValue:kThreshDefaultDb];
        [threshSlider setContinuous:YES];
        [threshSlider setTarget:self];
        [threshSlider setAction:@selector(onThresh:)];
        [threshSlider setAccessibilityLabel:@"Threshold"];
        [self addSubview:threshSlider];

        // ---- Make-up ----------------------------------------------------
        [self addSubview:[self labelWithFrame:NSMakeRect(Theme::LabelX, Theme::MakeUpLabelY, Theme::LabelWidth, Theme::LabelHeight)
                                        text:@"MAKE-UP GAIN"
                                        size:Theme::LabelSize
                                       weight:NSFontWeightSemibold
                                        color:ZLIColor(Theme::TextMuted)]];

        makeUpValue = [self valueFieldWithFrame:NSMakeRect(Theme::ValueX, Theme::MakeUpLabelY, Theme::ValueWidth, Theme::ValueHeight)
                                           text:@"0.0 dB"];
        [makeUpValue setAccessibilityLabel:@"Make-up gain value, click to type"];
        [self addSubview:makeUpValue];

        makeUpSlider = [[ZLIArrowSlider alloc] initWithFrame:NSMakeRect(Theme::SliderX, Theme::MakeUpSliderY, Theme::SliderWidth, Theme::SliderHeight)];
        [makeUpSlider setMinValue:0.0];
        [makeUpSlider setMaxValue:kMakeUpMaxDb];
        [makeUpSlider setDoubleValue:0.0];
        [makeUpSlider setContinuous:YES];
        [makeUpSlider setTarget:self];
        [makeUpSlider setAction:@selector(onMakeUp:)];
        [makeUpSlider setAccessibilityLabel:@"Make-up gain"];
        [self addSubview:makeUpSlider];

        // ---- GR meter ---------------------------------------------------
        [self addSubview:[self labelWithFrame:NSMakeRect(Theme::LabelX, Theme::GainLabelY, Theme::LabelWidth + 40, Theme::LabelHeight)
                                        text:@"GAIN REDUCTION"
                                        size:Theme::LabelSize
                                       weight:NSFontWeightSemibold
                                        color:ZLIColor(Theme::TextMuted)]];

        grValue = [self labelWithFrame:NSMakeRect(Theme::GainValueX, Theme::GainLabelY, Theme::GainValueWidth, Theme::ValueHeight)
                                 text:@"0.0 dB"
                                 size:Theme::ValueSize
                                weight:NSFontWeightMedium
                                 color:ZLIColor(Theme::TextPrimary)];
        [grValue setAlignment:NSTextAlignmentRight];
        [self addSubview:grValue];

        grMeter = [[ZLIGRMeterView alloc] initWithFrame:NSMakeRect(Theme::MeterX, Theme::MeterY, Theme::MeterWidth, Theme::MeterHeight)];
        [grMeter setAccessibilityLabel:@"Gain reduction meter"];
        [self addSubview:grMeter];

        [self syncFromController];
    }
    return self;
}

- (NSTextField*)labelWithFrame:(NSRect)frame
                          text:(NSString*)text
                          size:(CGFloat)size
                        weight:(NSFontWeight)weight
                         color:(NSColor*)color
{
    NSTextField* field = [[NSTextField alloc] initWithFrame:frame];
    [field setStringValue:text];
    [field setBezeled:NO];
    [field setDrawsBackground:NO];
    [field setEditable:NO];
    [field setSelectable:NO];
    [field setFont:[NSFont systemFontOfSize:size weight:weight]];
    [field setTextColor:color];
    return field;
}

- (ZLIValueField*)valueFieldWithFrame:(NSRect)frame
                                 text:(NSString*)text
{
    ZLIValueField* field = [[ZLIValueField alloc] initWithFrame:frame];
    [field setStringValue:text];
    [field setBezeled:NO];
    [field setDrawsBackground:NO];
    [field setEditable:NO];
    [field setSelectable:NO];
    [field setFocusRingType:NSFocusRingTypeNone];
    [field setFont:[NSFont systemFontOfSize:Theme::ValueSize weight:NSFontWeightMedium]];
    [field setTextColor:ZLIColor(Theme::TextPrimary)];
    [field setAlignment:NSTextAlignmentRight];
    [field setDelegate:self];
    return field;
}

// Parse "‑12.5", "-12,5", "-12.5 dB" and similar; rejects trailing junk.
static BOOL ZLIParseValue(NSString* text, double* outValue)
{
    NSString* cleaned = [text stringByReplacingOccurrencesOfString:@"\u2212" withString:@"-"];
    cleaned = [cleaned stringByReplacingOccurrencesOfString:@"," withString:@"."];
    cleaned = [cleaned stringByReplacingOccurrencesOfString:@"dB" withString:@""];
    cleaned = [cleaned stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if ([cleaned length] == 0)
        return NO;

    NSScanner* scanner = [NSScanner scannerWithString:cleaned];
    double value = 0.0;
    if (![scanner scanDouble:&value] || ![scanner isAtEnd])
        return NO;

    *outValue = value;
    return YES;
}

// The field editor ends the session; commit the typed value (or revert when
// the text was not a number) and restore the label look.
- (void)controlTextDidEndEditing:(NSNotification*)notification
{
    ZLIValueField* field = (ZLIValueField*)[notification object];

    double value = 0.0;
    const BOOL parsed = ZLIParseValue([field stringValue], &value);

    if (field == threshValue)
    {
        value = parsed ? MIN(MAX(value, kThreshMinDb), kThreshMaxDb) : [threshSlider doubleValue];
        [threshSlider setDoubleValue:value];
        [self onThresh:threshSlider];
    }
    else if (field == makeUpValue)
    {
        value = parsed ? MIN(MAX(value, 0.0), kMakeUpMaxDb) : [makeUpSlider doubleValue];
        [makeUpSlider setDoubleValue:value];
        [self onMakeUp:makeUpSlider];
    }

    [field setEditable:NO];
    [field setSelectable:NO];
    [field setDrawsBackground:NO];
}

- (BOOL)control:(NSControl*)control textView:(NSTextView*)textView doCommandBySelector:(SEL)command
{
    if (command == @selector(cancelOperation:))
    {
        // Escape: drop the typed text, keep the committed value.
        NSTextField* field = (NSTextField*)control;
        [control abortEditing];
        [field setEditable:NO];
        [field setSelectable:NO];
        [field setDrawsBackground:NO];
        [[control window] makeFirstResponder:nil];
        return YES;
    }
    return NO;
}

- (BOOL)isFlipped { return YES; }

//------------------------------------------------------------------------
- (void)viewDidMoveToWindow
{
    [super viewDidMoveToWindow];
    if (self.window)
        [self startTimer];
    else
        [self stopTimer];
}

- (void)startTimer
{
    [self stopTimer];
    refreshTimer = [NSTimer timerWithTimeInterval:(1.0 / 30.0)
                                           target:self
                                         selector:@selector(refresh:)
                                         userInfo:nil
                                          repeats:YES];
    // Common modes so the meter keeps moving while a slider is dragged.
    [[NSRunLoop currentRunLoop] addTimer:refreshTimer forMode:NSRunLoopCommonModes];
}

- (void)stopTimer
{
    [refreshTimer invalidate];
    refreshTimer = nil;
}

- (void)dealloc
{
    [self stopTimer];
}

//------------------------------------------------------------------------
- (void)syncFromController
{
    if (!controller)
        return;

    const double threshNorm = controller->getParamNormalized(kThreshId);
    const double makeUpNorm = controller->getParamNormalized(kMakeUpId);
    const double bypassNorm = controller->getParamNormalized(kBypassId);

    const double threshDb = kThreshMinDb + (kThreshMaxDb - kThreshMinDb) * threshNorm;
    const double makeUpDb = kMakeUpMaxDb * makeUpNorm;

    [threshSlider setDoubleValue:threshDb];
    [threshValue setStringValue:[NSString stringWithFormat:@"%.1f dB", threshDb]];
    [makeUpSlider setDoubleValue:makeUpDb];
    [makeUpValue setStringValue:[NSString stringWithFormat:@"%.1f dB", makeUpDb]];
    [bypassButton setState:(bypassNorm >= 0.5 ? NSControlStateValueOn : NSControlStateValueOff)];
}

- (void)refresh:(NSTimer*)timer
{
    if (!controller)
        return;

    // Follow host automation, but don't fight the user while dragging.
    if (![threshSlider isHighlighted])
    {
        const double threshNorm = controller->getParamNormalized(kThreshId);
        const double threshDb = kThreshMinDb + (kThreshMaxDb - kThreshMinDb) * threshNorm;
        if (fabs([threshSlider doubleValue] - threshDb) > 0.05)
        {
            [threshSlider setDoubleValue:threshDb];
            // Don't overwrite what the user is typing.
            if (![threshValue currentEditor])
                [threshValue setStringValue:[NSString stringWithFormat:@"%.1f dB", threshDb]];
        }
    }

    if (![makeUpSlider isHighlighted])
    {
        const double makeUpNorm = controller->getParamNormalized(kMakeUpId);
        const double makeUpDb = kMakeUpMaxDb * makeUpNorm;
        if (fabs([makeUpSlider doubleValue] - makeUpDb) > 0.05)
        {
            [makeUpSlider setDoubleValue:makeUpDb];
            if (![makeUpValue currentEditor])
                [makeUpValue setStringValue:[NSString stringWithFormat:@"%.1f dB", makeUpDb]];
        }
    }

    const double bypassNorm = controller->getParamNormalized(kBypassId);
    [bypassButton setState:(bypassNorm >= 0.5 ? NSControlStateValueOn : NSControlStateValueOff)];

    float grDb = ZeroLatencyLimiter::grMeterDb().load(std::memory_order_relaxed);
    if (grDb > 0.0f)
        grDb = 0.0f;
    if (grDb < -60.0f)
        grDb = -60.0f;

    [grMeter setGrDb:grDb];
    if (grDb < -0.05f)
        [grValue setStringValue:[NSString stringWithFormat:@"%.1f dB", grDb]];
    else
        [grValue setStringValue:@"0.0 dB"];

    // Dim the meter while bypassed.
    [grMeter setAlphaValue:(bypassNorm >= 0.5 ? 0.35 : 1.0)];
}

//------------------------------------------------------------------------
- (void)onBypass:(id)sender
{
    if (!controller)
        return;
    const float value = ([sender state] == NSControlStateValueOn) ? 1.0f : 0.0f;
    controller->beginEdit(kBypassId);
    controller->setParamNormalized(kBypassId, value);
    controller->performEdit(kBypassId, value);
    controller->endEdit(kBypassId);
}

- (void)onThresh:(id)sender
{
    if (!controller)
        return;
    const double db = [sender doubleValue];
    const float norm = (float)((db - kThreshMinDb) / (kThreshMaxDb - kThreshMinDb));
    controller->beginEdit(kThreshId);
    controller->setParamNormalized(kThreshId, norm);
    controller->performEdit(kThreshId, norm);
    controller->endEdit(kThreshId);
    [threshValue setStringValue:[NSString stringWithFormat:@"%.1f dB", db]];
}

- (void)onMakeUp:(id)sender
{
    if (!controller)
        return;
    const double db = [sender doubleValue];
    const float norm = (float)(db / kMakeUpMaxDb);
    controller->beginEdit(kMakeUpId);
    controller->setParamNormalized(kMakeUpId, norm);
    controller->performEdit(kMakeUpId, norm);
    controller->endEdit(kMakeUpId);
    [makeUpValue setStringValue:[NSString stringWithFormat:@"%.1f dB", db]];
}

@end

//------------------------------------------------------------------------
namespace Steinberg {
namespace Vst {
namespace ZeroLatencyLimiter {

LimiterView::LimiterView(EditController* pController)
    : fController(pController)
    , fNativeView(nullptr)
    , fFrame(nullptr)
    , fRefCount(1)
{
}

LimiterView::~LimiterView()
{
    removed();
}

tresult PLUGIN_API LimiterView::isPlatformTypeSupported(FIDString type)
{
    return (type && strcmp(type, kPlatformTypeNSView) == 0) ? kResultTrue : kResultFalse;
}

tresult PLUGIN_API LimiterView::attached(void* parent, FIDString type)
{
    if (!parent || !type || strcmp(type, kPlatformTypeNSView) != 0)
        return kResultFalse;

    if (fNativeView)
        removed();

    NSView* parentView = (__bridge NSView*)parent;
    NSRect frame = [parentView bounds];
    if (frame.size.width < 1.0 || frame.size.height < 1.0)
        frame = NSMakeRect(0, 0, Theme::EditorWidth, Theme::EditorHeight);

    ZLIMainView* view = [[ZLIMainView alloc] initWithFrame:frame controller:fController];
    [view setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
    [parentView addSubview:view];

    // Transfer ownership to the C++ object (released in removed()).
    fNativeView = (__bridge_retained void*)view;
    return kResultTrue;
}

tresult PLUGIN_API LimiterView::removed()
{
    if (fNativeView)
    {
        NSView* view = (__bridge_transfer NSView*)fNativeView;
        fNativeView = nullptr;
        [view removeFromSuperview];
    }
    return kResultTrue;
}

tresult PLUGIN_API LimiterView::getSize(ViewRect* size)
{
    if (!size)
        return kResultFalse;
    size->left = 0;
    size->top = 0;
    size->right = Theme::EditorWidth;
    size->bottom = Theme::EditorHeight;
    return kResultTrue;
}

tresult PLUGIN_API LimiterView::onSize(ViewRect* newSize)
{
    if (fNativeView && newSize)
    {
        NSView* view = (__bridge NSView*)fNativeView;
        [view setFrame:NSMakeRect(0, 0, newSize->right - newSize->left, newSize->bottom - newSize->top)];
        return kResultTrue;
    }
    return kResultFalse;
}

tresult PLUGIN_API LimiterView::queryInterface(const TUID _iid, void** obj)
{
    if (!obj)
        return kResultFalse;

    if (memcmp(_iid, FUnknown::iid, sizeof(TUID)) == 0 ||
        memcmp(_iid, IPlugView::iid, sizeof(TUID)) == 0)
    {
        addRef();
        *obj = static_cast<IPlugView*>(this);
        return kResultTrue;
    }

    *obj = nullptr;
    return kResultFalse;
}

uint32 PLUGIN_API LimiterView::addRef()
{
    return ++fRefCount;
}

uint32 PLUGIN_API LimiterView::release()
{
    const uint32 count = --fRefCount;
    if (count == 0)
        delete this;
    return count;
}

} // namespace ZeroLatencyLimiter
} // namespace Vst
} // namespace Steinberg
