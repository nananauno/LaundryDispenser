#include "DispenserDisplay.h"

#include <M5Unified.h>

#include <algorithm>
#include <cmath>

namespace {

// Upper-left/upper-right gauge arcs (measured detergent/softener weight).
constexpr float kGaugeHalfWidthDeg = 35.0f;
constexpr float kGaugeInnerRatio = 0.78f;
constexpr float kGaugeOuterRatio = 0.95f;
constexpr float kDetergentGaugeAngle = 300.0f;  // upper-left  (-60deg)
constexpr float kSoftenerGaugeAngle = 60.0f;    // upper-right

// Measured/target readout for each gauge, anchored inside the arc (radius <
// kGaugeInnerRatio). Both lines share one x (the anchor point); only the
// pixel y-offset separates them, so they stack vertically regardless of the
// gauge's angle.
constexpr float kGaugeLabelRadius = 0.55f;
constexpr float kGaugeLabelLineGapRatio = 0.09f;

// Lower-left/lower-right rounded-rect buttons (detergent-only/softener-only),
// sitting on top of the MEASURE band.
constexpr float kIngredientButtonCenterRatio = 0.55f;
constexpr float kIngredientButtonHalfW = 0.22f;
constexpr float kIngredientButtonHalfH = 0.14f;
constexpr float kDetergentButtonAngle = 240.0f;
constexpr float kSoftenerButtonAngle = 120.0f;

// Increase/decrease/number/unit are all stacked on the vertical axis
// straight up from center (angle 0). pointAt() maps a *negative* radius to
// "below center" (y = cy - radius), so a single angle constant covers the
// whole column and every position is just "how far up" as one number.
constexpr float kStepAxisAngle = 0.0f;
constexpr float kIncreaseRadius = 0.80f;      // "+": near the screen's top edge
constexpr float kTargetNumberRadius = 0.40f;  // big number
constexpr float kTargetUnitRadius = 0.20f;    // small "CUPS" unit, under the number
constexpr float kDecreaseRadius = -0.02f;     // "-": right at/just below center
constexpr float kStepperHalfW = 0.16f;
constexpr float kStepperHalfH = 0.11f;

constexpr float kButtonCornerRadius = 0.06f;

// MEASURE band: bottom slice of the screen, sized as a fraction of screen
// width/height (not tied to the circle radius) so it never overlaps the
// DET/SOFT buttons above it. Narrower than full width and lightly rounded,
// so a bit of the round panel's edge shows past the band's corners.
constexpr float kMeasureBandHeightRatio = 0.25f;
constexpr float kMeasureBandWidthRatio = 0.78f;
constexpr float kMeasureBandCornerRadius = 0.10f;  // fraction of g.r

constexpr int kColorBg = TFT_BLACK;
constexpr int kColorMeasureBandIdle = TFT_ORANGE;
constexpr int kColorMeasureBandActive = TFT_DARKGREY;  // dispensing: dimmed/busy look
constexpr int kColorStepper = TFT_WHITE;
constexpr int kColorButtonActive = TFT_DARKGREY;  // shared "dispensing" color for any button
constexpr int kColorGaugeBg = TFT_DARKGREY;       // gauge ring when there's no value yet
constexpr int kColorDetergent = TFT_SKYBLUE;      // pale light blue
constexpr int kColorSoftener = TFT_PINK;          // pale pink

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

}  // namespace

void DispenserDisplay::begin() { M5.Display.setTextDatum(textdatum_t::middle_center); }

DispenserDisplay::Geometry DispenserDisplay::geometry() {
    const int w = M5.Display.width();
    const int h = M5.Display.height();
    return {w / 2, h / 2, static_cast<float>(std::min(w, h)) / 2.0f};
}

// angleDeg: 0 = top (12 o'clock), increasing clockwise.
DispenserDisplay::Point DispenserDisplay::pointAt(const Geometry& g, float angleDeg,
                                                    float radiusPx) {
    const float rad = angleDeg * static_cast<float>(M_PI) / 180.0f;
    return {
        g.cx + static_cast<int>(std::lround(radiusPx * std::sin(rad))),
        g.cy - static_cast<int>(std::lround(radiusPx * std::cos(rad))),
    };
}

// Approximates an arc band as a strip of quads, using the same trig as
// hitTest() so drawing and touch detection always line up.
void DispenserDisplay::fillRingSegment(const Geometry& g, float rInner, float rOuter,
                                        float angleStart, float angleEnd, int color) {
    constexpr float kStepDeg = 4.0f;
    float a = angleStart;
    while (a < angleEnd) {
        const float aNext = std::min(a + kStepDeg, angleEnd);
        const Point i0 = pointAt(g, a, rInner);
        const Point o0 = pointAt(g, a, rOuter);
        const Point i1 = pointAt(g, aNext, rInner);
        const Point o1 = pointAt(g, aNext, rOuter);
        M5.Display.fillTriangle(i0.x, i0.y, o0.x, o0.y, o1.x, o1.y, color);
        M5.Display.fillTriangle(i0.x, i0.y, o1.x, o1.y, i1.x, i1.y, color);
        a = aNext;
    }
}

void DispenserDisplay::drawGaugeArc(const Geometry& g, float angleCenter, float measuredG,
                                     float targetG, int color, bool counterClockwise) const {
    const float rInner = kGaugeInnerRatio * g.r;
    const float rOuter = kGaugeOuterRatio * g.r;
    const float startAngle = angleCenter - kGaugeHalfWidthDeg;
    const float endAngle = angleCenter + kGaugeHalfWidthDeg;
    fillRingSegment(g, rInner, rOuter, startAngle, endAngle, kColorGaugeBg);

    const float ratio = targetG > 0.0f ? clamp01(measuredG / targetG) : 0.0f;
    if (ratio > 0.0f) {
        const float span = ratio * (endAngle - startAngle);
        // Both gauges anchor their empty end away from the top gap and fill
        // toward it, so growth reads as "upward" on both sides; that means
        // sweeping clockwise (increasing angle) on the left and counter-
        // clockwise (decreasing angle) on the right.
        if (counterClockwise) {
            fillRingSegment(g, rInner, rOuter, endAngle - span, endAngle, color);
        } else {
            fillRingSegment(g, rInner, rOuter, startAngle, startAngle + span, color);
        }
    }

    const Point anchor = pointAt(g, angleCenter, kGaugeLabelRadius * g.r);
    const int lineGap = static_cast<int>(kGaugeLabelLineGapRatio * g.r);

    M5.Display.setFont(&fonts::FreeSansBold9pt7b);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.drawString(String(static_cast<int>(measuredG)) + "g", anchor.x, anchor.y - lineGap);

    M5.Display.setTextColor(TFT_DARKGREY);
    M5.Display.drawString(String(static_cast<int>(targetG)) + "g", anchor.x, anchor.y + lineGap);
}

bool DispenserDisplay::hitRoundedButton(const Geometry& g, int touchX, int touchY,
                                         float angleCenter, float radiusRatio, float halfWRatio,
                                         float halfHRatio) {
    const Point center = pointAt(g, angleCenter, radiusRatio * g.r);
    const float halfW = halfWRatio * g.r;
    const float halfH = halfHRatio * g.r;
    return std::fabs(static_cast<float>(touchX - center.x)) <= halfW &&
           std::fabs(static_cast<float>(touchY - center.y)) <= halfH;
}

void DispenserDisplay::drawRoundedButton(const Geometry& g, float angleCenter, float radiusRatio,
                                          float halfWRatio, float halfHRatio, const char* label,
                                          int idleColor, bool active) const {
    const Point center = pointAt(g, angleCenter, radiusRatio * g.r);
    const int halfW = static_cast<int>(halfWRatio * g.r);
    const int halfH = static_cast<int>(halfHRatio * g.r);
    M5.Display.fillRoundRect(center.x - halfW, center.y - halfH, halfW * 2, halfH * 2,
                              static_cast<int>(kButtonCornerRadius * g.r),
                              active ? kColorButtonActive : idleColor);
    M5.Display.setFont(&fonts::FreeSansBold9pt7b);
    M5.Display.setTextColor(TFT_BLACK);
    M5.Display.drawString(label, center.x, center.y);
}

void DispenserDisplay::drawTriangleButton(const Geometry& g, float angleCenter, float radiusRatio,
                                           float halfWRatio, float halfHRatio, bool pointingUp,
                                           int color) const {
    const Point center = pointAt(g, angleCenter, radiusRatio * g.r);
    const int halfW = static_cast<int>(halfWRatio * g.r);
    const int halfH = static_cast<int>(halfHRatio * g.r);
    const int apexY = pointingUp ? center.y - halfH : center.y + halfH;
    const int baseY = pointingUp ? center.y + halfH : center.y - halfH;
    M5.Display.fillTriangle(center.x, apexY, center.x - halfW, baseY, center.x + halfW, baseY,
                             color);
}

DispenserDisplay::Rect DispenserDisplay::measureBandRect(const Geometry& g) {
    const int width = M5.Display.width();
    const int height = M5.Display.height();
    const int bandHeight = static_cast<int>(height * kMeasureBandHeightRatio);
    const int bandWidth = static_cast<int>(width * kMeasureBandWidthRatio);
    return {(width - bandWidth) / 2, height - bandHeight, bandWidth, bandHeight};
}

void DispenserDisplay::drawMeasureBand(const Geometry& g, bool active) const {
    const Rect band = measureBandRect(g);
    M5.Display.fillRoundRect(band.x, band.y, band.w, band.h,
                              static_cast<int>(kMeasureBandCornerRadius * g.r),
                              active ? kColorMeasureBandActive : kColorMeasureBandIdle);
    M5.Display.setFont(&fonts::FreeSansBold12pt7b);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.drawString(active ? "DISPENSING" : "MEASURE", g.cx, band.y + band.h / 2);
}

void DispenserDisplay::render(const DisplayState& state) {
    const Geometry g = geometry();

    M5.Display.startWrite();
    M5.Display.fillScreen(kColorBg);
    M5.Display.setTextDatum(textdatum_t::middle_center);

    const bool measuring = state.dispenseState == DispenseState::MeasureStep1 ||
                            state.dispenseState == DispenseState::MeasureStep2;
    drawMeasureBand(g, measuring);

    drawRoundedButton(g, kDetergentButtonAngle, kIngredientButtonCenterRatio,
                       kIngredientButtonHalfW, kIngredientButtonHalfH, "DET", kColorDetergent,
                       state.dispenseState == DispenseState::Detergent);
    drawRoundedButton(g, kSoftenerButtonAngle, kIngredientButtonCenterRatio,
                       kIngredientButtonHalfW, kIngredientButtonHalfH, "SOFT", kColorSoftener,
                       state.dispenseState == DispenseState::Softener);

    drawTriangleButton(g, kStepAxisAngle, kDecreaseRadius, kStepperHalfW, kStepperHalfH,
                        /*pointingUp=*/false, kColorStepper);
    drawTriangleButton(g, kStepAxisAngle, kIncreaseRadius, kStepperHalfW, kStepperHalfH,
                        /*pointingUp=*/true, kColorStepper);

    drawGaugeArc(g, kDetergentGaugeAngle, state.measuredDetergentG, state.targetDetergentG,
                 kColorDetergent, /*counterClockwise=*/false);
    drawGaugeArc(g, kSoftenerGaugeAngle, state.measuredSoftenerG, state.targetSoftenerG,
                 kColorSoftener, /*counterClockwise=*/true);

    const Point numberPos = pointAt(g, kStepAxisAngle, kTargetNumberRadius * g.r);
    M5.Display.setFont(&fonts::FreeSansBold24pt7b);
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.drawString(String(state.targetServings, 1), numberPos.x, numberPos.y);
    M5.Display.setTextSize(1);

    const Point unitPos = pointAt(g, kStepAxisAngle, kTargetUnitRadius * g.r);
    M5.Display.setFont(&fonts::FreeSansBold9pt7b);
    M5.Display.drawString("CUPS", unitPos.x, unitPos.y);

    M5.Display.endWrite();
}

void DispenserDisplay::showInit(int attempt, int maxAttempts) {
    const Geometry g = geometry();
    M5.Display.startWrite();
    M5.Display.fillScreen(kColorBg);
    M5.Display.setTextDatum(textdatum_t::middle_center);

    M5.Display.setFont(&fonts::FreeSansBold24pt7b);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.drawString("Init..", g.cx, g.cy - static_cast<int>(g.r / 2));

    M5.Display.setFont(&fonts::FreeSansBold12pt7b);
    M5.Display.setTextColor(TFT_DARKGREY);
    M5.Display.drawString(String(attempt) + " / " + String(maxAttempts), g.cx,
                           g.cy + static_cast<int>(g.r / 2));
    M5.Display.endWrite();
}

void DispenserDisplay::showMessage(const char* message) {
    const Geometry g = geometry();
    M5.Display.startWrite();
    M5.Display.fillScreen(kColorBg);
    M5.Display.setTextDatum(textdatum_t::middle_center);
    M5.Display.setFont(&fonts::FreeSans12pt7b);
    M5.Display.setTextColor(TFT_RED);
    M5.Display.drawString(message, g.cx, g.cy);
    M5.Display.endWrite();
}

ButtonId DispenserDisplay::hitTest(int touchX, int touchY) const {
    const Geometry g = geometry();
    const float dx = static_cast<float>(touchX - g.cx);
    const float dy = static_cast<float>(touchY - g.cy);
    const float dist = std::sqrt(dx * dx + dy * dy);
    if (dist > g.r) return ButtonId::None;

    if (hitRoundedButton(g, touchX, touchY, kStepAxisAngle, kIncreaseRadius, kStepperHalfW,
                          kStepperHalfH)) {
        return ButtonId::Increase;
    }
    if (hitRoundedButton(g, touchX, touchY, kStepAxisAngle, kDecreaseRadius, kStepperHalfW,
                          kStepperHalfH)) {
        return ButtonId::Decrease;
    }
    if (hitRoundedButton(g, touchX, touchY, kDetergentButtonAngle, kIngredientButtonCenterRatio,
                          kIngredientButtonHalfW, kIngredientButtonHalfH)) {
        return ButtonId::DetergentOnly;
    }
    if (hitRoundedButton(g, touchX, touchY, kSoftenerButtonAngle, kIngredientButtonCenterRatio,
                          kIngredientButtonHalfW, kIngredientButtonHalfH)) {
        return ButtonId::SoftenerOnly;
    }

    const Rect band = measureBandRect(g);
    if (touchX >= band.x && touchX <= band.x + band.w && touchY >= band.y) {
        return ButtonId::Measure;
    }

    return ButtonId::None;
}
