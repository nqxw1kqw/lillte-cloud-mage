#pragma once

#include "EnvironmentRegion.h"
#include <array>

// Âm thanh nạp một lần; vòng chơi chỉ đổi âm lượng và trạng thái phát.
class OceanAudio
{
public:
    ~OceanAudio();
    OceanAudio() = default;
    OceanAudio(const OceanAudio&) = delete;
    OceanAudio& operator=(const OceanAudio&) = delete;
    bool load();
    void update(float dt, const EnvironmentRegion::State& state, double worldTime, Vec3 cameraRight, bool active);
    void reset();
    bool ready() const { return ready_; }
    int errorCount() const { return errorCount_; }

private:
    struct Layer { int handle = -1, volume = -1, pan = 0; bool playing = false, cueStarted = false; };
    std::array<Layer, Config::OceanSound::FILES.size()> layers_{};
    bool ready_ = false;
    float gain_ = 0;
    int errorCount_ = 0;
    bool check(int result);
    void shutdown();
};
