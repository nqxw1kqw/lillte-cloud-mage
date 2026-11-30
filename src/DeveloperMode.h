#pragma once
#include "Config.h"
class Input;

// Thiết lập thử chỉ sống trong phiên chạy, không ghi đè Config.h.
class DeveloperMode
{
public:
    struct Settings
    {
        bool autoTime=true, galaxy=true, fog=true, scenery=Config::CLOUD_DECOR_ENABLED, islands=true;
        bool butterflies=true, rare=true, pause=false, preview=false, collisions=false;
        bool preferFps=Config::Effects::PREFER_FPS, postProcess=Config::Effects::POST_PROCESS;
        bool optimizeSky=Config::Effects::OPTIMIZE_SKY;
        float hour=23, clouds=Config::SKY_CLOUD_COVERAGE, nightClouds=Config::SKY_NIGHT_CLOUD_COVERAGE;
        float intensity=Config::SKY_GALAXY_INTENSITY, speed=Config::SKY_GALAXY_ROTATION_RATE;
        float size=Config::SKY_GALAXY_RADIUS, elevation=8, timeScale=1;
        int region=0, firstStair=Config::MOTH_STAIR, lastStair=Config::MOTH_LAST_STAIR;
        int mothCount=Config::MOTH_COUNT, stair=1, seed=42;
    };
    enum class Command { None, Step, Teleport, Regenerate, ButterflyPreset, Win, Fall, Fullscreen };
    enum class Kind { Toggle, Slider, Choice, Button };
    enum class Item { AutoTime, Hour, Clouds, NightClouds, Galaxy, Intensity, Speed, Size, Elevation,
        Fog, Scenery, Islands, Butterflies, Region, FirstStair, LastStair, Rare, MothCount, Preview, Day, Sunset, Night,
        ButterflyPreset, Pause, TimeScale, Collisions, Stair, Teleport, Seed, Regenerate, Step, Win, Fall, Defaults, Fullscreen,
        PreferFps, PostProcess, OptimizeSky };
    struct Row { const wchar_t* label; Item item; Kind kind; float min=0, max=1; };
    Command update(const Input& input, float dt);
    bool open() const { return open_; }
    bool enabled() const { return enabled_; }
    int tab() const { return tab_; }
    int focusedRow() const { return focus_; }
    int hoveredRow() const { return hover_; }
    int draggingRow() const { return dragging_; }
    const wchar_t* feedback() const { return feedback_; }
    const wchar_t* description() const;
    void setFullscreen(bool fullscreen) { fullscreen_=fullscreen; }
    void setPreviewHour(float hour) { enabled_=true;settings_.autoTime=false;settings_.hour=hour; }
    void setPreviewStart(int stair,float hour) { setPreviewHour(hour);settings_.stair=stair; }
    void openTesting() { enabled_=true;open_=true;tab_=2;focus_=0;hover_=-1;dragging_=-1; }
    int rowCount() const;
    Row row(int index) const;
    float value(Item item) const;
    const Settings& settings() const { return settings_; }
    double effectTime(double time) const { return time+previewOffset_; }
    const wchar_t* regionLabel() const;
private:
    Command change(Item item, float value);
    Settings settings_{};
    bool open_=false, enabled_=false;
    bool fullscreen_=false;
    int tab_=0, dragging_=-1;
    int focus_=0,hover_=-1;
    const wchar_t* feedback_=L"Chọn một mục để điều chỉnh";
    double previewOffset_=0;
    mutable wchar_t regionText_[64]{};
};
