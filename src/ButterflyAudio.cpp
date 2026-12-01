#include "ButterflyAudio.h"
#include "DxLib.h"
#include <algorithm>
#include <cmath>

ButterflyAudio::~ButterflyAudio() { shutdown(); }

bool ButterflyAudio::check(int result)
{
    if (result != -1) return true;
    if (errorCount_++ == 0)
        OutputDebugStringW(L"Âm miền bướm không khả dụng; game tiếp tục chạy.\n");
    return false;
}

bool ButterflyAudio::load()
{
    shutdown();
    for (size_t i = 0; i < layers_.size(); ++i)
    {
        auto& layer = layers_[i];
        layer.handle = LoadSoundMem(Config::ButterflySound::FILES[i], 1);
        if (!check(layer.handle) || !check(ChangeVolumeSoundMem(0, layer.handle)))
        {
            shutdown();
            return false;
        }
        layer.volume = 0;
    }
    ready_ = true;
    return true;
}

void ButterflyAudio::update(float dt, float journeyAmount, int supportCloud, bool active)
{
    if (!ready_) return;
    if (!active)
    {
        for (auto& layer : layers_)
        {
            if (layer.playing && !check(StopSoundMem(layer.handle))) { shutdown(); return; }
            layer.playing = false;
        }
        return;
    }
    // Không dùng nghịch đảo âm nước: rời đại dương ở bậc 40 không phải quay về miền bướm.
    const float target = supportCloud >= 0 && supportCloud < Config::Ocean::FIRST_STAIR - 1
        ? 1.0f - std::clamp(journeyAmount, 0.0f, 1.0f) : 0.0f;
    const float delta = std::clamp(dt, 0.0f, Config::MAX_DT) / Config::ButterflySound::FADE_SECONDS;
    gain_ += std::clamp(target - gain_, -delta, delta);
    for (size_t i = 0; i < layers_.size(); ++i)
    {
        auto& layer = layers_[i];
        // Giữ công suất tổng khi hai miền cùng phát, tránh hụt âm ở giữa chuyển cảnh.
        const int volume = static_cast<int>(std::lround(Config::ButterflySound::VOLUMES[i] * std::sqrt(gain_)));
        if (volume != layer.volume)
        {
            if (!check(ChangeVolumeSoundMem(volume, layer.handle))) { shutdown(); return; }
            layer.volume = volume;
        }
        if (volume > 0 && !layer.playing)
        {
            if (!check(PlaySoundMem(layer.handle, DX_PLAYTYPE_LOOP, FALSE))) { shutdown(); return; }
            layer.playing = true;
        }
        else if (volume == 0 && layer.playing)
        {
            if (!check(StopSoundMem(layer.handle))) { shutdown(); return; }
            layer.playing = false;
        }
    }
}

void ButterflyAudio::reset()
{
    gain_ = 0;
    for (auto& layer : layers_)
    {
        if (layer.handle == -1) continue;
        if (!check(StopSoundMem(layer.handle)) || !check(ChangeVolumeSoundMem(0, layer.handle)) ||
            !check(SetSoundCurrentTime(0, layer.handle))) { shutdown(); return; }
        layer.playing = false;
        layer.volume = 0;
    }
}

void ButterflyAudio::shutdown()
{
    for (auto& layer : layers_)
    {
        if (layer.handle != -1) check(DeleteSoundMem(layer.handle));
        layer = {};
    }
    ready_ = false;
    gain_ = 0;
}
