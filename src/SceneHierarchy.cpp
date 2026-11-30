#include "SceneEditor.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>

namespace
{
    bool inside(const SceneEditor& scene,int index,int ancestor)
    {
        for(int depth=0;index>=0 && index<scene.count() && depth<=Config::Editor::MAX_NODE_DEPTH;++depth){if(index==ancestor)return true;index=scene.at(index).parent;}return false;
    }
    float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    Vec3 divide(Vec3 v,float scale){return {v.x/scale,v.y/scale,v.z/scale};}
}

bool SceneEditor::hierarchyMovable(int index) const
{
    return index>=0 && index<count_ && at(index).type!=Type::Island && !gameplay(at(index).type) && !(prefabDocument_ && index==0);
}

const wchar_t* SceneEditor::prepareReparent(int index,int parent,const CloudField& clouds,Object& result) const
{
    if(!hierarchyMovable(index))return L"Đối tượng này được giữ cố định trong cây";
    if(parent< -1 || parent>=count_ || parent==index || inside(*this,parent,index))return L"Không thể thả vào chính vật hoặc nhánh con của nó";
    if(prefabDocument_ && parent<0)return L"Vật con phải nằm trong gốc prefab";
    if(!worldScene_ && parent>=0 && at(parent).type!=Type::Group)return L"Cảnh game cần Nhóm làm cha của vật con";
    for(int i=0;i<count_;++i)if(inside(*this,i,index) && at(i).prefabInstance)
    {
        const int ownRoot=prefabRoot(i);
        if(ownRoot<0)return L"Liên kết prefab không hợp lệ";
        if(inside(*this,ownRoot,index))
        {if(parent>=0 && prefabLink(parent) && !inside(*this,prefabRoot(parent),index))return L"Không lồng cụm có liên kết vào một prefab khác";}
        else if(parent<0 || !inside(*this,parent,ownRoot))return L"Giữ vật nguồn trong cụm prefab · Tách liên kết trước khi đưa ra ngoài";
    }
    result=at(index);if(result.parent==parent)return nullptr;
    const int newDepth=parent<0?0:depth(parent)+1,oldDepth=depth(index);
    for(int i=0;i<count_;++i)if(inside(*this,i,index) && depth(i)-oldDepth+newDepth>Config::Editor::MAX_NODE_DEPTH)return L"Nhóm mới sẽ vượt độ sâu cho phép";
    // Đổi hệ tọa độ cục bộ để cả nhánh giữ nguyên tư thế trong world.
    const float oldScale=worldScale(at(index)),parentScale=parent<0?1.f:worldScale(at(parent));
    result.scale=oldScale/parentScale;
    if(!std::isfinite(result.scale) || result.scale<Config::Editor::MIN_SCALE || result.scale>Config::Editor::MAX_SCALE)return L"Không giữ được tỉ lệ ngoài world trong giới hạn cho phép";
    Vec3 positionWorld{},origin{};
    if(!position(at(index),clouds,clouds.renderTime(),positionWorld))return L"Không xác định được vị trí hiện tại của vật";
    std::array<Vec3,3> parentAxes{{{1,0,0},{0,1,0},{0,0,1}}},worldAxes{};
    for(int axis=0;axis<3;++axis)
    {
        const Vec3 unit{axis==0?1.f:0.f,axis==1?1.f:0.f,axis==2?1.f:0.f};
        worldAxes[axis]=divide(transformVector(at(index),unit),oldScale);
        if(parent>=0)parentAxes[axis]=divide(transformVector(at(parent),unit),parentScale);
    }
    if(parent>=0){if(!position(at(parent),clouds,clouds.renderTime(),origin))return L"Không xác định được vị trí nhóm đích";}
    else {auto basis=at(index);basis.parent=-1;basis.offset={};if(!position(basis,clouds,clouds.renderTime(),origin))return L"Không xác định được neo gốc của vật";}
    const Vec3 delta{positionWorld.x-origin.x,positionWorld.y-origin.y,positionWorld.z-origin.z};
    result.offset={dot(parentAxes[0],delta)/parentScale,dot(parentAxes[1],delta)/parentScale,dot(parentAxes[2],delta)/parentScale};
    for(float value:{result.offset.x,result.offset.y,result.offset.z})if(!std::isfinite(value) || std::abs(value)>Config::Editor::MAX_OFFSET)return L"Không giữ được vị trí trong giới hạn tọa độ cục bộ";
    std::array<Vec3,3> local{};for(int i=0;i<3;++i)local[i]={dot(parentAxes[0],worldAxes[i]),dot(parentAxes[1],worldAxes[i]),dot(parentAxes[2],worldAxes[i])};
    // atan2 ổn định gần góc khóa trục; nhánh đặc biệt giữ cùng ma trận quay.
    const float yaw=std::atan2(-local[0].z,std::hypot(local[0].x,local[0].y));
    const bool regular=std::abs(std::cos(yaw))>Config::Studio::HIERARCHY_GIMBAL_EPSILON;
    const float pitch=regular?std::atan2(local[1].z,local[2].z):0.f;
    const float roll=regular?std::atan2(local[0].y,local[0].x):std::atan2(-local[1].x,local[1].y);
    result.pitch=pitch*360/Config::FULL_TURN;result.yaw=yaw*360/Config::FULL_TURN;result.roll=roll*360/Config::FULL_TURN;result.parent=parent;
    for(int axis=0;axis<3;++axis)
    {
        const Vec3 unit{axis==0?1.f:0.f,axis==1?1.f:0.f,axis==2?1.f:0.f};const auto after=transformVector(result,unit);const auto before=transformVector(at(index),unit);
        const float tolerance=Config::Studio::HIERARCHY_POSE_EPSILON*std::max(1.f,oldScale);
        if(!std::isfinite(after.x) || !std::isfinite(after.y) || !std::isfinite(after.z) || std::abs(after.x-before.x)>tolerance || std::abs(after.y-before.y)>tolerance || std::abs(after.z-before.z)>tolerance)return L"Không giữ được hướng của vật · Giữ nguyên cây";
    }
    return nullptr;
}

const wchar_t* SceneEditor::reparentProblem(int index,int parent,const CloudField& clouds) const
{
    Object result;return prepareReparent(index,parent,clouds,result);
}

bool SceneEditor::reparent(int index,int parent,const CloudField& clouds)
{
    Object result;if(const auto* problem=prepareReparent(index,parent,clouds,result)){feedback_=problem;return false;}
    if(at(index).parent==parent)return true;
    finishDrag();select(index);objects_[index]=result;dirty_=true;reloadArmed_=false;gizmo_={};colliderGizmo_={};remember();feedback_=L"Đã đổi cha · Giữ tư thế ngoài world · Ctrl+Z: hoàn tác";return true;
}
