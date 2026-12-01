#pragma once

#include "Config.h"
#include <array>

class Player;

// Chỉ nghe chuyển trạng thái thật; không thêm tín hiệu âm thanh vào bộ điều khiển.
class GameplayAudio
{
public:
    GameplayAudio() = default;
    ~GameplayAudio();
    GameplayAudio(const GameplayAudio&) = delete;
    GameplayAudio& operator=(const GameplayAudio&) = delete;
    bool load();
    void observe(const Player& before, const Player& after, float oceanAmount, bool active);
    void setActive(bool active);
    void reset();
    bool ready() const { return ready_; }
    int errorCount() const { return errorCount_; }

private:
    enum class Cue : size_t { Jump, DoubleJump, Land };
    struct Sound { int handle = -1, volume = -1; bool playing = false; };
    std::array<Sound, Config::GameplaySound::FILES.size()> sounds_{};
    std::array<unsigned, Config::GameplaySound::FILES.size()> playCounts_{};
    bool ready_ = false, active_ = false;
    int errorCount_ = 0;
    bool check(int result);
    void play(Cue cue, float oceanAmount);
    void shutdown();
};
