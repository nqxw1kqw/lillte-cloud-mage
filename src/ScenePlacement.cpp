#include "SceneEditor.h"
#include "ScenePhysics.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    using Box=ScenePhysics::Box;
    float coordinate(Vec3 v,int axis) {return axis==0?v.x:axis==1?v.y:v.z;}
    float dot(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
    Vec3 cross(Vec3 a,Vec3 b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    float radiusOn(const Box& box,Vec3 axis)
    {
        return std::abs(dot(box.axes[0],axis))*box.half.x+std::abs(dot(box.axes[1],axis))*box.half.y+
               std::abs(dot(box.axes[2],axis))*box.half.z;
    }

    // Giao các khoảng dịch chuyển theo 15 trục tách của hai hộp định hướng.
    // Nhờ vậy mép vật vẫn đáp lên bệ dù tâm nằm ngoài bệ.
    float distanceToSupport(const Box& moving,const Box& support)
    {
        constexpr float epsilon=Config::ScenePhysics::EPSILON;
        constexpr float none=std::numeric_limits<float>::infinity();
        const Vec3 delta{moving.center.x-support.center.x,moving.center.y-support.center.y,moving.center.z-support.center.z};
        float first=-none,last=none;
        auto overlap=[&](Vec3 axis)
        {
            const float length=std::sqrt(dot(axis,axis));
            if(length<epsilon)return true;
            axis={axis.x/length,axis.y/length,axis.z/length};
            const float radius=radiusOn(moving,axis)+radiusOn(support,axis),center=dot(delta,axis);
            if(std::abs(axis.y)<epsilon)return std::abs(center)<radius-epsilon;
            const float a=(center-radius)/axis.y,b=(center+radius)/axis.y;
            first=std::max(first,std::min(a,b));last=std::min(last,std::max(a,b));
            return first<=last+epsilon;
        };
        for(int i=0;i<3;++i)
        {
            if(!overlap(moving.axes[i]) || !overlap(support.axes[i]))return none;
            for(int j=0;j<3;++j)if(!overlap(cross(moving.axes[i],support.axes[j])))return none;
        }
        if(last<=epsilon && first<-epsilon)return none;
        // Nếu đáy đã lún vào bệ, đưa nó trở lại đúng mặt trên.
        if(first<-epsilon && moving.center.y<support.center.y)return none;
        return std::abs(first)<=epsilon?0.f:first;
    }

    float dropDistance(const SceneEditor& scene,int root,const std::array<int,Config::Editor::MAX_OBJECTS>& owner,
                       const CloudField& clouds,const SceneEditor::PlacementBounds& visuals,const std::vector<Box>& supports)
    {
        const float none=std::numeric_limits<float>::infinity();
        float distance=none;bool hasShape=false;
        auto measure=[&](Vec3 origin,const SceneEditor::Object& obj,const SceneEditor::Collider& shape)
        {
            const auto center=scene.transformVector(obj,shape.center);
            const float scale=scene.worldScale(obj);
            Box box;
            box.center={origin.x+center.x,origin.y+center.y,origin.z+center.z};
            box.half={shape.half.x*scale,shape.half.y*scale,shape.half.z*scale};
            for(int axis=0;axis<3;++axis)
            {
                const auto unit=scene.transformVector(obj,{axis==0?1.f:0.f,axis==1?1.f:0.f,axis==2?1.f:0.f});
                box.axes[axis]={unit.x/scale,unit.y/scale,unit.z/scale};
            }
            const float bottom=box.center.y-radiusOn(box,{0,1,0});
            if(box.center.y+radiusOn(box,{0,1,0})>=0)
                distance=std::min(distance,bottom);
            for(const auto& support:supports)distance=std::min(distance,distanceToSupport(box,support));
            hasShape=true;
        };
        for(int i=0;i<scene.count();++i)if(owner[i]==root)
        {
            const auto& obj=scene.at(i);
            if(!scene.visible(obj))continue;
            Vec3 origin;
            if(!scene.position(obj,clouds,clouds.renderTime(),origin))return none;
            if(obj.collider.enabled)measure(origin,obj,obj.collider);
            else if(visuals[i].enabled)measure(origin,obj,visuals[i]);
            else if(obj.type==SceneEditor::Type::Cube)measure(origin,obj,{true,{1,1,1},{}});
            else if(obj.type!=SceneEditor::Type::Group && obj.type!=SceneEditor::Type::Camera)return none;
        }
        if(!hasShape)
        {
            Vec3 origin;
            if(!scene.position(scene.at(root),clouds,clouds.renderTime(),origin))return none;
            measure(origin,scene.at(root),{true,{},{}});
        }
        return distance;
    }
}

SceneEditor::PlacementPlan SceneEditor::planPlacement(PlacementMode mode,int axis,const CloudField& clouds,const PlacementBounds& visuals) const
{
    PlacementPlan plan;
    plan.revision=revision_;plan.primary=selected_;plan.selection=selectionIds_;
    auto fail=[&](const wchar_t* problem){plan.layout.clear();plan.problem=problem;return std::move(plan);};
    if(selected_<0 || axis<0 || axis>2)return fail(L"Chọn vật thể để đặt");
    std::array<int,Config::Editor::MAX_OBJECTS> owner{};
    std::vector<int> roots;
    std::array<Vec3,Config::Editor::MAX_OBJECTS> pivots{},shifts{},targets{};
    for(int i=0;i<count_;++i)
    {
        owner[i]=-1;
        for(int p=i;p>=0;p=at(p).parent)if(isSelected(p))owner[i]=p;
        if(owner[i]<0)continue;
        if(!hierarchyMovable(i))return fail(L"Nhóm chọn có đối tượng cố định");
        if(owner[i]!=i)continue;
        roots.push_back(i);
        if(!position(at(i),clouds,clouds.renderTime(),pivots[i]))return fail(L"Không xác định được vị trí hiện tại của vật");
    }
    std::vector<Box> supports;
    if(mode==PlacementMode::Drop)
    {
        axis=1;
        ScenePhysics physics;physics.bind(*this,clouds);
        for(int i=0;i<count_;++i)if(owner[i]<0)
        {
            Box box;
            if(physics.box(i,clouds.renderTime(),box))supports.push_back(box);
        }
    }
    else
    {
        if(roots.size()<2)return fail(L"Cần ít nhất hai nhánh để căn trục");
        if(mode==PlacementMode::Distribute && roots.size()<3)return fail(L"Cần ít nhất ba nhánh để chia đều");
        std::stable_sort(roots.begin(),roots.end(),[&](int a,int b){return coordinate(pivots[a],axis)<coordinate(pivots[b],axis);});
    }
    Vec3 primary;
    if(!position(at(selected_),clouds,clouds.renderTime(),primary))return fail(L"Không xác định được vị trí hiện tại của vật");
    for(size_t n=0;n<roots.size();++n)
    {
        const int root=roots[n];const auto& obj=at(root);
        const float start=coordinate(pivots[root],axis);
        float step=0;
        if(mode==PlacementMode::Drop)
        {
            step=-dropDistance(*this,root,owner,clouds,visuals,supports);
            if(!std::isfinite(step))return fail(L"Không tìm được đáy vật hoặc mặt đỡ bên dưới");
        }
        else if(mode==PlacementMode::Align && root!=owner[selected_])step=coordinate(primary,axis)-start;
        else if(mode==PlacementMode::Distribute && n>0 && n+1<roots.size())
        {
            const float low=coordinate(pivots[roots.front()],axis),high=coordinate(pivots[roots.back()],axis);
            step=low+(high-low)*static_cast<float>(n)/static_cast<float>(roots.size()-1)-start;
        }
        const Vec3 local=localMoveDelta(obj.parent,{axis==0?step:0,axis==1?step:0,axis==2?step:0});
        const Vec3 target{obj.offset.x+local.x,obj.offset.y+local.y,obj.offset.z+local.z};
        for(float value:{target.x,target.y,target.z})
            if(!(std::abs(value)<=Config::Editor::MAX_OFFSET))return fail(L"Độ dời vượt giới hạn tọa độ của nhóm");
        targets[root]=target;
        const Vec3 actual{target.x-obj.offset.x,target.y-obj.offset.y,target.z-obj.offset.z};
        shifts[root]=obj.parent<0?actual:transformVector(at(obj.parent),actual);
    }
    for(int i=0;i<count_;++i)if(owner[i]>=0)
        plan.layout.push_back({i,at(i).parent,owner[i]==i?targets[i]:at(i).offset,shifts[owner[i]]});
    return plan;
}

bool SceneEditor::currentPlacement(const PlacementPlan& plan) const
{
    return plan.revision==revision_ && plan.primary==selected_ && plan.selection==selectionIds_;
}

bool SceneEditor::applyPlacement(const PlacementPlan& plan)
{
    if(!currentPlacement(plan) || plan.problem || plan.layout.empty())return false;
    bool changed=false;
    for(const auto& member:plan.layout)
    {
        auto& current=objects_[member.source].offset;
        const auto next=member.localOffset;
        if(current.x==next.x && current.y==next.y && current.z==next.z)continue;
        current=next;changed=true;
    }
    finishNumericGroupTransform(changed);
    feedback_=changed?L"Đã đặt vật thể · Ctrl+Z để hoàn tác":L"Các vật đã ở đúng vị trí";
    return true;
}
