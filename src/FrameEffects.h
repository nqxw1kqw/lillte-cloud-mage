#pragma once

#include "Config.h"

// Bộ đệm và hậu kỳ do Render sở hữu; không can thiệp mô phỏng hay tọa độ UI.
class FrameEffects
{
public:
    FrameEffects() = default;
    ~FrameEffects();
    FrameEffects(const FrameEffects&) = delete;
    FrameEffects& operator=(const FrameEffects&) = delete;
    void configure(int width, int height, bool preferFps, bool fullscreen, bool post, int msaa=Config::MSAA_SAMPLES);
    bool begin();
    bool finish();
    void shutdown();
    int width() const { return scene_ >= 0 ? width_ : outputWidth_; }
    int height() const { return scene_ >= 0 ? height_ : outputHeight_; }
    bool active() const { return scene_ >= 0; }
    bool hdr() const { return active() && hdr_; }
    bool postActive() const { return active() && post_ && bloom_[0] >= 0 && bloom_[1] >= 0; }
    static float scaleFor(int width, int height, bool preferFps, bool fullscreen);
private:
    bool pass(int destination, int width, int height, int shader, int source, int second,
              float sourceWidth, float sourceHeight, float directionX, float directionY);
    void releaseTargets();
    bool loadShaders();
    int scene_ = -1, bloom_[2] = {-1, -1};
    int extract_ = -1, blur_ = -1, composite_ = -1, constants_ = -1;
    int destination_ = -1;
    int width_ = 0, height_ = 0, outputWidth_ = 0, outputHeight_ = 0;
    int bloomWidth_ = 0, bloomHeight_ = 0;
    int msaa_ = Config::MSAA_SAMPLES;
    bool post_ = false, hdr_ = false, configured_ = false, failed_ = false;
};
