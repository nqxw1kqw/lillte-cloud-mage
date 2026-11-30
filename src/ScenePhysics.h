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
    struct Contact {Vec3 position{},normal{},shift{};float fraction=1;int id=-1;bool penetration=false;};
    struct Motion {Vec3 position{},normal{},shift{};int floor=-1;bool hit=false;};
    void bind(const SceneEditor& scene,const CloudField& clouds) {scene_=&scene;clouds_=&clouds;}
    bool box(int index,double time,Box& result) const;
    bool enabled(int support) const;
    Vec3 displacement(int support,double from,double to) const;
    bool supportHeight(int support,float x,float z,double time,float& height) const;
    bool sweep(const Vec3& from,const Vec3& to,double fromTime,double toTime,Contact& contact,int ignore=-1) const;
    Motion move(const Vec3& from,const Vec3& to,double fromTime,double toTime,int ignore=-1) const;
private:
    bool sweepBox(const Box& start,const Box& end,const Vec3& from,const Vec3& to,Contact& contact) const;
    const SceneEditor* scene_=nullptr;
    const CloudField* clouds_=nullptr;
};
