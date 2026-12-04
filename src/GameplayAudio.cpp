#include "GameplayAudio.h"
#include "DxLib.h"
#include "Player.h"
#include <algorithm>
#include <cmath>

GameplayAudio::~GameplayAudio() { shutdown(); }

bool GameplayAudio::check(int result)
{
    if (result != -1) return true;
    if (errorCount_++ == 0)
        OutputDebugStringW(L"Không phát được âm thao tác; game tiếp tục chạy.\n");
    return false;
}

bool GameplayAudio::load()
{
    shutdown();
    for (size_t i = 0; i < sounds_.size(); ++i)
    {
        auto& sound = sounds_[i];
        sound.handle = LoadSoundMem(Config::GameplaySound::FILES[i], 1);
        if (!check(sound.handle) || !check(ChangeVolumeSoundMem(0, sound.handle)))
        {
            shutdown();
            return false;
        }
        sound.volume = 0;
    }
    ready_ = true;
    return true;
}

void GameplayAudio::setActive(bool active)
{
    active_ = active;
    if (!ready_ || active) return;
    for (auto& sound : sounds_)
    {
        if (sound.playing && !check(StopSoundMem(sound.handle))) { shutdown(); return; }
        sound.playing = false;
    }
}

void GameplayAudio::play(Cue cue, float oceanAmount)
{
    if (!ready_ || !active_) return;
    const size_t index = static_cast<size_t>(cue);
    auto& sound = sounds_[index];
    const float gain = 1.0f - std::clamp(oceanAmount, 0.0f, 1.0f) * Config::GameplaySound::WATER_ATTENUATION;
    const int volume = static_cast<int>(std::lround(Config::GameplaySound::VOLUMES[index] * gain));
    if (volume != sound.volume)
    {
        if (!check(ChangeVolumeSoundMem(volume, sound.handle))) { shutdown(); return; }
        sound.volume = volume;
    }
    if (!check(PlaySoundMem(sound.handle, DX_PLAYTYPE_BACK, TRUE))) { shutdown(); return; }
    sound.playing = true;
    ++playCounts_[index];
}

void GameplayAudio::observe(const Player& before, const Player& after, float oceanAmount, bool active)
{
    setActive(active);
    if (!ready_ || !active_) return;
    const bool landed = !before.grounded() && after.grounded() && after.motion() == Player::Motion::Land;
    const bool bounced = !before.grounded() && after.motion() == Player::Motion::Bounce &&
        (before.motion() != Player::Motion::Bounce || after.motionTime() < before.motionTime());
    const bool launched=after.springFlight() && (!before.springFlight() || before.courseCloud()!=after.courseCloud());
    if (landed || bounced || launched) play(Cue::Land, oceanAmount);
    else if (before.grounded() && !after.grounded() && after.motion() == Player::Motion::Jump)
        play(Cue::Jump, oceanAmount);
    else if (before.canDoubleJump() && !after.canDoubleJump() && !after.grounded() && after.motion() == Player::Motion::Fly)
        play(Cue::DoubleJump, oceanAmount);
}

void GameplayAudio::reset()
{
    setActive(false);
    playCounts_.fill(0);
    for (auto& sound : sounds_)
    {
        if (sound.handle == -1) continue;
        if (!check(ChangeVolumeSoundMem(0, sound.handle)) || !check(SetSoundCurrentTime(0, sound.handle)))
        { shutdown(); return; }
        sound.volume = 0;
    }
}

void GameplayAudio::shutdown()
{
    for (auto& sound : sounds_)
    {
        if (sound.handle != -1) check(DeleteSoundMem(sound.handle));
        sound = {};
    }
    playCounts_.fill(0);
    ready_ = false;
    active_ = false;
}
