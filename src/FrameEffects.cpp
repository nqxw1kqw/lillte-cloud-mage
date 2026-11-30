#include "FrameEffects.h"
#include "Config.h"
#include "DxLib.h"
#include <algorithm>
#include <cmath>

namespace
{
    struct FrameConstants { FLOAT4 source, options, bloom; };

    bool checked(int value)
    {
        return value != -1;
    }

    int makeTarget(int width, int height, bool floating, int samples)
    {
        const int oldFloat = GetDrawValidFloatTypeGraphCreateFlag();
        const int oldBits = GetCreateGraphChannelBitDepth();
        if (oldFloat < 0 || oldBits < 0) return -1;
        const bool settings = checked(SetDrawValidFloatTypeGraphCreateFlag(floating ? TRUE : FALSE)) &&
            checked(SetCreateGraphChannelBitDepth(floating ? 16 : 8)) &&
            checked(SetCreateDrawValidGraphMultiSample(samples, 0));
        const int result = settings ? MakeScreen(width, height, TRUE) : -1;
        const bool restored = checked(SetDrawValidFloatTypeGraphCreateFlag(oldFloat)) &
            checked(SetCreateGraphChannelBitDepth(oldBits)) & checked(SetCreateDrawValidGraphMultiSample(0, 0));
        if (!restored)
        {
            if (result >= 0) static_cast<void>(DeleteGraph(result));
            return -1;
        }
        return result;
    }
}

FrameEffects::~FrameEffects() { shutdown(); }

float FrameEffects::scaleFor(int width, int height, bool preferFps, bool fullscreen)
{
    if (!preferFps || !fullscreen || width <= 0 || height <= 0) return 1.0f;
    return std::min(1.0f, std::sqrt(static_cast<float>(Config::Effects::PIXEL_BUDGET) /
        (static_cast<float>(width) * static_cast<float>(height))));
}

bool FrameEffects::loadShaders()
{
    if (composite_ >= 0 && extract_>=0 && blur_>=0 && constants_>=0) return true;
    if (failed_) return false;
    extract_ = LoadPixelShader(Config::Effects::EXTRACT_SHADER);
    blur_ = LoadPixelShader(Config::Effects::BLUR_SHADER);
    composite_ = LoadPixelShader(Config::Effects::COMPOSITE_SHADER);
    constants_ = CreateShaderConstantBuffer(sizeof(FrameConstants));
    if (extract_ >= 0 && blur_ >= 0 && composite_ >= 0 && constants_ >= 0) return true;
    failed_ = true;
    static_cast<void>(ErrorLogAdd(L"Cảnh báo: thiếu shader hậu kỳ, giữ bộ đệm gốc.\n"));
    return false;
}

void FrameEffects::releaseTargets()
{
    const int screen = GetDrawScreen();
    if (screen == scene_ || (screen >= 0 && (screen == bloom_[0] || screen == bloom_[1])))
        static_cast<void>(SetDrawScreen(DX_SCREEN_BACK));
    for (int* target : {&scene_, &bloom_[0], &bloom_[1]})
    {
        if (*target >= 0 && DeleteGraph(*target) == -1)
            static_cast<void>(ErrorLogAdd(L"Lỗi DxLib: không dọn được bộ đệm hậu kỳ.\n"));
        *target = -1;
    }
    hdr_ = false;
}

void FrameEffects::configure(int width, int height, bool preferFps, bool fullscreen, bool post, int msaa)
{
    const float scale = scaleFor(width, height, preferFps, fullscreen);
    const int desiredWidth = std::max(1, static_cast<int>(std::floor(static_cast<float>(width) * scale)));
    const int desiredHeight = std::max(1, static_cast<int>(std::floor(static_cast<float>(height) * scale)));
    if (configured_ && outputWidth_ == width && outputHeight_ == height &&
        width_ == desiredWidth && height_ == desiredHeight && post_ == post && msaa_==msaa) return;
    releaseTargets();
    configured_ = true;
    outputWidth_ = width; outputHeight_ = height;
    width_ = desiredWidth; height_ = desiredHeight; post_ = post;
    msaa_=msaa;
    if (width <= 0 || height <= 0 || (!post && scale >= 0.999f) || !loadShaders()) return;

    // Vẫn giữ MSAA ở cỡ gốc; đường giảm cỡ dùng FXAA trước khi phóng lại.
    const int samples = scale < 0.999f ? 0 : msaa_;
    scene_ = makeTarget(width_, height_, post, samples);
    if (scene_ < 0 && samples > 0) scene_ = makeTarget(width_, height_, post, 0);
    hdr_ = post && scene_ >= 0;
    if (scene_ < 0 && post) scene_ = makeTarget(width_, height_, false, 0);
    if (scene_ < 0)
    {
        static_cast<void>(ErrorLogAdd(L"Cảnh báo: không tạo được bộ đệm cảnh, giữ cách vẽ gốc.\n"));
        return;
    }
    if (post)
    {
        bloomWidth_ = std::max(1, width_ / Config::Effects::BLOOM_DIVISOR);
        bloomHeight_ = std::max(1, height_ / Config::Effects::BLOOM_DIVISOR);
        for (int& target : bloom_) target = makeTarget(bloomWidth_, bloomHeight_, hdr_, 0);
        if (bloom_[0] < 0 || bloom_[1] < 0)
            static_cast<void>(ErrorLogAdd(L"Cảnh báo: không tạo được quầng sáng, giữ cảnh không hậu kỳ.\n"));
    }
}

bool FrameEffects::begin()
{
    destination_ = GetDrawScreen();
    if (!active()) return true;
    if (!checked(SetDrawScreen(scene_)))
    {
        releaseTargets();
        return false;
    }
    return checked(SetDrawAreaFull());
}

bool FrameEffects::pass(int destination, int width, int height, int shader, int source, int second,
                        float sourceWidth, float sourceHeight, float directionX, float directionY)
{
    auto* data = static_cast<FrameConstants*>(GetBufferShaderConstantBuffer(constants_));
    if (!data) return false;
    data->source = {1.0f/sourceWidth, 1.0f/sourceHeight, Config::Effects::EXPOSURE, Config::Effects::BLOOM_STRENGTH};
    data->options = {directionX, directionY, postActive()?1.0f:0.0f,
        width_ < outputWidth_ || height_ < outputHeight_ ? 1.0f : 0.0f};
    data->bloom = {Config::Effects::BLOOM_THRESHOLD, Config::Effects::BLOOM_KNEE,
        Config::Effects::TONE_STRENGTH, Config::Effects::SHARPEN};
    const float uv[6][2] = {{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};
    VERTEX2DSHADER vertices[6]{};
    for (int i=0; i<6; ++i)
    {
        auto& vertex = vertices[i];
        vertex.pos = VGet(uv[i][0]*static_cast<float>(width), uv[i][1]*static_cast<float>(height), 0);
        vertex.rhw = 1; vertex.dif = GetColorU8(255,255,255,255);
        vertex.u = uv[i][0]; vertex.v = uv[i][1];
    }
    bool ok = checked(SetDrawScreen(destination)) && checked(SetDrawAreaFull()) &&
        checked(SetUseZBufferFlag(FALSE)) && checked(SetWriteZBufferFlag(FALSE)) &&
        checked(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0)) && checked(SetDrawMode(DX_DRAWMODE_BILINEAR)) &&
        checked(UpdateShaderConstantBuffer(constants_)) &&
        checked(SetShaderConstantBuffer(constants_,DX_SHADERTYPE_PIXEL,Config::Effects::CONSTANT_SLOT)) &&
        checked(SetUseVertexShader(-1)) && checked(SetUsePixelShader(shader)) &&
        checked(SetUseTextureToShader(0,source)) && checked(SetUseTextureToShader(1,second));
    if (ok) ok = checked(DrawPrimitive2DToShader(vertices,6,DX_PRIMTYPE_TRIANGLELIST));
    ok = checked(SetUseTextureToShader(0,-1)) & checked(SetUseTextureToShader(1,-1)) &
        checked(SetUsePixelShader(-1)) & ok;
    return ok;
}

bool FrameEffects::finish()
{
    if (!active()) return true;
    const int oldMode = GetDrawMode();
    bool ok = oldMode >= 0;
    if (postActive())
    {
        ok = pass(bloom_[0],bloomWidth_,bloomHeight_,extract_,scene_,-1,
                  static_cast<float>(width_),static_cast<float>(height_),0,0) && ok;
        if (ok) ok = pass(bloom_[1],bloomWidth_,bloomHeight_,blur_,bloom_[0],-1,
                         static_cast<float>(bloomWidth_),static_cast<float>(bloomHeight_),1,0);
        if (ok) ok = pass(bloom_[0],bloomWidth_,bloomHeight_,blur_,bloom_[1],-1,
                         static_cast<float>(bloomWidth_),static_cast<float>(bloomHeight_),0,1);
    }
    if (ok) ok = pass(destination_,outputWidth_,outputHeight_,composite_,scene_,postActive()?bloom_[0]:-1,
                     static_cast<float>(width_),static_cast<float>(height_),0,0);
    if (!ok)
    {
        // Hỏng hậu kỳ vẫn phải có cảnh và HUD, không để người chơi nhìn màn đen.
        ok = checked(SetDrawScreen(destination_)) & checked(SetDrawAreaFull());
        ok = checked(DrawExtendGraph(0,0,outputWidth_,outputHeight_,scene_,FALSE)) && ok;
        if (!failed_) static_cast<void>(ErrorLogAdd(L"Cảnh báo: hậu kỳ không hoạt động, dùng cảnh gốc.\n"));
        failed_ = true;
        releaseTargets();
    }
    if (oldMode >= 0) ok = checked(SetDrawMode(oldMode)) && ok;
    return checked(SetUseZBuffer3D(TRUE)) & checked(SetWriteZBuffer3D(TRUE)) & ok;
}

void FrameEffects::shutdown()
{
    releaseTargets();
    for (int* shader : {&extract_, &blur_, &composite_})
    {
        if (*shader >= 0 && DeleteShader(*shader) == -1)
            static_cast<void>(ErrorLogAdd(L"Lỗi DxLib: không dọn được shader hậu kỳ.\n"));
        *shader = -1;
    }
    if (constants_ >= 0 && DeleteShaderConstantBuffer(constants_) == -1)
        static_cast<void>(ErrorLogAdd(L"Lỗi DxLib: không dọn được hằng số hậu kỳ.\n"));
    constants_ = -1;
}
