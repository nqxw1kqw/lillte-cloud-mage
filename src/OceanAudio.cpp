#include "OceanAudio.h"
#include "DxLib.h"
#include <algorithm>
#include <cmath>

OceanAudio::~OceanAudio() { shutdown(); }

bool OceanAudio::check(int result)
{
    if (result != -1) return true;
    if (errorCount_++ == 0)
        OutputDebugStringW(L"Không phát được âm thanh đại dương; game tiếp tục ở chế độ im lặng.\n");
    return false;
}

bool OceanAudio::load()
{
    shutdown();
    for (size_t i = 0; i < layers_.size(); ++i)
    {
        auto& layer = layers_[i];
        layer.handle = LoadSoundMem(Config::OceanSound::FILES[i], 1);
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

void OceanAudio::update(float dt, const EnvironmentRegion::State& state, double worldTime, Vec3 cameraRight, bool active)
{
    if (!ready_) return;
    // Dừng ngay khi mất focus hoặc mở bảng để âm thanh không chạy ngầm lúc nghỉ.
    if (!active)
    {
        for (auto& layer : layers_)
        {
            if (layer.playing && !check(StopSoundMem(layer.handle))) { shutdown(); return; }
            layer.playing = false;
        }
        return;
    }
    const float target = state.valid ? std::clamp(state.amount, 0.0f, 1.0f) : 0.0f;
    const float delta = std::clamp(dt, 0.0f, Config::MAX_DT) / Config::OceanSound::FADE_SECONDS;
    gain_ += std::clamp(target - gain_, -delta, delta);
    const float depth = std::clamp(state.darkness, 0.0f, 1.0f);
    for (size_t i = 0; i < layers_.size(); ++i)
    {
        auto& layer = layers_[i];
        float depthGain = 1.0f - depth * Config::OceanSound::DEPTH_ATTENUATION[i];
        if (i == Config::OceanSound::GROWL && state.valid && gain_ > 0)
        {
            const auto shark = EnvironmentRegion::fish(state, Config::Ocean::FISH_COUNT - 1, worldTime);
            const float dx = shark.position.x - state.observer.x, dz = shark.position.z - state.observer.z;
            const float range = Config::Ocean::SHARK_ROAM_RADIUS_MAX;
            depthGain *= 1 - Config::OceanSound::GROWL_ROAM_ATTENUATION * std::clamp(std::hypot(dx, dz) / range, 0.f, 1.f);
            const float side = std::clamp((dx * cameraRight.x + dz * cameraRight.z) / range, -1.f, 1.f);
            const int pan = static_cast<int>(std::lround(side * Config::OceanSound::GROWL_PAN));
            if (pan != layer.pan)
            {
                if (!check(ChangePanSoundMem(pan, layer.handle))) { shutdown(); return; }
                layer.pan = pan;
            }
        }
        const int volume = static_cast<int>(std::lround(Config::OceanSound::VOLUMES[i] * std::sqrt(gain_) * depthGain));
        if (volume != layer.volume)
        {
            if (!check(ChangeVolumeSoundMem(volume, layer.handle))) { shutdown(); return; }
            layer.volume = volume;
        }
        const bool cue=i==Config::OceanSound::GROWL && state.encounterAudio;
        if(cue && !state.growl)layer.cueStarted=false;
        const bool audible=volume>0 && (!cue || state.growl);
        if (audible && !layer.playing)
        {
            // Giữ con trỏ phát để tiếp tục sau tạm dừng, tránh nghe lại cùng một bọt khí.
            if(cue && !layer.cueStarted && !check(SetSoundCurrentTime(Config::Course::GROWL_START_MS,layer.handle))) { shutdown();return; }
            if (!check(PlaySoundMem(layer.handle, cue?DX_PLAYTYPE_BACK:DX_PLAYTYPE_LOOP, FALSE))) { shutdown(); return; }
            layer.playing = true;
            layer.cueStarted=cue;
        }
        else if (!audible && layer.playing)
        {
            if (!check(StopSoundMem(layer.handle))) { shutdown(); return; }
            layer.playing = false;
        }
    }
}

void OceanAudio::reset()
{
    gain_ = 0;
    for (auto& layer : layers_)
    {
        if (layer.handle == -1) continue;
        if (!check(StopSoundMem(layer.handle)) || !check(ChangeVolumeSoundMem(0, layer.handle)) ||
            !check(SetSoundCurrentTime(0, layer.handle))) { shutdown(); return; }
        layer.playing = false;
        layer.volume = 0;
        layer.cueStarted = false;
    }
}

void OceanAudio::shutdown()
{
    for (auto& layer : layers_)
    {
        if (layer.handle != -1) check(DeleteSoundMem(layer.handle));
        layer = {};
    }
    ready_ = false;
    gain_ = 0;
}
