#pragma once

#include "Config.h"
#include <array>

// Nhạc Dream Core dùng cùng tiến độ chuyển world, không chạy trở lại sau bậc 40.
class ButterflyAudio
{
public:
    ButterflyAudio() = default;
    ~ButterflyAudio();
    ButterflyAudio(const ButterflyAudio&) = delete;
    ButterflyAudio& operator=(const ButterflyAudio&) = delete;
    bool load();
    void update(float dt, float journeyAmount, int supportCloud, bool active);
    void reset();
    bool ready() const { return ready_; }
    int errorCount() const { return errorCount_; }

private:
    struct Layer { int handle = -1, volume = -1; bool playing = false; };
    std::array<Layer, Config::ButterflySound::FILES.size()> layers_{};
    bool ready_ = false;
    float gain_ = 0;
    int errorCount_ = 0;
    bool check(int result);
    void shutdown();
};
