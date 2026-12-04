#pragma once

#include "ButterflyLodData.h"
#include "Config.h"
#include "Player.h"
#include <array>
#include <cstddef>

struct ButterflyInstance
{
    Vec3 position;
    int key, index;
    size_t palette;
    float yaw, roll, scale;
    bool moth, rare;
};

namespace ButterflyAnimation
{
    int phase(int key, float clipTicks);
    float frame(long long tick, int rate, int phase, float clipTicks);
}

class ButterflyLod
{
public:
    ~ButterflyLod();
    ButterflyLod() = default;
    ButterflyLod(const ButterflyLod&) = delete;
    ButterflyLod& operator=(const ButterflyLod&) = delete;

    bool load(int source, float clipTicks);
    void begin(double sceneTime, const std::array<float,4>& nearPlane,
               float focalPixels, float dreamAmount, bool opaque);
    bool queue(const ButterflyInstance& instance);
    bool draw(double time, float clipTicks);
    int count() const { return count_; }
    const ButterflyInstance& at(int index) const { return instances_[index]; }

private:
    static constexpr size_t Vertices = ButterflyLodData::panels.size()*4;
    static constexpr size_t Triangles = ButterflyLodData::panels.size()*2;
    static constexpr int Capacity = Config::STAIR_COUNT*(Config::MOTH_COUNT+Config::BUTTERFLIES_PER_CLOUD);
    static_assert(Vertices*Capacity<=65536);

    bool loadAtlas();
    bool samplePoses(int model, float clipTicks);

    std::array<std::array<VECTOR,Vertices>,Config::Effects::BUTTERFLY_LOD_SAMPLES> poses_{};
    std::array<ButterflyInstance,Capacity> instances_{};
    std::array<bool,Capacity> distant_{};
    std::array<VERTEX3D,Vertices*Capacity> vertices_{};
    std::array<unsigned short,Triangles*Capacity*3> indices_{};
    std::array<float,4> nearPlane_{};
    double lastSceneTime_=-1;
    int atlas_=-1, count_=0, tintRow_=0;
    float radius_=0, focalPixels_=0;
    bool eligible_=false;
};
