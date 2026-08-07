#pragma once

#include <cstdint>

// Identifies which on-screen button a touch point falls within. hitTest()
// and render() share the same geometry, so a button's ID here always
// corresponds to what render() drew.
enum class ButtonId {
    None,
    Increase,       // target servings +1
    Decrease,       // target servings -1
    DetergentOnly,  // dispense detergent only, up to target
    SoftenerOnly,   // dispense softener only, up to target
    Measure,        // dispense detergent then softener, up to target
};

// Current dispensing phase. Drives which pump main.cpp should drive and
// which button/gauge gets highlighted on screen.
enum class DispenseState {
    Idle,
    Detergent,
    Softener,
    MeasureStep1,  // Measure flow: detergent phase
    MeasureStep2,  // Measure flow: softener phase
};

// Everything render() needs to draw one frame. main.cpp owns all business
// logic (scale reading, pump control, serving->gram lookup); this struct is
// the only thing it hands to the display.
struct DisplayState {
    float targetServings = 0.1f;  // cups, 0.1-1.0 in 0.1 steps
    float measuredDetergentG = 0.0f;
    float measuredSoftenerG = 0.0f;
    float targetDetergentG = 0.0f;
    float targetSoftenerG = 0.0f;
    DispenseState dispenseState = DispenseState::Idle;
};

// Owns the round-panel layout: button shapes, gauge arcs, and hit regions.
// main.cpp never deals with pixel coordinates directly.
class DispenserDisplay {
public:
    void begin();

    // Startup zero-calibration screen.
    void showInit(int attempt, int maxAttempts);

    // Centered status/error text (e.g. "scale not found").
    void showMessage(const char* message);

    void render(const DisplayState& state);

    // touchX/touchY: raw coordinates from M5.Touch.getDetail(). Returns
    // which button, if any, contains that point.
    ButtonId hitTest(int touchX, int touchY) const;

private:
    struct Geometry {
        int cx;
        int cy;
        float r;
    };
    struct Point {
        int x;
        int y;
    };
    struct Rect {
        int x;
        int y;
        int w;
        int h;
    };

    static Geometry geometry();
    static Point pointAt(const Geometry& g, float angleDeg, float radiusPx);
    static Rect measureBandRect(const Geometry& g);

    static void fillRingSegment(const Geometry& g, float rInner, float rOuter,
                                 float angleStart, float angleEnd, int color);

    // radiusRatio/halfWRatio/halfHRatio are fractions of g.r, shared between
    // drawRoundedButton() and hitRoundedButton() so a button's drawn bounds
    // and its touch bounds always match.
    static bool hitRoundedButton(const Geometry& g, int touchX, int touchY, float angleCenter,
                                  float radiusRatio, float halfWRatio, float halfHRatio);

    void drawGaugeArc(const Geometry& g, float angleCenter, float measuredG, float targetG,
                       int color, bool counterClockwise) const;
    void drawRoundedButton(const Geometry& g, float angleCenter, float radiusRatio,
                            float halfWRatio, float halfHRatio, const char* label,
                            int idleColor, bool active) const;
    // Hit-tested the same way as drawRoundedButton (see hitRoundedButton), just
    // drawn as a triangle instead of a rounded rect.
    void drawTriangleButton(const Geometry& g, float angleCenter, float radiusRatio,
                             float halfWRatio, float halfHRatio, bool pointingUp,
                             int color) const;
    void drawMeasureBand(const Geometry& g, bool active) const;
};
