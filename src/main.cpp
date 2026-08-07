#include <M5Unified.h>
#include <UNIT_SCALES.h>
#include <cmath>

#include <algorithm>

#include "DispenserDisplay.h"

namespace {

// Mini Scales Unit (HX711) on the Grove port: G10=SDA, G11=SCL.
constexpr int kScaleSDA = 10;
constexpr int kScaleSCL = 11;

// Pump control pins: HIGH = ON. Mutually exclusive (current draw limit).
constexpr int kDetergentPumpPin = 3;
constexpr int kSoftenerPumpPin = 4;

UNIT_SCALES scale;
bool scaleReady = false;

// Startup zero-calibration: retry until the reading settles below this
// threshold, or give up after kZeroMaxAttempts and continue anyway.
constexpr int kZeroMaxAttempts = 10;
constexpr uint32_t kZeroRetryDelayMs = 500;
constexpr float kZeroThresholdG = 1.0f;

DispenserDisplay display;

// Target is 0.1-1.0 cups in 0.1 steps, tracked internally as an integer
// tenths-count (1-10) so it can index straight into the lookup tables below.
constexpr int kMinStep = 1;   // 0.1 cups
constexpr int kMaxStep = 10;  // 1.0 cups

// TODO: replace with the real 杯(cup)->g lookup tables. Index = tenths of a
// cup, e.g. kDetergentTableG[3] is the grams for a target of 0.3 cups.
constexpr float kDetergentTableG[kMaxStep + 1] = {0, 5, 8, 10, 15, 20, 23, 26, 30, 35, 40};
constexpr float kSoftenerTableG[kMaxStep + 1] = {0, 5, 8, 10, 15, 20, 23, 26, 30, 35, 40};

int targetStep = kMinStep;
DispenseState dispenseState = DispenseState::Idle;
float measuredDetergentG = 0.0f;
float measuredSoftenerG = 0.0f;
float phaseBaselineG = 0.0f;  // scale reading at the start of the current phase

float targetDetergentG() { return kDetergentTableG[targetStep]; }
float targetSoftenerG() { return kSoftenerTableG[targetStep]; }
float targetCups() { return targetStep * 0.1f; }

void calibrateZero() {
    for (int attempt = 1; attempt <= kZeroMaxAttempts; ++attempt) {
        display.showInit(attempt, kZeroMaxAttempts);
        scale.setOffset();
        M5.delay(kZeroRetryDelayMs);
        if (fabsf(scale.getWeight()) < kZeroThresholdG) break;
    }
}

// Assumes the cup is empty when a phase starts: from then on, scale weight
// increase == amount dispensed in that phase.
void startPhase(DispenseState newState, float currentWeight) {
    dispenseState = newState;
    phaseBaselineG = currentWeight;
    measuredDetergentG = 0.0f;
    measuredSoftenerG = 0.0f;
}

}  // namespace

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);

    pinMode(kDetergentPumpPin, OUTPUT);
    pinMode(kSoftenerPumpPin, OUTPUT);
    digitalWrite(kDetergentPumpPin, LOW);
    digitalWrite(kSoftenerPumpPin, LOW);

    display.begin();

    scaleReady = scale.begin(&Wire, kScaleSDA, kScaleSCL, DEVICE_DEFAULT_ADDR);
    if (scaleReady) {
        calibrateZero();
    }
}

void loop() {
    M5.update();

    if (!scaleReady) {
        scaleReady = scale.begin(&Wire, kScaleSDA, kScaleSCL, DEVICE_DEFAULT_ADDR);
        if (scaleReady) {
            calibrateZero();
        } else {
            display.showMessage("scale not found");
            M5.delay(100);
            return;
        }
    }

    const float weight = scale.getWeight();
    const auto touch = M5.Touch.getDetail();

    // Buttons only take new input while idle: a dispense in progress must
    // finish (or the target being adjusted mid-run would be confusing).
    if (dispenseState == DispenseState::Idle && touch.wasPressed()) {
        switch (display.hitTest(touch.x, touch.y)) {
            case ButtonId::Increase:
                targetStep = std::min(targetStep + 1, kMaxStep);
                break;
            case ButtonId::Decrease:
                targetStep = std::max(targetStep - 1, kMinStep);
                break;
            case ButtonId::DetergentOnly:
                startPhase(DispenseState::Detergent, weight);
                break;
            case ButtonId::SoftenerOnly:
                startPhase(DispenseState::Softener, weight);
                break;
            case ButtonId::Measure:
                startPhase(DispenseState::MeasureStep1, weight);
                break;
            case ButtonId::None:
                break;
        }
    }

    bool detergentPumpOn = false;
    bool softenerPumpOn = false;

    switch (dispenseState) {
        case DispenseState::Detergent:
            measuredDetergentG = weight - phaseBaselineG;
            if (measuredDetergentG < targetDetergentG()) {
                detergentPumpOn = true;
            } else {
                dispenseState = DispenseState::Idle;
            }
            break;
        case DispenseState::Softener:
            measuredSoftenerG = weight - phaseBaselineG;
            if (measuredSoftenerG < targetSoftenerG()) {
                softenerPumpOn = true;
            } else {
                dispenseState = DispenseState::Idle;
            }
            break;
        case DispenseState::MeasureStep1:
            measuredDetergentG = weight - phaseBaselineG;
            if (measuredDetergentG < targetDetergentG()) {
                detergentPumpOn = true;
            } else {
                phaseBaselineG = weight;  // hand off to the softener phase
                dispenseState = DispenseState::MeasureStep2;
            }
            break;
        case DispenseState::MeasureStep2:
            measuredSoftenerG = weight - phaseBaselineG;
            if (measuredSoftenerG < targetSoftenerG()) {
                softenerPumpOn = true;
            } else {
                dispenseState = DispenseState::Idle;
            }
            break;
        case DispenseState::Idle:
            break;
    }

    digitalWrite(kDetergentPumpPin, detergentPumpOn ? HIGH : LOW);
    digitalWrite(kSoftenerPumpPin, softenerPumpOn ? HIGH : LOW);

    DisplayState state;
    state.targetServings = targetCups();
    state.measuredDetergentG = measuredDetergentG;
    state.measuredSoftenerG = measuredSoftenerG;
    state.targetDetergentG = targetDetergentG();
    state.targetSoftenerG = targetSoftenerG();
    state.dispenseState = dispenseState;
    display.render(state);

    M5.delay(100);
}
