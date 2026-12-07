// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace miniscratch
{

// Per-sample portablism Battle Crossfader combining Mixxx's curve math with
// SC500 (Cut-In Lag, Dual-Side Cut, Cut-Beat, Hamster) and Shinobi (Calibration, Fader Start).
class BattleCrossfader
{
public:
    enum class CurveMode
    {
        BattleCut = 0,     // Razor-sharp InnoFader cut-in curve
        ConstantPower = 1, // Smooth club blend (Mixxx EngineXfader const-power)
        Linear = 2
    };

    struct Config
    {
        CurveMode curveMode { CurveMode::BattleCut };
        float calMin { 0.01f };       // Calibrated physical left deadzone
        float calMax { 0.99f };       // Calibrated physical right deadzone
        float cutInLag { 0.015f };    // 0.005 (0.5% razor cut) .. 0.50 (linear crossfade)
        float declickMs { 1.5f };     // Raised-cosine click suppression time
        bool hamster { false };           // Reverse fader polarity
        bool mixMode { false };           // Pure 2-deck DJ Mix crossfade (constant-power blend -> linear at 0.50)
        bool deck1UseCrossfader { true }; // Deck 1 routing (Battle mode): true = XFADE, false = THRU (passthrough)
        bool cutBeat { false };           // Deck 2 routing (Battle mode): true = XFADE, false = THRU (passthrough)
        bool faderStart { false };        // Shinobi Fader Start: closed->open fires Deck 1 cue
    };

    struct SampleResult
    {
        float gainDeck1 { 1.0f };
        float gainDeck2 { 1.0f };
        bool faderStartTriggered { false };
    };

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void setConfig(const Config& cfg) noexcept;
    [[nodiscard]] const Config& getConfig() const noexcept { return config_; }

    // Set raw hardware crossfader position [0.0 .. 1.0]
    void setRawPosition(float rawPos01) noexcept;
    [[nodiscard]] float getRawPosition() const noexcept { return rawPos_; }
    [[nodiscard]] float getCalibratedPosition() const noexcept;

    // Interactive calibration helpers (Shinobi / SC500 wizard)
    void calibrateLeftEndpoint() noexcept;
    void calibrateRightEndpoint() noexcept;

    // Pure stateless curve evaluation (also used by UI oscilloscope!)
    void computeTargetGains(float calibratedPos01, float& outGain1, float& outGain2) const noexcept;

    // Per-sample de-clicked gain evaluation + Fader Start edge detection
    [[nodiscard]] SampleResult processSample() noexcept;

private:
    Config config_ {};
    double sampleRate_ { 48000.0 };
    float smoothingCoeff_ { 0.05f };

    float rawPos_ { 0.5f };
    float smoothGain1_ { 1.0f };
    float smoothGain2_ { 1.0f };
    bool deck1WasClosed_ { false };
};

} // namespace miniscratch
