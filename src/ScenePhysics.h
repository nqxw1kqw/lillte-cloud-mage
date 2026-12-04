#pragma once
#include <array>
#include "Player.h"

class SceneEditor;
class CloudField;

// Hộp định hướng của cảnh, truy vấn liên tục để không xuyên vật khi bay nhanh.
class ScenePhysics
{
public:
    struct Box {Vec3 center{},half{},axes[3]{{1,0,0},{0,1,0},{0,0,1}};};
    struct Capsule {float radius=0,height=0;};
    struct Contact {Vec3 position{},normal{},shift{};float fraction=1;int id=-1;bool penetration=false;};
    struct Motion
    {
        Vec3 position{},normal{},shift{};
        int floor=-1;
        bool hit=false;
        std::array<Vec3,Config::ScenePhysics::SLIDE_STEPS+2> path{};
        size_t pathSize=0;
    };
    void bind(const SceneEditor& scene,const CloudField& clouds) {scene_=&scene;clouds_=&clouds;}
    bool box(int index,double time,Box& result) const;
    bool capsule(int index,Capsule& result) const;
    bool triggerBox(int index,double time,Box& result) const;
    bool overlapsVolume(const Box& volume,int actor,Vec3 feet) const;
    bool crossesVolume(const Box& volume,int actor,Vec3 from,Vec3 to,Contact& contact) const;
    bool enteredPortal(int index,Vec3 from,Vec3 to,Contact& contact,int actor=-1) const;
    float cameraClearance(Vec3 focus,Vec3 eye,float radius,double time,int target,int camera) const;
    bool enabled(int support) const;
    Vec3 displacement(int support,double from,double to) const;
    bool supportHeight(int support,float x,float z,double time,float& height) const;
    bool sweep(const Vec3& from,const Vec3& to,double fromTime,double toTime,Contact& contact,int ignore=-1) const;
    Motion move(const Vec3& from,const Vec3& to,double fromTime,double toTime,int ignore=-1) const;
private:
    bool objectBox(int index,double time,Vec3 half,Vec3 center,Box& result) const;
    bool sweepBox(const Box& start,const Box& end,const Vec3& from,const Vec3& to,Contact& contact) const;
    static bool sweepCapsule(const Box& start,const Box& end,Capsule body,Vec3 from,Vec3 to,Contact& contact,
        bool allowInitialExit=false);
    const SceneEditor* scene_=nullptr;
    const CloudField* clouds_=nullptr;
};
