#include "SceneEditor.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    bool inside(const SceneEditor& scene,int index,int ancestor)
    {
        for(int depth=0;index>=0 && index<scene.count() && depth<=Config::Editor::MAX_NODE_DEPTH;++depth){if(index==ancestor)return true;index=scene.at(index).parent;}return false;
    }
    float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    Vec3 basisAngles(const std::array<Vec3,3>& axes)
    {
        // Khi hai trục Euler trùng nhau, giữ cùng tư thế bằng một góc roll duy nhất.
        const float yaw=std::atan2(-axes[0].z,std::hypot(axes[0].x,axes[0].y));
        const bool regular=std::abs(std::cos(yaw))>Config::Studio::HIERARCHY_GIMBAL_EPSILON;
        const float pitch=regular?std::atan2(axes[1].z,axes[2].z):0.f;
        const float roll=regular?std::atan2(axes[0].y,axes[0].x):std::atan2(-axes[1].x,axes[1].y);
        return {pitch*360/Config::FULL_TURN,yaw*360/Config::FULL_TURN,roll*360/Config::FULL_TURN};
    }

    Vec3 rotatedVector(Vec3 v,Vec3 axis,float sine,float cosine)
    {
        const float along=dot(axis,v)*(1-cosine);
        return {v.x*cosine+(axis.y*v.z-axis.z*v.y)*sine+axis.x*along,
                v.y*cosine+(axis.z*v.x-axis.x*v.z)*sine+axis.y*along,
                v.z*cosine+(axis.x*v.y-axis.y*v.x)*sine+axis.z*along};
    }

    Vec3 divide(Vec3 v,float scale){return {v.x/scale,v.y/scale,v.z/scale};}
}

bool SceneEditor::isSelected(int index) const
{
    if(index<0 || index>=count_)return false;
    return index==selected_ || std::find(selectionIds_.begin(),selectionIds_.end(),at(index).editorId)!=selectionIds_.end();
}

int SceneEditor::selectionAnchor() const
{
    for(int i=0;i<count_;++i)if(at(i).editorId==anchorId_)return i;
    return selected_;
}

void SceneEditor::recordSelection()
{
    using namespace Config::Studio;
    if(inspectorPage_==CAMERA_PAGE && !cameraFollowAllowed())setInspectorPage(ANIMATION_PAGE);
    else if(inspectorPage_==ANIMATION_PAGE && cameraFollowAllowed())setInspectorPage(CAMERA_PAGE);
    if(historyCount_==0)return;
    auto& state=(*history_)[historyIndex_];
    state.selected=selected_;state.selectionIds=selectionIds_;state.anchorId=anchorId_;
}

void SceneEditor::setSelection(const SelectionMask& mask,int active,int anchor)
{
    finishDrag();
    selectionIds_.clear();selected_=-1;
    for(int i=0;i<count_;++i)if(mask[i])
    {
        selectionIds_.push_back(at(i).editorId);
        if(selected_<0 || i==active)selected_=i;
    }
    if(selectionIds_.size()<2)selectionIds_.clear();
    if(anchor<0 || anchor>=count_ || !mask[anchor])anchor=selected_;
    anchorId_=anchor>=0?at(anchor).editorId:0;
    reloadArmed_=false;gizmo_={};colliderGizmo_={};recordSelection();
}

void SceneEditor::toggleSelected(int index)
{
    if(index<0 || index>=count_)return;
    SelectionMask mask{};
    for(int i=0;i<count_;++i)mask[i]=isSelected(i);
    mask[index]=!mask[index];
    setSelection(mask,mask[index]?index:selected_,mask[index]?index:selectionAnchor());
}

bool SceneEditor::selectionRoot(int index) const
{
    if(!isSelected(index))return false;
    for(int parent=at(index).parent;parent>=0;parent=at(parent).parent)
        if(isSelected(parent))return false;
    return true;
}

Vec3 SceneEditor::localMoveDelta(int parent,Vec3 delta) const
{
    if(parent<0)return delta;
    const auto& basis=at(parent);
    const float scale=worldScale(basis);
    return divide({dot(delta,transformVector(basis,{1,0,0})),dot(delta,transformVector(basis,{0,1,0})),
        dot(delta,transformVector(basis,{0,0,1}))},scale*scale);
}

double SceneEditor::allowedMoveFraction(Vec3 start,Vec3 delta)
{
    double fraction=1;
    auto limit=[&](double origin,double distance){
        if(distance>0)fraction=std::min(fraction,(Config::Editor::MAX_OFFSET-origin)/distance);
        if(distance<0)fraction=std::min(fraction,(-Config::Editor::MAX_OFFSET-origin)/distance);
    };
    limit(start.x,delta.x);limit(start.y,delta.y);limit(start.z,delta.z);
    return std::clamp(fraction,0.0,1.0);
}

bool SceneEditor::beginGroupMove()
{
    if(selectionCount()<2)return true;
    movingRoots_.fill(false);
    for(int i=0;i<count_;++i)if(isSelected(i))
    {
        if(!hierarchyMovable(i))
        {
            movingRoots_.fill(false);feedback_=L"Nhóm chọn có đối tượng cố định";return false;
        }
        if(selectionRoot(i)){movingRoots_[i]=true;groupStart_[i]=at(i).offset;}
    }
    return true;
}

SceneEditor::MoveResult SceneEditor::applyGroupMove(Vec3 delta,bool allowPartial)
{
    // Cùng một độ dời ngoài world, kể cả khi các cha xoay hoặc có tỉ lệ khác nhau.
    std::array<Vec3,Config::Editor::MAX_OBJECTS> steps{};
    double fraction=1;
    for(int i=0;i<count_;++i)if(movingRoots_[i])
    {
        const auto step=localMoveDelta(at(i).parent,delta);
        if(!std::isfinite(step.x) || !std::isfinite(step.y) || !std::isfinite(step.z))return MoveResult::Blocked;
        steps[i]=step;
        fraction=std::min(fraction,allowedMoveFraction(groupStart_[i],step));
    }
    if(!allowPartial && fraction<1)return MoveResult::Blocked;
    bool changed=false;
    for(int i=0;i<count_;++i)if(movingRoots_[i])
    {
        const auto start=groupStart_[i],step=steps[i];
        Vec3 target{static_cast<float>(start.x+step.x*fraction),static_cast<float>(start.y+step.y*fraction),
                    static_cast<float>(start.z+step.z*fraction)};
        auto& current=objects_[i].offset;
        if(current.x==target.x && current.y==target.y && current.z==target.z)continue;
        current=target;changed=true;
    }
    return changed?MoveResult::Moved:MoveResult::Unchanged;
}

bool SceneEditor::moveGroupByDistance(int axis,double distance)
{
    finishDrag();
    if(selectionCount()<2 || axis<0 || axis>2){feedback_=L"Không thể dời nhóm đã chọn";return false;}
    if(!beginGroupMove())return false;
    if(!std::isfinite(distance) || std::abs(distance)>std::numeric_limits<float>::max())
    {
        feedback_=L"Độ dời vượt giới hạn tọa độ của nhóm";return false;
    }
    const float step=static_cast<float>(distance);
    const Vec3 delta{axis==0?step:0,axis==1?step:0,axis==2?step:0};
    const auto result=applyGroupMove(delta,false);
    if(result==MoveResult::Blocked){feedback_=L"Độ dời vượt giới hạn tọa độ của nhóm";return false;}
    finishNumericGroupTransform(result==MoveResult::Moved);
    feedback_=result==MoveResult::Moved?L"Đã dời cả nhóm theo trục của cảnh":L"Đã giữ nguyên vị trí nhóm";
    return true;
}

bool SceneEditor::groupPivot(const CloudField& clouds,Vec3& pivot) const
{
    if(dragging_ && !transformMembers_.empty()){pivot=axisPlaneOrigin_;return true;}
    pivot={};
    int roots=0;
    for(int i=0;i<count_;++i)if(isSelected(i))
    {
        if(!hierarchyMovable(i))return false;
        if(!selectionRoot(i))continue;
        Vec3 point;
        if(!position(at(i),clouds,clouds.renderTime(),point))return false;
        pivot.x+=point.x;pivot.y+=point.y;pivot.z+=point.z;
        ++roots;
    }
    if(!roots)return false;
    pivot=divide(pivot,static_cast<float>(roots));return true;
}

bool SceneEditor::beginGroupTransform(const CloudField& clouds,Tool operation)
{
    if(!groupPivot(clouds,axisPlaneOrigin_))return false;
    for(int i=0;i<count_;++i)if(selectionRoot(i))
    {
        const auto& object=at(i);
        Vec3 start;
        if(!position(object,clouds,clouds.renderTime(),start))return false;
        TransformMember member;
        member.index=i;member.offset=object.offset;member.scale=object.scale;
        // Dùng hệ trục cha tại lúc nhấn chuột để các khung hình sau không cộng dồn sai số.
        member.arm=localMoveDelta(object.parent,{start.x-axisPlaneOrigin_.x,start.y-axisPlaneOrigin_.y,start.z-axisPlaneOrigin_.z});
        if(operation==Tool::Rotate)
        {
            member.angles={object.pitch,object.yaw,object.roll};
            const auto axis=localMoveDelta(object.parent,axisPlaneNormal_);
            member.axis=divide(axis,std::sqrt(dot(axis,axis)));
            Object local=object;local.parent=-1;local.scale=1;
            member.basis={transformVector(local,{1,0,0}),transformVector(local,{0,1,0}),transformVector(local,{0,0,1})};
        }
        transformMembers_.push_back(member);
    }
    if(operation==Tool::Scale)measureGroupScaleLimits();
    dirtyBeforeTransform_=dirty_;appliedRotation_=0;appliedGroupFactor_=1;return true;
}

void SceneEditor::measureGroupScaleLimits()
{
    using namespace Config::Editor;
    minGroupFactor_=0;
    maxGroupFactor_=static_cast<double>(MAX_SCALE)/MIN_SCALE;
    SelectionMask roots{};
    for(const auto& member:transformMembers_)
    {
        roots[member.index]=true;
        minGroupFactor_=std::max(minGroupFactor_,static_cast<double>(MIN_SCALE)/member.scale);
        maxGroupFactor_=std::min(maxGroupFactor_,static_cast<double>(MAX_SCALE)/member.scale);
        // Tọa độ mới bằng offset + (hệ số - 1) nhân khoảng cách có dấu tới tâm.
        auto limitOffset=[&](double offset,double arm){
            if(arm==0)return;
            const double a=1+(-MAX_OFFSET-offset)/arm,b=1+(MAX_OFFSET-offset)/arm;
            minGroupFactor_=std::max(minGroupFactor_,std::min(a,b));
            maxGroupFactor_=std::min(maxGroupFactor_,std::max(a,b));
        };
        limitOffset(member.offset.x,member.arm.x);
        limitOffset(member.offset.y,member.arm.y);
        limitOffset(member.offset.z,member.arm.z);
    }
    // Bộ nạp kiểm tra từng tích tỉ lệ trên đường từ vật con lên gốc.
    // Chỉ các tích chứa gốc đang đổi cỡ mới phụ thuộc hệ số kéo.
    for(int i=0;i<count_;++i)
    {
        double scale=at(i).scale;
        bool affected=roots[i];
        for(int parent=at(i).parent;parent>=0;parent=at(parent).parent)
        {
            scale*=at(parent).scale;
            affected=affected || roots[parent];
            if(!affected)continue;
            constexpr double margin=Config::Studio::SCALE_HIERARCHY_MARGIN;
            minGroupFactor_=std::max(minGroupFactor_,MIN_WORLD_SCALE*(1+margin)/scale);
            maxGroupFactor_=std::min(maxGroupFactor_,MAX_WORLD_SCALE*(1-margin)/scale);
        }
    }
    // Giá trị lúc nhấn chuột vẫn hợp lệ ngay cả khi vật nằm đúng biên.
    minGroupFactor_=std::min(1.0,minGroupFactor_);
    maxGroupFactor_=std::max(1.0,maxGroupFactor_);
}

bool SceneEditor::updateGroupScale(double factor)
{
    if(!std::isfinite(factor))return false;
    factor=std::clamp(factor,minGroupFactor_,maxGroupFactor_);
    if(factor==appliedGroupFactor_)return false;
    for(const auto& member:transformMembers_)
    {
        auto& object=objects_[member.index];
        object.scale=static_cast<float>(member.scale*factor);
        object.offset={static_cast<float>(member.offset.x+member.arm.x*(factor-1)),
                       static_cast<float>(member.offset.y+member.arm.y*(factor-1)),
                       static_cast<float>(member.offset.z+member.arm.z*(factor-1))};
    }
    appliedGroupFactor_=factor;return true;
}

bool SceneEditor::setGroupScalePercent(const CloudField& clouds,double percent)
{
    finishDrag();
    if(selectionCount()<2 || !beginGroupTransform(clouds,Tool::Scale))
    {
        transformMembers_.clear();
        feedback_=L"Không thể đổi cỡ nhóm đã chọn";
        return false;
    }

    const double factor=percent/100.0;
    if(!std::isfinite(factor) || factor<minGroupFactor_ || factor>maxGroupFactor_)
    {
        transformMembers_.clear();
        feedback_=L"Tỉ lệ vượt giới hạn kích thước hoặc vị trí của nhóm";
        return false;
    }
    const bool changed=updateGroupScale(factor);
    finishNumericGroupTransform(changed);
    feedback_=changed?L"Đã đổi cỡ cả nhóm quanh tâm chung":L"Đã giữ nguyên tỉ lệ nhóm";
    return true;
}

void SceneEditor::finishNumericGroupTransform(bool changed)
{
    transformMembers_.clear();
    if(changed)
    {
        dirty_=true;
        reloadArmed_=false;
        gizmo_={};
        colliderGizmo_={};
        remember();
    }
}

bool SceneEditor::rotateGroupDegrees(const CloudField& clouds,int axis,double degrees)
{
    finishDrag();
    if(axis<0 || axis>2 || selectionCount()<2 || !std::isfinite(degrees))
    {
        feedback_=L"Không thể xoay nhóm đã chọn";
        return false;
    }
    axisPlaneNormal_=rotationAxis(axis);
    if(!beginGroupTransform(clouds,Tool::Rotate))
    {
        transformMembers_.clear();
        feedback_=L"Không thể xoay nhóm đã chọn";
        return false;
    }
    // Rút góc theo độ trước khi đổi sang float để vòng tròn đầy giữ nguyên tư thế.
    const float angle=static_cast<float>(std::remainder(degrees,360.0)*Config::FULL_TURN/360.0);
    const bool changed=updateGroupRotation(angle);
    finishNumericGroupTransform(changed);
    if(angle!=0 && !changed)return false;
    feedback_=changed?L"Đã xoay nhóm quanh tâm chung":L"Đã giữ nguyên góc xoay nhóm";
    return true;
}

bool SceneEditor::updateGroupRotation(float angle)
{
    if(angle==appliedRotation_ || !std::isfinite(angle))return false;
    const float sine=std::sin(angle),cosine=std::cos(angle);
    // Tính đủ cả nhóm trước khi ghi. Nếu một vật vượt biên, giữ tư thế hợp lệ gần nhất.
    for(auto& member:transformMembers_)
    {
        member.nextOffset=member.offset;member.nextAngles=member.angles;
        if(angle==0)continue;
        const auto arm=rotatedVector(member.arm,member.axis,sine,cosine);
        member.nextOffset.x+=arm.x-member.arm.x;
        member.nextOffset.y+=arm.y-member.arm.y;
        member.nextOffset.z+=arm.z-member.arm.z;
        for(float value:{member.nextOffset.x,member.nextOffset.y,member.nextOffset.z})
            if(!std::isfinite(value) || std::abs(value)>Config::Editor::MAX_OFFSET)
            {
                feedback_=L"Đã chạm giới hạn tọa độ khi xoay nhóm";return false;
            }
        auto axes=member.basis;
        for(auto& axis:axes)axis=rotatedVector(axis,member.axis,sine,cosine);
        member.nextAngles=basisAngles(axes);
    }
    for(const auto& member:transformMembers_)
    {
        auto& object=objects_[member.index];
        object.offset=member.nextOffset;object.pitch=member.nextAngles.x;
        object.yaw=member.nextAngles.y;object.roll=member.nextAngles.z;
    }
    appliedRotation_=angle;
    return true;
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
    const auto angles=basisAngles(local);
    result.pitch=angles.x;result.yaw=angles.y;result.roll=angles.z;result.parent=parent;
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
