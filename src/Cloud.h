#pragma once

#include <array>
#include <vector>

#include "Config.h"
#include "Player.h"

struct CloudContact
{
    Vec3 pos{};
    float fraction = 1.0f;
    float slopeX = 0.0f;
    float slopeZ = 0.0f;
    Vec3 platformShift{};
};

// Độ cao bám theo mái model; vùng bao ngoài lấp các khe nhỏ để mép mây an toàn.
class CloudSurface
{
public:
    void addTriangle(const Vec3& a, const Vec3& b, const Vec3& c);
    void addPoint(const Vec3& point) { footprint_.push_back(point); }
    void buildFootprint();
    void bakeHeightfield();
    bool cross(const Vec3& from, const Vec3& to, CloudContact& contact) const;
    bool roofHeight(float x, float z, float& height) const;
    float surfaceHeight(float x, float z) const { return sampledHeight(x,z); }
    const std::vector<Vec3>& outline() const { return footprint_; }

private:
    bool contains(float x, float z) const;
    float sourceHeight(float x, float z) const;
    bool meshHeight(float x, float z, float& height) const;
    float sampledHeight(float x, float z) const;
    struct RoofTriangle
    {
        Vec3 a,b,c;
        float determinant,slopeX,slopeZ;
        float minX,maxX,minZ,maxZ;
    };
    std::vector<RoofTriangle> roof_;
    std::array<float,Config::CLOUD_HEIGHT_COLS*Config::CLOUD_HEIGHT_ROWS> heights_{};
    bool baked_ = false;
    std::vector<Vec3> footprint_;
};

struct Cloud
{
    int id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    size_t model = 0;
    Vec3 ferryTravel{};
    double collapseStarted=-1.0;
    double heldUntil=-1.0;
    float scale() const { return Config::Course::isShortcut(id)?Config::Course::SHORTCUT_SCALE:1.f; }
    Vec3 positionAt(double time) const;
    bool solidAt(double time) const;
    float timeRemaining(double time) const;
};

class CloudField
{
public:
    CloudField();
    void reset(unsigned int seed = 0);
    void setEditorOffset(int cloudId,const Vec3& offset);
    void extend(float playerZ);
    void advance(float dt,int standingId=-1,int occupiedId=-1);
    void restoreHazards();
    void prepareSpawn(int cloudId);
    bool solidAt(int cloudId,double time) const;
    double time() const { return time_; }
    double previousTime() const { return previousTime_; }
    void setRenderAlpha(float alpha);
    void snapInterpolation() { previousTime_ = time_; renderAlpha_ = 1.0; }
    double renderTime() const { return previousTime_ + (time_ - previousTime_) * renderAlpha_; }
    Vec3 displacement(int cloudId, double from, double to) const;
    Vec3 cloudPosition(int id) const;
    Vec3 cloudPositionAt(int id, double sampleTime) const;

    CloudSurface& surface(size_t model) { return surfaces_[model]; }
    const CloudSurface& surface(size_t model) const { return surfaces_[model]; }
    float startHeight() const;
    bool supportAt(int cloudId, float x, float z, float& height) const;
    bool supportAtTime(int cloudId, float x, float z, float& height, double sampleTime) const;
    int count() const { return count_; }
    int platformCount() const { return count_ + (count_ ? static_cast<int>(auxiliary_.size()) : 0); }
    const Cloud& platform(int index) const { return index < count_ ? at(index) : auxiliary_[index-count_]; }
    // i = 0 là mây cũ nhất.
    const Cloud& at(int i) const { return pool_[static_cast<size_t>((head_ + i) % Config::CLOUD_POOL_SIZE)]; }
    const Cloud& first() const { return at(0); }
    const Cloud* findLanding(const Vec3& from, const Vec3& to, double fromTime, double toTime,
                             CloudContact& contact) const;

private:
    const CloudSurface& platformSurface(const Cloud& cloud) const;
    void updateAuxiliaryPlatforms();
    std::array<Cloud,Config::Course::FERRY_BANKS.size()+Config::Course::SHORTCUT_FRACTIONS.size()> auxiliary_{};
    CloudSurface restSurface_;
    const Cloud* find(int id) const;
    void addCloud(float x, float y, float z);

    std::array<Cloud, Config::CLOUD_POOL_SIZE> pool_{};
    std::array<Vec3, Config::CLOUD_POOL_SIZE> generatedPositions_{};
    std::array<CloudSurface, Config::CLOUD_PLATFORM_COUNT> surfaces_{};
    int head_ = 0;
    int count_ = 0;
    int nextId_ = 0;
    double time_ = 0.0;
    double previousTime_ = 0.0;
    double renderAlpha_ = 1.0;
};
