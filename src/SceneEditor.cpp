#include "SceneEditor.h"
#include "Input.h"
#include "Cloud.h"
#include "Camera.h"
#include "ScriptRegistry.h"
#include "EngineProject.h"
#include "PrefabResource.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <limits>
#include <string>
#include <windows.h>

const wchar_t* SceneEditor::objectName(int index) const
{
    const auto& object=at(index);
    return object.name[0]?object.name.data():typeName(object.type);
}

std::filesystem::path SceneEditor::modelFile(const Object& object) const
{
    return assetFile(object.model.data());
}

std::filesystem::path SceneEditor::textureFile(const Surface& surface) const
{
    try {return assetFile(surface.texture.data());}catch(const std::exception&) {return {};}
}

std::filesystem::path SceneEditor::assetFile(const std::filesystem::path& relative) const
{
    return MaterialResource::projectFile(assetRoot_,relative);
}

Vec3 SceneEditor::transformVector(const Object& o,Vec3 v) const
{
    const float factor=Config::FULL_TURN/360;
    const float cx=std::cos(o.pitch*factor),sx=std::sin(o.pitch*factor);
    const float cy=std::cos(o.yaw*factor),sy=std::sin(o.yaw*factor);
    const float cz=std::cos(o.roll*factor),sz=std::sin(o.roll*factor);
    v={v.x,cx*v.y-sx*v.z,sx*v.y+cx*v.z};
    v={cy*v.x+sy*v.z,v.y,-sy*v.x+cy*v.z};
    v={(cz*v.x-sz*v.y)*o.scale,(sz*v.x+cz*v.y)*o.scale,v.z*o.scale};
    return o.parent>=0?transformVector(at(o.parent),v):v;
}

float SceneEditor::worldScale(const Object& o) const
{
    return o.scale*(o.parent>=0?worldScale(at(o.parent)):1);
}

bool SceneEditor::visible(const Object& o) const
{
    return o.visible && (o.parent<0 || visible(at(o.parent)));
}

int SceneEditor::depth(int index) const
{
    int result=0;
    while(at(index).parent>=0) {++result;index=at(index).parent;}
    return result;
}

int SceneEditor::treeIndex(int row) const
{
    std::array<int,Config::Editor::MAX_OBJECTS> order{};int count=0;
    auto visit=[&](auto&& self,int parent)->void {
        for(int i=0;i<count_;++i)if(at(i).parent==parent) {order[static_cast<size_t>(count++)]=i;self(self,i);}
    };
    visit(visit,-1);
    return row>=0 && row<count?order[static_cast<size_t>(row)]:-1;
}

void SceneEditor::focusSelected(const CloudField& clouds,Camera& camera)
{
    if(externalUi_ && usesGroupPivot())
    {
        Vec3 pivot;
        if(!groupPivot(clouds,pivot))
        {
            feedback_=tool_==Tool::Rotate?L"Không thể xoay nhóm đã chọn":L"Không thể đổi cỡ nhóm đã chọn";return;
        }
        float extent=0;
        for(int i=0;i<count_;++i)if(isSelected(i))
        {
            Vec3 point;
            if(position(at(i),clouds,clouds.renderTime(),point))
                extent=std::max(extent,std::hypot(point.x-pivot.x,point.y-pivot.y,point.z-pivot.z)+radius(at(i)));
        }
        focus_=pivot;camera.frameEditor(pivot,extent*Config::Studio::TRANSFORM_FRAME_FACTOR);
        feedback_=tool_==Tool::Rotate?L"Xoay nhóm quanh tâm chung · Shift: 15°":L"Đổi cỡ cả nhóm · Shift: bước 10%";return;
    }
    Vec3 p;if(selected_>=0 && position(at(selected_),clouds,clouds.renderTime(),p))
    {
        focus_=p;
        if(externalUi_)
        {
            const auto& object=at(selected_);
            if(tool_==Tool::Collider && object.collider.enabled && componentAllowed())
            {
                const auto delta=transformVector(object,object.collider.center);
                focus_={p.x+delta.x,p.y+delta.y,p.z+delta.z};
                const auto half=object.collider.half;
                camera.frameEditor(focus_,std::sqrt(half.x*half.x+half.y*half.y+half.z*half.z)*worldScale(object)*Config::Studio::TRANSFORM_FRAME_FACTOR);return;
            }
            const auto center=transformVector(object,{0,tool_==Tool::Rotate || tool_==Tool::Scale?0:Config::Editor::PICK_CENTER_Y[static_cast<size_t>(object.type)],0});
            focus_.x+=center.x;focus_.y+=center.y;focus_.z+=center.z;
            const float framing=object.type==Type::PlayerStart?Config::Studio::PLAYER_FRAME_FACTOR:tool_==Tool::Rotate || tool_==Tool::Scale?Config::Studio::TRANSFORM_FRAME_FACTOR:1.0f;
            camera.frameEditor(focus_,radius(object)*framing);
        }
        else camera.reset(focus_);
    }
}

bool SceneEditor::prefabDependencies() const
{
    ScriptRegistry registry;
    for(int i=0;i<count_;++i)
    {
        const auto& object=at(i);std::error_code error;
        if(object.model[0] && !std::filesystem::is_regular_file(assetFile(object.model.data()),error))return false;
        if(object.surface.texture[0] && !std::filesystem::is_regular_file(assetFile(object.surface.texture.data()),error))return false;
        if(object.behaviour.enabled && registry.find(object.behaviour.className.data())<0)return false;
    }
    return true;
}

bool SceneEditor::addModel(const std::filesystem::path& relative,int anchor,int animation)
{
    if(animation < -1 || animation>=Config::Editor::MAX_MODEL_ANIMATIONS ||
        count_>=Config::Editor::MAX_OBJECTS || relative.empty() || relative.is_absolute() || relative.has_root_name())return false;
    for(const auto& part:relative)if(part==L"..")return false;
    const auto path=relative.wstring(),name=relative.stem().wstring();
    if(path.size()>=Config::Editor::PATH_LENGTH || name.size()>=Config::Editor::NAME_LENGTH)return false;
    finishDrag();Object object;object.type=Type::Model;object.anchor=worldScene_?-1:std::clamp(anchor,-1,Config::STAIR_COUNT-1);object.offset=worldScene_?Vec3{}:Vec3{4,2,0};
    object.modelAnimation=animation;
    wcscpy_s(object.model.data(),object.model.size(),path.c_str());wcscpy_s(object.name.data(),object.name.size(),name.c_str());
    if(!preparePrefabObject(object,selected_))return false;
    objects_[static_cast<size_t>(count_)]=object;selected_=count_++;dirty_=true;reloadArmed_=false;remember();
    feedback_=L"Đã thêm model · F: tìm vật thể";return true;
}

void SceneEditor::duplicate()
{
    finishDrag();
    if(selectionCount()>1)
    {
        if(duplicateLinearArray(2,0,0))feedback_=L"Đã nhân bản nhóm tại chỗ";
        return;
    }
    if(prefabDocument_ && selected_==0){feedback_=L"Gốc prefab được giữ · Chọn vật con để nhân bản";return;}
    if(selected_>=0 && gameplay(at(selected_).type)) {feedback_=L"Không thể xóa, ẩn hoặc nhân bản đối tượng gameplay";return;}
    if(selected_<0 || count_>=Config::Editor::MAX_OBJECTS || at(selected_).type==Type::Island) {feedback_=L"Chỉ nhân bản đồ trang trí hoặc nhóm";return;}
    if(at(selected_).prefabInstance && prefabRoot(selected_)==selected_) {duplicatePrefab();return;}
    auto object=at(selected_);object.editorId=0;object.prefabInstance=0;object.prefabNode=0;object.offset.x+=Config::Editor::POSITION_STEP;
    if(object.type==Type::Spawn)
    {
        object.spawnId=0;
        while(spawnPoint(object.spawnId)>=0)++object.spawnId;
    }
    if(!preparePrefabObject(object,object.parent))return;
    objects_[static_cast<size_t>(count_)]=object;selected_=count_++;dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã nhân bản vật thể";
}

bool SceneEditor::attachModel(const std::filesystem::path& relative,int animation)
{
    if(animation < -1 || animation>=Config::Editor::MAX_MODEL_ANIMATIONS ||
        !componentAllowed() || at(selected_).type==Type::Camera || relative.empty() || relative.is_absolute() || relative.has_root_name())return false;
    for(const auto& part:relative)if(part==L"..")return false;
    const auto path=relative.generic_wstring();if(path.size()>=Config::Editor::PATH_LENGTH)return false;
    if(!worldScene_)for(int i=0;i<count_;++i)if(at(i).parent==selected_)return false;
    finishDrag();auto& object=objects_[static_cast<size_t>(selected_)];object.type=Type::Model;
    if(_wcsicmp(object.model.data(),path.c_str())!=0)object.animator={};
    object.modelAnimation=animation;
    wcscpy_s(object.model.data(),object.model.size(),path.c_str());dirty_=true;remember();feedback_=L"Đã gắn model · Giữ biến đổi và các thành phần";return true;
}

bool SceneEditor::setModelAnimation(int animation)
{
    if(selected_<0 || at(selected_).type!=Type::Model || animation < -1 ||
        animation>=Config::Editor::MAX_MODEL_ANIMATIONS)return false;
    auto& object=objects_[static_cast<size_t>(selected_)];
    if(object.modelAnimation==animation)return true;
    finishDrag();object.modelAnimation=animation;dirty_=true;reloadArmed_=false;remember();
    return true;
}

bool SceneEditor::Animator::valid() const
{
    return std::isfinite(blend) && blend>=0 && blend<=Config::Editor::ANIMATOR_BLEND_MAX &&
        std::all_of(clips.begin(),clips.end(),[](int clip){return clip>=-1 && clip<Config::Editor::MAX_MODEL_ANIMATIONS;});
}

bool SceneEditor::setAnimator(const Animator& settings)
{
    if(selected_<0 || at(selected_).type!=Type::Model || !settings.valid())return false;
    auto& object=objects_[static_cast<size_t>(selected_)];
    if(object.animator==settings)return true;
    finishDrag();object.animator=settings;dirty_=true;reloadArmed_=false;remember();
    return true;
}

bool SceneEditor::setCameraFollow(const Camera::FollowSettings& settings)
{
    if(!cameraFollowAllowed() || !settings.valid())return false;
    finishDrag();
    auto& current=objects_[static_cast<size_t>(selected_)].cameraFollow;
    if(current==settings)return true;
    current=settings;dirty_=true;reloadArmed_=false;remember();return true;
}

void SceneEditor::setAnimationMotion(int index,AnimationState state)
{
    auto& motion=animationMotion_[static_cast<size_t>(index)];
    if(groundedAnimation(state) && (motion.state==AnimationState::Jump ||
        motion.state==AnimationState::Fly || motion.state==AnimationState::Fall))++motion.landings;
    motion.state=state;
}

bool SceneEditor::fitCollider(Vec3 half,Vec3 center)
{
    if(selected_<0 || (at(selected_).type!=Type::Cube && at(selected_).type!=Type::Model))return false;
    finishDrag();auto& collider=objects_[static_cast<size_t>(selected_)].collider;
    collider.enabled=true;collider.center=center;
    collider.half={std::clamp(half.x,Config::Editor::MIN_COLLIDER_HALF,Config::Editor::MAX_COLLIDER_HALF),std::clamp(half.y,Config::Editor::MIN_COLLIDER_HALF,Config::Editor::MAX_COLLIDER_HALF),std::clamp(half.z,Config::Editor::MIN_COLLIDER_HALF,Config::Editor::MAX_COLLIDER_HALF)};
    dirty_=true;remember();feedback_=L"Đã căn hộp va chạm theo model";return true;
}

bool SceneEditor::Collider::validShape() const
{
    using namespace Config::Editor;
    return kind>=ColliderKind::Box && kind<=ColliderKind::Trigger &&
        action>=TriggerAction::Event && action<=TriggerAction::Checkpoint &&
        std::isfinite(radius) && radius>=CAPSULE_MIN_RADIUS && radius<=CAPSULE_MAX_RADIUS &&
        std::isfinite(height) && height>=2*radius && height<=CAPSULE_MAX_HEIGHT;
}

bool SceneEditor::setColliderShape(ColliderKind kind,float radius,float height,TriggerAction action)
{
    if(!worldScene_ || !componentAllowed())return false;
    auto& collider=objects_[static_cast<size_t>(selected_)].collider;
    auto next=collider;next.kind=kind;next.radius=radius;next.height=height;next.action=action;
    if(!next.validShape())return false;
    if(collider.sameShape(next))return true;
    finishDrag();collider=next;
    if(kind==ColliderKind::Capsule && tool_==Tool::Collider)setTool(Tool::Select);
    if(field_>=propertyCount(1))field_=0;
    dirty_=true;reloadArmed_=false;remember();return true;
}

bool SceneEditor::componentAllowed() const
{
    return selected_>=0 && !gameplay(at(selected_).type) && !sceneMarker(at(selected_).type) && at(selected_).type!=Type::Island;
}

bool SceneEditor::hasVisual() const
{
    if(!componentAllowed())return false;
    const auto type=at(selected_).type;return type==Type::Cube || (type>=Type::Tree && type<=Type::Model);
}

bool SceneEditor::attachComponent(Component component)
{
    if(!componentAllowed() || component==Component::Visual)return false;
    finishDrag();auto& object=objects_[static_cast<size_t>(selected_)];
    if(tool_==Tool::Collider && component!=Component::Collider)setTool(Tool::Select);
    if(component==Component::Collider) {inspectorPage_=1;if(object.collider.enabled)return true;object.collider.enabled=true;}
    else if(component==Component::Light) {inspectorPage_=2;if(object.light.enabled)return true;object.light.enabled=true;}
    else
    {
        inspectorPage_=3;
        if(object.behaviour.enabled)return true;
        if(!object.behaviour.className[0]) {ScriptRegistry registry;if(!registry.count())return false;const auto& first=registry.at(0);wcscpy_s(object.behaviour.className.data(),object.behaviour.className.size(),first.name);object.behaviour.values=first.values;object.behaviour.rate=first.rate;}
        object.behaviour.enabled=true;
    }
    field_=0;dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã gắn thành phần · Ctrl+Z: hoàn tác";return true;
}

bool SceneEditor::removeComponent(Component component)
{
    if(!componentAllowed() || (component==Component::Visual && !hasVisual()))return false;
    // Cảnh mây cũ chỉ cho nhóm làm cha; giữ nhóm nếu việc gỡ hình có các con.
    finishDrag();auto& object=objects_[static_cast<size_t>(selected_)];
    if(component==Component::Visual) {object.type=Type::Group;object.model.fill(0);object.modelAnimation=-1;object.animator={};}
    else if(component==Component::Collider) {object.collider={};if(object.type==Type::Cube)object.collider.center={};if(tool_==Tool::Collider)setTool(Tool::Select);}
    else if(component==Component::Light)object.light={};
    else object.behaviour={};
    dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã gỡ thành phần · Đối tượng vẫn được giữ";return true;
}

SceneEditor::SceneEditor() : history_(std::make_unique<std::array<Snapshot,Config::Editor::HISTORY>>())
{
    for(size_t i=0;i<Config::ENVIRONMENT_SITES.size();++i)
    {
        auto& object=objects_[static_cast<size_t>(count_++)];
        object.type=Type::Island;object.site=static_cast<int>(i);
        object.anchor=Config::ENVIRONMENT_SITES[i].cloudId;
    }
    selected_=0;
    remember();
}

void SceneEditor::makeWorld()
{
    clearAnimationMotion();
    finishDrag();worldScene_=true;prefabDocument_=false;prefabVersion_=0;prefabNextNode_=1;for(auto& object:objects_)object=Object{};materials_.clear();prefabs_.clear();count_=0;selected_=-1;
    historyCount_=0;historyIndex_=0;remember();dirty_=true;
}

void SceneEditor::copyRuntime(const SceneEditor& source)
{
    clearAnimationMotion();
    finishDrag();objects_=source.objects_;count_=source.count_;nextEditorId_=source.nextEditorId_;worldScene_=source.worldScene_;prefabDocument_=false;
    selectionIds_.clear();anchorId_=0;
    scenePath_=source.scenePath_;assetRoot_=source.assetRoot_;materials_=source.materials_;prefabs_=source.prefabs_;selected_=-1;open_=false;externalUi_=false;
    historyCount_=0;historyIndex_=0;++revision_;dirty_=false;
}

bool SceneEditor::setBehaviour(const wchar_t* className)
{
    if(!componentAllowed() || !className || std::wcslen(className)>=Config::Editor::NAME_LENGTH)return false;
    finishDrag();auto& behaviour=objects_[static_cast<size_t>(selected_)].behaviour;
    wcscpy_s(behaviour.className.data(),behaviour.className.size(),className);behaviour.enabled=className[0]!=0;
    dirty_=true;reloadArmed_=false;remember();return true;
}

int SceneEditor::playerStartIndex() const
{
    return typeIndex(Type::PlayerStart);
}

int SceneEditor::typeIndex(Type type) const
{
    for(int i=0;i<count_;++i)if(at(i).type==type)return i;
    return -1;
}

float SceneEditor::seaLevel() const
{
    const int index=typeIndex(Type::Sea);
    return index>=0?at(index).offset.y:Config::SEA_Y;
}

void SceneEditor::configureGameplay(Player& player,Camera& camera) const
{
    const int p=playerStartIndex(),c=typeIndex(Type::FollowCamera);
    player.configureGameplay(p<0?Vec3{1,1,1}:at(p).gameplayFactors,p<0?1:at(p).gameplayRate,seaLevel());
    camera.configureGameplay(c<0?Vec3{1,1,1}:at(c).gameplayFactors,c<0?1:at(c).gameplayRate,seaLevel());
}

int SceneEditor::spawnAnchor(int fallback) const
{
    const int index=playerStartIndex();return index<0?fallback:at(index).anchor;
}

bool SceneEditor::ensureGameplayNodes(int startCloud)
{
    if(worldScene_)return true;
    std::array<bool,Config::STAIR_COUNT> present{};int missing=playerStartIndex()<0?1:0;
    for(auto type:{Type::FollowCamera,Type::Sea})if(typeIndex(type)<0)++missing;
    for(int i=0;i<count_;++i)if(at(i).type==Type::CourseCloud)present[static_cast<size_t>(at(i).anchor)]=true;
    for(bool found:present)if(!found)++missing;
    if(!missing)return true;
    if(count_+missing>Config::Editor::MAX_OBJECTS) {feedback_=L"Không đủ chỗ cho các đối tượng gameplay";return false;}
    finishDrag();
    if(playerStartIndex()<0)
    {
        Object object;object.type=Type::PlayerStart;object.anchor=std::clamp(startCloud,0,Config::STAIR_COUNT-1);
        objects_[static_cast<size_t>(count_++)]=object;
    }
    for(auto type:{Type::FollowCamera,Type::Sea})if(typeIndex(type)<0)
    {
        Object object;object.type=type;object.anchor=-1;
        if(type==Type::Sea)object.offset.y=Config::SEA_Y;
        objects_[static_cast<size_t>(count_++)]=object;
    }
    for(int id=0;id<Config::STAIR_COUNT;++id)if(!present[static_cast<size_t>(id)])
    {
        Object object;object.type=Type::CourseCloud;object.anchor=id;objects_[static_cast<size_t>(count_++)]=object;
    }
    // Cảnh cũ được nâng cấp trong bộ nhớ; hoàn tác không được xóa các nút thiết yếu.
    historyCount_=0;historyIndex_=0;remember();dirty_=true;return true;
}

bool SceneEditor::propertyEditable(int page,int field) const
{
    if(selected_<0)return false;
    const auto type=at(selected_).type;
    if(prefabDocument_ && selected_==0 && page==0 && ((field>=0 && field<3) || field==5 || field==7))return false;
    if(page==4)return surfaceAllowed(type) && field>=0 && field<propertyCount(page) && (field<5 || at(selected_).surface.shader==0);
    if(page==6 || page==Config::Studio::ANIMATION_PAGE)return false;
    if(page==Config::Studio::CAMERA_PAGE)return field>=0 && field<propertyCount(page);
    if(sceneMarker(type) && page!=0)return false;
    if(page==5)return surfaceAllowed(type) && field>=0 && field<7 && (field==4 || (field==6?at(selected_).surface.alphaMode==2:at(selected_).surface.texture[0] && (field!=5 || at(selected_).surface.alphaMode==1)));
    if(worldScene_ && page==0 && field==5)return false;
    if(tunable(type) && page==3)return field>=0 && field<4;
    if(type==Type::FollowCamera)return false;
    if(type==Type::Sea)return page==0 && field==1;
    if(gameplay(type))return page==0 && (field<3 || (field==5 && type==Type::PlayerStart));
    if(type==Type::Island)return page==0 && field!=5 && field!=7 && field!=8 && field!=9;
    if(page==1)return field>=0 && field<propertyCount(page);
    if(page==2 && groupLightField(field) && selectionCount()>1){float value=0;bool mixed=false;return selectedLightNumber(field,value,mixed)>0;}
    return true;
}

int SceneEditor::propertyCount(int page) const
{
    if(page==6 || page==Config::Studio::ANIMATION_PAGE)return 0;
    if(page==Config::Studio::CAMERA_PAGE)return cameraFollowAllowed()?(at(selected_).cameraFollow.enabled?4:1):0;
    if(page==5)return selected_>=0 && surfaceAllowed(at(selected_).type)?7:0;
    if(page==4)
    {
        if(selected_<0 || !surfaceAllowed(at(selected_).type))return 0;
        const auto type=at(selected_).type;
        return (type==Type::CourseCloud && at(selected_).anchor!=Config::REST_ISLAND_ID) || type==Type::Sea?7:type==Type::PlayerStart?6:5;
    }
    if(page==0)return Config::Editor::STUDIO_FIELDS;
    if(selected_>=0 && sceneMarker(at(selected_).type))return 0;
    if(selected_>=0 && gameplay(at(selected_).type))return page==3 && tunable(at(selected_).type)?4:0;
    if(page==1 && worldScene_ && componentAllowed())
    {
        switch(at(selected_).collider.kind)
        {
        case ColliderKind::Capsule:return 4;
        case ColliderKind::Trigger:return 9;
        case ColliderKind::Box:return 8;
        }
    }
    return page==1?7:page==2?9:6;
}

void SceneEditor::propagateSurface()
{
    if(selected_<0 || !at(selected_).material[0])return;
    const auto& source=at(selected_);
    for(int i=0;i<count_;++i)if(i!=selected_ && _wcsicmp(at(i).material.data(),source.material.data())==0)objects_[i].surface=source.surface;
}

int SceneEditor::materialUsers(int index) const
{
    if(index<0 || index>=count_ || !at(index).material[0])return 0;
    int users=0;for(int i=0;i<count_;++i)if(_wcsicmp(at(i).material.data(),at(index).material.data())==0)++users;return users;
}

bool SceneEditor::assignMaterial(const std::filesystem::path& relative)
{
    if(selected_<0 || !surfaceAllowed(at(selected_).type)) {feedback_=L"Chọn đối tượng có bề mặt để gán vật liệu";return false;}
    try
    {
        const auto file=assetFile(relative);
        if(file.empty() || !MaterialResource::extension(relative)) {feedback_=L"Vật liệu phải là tệp .crowmat trong dự án";return false;}
        const auto path=std::filesystem::relative(file,std::filesystem::weakly_canonical(assetRoot_)).generic_wstring();
        if(path.size()>=Config::Editor::PATH_LENGTH)return false;
        if(_wcsicmp(path.c_str(),at(selected_).material.data())==0)return true;
        MaterialState loaded;loaded.path=path;
        if(!MaterialResource::load(file,assetRoot_,loaded.saved,loaded.stamp)) {feedback_=L"Không nạp được vật liệu dùng chung · Giữ nguyên cảnh";return false;}
        Surface value=loaded.saved;bool shared=false;
        for(int i=0;i<count_;++i)if(_wcsicmp(at(i).material.data(),path.c_str())==0) {value=at(i).surface;shared=true;break;}
        auto state=std::find_if(materials_.begin(),materials_.end(),[&](const MaterialState& s){return _wcsicmp(s.path.c_str(),path.c_str())==0;});
        if(!shared) {if(state==materials_.end())materials_.push_back(std::move(loaded));else *state=std::move(loaded);}
        finishDrag();auto& object=objects_[selected_];object.surface=value;wcscpy_s(object.material.data(),object.material.size(),path.c_str());
        dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã gán vật liệu dùng chung · Ctrl+S: lưu";return true;
    }
    catch(const std::exception&) {feedback_=L"Không nạp được vật liệu dùng chung · Giữ nguyên cảnh";return false;}
}

bool SceneEditor::saveMaterialAs(const std::filesystem::path& relative)
{
    if(selected_<0 || !surfaceAllowed(at(selected_).type)) {feedback_=L"Chọn đối tượng có bề mặt để gán vật liệu";return false;}
    const auto file=assetFile(relative);std::string stamp;
    if(file.empty() || relative.generic_wstring().size()>=Config::Editor::PATH_LENGTH || !MaterialResource::save(file,assetRoot_,at(selected_).surface,nullptr,stamp))
        {feedback_=L"Không tạo được vật liệu mới · Không ghi đè tệp có sẵn";return false;}
    if(!assignMaterial(relative))return false;
    feedback_=L"Đã tạo vật liệu mới · Bấm trong kho để gán cho vật khác";return true;
}

bool SceneEditor::detachMaterial()
{
    if(selected_<0 || !at(selected_).material[0])return false;
    finishDrag();objects_[selected_].material={};dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã tách riêng · Giữ nguyên màu, ảnh và UV";return true;
}

bool SceneEditor::validateMaterialResources()
{
    for(int i=0;i<count_;++i)if(at(i).material[0])
    {
        const auto& object=at(i);const auto file=assetFile(object.material.data());
        if(file.empty() || !MaterialResource::valid(object.surface,assetRoot_)) {feedback_=L"Vật liệu dùng chung không hợp lệ";return false;}
        bool first=true;
        for(int j=0;j<i;++j)if(_wcsicmp(at(j).material.data(),object.material.data())==0)
        {
            first=false;if(!MaterialResource::equal(at(j).surface,object.surface)) {feedback_=L"Các bản dùng chung vật liệu không đồng nhất";return false;}break;
        }
        if(!first)continue;
        const auto state=std::find_if(materials_.begin(),materials_.end(),[&](const MaterialState& s){return _wcsicmp(s.path.c_str(),object.material.data())==0;});
        std::string bytes;
        if(state==materials_.end() || !MaterialResource::contents(file,bytes)) {feedback_=L"Thiếu vật liệu dùng chung · Khôi phục tệp hoặc tách riêng";return false;}
        if(bytes!=state->stamp) {feedback_=L"Vật liệu đã đổi ngoài editor · Quét lại để nạp, Ctrl+Z để giữ chỉnh sửa";return false;}
    }
    return true;
}

bool SceneEditor::saveMaterialResources()
{
    if(!validateMaterialResources())return false;
    for(auto& state:materials_)
    {
        const Object* source=nullptr;
        for(int i=0;i<count_;++i)if(_wcsicmp(at(i).material.data(),state.path.c_str())==0) {source=&at(i);break;}
        if(!source || MaterialResource::equal(source->surface,state.saved))continue;
        std::string stamp;
        if(!MaterialResource::save(assetFile(state.path),assetRoot_,source->surface,&state.stamp,stamp)) {feedback_=L"Không lưu được vật liệu · Kiểm tra tệp và quyền ghi";return false;}
        state.saved=source->surface;state.stamp=std::move(stamp);
    }
    return true;
}

bool SceneEditor::reloadMaterialResources()
{
    try
    {
        auto candidate=std::make_unique<Objects>(objects_);std::vector<MaterialState> states;
        bool changed=false;
        for(int i=0;i<count_;++i)if(at(i).material[0])
        {
            const auto& path=at(i).material;
            auto state=std::find_if(states.begin(),states.end(),[&](const MaterialState& s){return _wcsicmp(s.path.c_str(),path.data())==0;});
            if(state==states.end())
            {
                MaterialState next;next.path=path.data();
                if(!MaterialResource::load(assetFile(next.path),assetRoot_,next.saved,next.stamp)) {feedback_=L"Không nạp được vật liệu dùng chung · Giữ nguyên cảnh";return false;}
                states.push_back(std::move(next));state=std::prev(states.end());
            }
            changed=changed || !MaterialResource::equal(at(i).surface,state->saved);(*candidate)[i].surface=state->saved;
        }
        for(const auto& old:materials_)if(std::none_of(states.begin(),states.end(),[&](const MaterialState& state){return _wcsicmp(state.path.c_str(),old.path.c_str())==0;}))states.push_back(old);
        finishDrag();materials_=std::move(states);
        if(changed) {objects_=*candidate;dirty_=true;reloadArmed_=false;remember();}
        feedback_=L"Đã nạp lại vật liệu · Ctrl+Z: hoàn tác thay đổi";return true;
    }
    catch(const std::exception&) {feedback_=L"Không nạp được vật liệu dùng chung · Giữ nguyên cảnh";return false;}
}

bool SceneEditor::resetSurface()
{
    if(selected_<0 || !surfaceAllowed(at(selected_).type))return false;
    finishDrag();auto& surface=objects_[static_cast<size_t>(selected_)].surface;
    if(!surface.custom())return true;
    surface={};propagateSurface();dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã khôi phục vật liệu gốc";return true;
}

bool SceneEditor::setTexture(const std::filesystem::path& relative)
{
    if(selected_<0 || !surfaceAllowed(at(selected_).type)) {feedback_=L"Chọn đối tượng có bề mặt để gán texture";return false;}
    const auto path=relative.generic_wstring();
    if(!path.empty() && (path.size()>=Config::Editor::PATH_LENGTH || !EngineProject::relativePath(relative) || !AssetLibrary::imageExtension(relative) || assetFile(relative).empty()))
        {feedback_=L"Texture phải nằm trong dự án và là PNG/JPG/BMP";return false;}
    auto& surface=objects_[static_cast<size_t>(selected_)].surface;
    if(path==surface.texture.data())return true;
    finishDrag();wcscpy_s(surface.texture.data(),surface.texture.size(),path.c_str());
    propagateSurface();dirty_=true;reloadArmed_=false;remember();feedback_=path.empty()?L"Đã gỡ texture · Giữ màu và shader":L"Đã gán texture · F5 để chơi thử";return true;
}

void SceneEditor::setSpawnAnchor(int anchor)
{
    const int index=playerStartIndex();if(index<0)return;
    anchor=std::clamp(anchor,0,Config::STAIR_COUNT-1);if(at(index).anchor==anchor)return;
    finishDrag();objects_[static_cast<size_t>(index)].anchor=anchor;dirty_=true;remember();
}

void SceneEditor::applyCloudOffsets(CloudField& clouds) const
{
    // Đặt lại từ tọa độ sinh theo seed để kéo/hoàn tác không cộng dồn độ lệch.
    for(int id=0;id<clouds.count();++id)clouds.setEditorOffset(clouds.at(id).id,{});
    for(int i=0;i<count_;++i)if(at(i).type==Type::CourseCloud)clouds.setEditorOffset(at(i).anchor,at(i).offset);
}

void SceneEditor::placePlayer(Player& player,const CloudField& clouds,int fallback) const
{
    const int index=playerStartIndex(),anchor=spawnAnchor(fallback);Vec3 p;
    if(index>=0)position(at(index),clouds,clouds.time(),p);
    else
    {
        p=clouds.cloudPosition(anchor);float height=0;
        if(clouds.supportAt(anchor,p.x,p.z,height))p.y=height;
    }
    float height=0;
    const bool supported=clouds.supportAt(anchor,p.x,p.z,height) && std::abs(p.y-height)<=Config::Studio::GIZMO_EPSILON;
    player.placeAt(p,supported?anchor:-1);
}

const wchar_t* SceneEditor::typeName(Type type) const
{
    switch(type)
    {
    case Type::Island:return L"Đảo nền";
    case Type::Tree:return L"Cây phép";
    case Type::Lamp:return L"Đèn trang trí";
    case Type::Crystal:return L"Pha lê";
    case Type::Cloud:return L"Mây trang trí";
    case Type::Model:return L"Model 3D";
    case Type::Group:return L"Nhóm";
    case Type::CourseCloud:return L"Mây gameplay";
    case Type::PlayerStart:return L"Nhân vật · Điểm sinh";
    case Type::Cube:return L"Khối hộp";
    case Type::Camera:return L"Camera";
    case Type::FollowCamera:return L"Camera bám nhân vật";
    case Type::Sea:return L"Biển · Ngưỡng thua";
    case Type::Portal:return L"Cửa chuyển cảnh";
    case Type::Spawn:return L"Điểm đến";
    }
    return L"Vật thể";
}

void SceneEditor::toggle(const Vec3& focus,Camera& camera)
{
    finishDrag();open_=!open_;orbiting_=false;panning_=false;
    if(open_) {focus_=focus;camera.reset(focus_);if(externalUi_)camera.setEditorView(true);}
}

void SceneEditor::remember()
{
    // Mã phiên đi cùng vật qua xóa/Undo; bản sao mới nhận mã riêng.
    for(int i=0;i<count_;++i)
    {
        bool duplicate=false;for(int j=0;j<i;++j)if(objects_[i].editorId==objects_[j].editorId){duplicate=true;break;}
        if(!objects_[i].editorId || duplicate)objects_[i].editorId=nextEditorId_++;
        else nextEditorId_=std::max(nextEditorId_,objects_[i].editorId+1);
    }
    if(selected_<0 || (!selectionIds_.empty() &&
        std::find(selectionIds_.begin(),selectionIds_.end(),at(selected_).editorId)==selectionIds_.end()))
        selectionIds_.clear();
    selectionIds_.erase(std::remove_if(selectionIds_.begin(),selectionIds_.end(),[&](std::uint64_t id){
        return std::none_of(objects_.begin(),objects_.begin()+count_,[&](const Object& object){return object.editorId==id;});
    }),selectionIds_.end());
    if(selectionIds_.size()<2){selectionIds_.clear();anchorId_=selected_>=0?at(selected_).editorId:0;}
    ++revision_;
    if(historyIndex_<historyCount_-1) historyCount_=historyIndex_+1;
    if(historyCount_==Config::Editor::HISTORY)
    {
        for(int i=1;i<historyCount_;++i)(*history_)[static_cast<size_t>(i-1)]=(*history_)[static_cast<size_t>(i)];
        --historyCount_;
    }
    auto& snapshot=(*history_)[static_cast<size_t>(historyCount_)];snapshot.objects=objects_;snapshot.count=count_;snapshot.selected=selected_;snapshot.prefabs=prefabs_;
    historyIndex_=historyCount_++;
    recordSelection();
}

void SceneEditor::restore(const Snapshot& state)
{
    ++revision_;
    objects_=state.objects;count_=state.count;selected_=state.selected;prefabs_=state.prefabs;
    selectionIds_=state.selectionIds;anchorId_=state.anchorId;
    dirty_=true;reloadArmed_=false;
}

void SceneEditor::finishDrag()
{
    if(dragging_ && dragChanged_)
    {
        if(!transformMembers_.empty() && appliedRotation_==0 && appliedGroupFactor_==1)dirty_=dirtyBeforeTransform_;
        else {dirty_=true;remember();}
    }
    transformMembers_.clear();
    dragging_=false;dragChanged_=false;dragAxis_=-1;dragTool_=Tool::Select;
}

int SceneEditor::gizmoAxisAt(int x,int y) const
{
    if(tool_==Tool::Collider)return -1;
    if(selected_>=0 && gameplay(at(selected_).type) && tool_!=Tool::Move)return -1;
    if(!externalUi_ || tool_==Tool::Select || gizmo_.tool!=tool_ || !Config::Studio::VIEWPORT.contains(x,y) || !gizmo_.valid || gizmo_.selected!=selected_ || selected_<0 || !visible(at(selected_)))return -1;
    if(tool_==Tool::Scale && std::abs(x-gizmo_.center.x)<=Config::Studio::SCALE_BOX+Config::Studio::GIZMO_HIT_PIXELS &&
        std::abs(y-gizmo_.center.y)<=Config::Studio::SCALE_BOX+Config::Studio::GIZMO_HIT_PIXELS)return 3;
    if(tool_==Tool::Rotate)
    {
        int result=-1;float nearest=Config::Studio::GIZMO_HIT_PIXELS*Config::Studio::GIZMO_HIT_PIXELS;
        for(int axis=0;axis<3;++axis)if(gizmo_.axes[static_cast<size_t>(axis)])
            for(int segment=0;segment<Config::Studio::ROTATION_SEGMENTS;++segment)
            {
                if(!gizmo_.ringPoints[axis][segment] || !gizmo_.ringPoints[axis][segment+1])continue;
                const auto a=gizmo_.rings[axis][segment],b=gizmo_.rings[axis][segment+1];const float dx=b.x-a.x,dy=b.y-a.y,square=dx*dx+dy*dy;
                if(square<Config::Studio::GIZMO_EPSILON)continue;
                const float t=std::clamp(((x-a.x)*dx+(y-a.y)*dy)/square,0.0f,1.0f);
                const float px=x-a.x-t*dx,py=y-a.y-t*dy,distance=px*px+py*py;
                if(distance<nearest) {nearest=distance;result=axis;}
            }
        return result;
    }
    int result=-1;float nearest=Config::Studio::GIZMO_TIP_HIT_PIXELS*Config::Studio::GIZMO_TIP_HIT_PIXELS;
    // Ưu tiên đầu mũi tên để vẫn chọn được hai trục gần chồng nhau.
    for(int axis=0;axis<3;++axis)if(gizmo_.axes[static_cast<size_t>(axis)])
    {
        const auto end=gizmo_.ends[static_cast<size_t>(axis)];
        const float dx=x-end.x,dy=y-end.y,distance=dx*dx+dy*dy;
        if(distance<nearest) {nearest=distance;result=axis;}
    }
    if(result>=0)return result;
    nearest=Config::Studio::GIZMO_HIT_PIXELS*Config::Studio::GIZMO_HIT_PIXELS;
    for(int axis=0;axis<3;++axis)if(gizmo_.axes[static_cast<size_t>(axis)])
    {
        const auto end=gizmo_.ends[static_cast<size_t>(axis)];
        const float dx=end.x-gizmo_.center.x,dy=end.y-gizmo_.center.y;
        const float t=std::clamp(((x-gizmo_.center.x)*dx+(y-gizmo_.center.y)*dy)/(dx*dx+dy*dy),Config::Studio::GIZMO_SHAFT_START,1.0f);
        const float px=x-gizmo_.center.x-t*dx,py=y-gizmo_.center.y-t*dy,distance=px*px+py*py;
        if(distance<nearest) {nearest=distance;result=axis;}
    }
    return result;
}

int SceneEditor::colliderFaceAt(int x,int y) const
{
    if(!externalUi_ || tool_!=Tool::Collider || !componentAllowed() || !at(selected_).collider.enabled ||
        !visible(at(selected_)) || !colliderGizmo_.valid || colliderGizmo_.selected!=selected_ || !Config::Studio::VIEWPORT.contains(x,y))return -1;
    int result=-1;float nearest=static_cast<float>(Config::Studio::COLLIDER_HIT*Config::Studio::COLLIDER_HIT);
    for(int face=0;face<6;++face)if(colliderGizmo_.visible[face])
    {
        const auto point=colliderGizmo_.points[face];const float dx=x-point.x,dy=y-point.y,square=dx*dx+dy*dy;
        if(square<nearest || (std::abs(square-nearest)<Config::Studio::GIZMO_EPSILON && result>=0 && colliderGizmo_.depths[face]<colliderGizmo_.depths[result])) {nearest=square;result=face;}
    }
    return result;
}

bool SceneEditor::beginColliderDrag(int face,const Ray& ray)
{
    if(!ray.valid || face<0 || face>=6 || !componentAllowed() || !at(selected_).collider.enabled)return false;
    const int axis=face/2;auto direction=transformVector(at(selected_),{axis==0?1.0f:0.0f,axis==1?1.0f:0.0f,axis==2?1.0f:0.0f});
    const float scale=worldScale(at(selected_));direction={direction.x/scale,direction.y/scale,direction.z/scale};
    const float along=ray.direction.x*direction.x+ray.direction.y*direction.y+ray.direction.z*direction.z;
    Vec3 normal{ray.direction.x-direction.x*along,ray.direction.y-direction.y*along,ray.direction.z-direction.z*along};
    const float length=std::sqrt(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);if(length<Config::Studio::GIZMO_EPSILON)return false;
    normal={normal.x/length,normal.y/length,normal.z/length};const auto point=colliderGizmo_.faces[face];
    const float denominator=ray.direction.x*normal.x+ray.direction.y*normal.y+ray.direction.z*normal.z;
    if(std::abs(denominator)<Config::Studio::GIZMO_EPSILON)return false;
    const Vec3 delta{point.x-ray.origin.x,point.y-ray.origin.y,point.z-ray.origin.z};
    const float t=(delta.x*normal.x+delta.y*normal.y+delta.z*normal.z)/denominator;if(t<=0 || !std::isfinite(t))return false;
    finishDrag();axisPlaneOrigin_=point;axisPlaneNormal_=normal;colliderDirection_=direction;dragCollider_=at(selected_).collider;
    dragStart_={ray.origin.x+t*ray.direction.x,ray.origin.y+t*ray.direction.y,ray.origin.z+t*ray.direction.z};
    dragAxis_=face;dragTool_=Tool::Collider;dragging_=true;dragChanged_=false;return true;
}

void SceneEditor::updateColliderDrag(const Input& input,const Ray& ray)
{
    if(!ray.valid || !componentAllowed() || !at(selected_).collider.enabled)return;
    const float denominator=ray.direction.x*axisPlaneNormal_.x+ray.direction.y*axisPlaneNormal_.y+ray.direction.z*axisPlaneNormal_.z;
    if(std::abs(denominator)<Config::Studio::GIZMO_EPSILON)return;
    const Vec3 d{axisPlaneOrigin_.x-ray.origin.x,axisPlaneOrigin_.y-ray.origin.y,axisPlaneOrigin_.z-ray.origin.z};
    const float t=(d.x*axisPlaneNormal_.x+d.y*axisPlaneNormal_.y+d.z*axisPlaneNormal_.z)/denominator;
    if(t<=0 || !std::isfinite(t))return;
    const Vec3 delta{ray.origin.x+t*ray.direction.x-dragStart_.x,ray.origin.y+t*ray.direction.y-dragStart_.y,ray.origin.z+t*ray.direction.z-dragStart_.z};
    const float movement=(delta.x*colliderDirection_.x+delta.y*colliderDirection_.y+delta.z*colliderDirection_.z)/worldScale(at(selected_));
    const int axis=dragAxis_/2;const float sign=dragAxis_%2?1.0f:-1.0f;
    auto coordinate=[](Vec3& v,int index)->float& {return index==0?v.x:index==1?v.y:v.z;};
    const float center=coordinate(dragCollider_.center,axis),half=coordinate(dragCollider_.half,axis),opposite=center-sign*half;
    float face=center+sign*half+movement;
    if(input.sprintHeld() && std::abs(movement)>Config::Studio::GIZMO_EPSILON)face=std::round(face/Config::Editor::GRID)*Config::Editor::GRID;
    const float a=(-Config::Editor::MAX_OFFSET-opposite)*sign,b=(Config::Editor::MAX_OFFSET-opposite)*sign;
    const float minimum=std::max(Config::Editor::MIN_COLLIDER_HALF,std::min(a,b)),maximum=std::min(Config::Editor::MAX_COLLIDER_HALF,std::max(a,b));
    if(minimum>maximum)return;
    const float size=std::clamp((face-opposite)*sign*.5f,minimum,maximum),newCenter=opposite+sign*size;
    auto& collider=objects_[static_cast<size_t>(selected_)].collider;
    if(std::abs(coordinate(collider.half,axis)-size)+std::abs(coordinate(collider.center,axis)-newCenter)<=Config::Studio::GIZMO_EPSILON)return;
    coordinate(collider.half,axis)=size;coordinate(collider.center,axis)=newCenter;
    dragChanged_=true;dirty_=true;reloadArmed_=false;feedback_=L"Đã chỉnh mặt collider · Ctrl+Z: hoàn tác";
}

bool SceneEditor::beginAxisDrag(int axis,const Ray& ray)
{
    if(!propertyEditable(0,axis))return false;
    if(!ray.valid || axis<0 || axis>2 || selected_<0)return false;
    const Vec3 direction{axis==0?1.0f:0.0f,axis==1?1.0f:0.0f,axis==2?1.0f:0.0f};
    const float along=ray.direction.x*direction.x+ray.direction.y*direction.y+ray.direction.z*direction.z;
    Vec3 normal{ray.direction.x-direction.x*along,ray.direction.y-direction.y*along,ray.direction.z-direction.z*along};
    const float length=std::sqrt(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
    if(length<Config::Studio::GIZMO_EPSILON)return false;
    normal={normal.x/length,normal.y/length,normal.z/length};
    const float denominator=ray.direction.x*normal.x+ray.direction.y*normal.y+ray.direction.z*normal.z;
    if(std::abs(denominator)<Config::Studio::GIZMO_EPSILON)return false;
    const Vec3 delta{gizmo_.origin.x-ray.origin.x,gizmo_.origin.y-ray.origin.y,gizmo_.origin.z-ray.origin.z};
    const float t=(delta.x*normal.x+delta.y*normal.y+delta.z*normal.z)/denominator;
    if(t<=0 || !std::isfinite(t))return false;
    finishDrag();axisPlaneOrigin_=gizmo_.origin;axisPlaneNormal_=normal;axisSnapOrigin_=gizmo_.pivot;
    dragStart_={ray.origin.x+t*ray.direction.x,ray.origin.y+t*ray.direction.y,ray.origin.z+t*ray.direction.z};
    if(!beginGroupMove())return false;
    dragOffset_=at(selected_).offset;dragAxis_=axis;dragTool_=Tool::Move;dragging_=true;dragChanged_=false;
    return true;
}

Vec3 SceneEditor::rotationAxis(int axis) const
{
    if(selected_<0)return {};
    if(selectionCount()>1)return {axis==0?1.f:0.f,axis==1?1.f:0.f,axis==2?1.f:0.f};
    const auto& object=at(selected_);const float factor=Config::FULL_TURN/360;
    const float c=std::cos(object.roll*factor),s=std::sin(object.roll*factor),cy=std::cos(object.yaw*factor),sy=std::sin(object.yaw*factor);
    Vec3 result=axis==0?Vec3{c*cy,s*cy,-sy}:axis==1?Vec3{-s,c,0}:Vec3{0,0,1};
    if(object.parent>=0)result=transformVector(at(object.parent),result);
    const float length=std::sqrt(result.x*result.x+result.y*result.y+result.z*result.z);
    return {result.x/length,result.y/length,result.z/length};
}

bool SceneEditor::rayPlaneDirection(const Ray& ray,Vec3 center,Vec3 normal,Vec3& direction)
{
    if(!ray.valid)return false;
    const float denominator=ray.direction.x*normal.x+ray.direction.y*normal.y+ray.direction.z*normal.z;
    if(std::abs(denominator)<Config::Studio::GIZMO_EPSILON)return false;
    const Vec3 offset{center.x-ray.origin.x,center.y-ray.origin.y,center.z-ray.origin.z};
    const float t=(offset.x*normal.x+offset.y*normal.y+offset.z*normal.z)/denominator;
    if(t<=0 || !std::isfinite(t))return false;
    direction={ray.origin.x+t*ray.direction.x-center.x,ray.origin.y+t*ray.direction.y-center.y,ray.origin.z+t*ray.direction.z-center.z};
    const float length=std::sqrt(direction.x*direction.x+direction.y*direction.y+direction.z*direction.z);
    if(length<Config::Studio::GIZMO_EPSILON)return false;
    direction={direction.x/length,direction.y/length,direction.z/length};return true;
}

bool SceneEditor::beginPropertyDrag(int handle,const Ray& ray,int x,int y,const CloudField& clouds)
{
    if(selected_>=0 && gameplay(at(selected_).type))return false;
    if(selected_<0 || handle<0 || handle>3 || (tool_!=Tool::Rotate && tool_!=Tool::Scale))return false;
    if(tool_==Tool::Rotate && (handle>2 || (at(selected_).type==Type::Island && handle!=1)))return false;
    finishDrag();dragTool_=tool_;dragAxis_=handle;transformMouseStart_={static_cast<float>(x),static_cast<float>(y)};
    const auto& object=at(selected_);dragAngles_={object.pitch,object.yaw,object.roll};dragScale_=object.scale;
    axisPlaneOrigin_=gizmo_.pivot;rotationAccumulated_=0;rotationPrevious_=0;
    if(tool_==Tool::Rotate)axisPlaneNormal_=gizmo_.directions[static_cast<size_t>(handle)];
    if(usesGroupPivot() && !beginGroupTransform(clouds,dragTool_)){finishDrag();return false;}
    if(tool_==Tool::Rotate)
    {
        const float denominator=ray.direction.x*axisPlaneNormal_.x+ray.direction.y*axisPlaneNormal_.y+ray.direction.z*axisPlaneNormal_.z;
        rotationScreenFallback_=std::abs(denominator)<Config::Studio::ROTATION_PLANE_EPSILON || !rayPlaneDirection(ray,axisPlaneOrigin_,axisPlaneNormal_,rotationStart_);
        if(rotationScreenFallback_)
        {
            float nearest=std::numeric_limits<float>::max();bool found=false;
            for(int i=0;i<Config::Studio::ROTATION_SEGMENTS;++i)
            {
                if(!gizmo_.ringPoints[handle][i] || !gizmo_.ringPoints[handle][i+1])continue;
                const auto a=gizmo_.rings[handle][i],b=gizmo_.rings[handle][i+1];const float dx=b.x-a.x,dy=b.y-a.y,square=dx*dx+dy*dy;
                if(square<Config::Studio::GIZMO_EPSILON)continue;
                const float t=std::clamp(((x-a.x)*dx+(y-a.y)*dy)/square,0.0f,1.0f),px=x-a.x-t*dx,py=y-a.y-t*dy;
                if(px*px+py*py<nearest)
                {
                    nearest=px*px+py*py;const float length=std::sqrt(square);rotationScreenDirection_={dx/length,dy/length};
                    rotationPixelRate_=length*Config::Studio::ROTATION_SEGMENTS/Config::FULL_TURN;found=true;
                }
            }
            if(!found) {finishDrag();return false;}
        }
    }
    inspectorPage_=0;field_=tool_==Tool::Scale?4:handle==0?8:handle==1?3:9;
    dragging_=true;dragChanged_=false;return true;
}

void SceneEditor::updatePropertyDrag(const Input& input,const Ray& ray)
{
    if(selected_<0)return;
    auto& object=objects_[static_cast<size_t>(selected_)];bool changed=false;
    if(dragTool_==Tool::Rotate)
    {
        float angle=0;
        if(rotationScreenFallback_)
            angle=((input.pointerX()-transformMouseStart_.x)*rotationScreenDirection_.x+(input.pointerY()-transformMouseStart_.y)*rotationScreenDirection_.y)/rotationPixelRate_;
        else
        {
            Vec3 direction;if(!rayPlaneDirection(ray,axisPlaneOrigin_,axisPlaneNormal_,direction))return;
            const Vec3 cross{rotationStart_.y*direction.z-rotationStart_.z*direction.y,rotationStart_.z*direction.x-rotationStart_.x*direction.z,rotationStart_.x*direction.y-rotationStart_.y*direction.x};
            const float relative=std::atan2(cross.x*axisPlaneNormal_.x+cross.y*axisPlaneNormal_.y+cross.z*axisPlaneNormal_.z,rotationStart_.x*direction.x+rotationStart_.y*direction.y+rotationStart_.z*direction.z);
            rotationAccumulated_+=std::remainder(relative-rotationPrevious_,Config::FULL_TURN);rotationPrevious_=relative;angle=rotationAccumulated_;
        }
        if(!transformMembers_.empty())
        {
            if(input.sprintHeld())
            {
                constexpr float step=Config::Editor::ROTATION_STEP*Config::FULL_TURN/360;
                angle=std::round(angle/step)*step;
            }
            angle=std::remainder(angle,Config::FULL_TURN);
            if(std::abs(angle)<Config::Studio::GIZMO_EPSILON)angle=0;
            if(updateGroupRotation(angle))
            {
                dragChanged_=true;dirty_=true;reloadArmed_=false;feedback_=L"Đã xoay nhóm quanh tâm chung";
            }
            return;
        }
        const float initial=dragAxis_==0?dragAngles_.x:dragAxis_==1?dragAngles_.y:dragAngles_.z;
        float value=initial+angle*360/Config::FULL_TURN;
        if(input.sprintHeld() && std::abs(angle)>Config::Studio::GIZMO_EPSILON)value=std::round(value/Config::Editor::ROTATION_STEP)*Config::Editor::ROTATION_STEP;
        value=std::remainder(value,360.0f);float& target=dragAxis_==0?object.pitch:dragAxis_==1?object.yaw:object.roll;
        if(std::abs(target-value)>Config::Studio::GIZMO_EPSILON) {target=value;changed=true;}
    }
    else if(dragTool_==Tool::Scale)
    {
        const float dx=input.pointerX()-transformMouseStart_.x,dy=input.pointerY()-transformMouseStart_.y;float movement=0;
        if(dragAxis_==3)movement=(dx-dy)*Config::Studio::SCALE_CENTER_DIAGONAL;
        else
        {
            const auto end=gizmo_.ends[static_cast<size_t>(dragAxis_)];const float vx=end.x-gizmo_.center.x,vy=end.y-gizmo_.center.y,length=std::sqrt(vx*vx+vy*vy);
            if(length<Config::Studio::GIZMO_EPSILON)return;movement=(dx*vx+dy*vy)/length;
        }
        const float factor=std::exp(std::clamp(movement/Config::Studio::GIZMO_PIXELS*Config::Studio::SCALE_DRAG_RATE,-Config::Studio::SCALE_EXPONENT_LIMIT,Config::Studio::SCALE_EXPONENT_LIMIT));
        if(!transformMembers_.empty())
        {
            const float step=Config::Editor::SCALE_STEP;
            const float requested=input.sprintHeld()?1+std::round((factor-1)/step)*step:factor;
            if(updateGroupScale(requested))
            {
                dragChanged_=true;dirty_=true;reloadArmed_=false;feedback_=L"Đã đổi cỡ cả nhóm quanh tâm chung";
            }
            return;
        }
        float value=dragScale_*factor;
        if(input.sprintHeld() && std::abs(movement)>Config::Studio::GIZMO_EPSILON)value=std::round(value/Config::Editor::SCALE_STEP)*Config::Editor::SCALE_STEP;
        float minimum=Config::Editor::MIN_SCALE,maximum=Config::Editor::MAX_SCALE;
        for(int i=0;i<count_;++i)
        {
            int ancestor=i;while(ancestor>=0 && ancestor!=selected_)ancestor=at(ancestor).parent;
            if(ancestor!=selected_)continue;
            const float relative=worldScale(at(i))/object.scale;
            minimum=std::max(minimum,Config::Editor::MIN_WORLD_SCALE/relative*(1+Config::Studio::SCALE_HIERARCHY_MARGIN));maximum=std::min(maximum,Config::Editor::MAX_WORLD_SCALE/relative*(1-Config::Studio::SCALE_HIERARCHY_MARGIN));
        }
        if(minimum>maximum)return;value=std::clamp(value,minimum,maximum);
        if(std::abs(object.scale-value)>Config::Studio::GIZMO_EPSILON) {object.scale=value;changed=true;}
    }
    if(changed) {dragChanged_=true;dirty_=true;reloadArmed_=false;feedback_=dragTool_==Tool::Rotate?L"Đã xoay · Ctrl+Z: hoàn tác":L"Đã đổi cỡ đồng đều · Ctrl+Z: hoàn tác";}
}

void SceneEditor::undo()
{
    finishDrag();
    if(historyIndex_>0) {restore((*history_)[static_cast<size_t>(--historyIndex_)]);feedback_=L"Đã hoàn tác";}
}

void SceneEditor::redo()
{
    finishDrag();
    if(historyIndex_+1<historyCount_) {restore((*history_)[static_cast<size_t>(++historyIndex_)]);feedback_=L"Đã làm lại";}
}

void SceneEditor::select(int index)
{
    finishDrag();selected_=count_?std::clamp(index,0,count_-1):-1;reloadArmed_=false;
    selectionIds_.clear();anchorId_=selected_>=0?at(selected_).editorId:0;recordSelection();
}

int SceneEditor::firstRow() const
{
    return std::clamp(selected_-Config::Editor::LIST_ROWS/2,0,std::max(0,count_-Config::Editor::LIST_ROWS));
}

int SceneEditor::spawnPoint(int id) const
{
    for(int i=0;i<count_;++i)if(at(i).type==Type::Spawn && at(i).spawnId==id)return i;
    return -1;
}

bool SceneEditor::setPortalLink(int scene,int spawn)
{
    if(selected_<0 || at(selected_).type!=Type::Portal ||
        scene< -1 || scene>=Config::Editor::MAX_PROJECT_SCENES || spawn<0 || spawn>=Config::Editor::MAX_SPAWN_POINTS)return false;
    finishDrag();
    auto& portal=runtimeObject(selected_);
    if(portal.portalScene==scene && portal.spawnId==spawn)return true;
    portal.portalScene=scene;
    portal.spawnId=spawn;
    dirty_=true;remember();
    return true;
}

void SceneEditor::add(Type type,int anchor)
{
    finishDrag();
    if(gameplay(type))return;
    if(type==Type::Island || type==Type::Model || count_>=Config::Editor::MAX_OBJECTS) {feedback_=L"Đã đạt giới hạn vật thể";return;}
    if(sceneMarker(type) && (!worldScene_ || prefabDocument_))return;
    Object object;object.type=type;object.anchor=worldScene_?-1:std::clamp(anchor,-1,Config::STAIR_COUNT-1);
    if(type==Type::Lamp) {object.light.enabled=true;object.light.center={0,3.6f,0};}
    object.offset=worldScene_?Vec3{}:Vec3{4,2,0};
    if(type==Type::Cube)object.collider.center={};
    if(type==Type::Camera) {object.offset={0,Config::Studio::WORLD_CAMERA_HEIGHT,Config::Studio::WORLD_CAMERA_Z};object.pitch=Config::Studio::WORLD_CAMERA_PITCH;}
    if(type==Type::Portal)object.offset.y=Config::Editor::PORTAL_HALF[1];
    if(type==Type::Spawn)while(spawnPoint(object.spawnId)>=0)++object.spawnId;
    if(!preparePrefabObject(object,selected_))return;
    objects_[static_cast<size_t>(count_)]=object;selected_=count_++;
    dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã thêm · F: đưa vật thể vào giữa cảnh";
}

const wchar_t* SceneEditor::prepareErase(SelectionMask& removed,SelectionMask& hidden) const
{
    removed.fill(false);hidden.fill(false);
    if(selected_<0)return L"Chọn đối tượng để xóa";
    SelectionMask roots{};
    for(int i=0;i<count_;++i)roots[i]=selectionRoot(i);
    for(int i=0;i<count_;++i)
    {
        int root=i;
        while(root>=0 && !roots[root])root=at(root).parent;
        if(root<0)continue;
        if(prefabDocument_ && i==0)return L"Không thể xóa gốc prefab";
        if(gameplay(at(i).type))return L"Không thể xóa, ẩn hoặc nhân bản đối tượng gameplay";
        if(at(root).type==Type::Island)hidden[root]=true;
        else
        {
            if(at(i).type==Type::Island)return L"Nhóm chọn chứa đảo nền cố định";
            removed[i]=true;
        }
    }
    return nullptr;
}

const wchar_t* SceneEditor::eraseProblem() const
{
    SelectionMask removed{},hidden{};
    return prepareErase(removed,hidden);
}

void SceneEditor::erase()
{
    finishDrag();
    SelectionMask removed{},hidden{};
    if(const auto problem=prepareErase(removed,hidden)){feedback_=problem;return;}
    bool erased=false,hid=false;
    std::array<int,Config::Editor::MAX_OBJECTS> indices;
    indices.fill(-1);
    int remaining=0;
    for(int i=0;i<count_;++i)
    {
        erased=erased || removed[i];
        hid=hid || (hidden[i] && at(i).visible);
        if(!removed[i])indices[i]=remaining++;
    }
    if(!erased && !hid){feedback_=L"Đã ẩn đảo nền · Có thể hiện lại ở thuộc tính";return;}

    // Lập đủ ánh xạ trước khi dồn mảng để cha có chỉ số lớn hơn con vẫn được giữ đúng.
    const int previousCount=count_;
    int nextSelection=-1;
    for(int i=0;i<previousCount;++i)if(indices[i]>=0)
    {
        const int destination=indices[i];
        objects_[destination]=objects_[i];
        auto& object=objects_[destination];
        if(hidden[i])object.visible=false;
        if(object.parent>=0)object.parent=indices[object.parent];
        if(i>=selected_ && nextSelection<0)nextSelection=destination;
    }
    count_=remaining;
    for(int i=count_;i<previousCount;++i)objects_[i]={};
    prefabs_.erase(std::remove_if(prefabs_.begin(),prefabs_.end(),[&](const PrefabLink& link){
        return std::none_of(objects_.begin(),objects_.begin()+count_,[&](const Object& object){return object.prefabInstance==link.id;});
    }),prefabs_.end());
    selected_=nextSelection>=0?nextSelection:count_-1;
    if(erased){selectionIds_.clear();anchorId_=selected_>=0?at(selected_).editorId:0;}
    gizmo_={};colliderGizmo_={};dirty_=true;reloadArmed_=false;remember();
    feedback_=erased?(hid?L"Đã xóa lựa chọn và ẩn đảo nền · Ctrl+Z: hoàn tác":L"Đã xóa lựa chọn cùng các nhánh con · Ctrl+Z: hoàn tác"):L"Đã ẩn đảo nền · Có thể hiện lại ở thuộc tính";
}

void SceneEditor::adjust(int field,float direction)
{
    finishDrag();
    if(selected_<0)return;
    if(!propertyEditable(0,field)) {feedback_=L"Gameplay: chỉnh vị trí; đổi bậc tại điểm sinh";return;}
    auto& o=objects_[static_cast<size_t>(selected_)];
    const Object previous=o;
    if(field<3)
    {
        float* coordinate=field==0?&o.offset.x:field==1?&o.offset.y:&o.offset.z;
        *coordinate=std::clamp(*coordinate+direction*Config::Editor::POSITION_STEP,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET);
    }
    else if(field==3) o.yaw=std::remainder(o.yaw+direction*Config::Editor::ROTATION_STEP,360.0f);
    else if(field==4) o.scale=std::clamp(o.scale+direction*Config::Editor::SCALE_STEP,Config::Editor::MIN_SCALE,Config::Editor::MAX_SCALE);
    else if(field==5 && o.type!=Type::Island) o.anchor=std::clamp(o.anchor+static_cast<int>(direction),gameplay(o.type)?0:-1,Config::STAIR_COUNT-1);
    else if(field==6) o.visible=!o.visible;
    else if(field==7 && o.type!=Type::Island)
    {
        int candidate=std::clamp(o.parent+static_cast<int>(direction),-1,count_-1);
        while(candidate>=0 && (worldScene_?candidate==selected_:at(candidate).type!=Type::Group))
        {
            candidate+=direction>0?1:-1;
            if(candidate>=count_) {candidate=-1;break;}
        }
        if(prefabDocument_ && candidate<0){feedback_=L"Vật con phải nằm trong gốc prefab";return;}
        int parent=candidate;
        while(parent>=0) {if(parent==selected_) {feedback_=L"Không thể tạo vòng lặp cha/con";return;}parent=at(parent).parent;}
        o.parent=candidate;
    }
    else if(field==8 && o.type!=Type::Island) o.pitch=std::remainder(o.pitch+direction*Config::Editor::ROTATION_STEP,360.0f);
    else if(field==9 && o.type!=Type::Island) o.roll=std::remainder(o.roll+direction*Config::Editor::ROTATION_STEP,360.0f);
    else return;
    for(int i=0;i<count_;++i)
    {
        const float scale=worldScale(at(i));
        if(depth(i)>Config::Editor::MAX_NODE_DEPTH || !std::isfinite(scale) || scale<Config::Editor::MIN_WORLD_SCALE || scale>Config::Editor::MAX_WORLD_SCALE)
        {
            o=previous;feedback_=L"Nhóm quá sâu hoặc tỉ lệ kế thừa vượt giới hạn";return;
        }
    }
    dirty_=true;reloadArmed_=false;remember();feedback_=externalUi_?L"Đã chỉnh · Ctrl+S: lưu cảnh":L"Đã chỉnh · F5: lưu cảnh";
}

void SceneEditor::adjustProperty(int field,float direction)
{
    if(!propertyEditable(inspectorPage_,field)) {feedback_=L"Trường này không nhận số hoặc đang bị khóa";return;}
    if(inspectorPage_==0) {adjust(field,direction);return;}
    if(inspectorPage_==Config::Studio::CAMERA_PAGE)
    {
        if(!std::isfinite(direction) || direction==0)return;
        if(field==0)
        {
            auto settings=at(selected_).cameraFollow;
            settings.enabled=!settings.enabled;setCameraFollow(settings);
            return;
        }
        float value=0,minimum=0,maximum=0;
        if(propertyNumber(inspectorPage_,field,value) && propertyNumberRange(inspectorPage_,field,minimum,maximum))
            setPropertyNumber(inspectorPage_,field,std::clamp(value+direction*Config::Editor::POSITION_STEP,minimum,maximum));
        return;
    }
    finishDrag();if(selected_<0)return;
    if(inspectorPage_==2 && selectionCount()>1)
    {
        if(!std::isfinite(direction) || direction==0)return;
        if(field==0){setSelectedLightsEnabled(direction>0);return;}
        if(groupLightField(field))
        {
            float step=Config::Editor::LIGHT_COLOR_STEP;
            if(field==1)step=Config::Editor::LIGHT_POWER_STEP;
            else if(field==2)step=Config::Editor::LIGHT_RANGE_STEP;
            else if(field>=6)step=Config::Editor::POSITION_STEP;
            changeSelectedLightNumber(field,direction*step,true);
            return;
        }
    }
    auto& object=objects_[static_cast<size_t>(selected_)];
    if(inspectorPage_==5)
    {
        if(field==4)object.surface.alphaMode=(object.surface.alphaMode+(direction>0?1:2))%3;
        else if(field==6)object.surface.opacity=std::clamp(object.surface.opacity+direction*Config::Editor::OPACITY_STEP,0.0f,1.0f);
        else if(field==5)object.surface.alphaCutoff=std::clamp(object.surface.alphaCutoff+direction*Config::Editor::ALPHA_CUTOFF_STEP,0.0f,1.0f);
        else
        {
            auto& value=object.surface.uv[static_cast<size_t>(field)];
            value=std::clamp(value+direction*Config::Editor::UV_STEP,field<2?Config::Editor::MIN_UV_TILE:-Config::Editor::MAX_UV_OFFSET,field<2?Config::Editor::MAX_UV_TILE:Config::Editor::MAX_UV_OFFSET);
        }
        propagateSurface();dirty_=true;reloadArmed_=false;remember();feedback_=field>=4?L"Đã chỉnh alpha và độ đục · F5 để chơi thử":L"Đã chỉnh UV · F5 để chơi thử";return;
    }
    if(inspectorPage_==4)
    {
        auto& surface=object.surface;
        if(field==0)surface.shader=1-surface.shader;
        else
        {
            float& value=field==1?surface.tint.x:field==2?surface.tint.y:field==3?surface.tint.z:field==4?surface.emission:field==5?surface.effect:surface.speed;
            const float maximum=field<4?1.0f:field==4?Config::Editor::MAX_EMISSION:Config::Editor::MAX_SURFACE_EFFECT;
            value=std::clamp(value+direction*Config::Editor::MATERIAL_STEP,0.0f,maximum);
        }
        propagateSurface();dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã chỉnh vật liệu · F5 để chơi thử";return;
    }
    if(tunable(object.type) && inspectorPage_==3)
    {
        float& value=field==0?object.gameplayFactors.x:field==1?object.gameplayFactors.y:field==2?object.gameplayFactors.z:object.gameplayRate;
        value=std::clamp(value+direction*Config::Editor::GAME_FACTOR_STEP,Config::Editor::MIN_GAME_FACTOR,Config::Editor::MAX_GAME_FACTOR);
        dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã chỉnh thông số game · F5 để chơi thử";return;
    }
    if(object.type==Type::Island) {feedback_=L"Hãy gắn va chạm/đèn vào vật thể hoặc nhóm riêng";return;}
    auto coordinate=[](Vec3& v,int index)->float& {return index==0?v.x:index==1?v.y:v.z;};
    if(inspectorPage_==3)
    {
        if(field==1)
        {
            ScriptRegistry registry;int index=registry.find(object.behaviour.className.data());
            index+=direction>0?1:-1;if(index>=registry.count())index=-1;if(index<-1)index=registry.count()-1;
            object.behaviour={};
            if(index>=0) {const auto& entry=registry.at(index);wcscpy_s(object.behaviour.className.data(),object.behaviour.className.size(),entry.name);object.behaviour.enabled=true;object.behaviour.values=entry.values;object.behaviour.rate=entry.rate;}
        }
        else if(field==0) {if(!object.behaviour.className[0]) {feedback_=L"Chọn lớp C++ trước khi bật hành vi";return;}object.behaviour.enabled=!object.behaviour.enabled;}
        else if(field>=2 && field<=4) {auto& value=coordinate(object.behaviour.values,field-2);value=std::clamp(value+direction*Config::Editor::POSITION_STEP,-Config::Editor::MAX_SCRIPT_VALUE,Config::Editor::MAX_SCRIPT_VALUE);}
        else if(field==5)object.behaviour.rate=std::clamp(object.behaviour.rate+direction*Config::Editor::SCALE_STEP,0.0f,Config::Editor::MAX_SCRIPT_VALUE);
        else return;
    }
    else if(inspectorPage_==1)
    {
        const auto& collider=object.collider;
        const bool capsule=collider.kind==ColliderKind::Capsule;
        if(worldScene_ && field==(capsule?3:7))
        {
            const auto next=static_cast<ColliderKind>((static_cast<int>(collider.kind)+(direction>0?1:2))%3);
            setColliderShape(next,collider.radius,collider.height,collider.action);return;
        }
        if(worldScene_ && collider.kind==ColliderKind::Trigger && field==8)
        {
            const auto next=static_cast<TriggerAction>((static_cast<int>(collider.action)+(direction>0?1:2))%3);
            setColliderShape(collider.kind,collider.radius,collider.height,next);return;
        }
        if(capsule && (field==1 || field==2))
        {
            float value=0,minimum=0,maximum=0;
            if(std::isfinite(direction) && propertyNumber(1,field,value) && propertyNumberRange(1,field,minimum,maximum))
                setPropertyNumber(1,field,std::clamp(value+direction*Config::Editor::CAPSULE_STEP,minimum,maximum));
            return;
        }
        if(field==0)object.collider.enabled=!object.collider.enabled;
        else if(field>=1 && field<=3)
        {
            float& value=coordinate(object.collider.half,field-1);
            value=std::clamp(value+direction*Config::Editor::POSITION_STEP,Config::Editor::MIN_COLLIDER_HALF,Config::Editor::MAX_COLLIDER_HALF);
        }
        else if(field>=4 && field<=6)
        {
            float& value=coordinate(object.collider.center,field-4);
            value=std::clamp(value+direction*Config::Editor::POSITION_STEP,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET);
        }
        else return;
    }
    else
    {
        if(field==0)object.light.enabled=!object.light.enabled;
        else if(field==1)object.light.power=std::clamp(object.light.power+direction*Config::Editor::LIGHT_POWER_STEP,0.0f,Config::Editor::MAX_LIGHT_POWER);
        else if(field==2)object.light.range=std::clamp(object.light.range+direction*Config::Editor::LIGHT_RANGE_STEP,Config::Editor::MIN_LIGHT_RANGE,Config::Editor::MAX_LIGHT_RANGE);
        else if(field>=3 && field<=5)
        {
            float& value=coordinate(object.light.color,field-3);
            value=std::clamp(value+direction*Config::Editor::LIGHT_COLOR_STEP,0.0f,1.0f);
        }
        else if(field>=6 && field<=8)
        {
            float& value=coordinate(object.light.center,field-6);
            value=std::clamp(value+direction*Config::Editor::POSITION_STEP,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET);
        }
        else return;
    }
    dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã chỉnh va chạm/đèn · Ctrl+S: lưu · F5: chạy thử";
}

const SceneEditor::Object* SceneEditor::island(int site) const
{
    for(int i=0;i<count_;++i)if(at(i).type==Type::Island && at(i).site==site)return &at(i);
    return nullptr;
}

bool SceneEditor::islandBase(int index,const CloudField& clouds,double time,Vec3& center,float& yaw)
{
    if(index<0 || index>=static_cast<int>(Config::ENVIRONMENT_SITES.size()))return false;
    const auto& site=Config::ENVIRONMENT_SITES[static_cast<size_t>(index)];
    if(site.cloudId>=clouds.count())return false;
    const Vec3 origin=clouds.at(site.cloudId).positionAt(clouds.renderTime());
    const Vec3 next=clouds.at(std::min(site.cloudId+1,clouds.count()-1)).positionAt(clouds.renderTime());
    const float length=std::hypot(next.x-origin.x,next.z-origin.z);
    const float tx=length>0?(next.x-origin.x)/length:0,tz=length>0?(next.z-origin.z)/length:1;
    const float nx=tz*site.side,nz=-tx*site.side;
    yaw=std::atan2(nx,nz);
    for(int attempt=0;attempt<Config::ENV_PLACEMENT_ATTEMPTS;++attempt)
    {
        const float offset=Config::ENV_SIDE_DISTANCE+attempt*Config::ENV_PLACEMENT_STEP;
        center={origin.x+nx*offset+tx*Config::ENV_FORWARD_OFFSET,
            origin.y+Config::ENV_HEIGHT_OFFSET+Config::ENV_BOB_HEIGHT*static_cast<float>(std::sin(time*Config::ENV_BOB_SPEED+index)),
            origin.z+nz*offset+tz*Config::ENV_FORWARD_OFFSET};
        bool clear=true;
        const float margin=Config::ENV_ISLAND_RADIUS*1.2f*site.scale+Config::ENV_PATH_MARGIN;
        for(int k=0;k<clouds.count();++k)
        {
            const auto p=clouds.at(k).positionAt(clouds.renderTime());
            if(std::hypot(center.x-p.x,center.z-p.z)<margin) {clear=false;break;}
        }
        if(clear)return true;
    }
    return false;
}

bool SceneEditor::position(const Object& o,const CloudField& clouds,double time,Vec3& result) const
{
    if(o.type==Type::Sea) {result={0,o.offset.y,0};return true;}
    if(o.type==Type::FollowCamera)
    {
        const int index=playerStartIndex();Vec3 spawn{};
        if(index>=0)position(at(index),clouds,time,spawn);
        Camera camera;camera.configureGameplay(o.gameplayFactors,o.gameplayRate,seaLevel());camera.reset(spawn);
        result=camera.position();return true;
    }
    if(o.type==Type::CourseCloud) {result=clouds.cloudPositionAt(o.anchor,time);return true;}
    if(o.type==Type::PlayerStart)
    {
        result=clouds.cloudPositionAt(o.anchor,time);result.x+=o.offset.x;result.z+=o.offset.z;
        float height=0;if(clouds.supportAtTime(o.anchor,result.x,result.z,height,time))result.y=height;
        result.y+=o.offset.y;return true;
    }
    if(o.type==Type::Island)
    {
        float yaw=0;if(!islandBase(o.site,clouds,time+presentationOffset_,result,yaw))return false;
    }
    else
    {
        if(o.anchor>=clouds.count())return false;
        result=o.anchor<0?Vec3{}:clouds.cloudPositionAt(o.anchor,time);
    }
    if(o.parent>=0)
    {
        if(!position(at(o.parent),clouds,time,result))return false;
        const auto delta=transformVector(at(o.parent),o.offset);
        result.x+=delta.x;result.y+=delta.y;result.z+=delta.z;
    }
    else {result.x+=o.offset.x;result.y+=o.offset.y;result.z+=o.offset.z;}
    return true;
}

float SceneEditor::radius(const Object& o) const
{
    return worldScale(o)*(o.type==Type::Island?Config::Editor::PICK_RADII[0]*Config::ENVIRONMENT_SITES[static_cast<size_t>(o.site)].scale:Config::Editor::PICK_RADII[static_cast<size_t>(o.type)]);
}

int SceneEditor::pick(const Ray& ray,const CloudField& clouds) const
{
    if(!ray.valid)return -1;
    int result=-1;float nearest=Config::CAMERA_FAR;
    CloudContact cloudContact;
    const Vec3 end{ray.origin.x+ray.direction.x*Config::CAMERA_FAR,ray.origin.y+ray.direction.y*Config::CAMERA_FAR,ray.origin.z+ray.direction.z*Config::CAMERA_FAR};
    const auto* hitCloud=clouds.findLanding(ray.origin,end,clouds.renderTime(),clouds.renderTime(),cloudContact);
    for(int i=0;i<count_;++i)
    {
        const auto& o=at(i);Vec3 p;
        if(!visible(o) || !position(o,clouds,clouds.renderTime(),p))continue;
        if(o.type==Type::Sea)
        {
            if(std::abs(ray.direction.y)>Config::Studio::GIZMO_EPSILON)
            {
                const float distance=(p.y-ray.origin.y)/ray.direction.y;
                if(distance>=0 && distance<nearest) {nearest=distance;result=i;}
            }
            continue;
        }
        if(o.type==Type::CourseCloud)
        {
            if(hitCloud && hitCloud->id==o.anchor)
            {
                const float distance=cloudContact.fraction*Config::CAMERA_FAR;
                if(distance<nearest) {nearest=distance;result=i;}
            }
            continue;
        }
        const auto center=transformVector(o,{0,Config::Editor::PICK_CENTER_Y[static_cast<size_t>(o.type)],0});
        p.x+=center.x;p.y+=center.y;p.z+=center.z;
        const Vec3 d{ray.origin.x-p.x,ray.origin.y-p.y,ray.origin.z-p.z};
        const float b=d.x*ray.direction.x+d.y*ray.direction.y+d.z*ray.direction.z;
        const float c=d.x*d.x+d.y*d.y+d.z*d.z-radius(o)*radius(o),disc=b*b-c;
        if(disc<0)continue;
        const float distance=std::max(0.0f,-b-std::sqrt(disc));
        if(-b+std::sqrt(disc)>0 && distance<nearest) {nearest=distance;result=i;}
    }
    return result;
}

void SceneEditor::writeData(std::ostream& out) const
{
    out.imbue(std::locale::classic());
    const bool markers=std::any_of(objects_.begin(),objects_.begin()+count_,[](const Object& object){return sceneMarker(object.type);});
    const auto end=objects_.begin()+count_;
    const bool followCameras=std::any_of(objects_.begin(),end,[](const Object& object){return !(object.cameraFollow==Camera::FollowSettings{});});
    const bool colliderShapes=followCameras || std::any_of(objects_.begin(),end,[](const Object& object){return !object.collider.sameShape(Collider{});});
    const bool animators=colliderShapes || std::any_of(objects_.begin(),end,[](const Object& object){return !(object.animator==Animator{});});
    const bool animations=animators || std::any_of(objects_.begin(),end,[](const Object& object){return object.modelAnimation>=0;});
    out<<"AIKA_DXLIB_SCENE "<<(followCameras?17:colliderShapes?16:animators?15:animations?14:markers?13:12)
        <<' '<<count_<<' '<<worldScene_<<'\n'<<std::setprecision(9);
    for(int i=0;i<count_;++i)
    {
        const auto& o=at(i);
        out<<static_cast<int>(o.type)<<' '<<o.site<<' '<<o.anchor<<' '<<o.offset.x<<' '<<o.offset.y<<' '<<o.offset.z<<' '<<o.yaw<<' '<<o.scale<<' '<<o.visible<<' '<<o.parent<<' '<<o.pitch<<' '<<o.roll<<' '
            <<std::quoted(std::filesystem::path(o.name.data()).u8string())<<' '<<std::quoted(std::filesystem::path(o.model.data()).generic_u8string())
            <<' '<<o.collider.enabled<<' '<<o.collider.half.x<<' '<<o.collider.half.y<<' '<<o.collider.half.z
            <<' '<<o.collider.center.x<<' '<<o.collider.center.y<<' '<<o.collider.center.z
            <<' '<<o.light.enabled<<' '<<o.light.power<<' '<<o.light.range<<' '<<o.light.color.x<<' '<<o.light.color.y<<' '<<o.light.color.z
            <<' '<<o.light.center.x<<' '<<o.light.center.y<<' '<<o.light.center.z
            <<' '<<o.behaviour.enabled<<' '<<std::quoted(std::filesystem::path(o.behaviour.className.data()).u8string())
            <<' '<<o.behaviour.values.x<<' '<<o.behaviour.values.y<<' '<<o.behaviour.values.z<<' '<<o.behaviour.rate
            <<' '<<o.gameplayFactors.x<<' '<<o.gameplayFactors.y<<' '<<o.gameplayFactors.z<<' '<<o.gameplayRate
            <<' '<<o.surface.shader<<' '<<o.surface.tint.x<<' '<<o.surface.tint.y<<' '<<o.surface.tint.z
            <<' '<<o.surface.emission<<' '<<o.surface.effect<<' '<<o.surface.speed
            <<' '<<std::quoted(std::filesystem::path(o.surface.texture.data()).generic_u8string())
            <<' '<<o.surface.uv[0]<<' '<<o.surface.uv[1]<<' '<<o.surface.uv[2]<<' '<<o.surface.uv[3]
            <<' '<<std::quoted(std::filesystem::path(o.material.data()).generic_u8string())<<' '<<o.surface.alphaMode<<' '<<o.surface.alphaCutoff<<' '<<o.surface.opacity<<' '<<o.prefabInstance<<' '<<o.prefabNode;
        if(markers && sceneMarker(o.type))out<<' '<<o.portalScene<<' '<<o.spawnId;
        if(animations)out<<' '<<o.modelAnimation;
        if(animators)
        {
            out<<' '<<o.animator.enabled<<' '<<o.animator.blend;
            for(int clip:o.animator.clips)out<<' '<<clip;
        }
        if(colliderShapes)
            out<<' '<<static_cast<int>(o.collider.kind)<<' '<<static_cast<int>(o.collider.action)
                <<' '<<o.collider.radius<<' '<<o.collider.height;
        if(followCameras)
            out<<' '<<o.cameraFollow.enabled<<' '<<o.cameraFollow.distance<<' '<<o.cameraFollow.height<<' '<<o.cameraFollow.rate;
        out<<'\n';
    }
    out<<"CROW_PREFAB_LINKS 1 "<<prefabs_.size()<<'\n';
    for(const auto& link:prefabs_)out<<link.id<<' '<<std::quoted(std::filesystem::path(link.path).generic_u8string())<<' '<<std::quoted(link.stamp)<<' '<<link.base->version<<' '<<std::quoted(link.base->text)<<'\n';
}

bool SceneEditor::save(const std::filesystem::path& path)
{
    if(prefabDocument_){feedback_=L"Dùng Lưu prefab để lưu nguồn đang chỉnh";return false;}
    finishDrag();
    try
    {
        if(path.has_parent_path())std::filesystem::create_directories(path.parent_path());
        auto temporary=path;temporary+=L".tmp";
        std::ofstream out(temporary,std::ios::trunc);out.imbue(std::locale::classic());
        writeData(out);
        out.flush();const bool success=out.good();out.close();
        if(success && !out.fail() && !saveMaterialResources())return false;
        if(!success || out.fail() || !MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            {feedback_=L"Không lưu được cảnh · Bản đã lưu vẫn được giữ";return false;}
        scenePath_=path;dirty_=false;reloadArmed_=false;feedback_=externalUi_?L"Đã lưu cảnh":L"Đã lưu cảnh · Lần mở game sau sẽ tự nạp";return true;
    }
    catch(const std::exception&) {feedback_=L"Không lưu được · Kiểm tra quyền ghi thư mục";return false;}
}

bool SceneEditor::load(const std::filesystem::path& path)
{
    if(prefabDocument_){feedback_=L"Quay lại cảnh trước khi nạp scene khác";return false;}
    finishDrag();
    try
    {
        std::error_code sizeError;const auto size=std::filesystem::file_size(path,sizeError);
        if(sizeError || size>Config::Editor::MAX_SCENE_BYTES) {feedback_=L"Không đọc được cảnh · Giữ nguyên cảnh hiện tại";return false;}
        std::ifstream in(path);in.imbue(std::locale::classic());
        if(!in) {feedback_=L"Chưa có tệp cảnh · Dùng cảnh hiện tại";return false;}
        if(!readData(in))return false;
        scenePath_=path;return true;
    }
    catch(const std::exception&) {feedback_=L"Không đọc được cảnh · Giữ nguyên cảnh hiện tại";return false;}
}

bool SceneEditor::readData(std::istream& in,bool resolveMaterials,bool allowLinks)
{
    try
    {
        in.imbue(std::locale::classic());
        std::string magic;int version=0,count=0,world=0;auto candidateStorage=std::make_unique<Objects>();auto& candidate=*candidateStorage;
        bool valid=static_cast<bool>(in>>magic>>version>>count) && magic=="AIKA_DXLIB_SCENE" && version>=1 && version<=Config::Editor::FORMAT_VERSION &&
            count>=0 && count<=Config::Editor::MAX_OBJECTS;
        if(valid && version>=5)valid=static_cast<bool>(in>>world) && (world==0 || world==1);
        if(!world)valid=valid && count>=static_cast<int>(Config::ENVIRONMENT_SITES.size());
        std::array<bool,Config::ENVIRONMENT_SITES.size()> sites{};
        std::array<bool,Config::Editor::MAX_SPAWN_POINTS> spawns{};
        std::array<bool,Config::STAIR_COUNT> courseClouds{};int playerStarts=0,gameplayCount=0,followCameras=0,seas=0;
        for(int i=0;valid && i<count;++i)
        {
            auto& o=candidate[static_cast<size_t>(i)];int type=-1,visible=-1;
            valid=static_cast<bool>(in>>type>>o.site>>o.anchor>>o.offset.x>>o.offset.y>>o.offset.z>>o.yaw>>o.scale>>visible);
            valid=valid && type>=0 && type<=static_cast<int>(version==1?Type::Cloud:version<4?Type::Group:version<5?Type::PlayerStart:version<6?Type::Camera:version<13?Type::Sea:Type::Spawn) && (visible==0 || visible==1) &&
                o.anchor>=(version<5?0:-1) && o.anchor<Config::STAIR_COUNT && std::isfinite(o.offset.x) && std::isfinite(o.offset.y) && std::isfinite(o.offset.z) &&
                std::abs(o.offset.x)<=Config::Editor::MAX_OFFSET && std::abs(o.offset.y)<=Config::Editor::MAX_OFFSET && std::abs(o.offset.z)<=Config::Editor::MAX_OFFSET &&
                std::isfinite(o.yaw) && std::abs(o.yaw)<=360 && std::isfinite(o.scale) && o.scale>=Config::Editor::MIN_SCALE && o.scale<=Config::Editor::MAX_SCALE;
            if(valid && version>=2)
            {
                std::string name,model;
                valid=static_cast<bool>(in>>o.parent>>o.pitch>>o.roll>>std::quoted(name)>>std::quoted(model));
                valid=valid && o.parent>=-1 && o.parent<count && o.parent!=i && std::isfinite(o.pitch) && std::abs(o.pitch)<=360 && std::isfinite(o.roll) && std::abs(o.roll)<=360;
                const auto wideName=std::filesystem::u8path(name).wstring(),wideModel=std::filesystem::u8path(model).wstring();
                valid=valid && wideName.size()<o.name.size() && wideModel.size()<o.model.size();
                if(valid) {wcscpy_s(o.name.data(),o.name.size(),wideName.c_str());wcscpy_s(o.model.data(),o.model.size(),wideModel.c_str());}
            }
            if(!valid)break;
            if(version>=3)
            {
                int solid=-1,light=-1;
                valid=static_cast<bool>(in>>solid>>o.collider.half.x>>o.collider.half.y>>o.collider.half.z
                    >>o.collider.center.x>>o.collider.center.y>>o.collider.center.z
                    >>light>>o.light.power>>o.light.range>>o.light.color.x>>o.light.color.y>>o.light.color.z
                    >>o.light.center.x>>o.light.center.y>>o.light.center.z);
                auto range=[](float value,float minimum,float maximum) {return std::isfinite(value) && value>=minimum && value<=maximum;};
                auto vectorRange=[&](Vec3 value,float minimum,float maximum) {return range(value.x,minimum,maximum)&&range(value.y,minimum,maximum)&&range(value.z,minimum,maximum);};
                valid=valid && (solid==0 || solid==1) && (light==0 || light==1) &&
                    vectorRange(o.collider.half,Config::Editor::MIN_COLLIDER_HALF,Config::Editor::MAX_COLLIDER_HALF) &&
                    vectorRange(o.collider.center,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET) &&
                    vectorRange(o.light.center,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET) &&
                    vectorRange(o.light.color,0,1) && range(o.light.power,0,Config::Editor::MAX_LIGHT_POWER) && range(o.light.range,Config::Editor::MIN_LIGHT_RANGE,Config::Editor::MAX_LIGHT_RANGE);
                o.collider.enabled=solid==1;o.light.enabled=light==1;
                if(!valid)break;
            }
            if(version>=5)
            {
                int enabled=-1;std::string name;
                valid=static_cast<bool>(in>>enabled>>std::quoted(name)>>o.behaviour.values.x>>o.behaviour.values.y>>o.behaviour.values.z>>o.behaviour.rate);
                const auto wide=std::filesystem::u8path(name).wstring();
                valid=valid && (enabled==0 || enabled==1) && wide.size()<o.behaviour.className.size() && (!enabled || !wide.empty()) &&
                    std::isfinite(o.behaviour.values.x) && std::abs(o.behaviour.values.x)<=Config::Editor::MAX_SCRIPT_VALUE &&
                    std::isfinite(o.behaviour.values.y) && std::abs(o.behaviour.values.y)<=Config::Editor::MAX_SCRIPT_VALUE &&
                    std::isfinite(o.behaviour.values.z) && std::abs(o.behaviour.values.z)<=Config::Editor::MAX_SCRIPT_VALUE &&
                    std::isfinite(o.behaviour.rate) && o.behaviour.rate>=0 && o.behaviour.rate<=Config::Editor::MAX_SCRIPT_VALUE;
                if(!valid)break;
                o.behaviour.enabled=enabled==1;wcscpy_s(o.behaviour.className.data(),o.behaviour.className.size(),wide.c_str());
            }
            if(version>=6)
            {
                valid=static_cast<bool>(in>>o.gameplayFactors.x>>o.gameplayFactors.y>>o.gameplayFactors.z>>o.gameplayRate);
                for(float factor:{o.gameplayFactors.x,o.gameplayFactors.y,o.gameplayFactors.z,o.gameplayRate})
                    valid=valid && std::isfinite(factor) && factor>=Config::Editor::MIN_GAME_FACTOR && factor<=Config::Editor::MAX_GAME_FACTOR;
                if(!valid)break;
            }
            if(version>=7)
            {
                auto& m=o.surface;
                valid=static_cast<bool>(in>>m.shader>>m.tint.x>>m.tint.y>>m.tint.z>>m.emission>>m.effect>>m.speed) && (m.shader==0 || m.shader==1);
                auto range=[](float value,float maximum) {return std::isfinite(value) && value>=0 && value<=maximum;};
                valid=valid && range(m.tint.x,1) && range(m.tint.y,1) && range(m.tint.z,1) && range(m.emission,Config::Editor::MAX_EMISSION) && range(m.effect,Config::Editor::MAX_SURFACE_EFFECT) && range(m.speed,Config::Editor::MAX_SURFACE_EFFECT);
                if(!valid)break;
            }
            if(version>=8)
            {
                std::string texture;auto& surface=o.surface;
                valid=static_cast<bool>(in>>std::quoted(texture)>>surface.uv[0]>>surface.uv[1]>>surface.uv[2]>>surface.uv[3]);
                const auto relative=std::filesystem::u8path(texture);const auto wide=relative.generic_wstring();
                valid=valid && wide.size()<surface.texture.size() && (wide.empty() || (EngineProject::relativePath(relative) && AssetLibrary::imageExtension(relative)));
                for(int field=0;field<4;++field)valid=valid && std::isfinite(surface.uv[field]) && surface.uv[field]>=(field<2?Config::Editor::MIN_UV_TILE:-Config::Editor::MAX_UV_OFFSET) && surface.uv[field]<=(field<2?Config::Editor::MAX_UV_TILE:Config::Editor::MAX_UV_OFFSET);
                if(!valid)break;wcscpy_s(surface.texture.data(),surface.texture.size(),wide.c_str());
            }
            if(version>=9)
            {
                std::string material;valid=static_cast<bool>(in>>std::quoted(material));const auto relative=std::filesystem::u8path(material);const auto wide=relative.generic_wstring();
                valid=valid && wide.size()<o.material.size() && (wide.empty() || (EngineProject::relativePath(relative) && MaterialResource::extension(relative)));
                if(!valid)break;wcscpy_s(o.material.data(),o.material.size(),wide.c_str());
            }
            if(version>=10)
            {
                valid=static_cast<bool>(in>>o.surface.alphaMode>>o.surface.alphaCutoff) && o.surface.alphaMode>=0 && o.surface.alphaMode<=(version>=11?2:1) && std::isfinite(o.surface.alphaCutoff) && o.surface.alphaCutoff>=0 && o.surface.alphaCutoff<=1;
                if(!valid)break;
            }
            if(version>=11) {valid=static_cast<bool>(in>>o.surface.opacity) && std::isfinite(o.surface.opacity) && o.surface.opacity>=0 && o.surface.opacity<=1;if(!valid)break;}
            if(version>=12) {valid=static_cast<bool>(in>>o.prefabInstance>>o.prefabNode) && o.prefabInstance<=Config::Editor::PREFAB_ID_MAX && o.prefabNode<=Config::Editor::PREFAB_ID_MAX;if(!valid)break;}
            o.type=static_cast<Type>(type);o.visible=visible==1;
            if(sceneMarker(o.type))
            {
                valid=world && allowLinks && o.prefabInstance==0 && o.prefabNode==0 &&
                    !o.collider.enabled && !o.light.enabled && !o.behaviour.enabled && !o.material[0] && !o.surface.texture[0] &&
                    static_cast<bool>(in>>o.portalScene>>o.spawnId) && o.portalScene>=-1 &&
                    o.portalScene<Config::Editor::MAX_PROJECT_SCENES && o.spawnId>=0 && o.spawnId<Config::Editor::MAX_SPAWN_POINTS;
                if(valid && o.type==Type::Spawn)
                {
                    valid=o.portalScene==-1 && !spawns[o.spawnId];spawns[o.spawnId]=true;
                }
                if(!valid)break;
            }
            if(version>=14)
            {
                valid=static_cast<bool>(in>>o.modelAnimation) && o.modelAnimation>=-1 &&
                    o.modelAnimation<Config::Editor::MAX_MODEL_ANIMATIONS && (o.type==Type::Model || o.modelAnimation==-1);
                if(!valid)break;
            }
            if(version>=15)
            {
                valid=static_cast<bool>(in>>o.animator.enabled>>o.animator.blend);
                for(auto& clip:o.animator.clips)if(!(in>>clip)){valid=false;break;}
                if(!valid || !o.animator.valid() || (o.type!=Type::Model && !(o.animator==Animator{}))){valid=false;break;}
            }
            if(version>=16)
            {
                int kind=0,action=0;
                valid=static_cast<bool>(in>>kind>>action>>o.collider.radius>>o.collider.height);
                o.collider.kind=static_cast<ColliderKind>(kind);o.collider.action=static_cast<TriggerAction>(action);
                if(!valid || !o.collider.validShape() || ((!world || sceneMarker(o.type) || gameplay(o.type) || o.type==Type::Island) &&
                    !o.collider.sameShape(Collider{}))){valid=false;break;}
            }
            if(version>=17)
            {
                auto& camera=o.cameraFollow;
                valid=static_cast<bool>(in>>camera.enabled>>camera.distance>>camera.height>>camera.rate) && camera.valid() &&
                    ((world && o.type==Type::Camera) || camera==Camera::FollowSettings{});
                if(!valid)break;
            }
            if(world && (o.type==Type::Island || gameplay(o.type) || o.anchor!=-1)) {valid=false;break;}
            if(o.type==Type::Island)
            {
                valid=o.site>=0 && o.site<static_cast<int>(sites.size()) && !o.collider.enabled && !o.light.enabled && !o.behaviour.enabled;
                if(valid) {valid=o.parent==-1 && o.pitch==0 && o.roll==0 && !sites[static_cast<size_t>(o.site)] && o.anchor==Config::ENVIRONMENT_SITES[static_cast<size_t>(o.site)].cloudId;sites[static_cast<size_t>(o.site)]=true;}
            }
            else valid=o.site==-1;
            if(gameplay(o.type))
            {
                ++gameplayCount;
                const bool global=o.type==Type::FollowCamera || o.type==Type::Sea;
                valid=valid && (global?o.anchor==-1:o.anchor>=0) && o.parent==-1 && o.visible && o.yaw==0 && o.pitch==0 && o.roll==0 && o.scale==1 && !o.collider.enabled && !o.light.enabled && !o.behaviour.enabled;
                if(!valid)break;
                if(o.type==Type::PlayerStart)valid=valid && ++playerStarts==1;
                else if(o.type==Type::FollowCamera)valid=++followCameras==1 && o.offset.x==0 && o.offset.y==0 && o.offset.z==0;
                else if(o.type==Type::Sea)valid=++seas==1 && o.offset.x==0 && o.offset.z==0;
                else {valid=valid && !courseClouds[static_cast<size_t>(o.anchor)];courseClouds[static_cast<size_t>(o.anchor)]=true;}
            }
            if(o.type==Type::Model)
            {
                const auto relative=std::filesystem::path(o.model.data());
                valid=valid && !relative.empty() && !relative.is_absolute() && !relative.has_root_name();
                for(const auto& part:relative)if(part==L"..")valid=false;
            }
            else valid=valid && o.model[0]==0;
        }
        for(int i=0;valid && i<count;++i)
        {
            int parent=candidate[static_cast<size_t>(i)].parent;
            if(parent>=0 && !world && candidate[static_cast<size_t>(parent)].type!=Type::Group) {valid=false;break;}
            for(int visited=0;parent>=0;++visited)
            {
                if(visited>=count || parent==i) {valid=false;break;}
                parent=candidate[static_cast<size_t>(parent)].parent;
            }
            int depth=0;float scale=candidate[static_cast<size_t>(i)].scale;
            parent=candidate[static_cast<size_t>(i)].parent;
            while(valid && parent>=0)
            {
                ++depth;scale*=candidate[static_cast<size_t>(parent)].scale;parent=candidate[static_cast<size_t>(parent)].parent;
                if(depth>Config::Editor::MAX_NODE_DEPTH || !std::isfinite(scale) || scale<Config::Editor::MIN_WORLD_SCALE || scale>Config::Editor::MAX_WORLD_SCALE)valid=false;
            }
        }
        std::vector<PrefabLink> links;
        if(valid && version>=12)valid=readPrefabLinks(in,candidate,count,links,allowLinks);
        std::string extra;if(in>>extra)valid=false;
        if(!world)for(bool present:sites)valid=valid&&present;
        if(gameplayCount>0)
        {
            valid=valid && playerStarts==1;
            for(bool present:courseClouds)valid=valid && present;
        }
        if(!valid) {feedback_=L"Tệp cảnh không hợp lệ · Giữ nguyên cảnh hiện tại";return false;}
        std::vector<MaterialState> materials;
        for(int i=0;resolveMaterials && i<count;++i)if(candidate[i].material[0])
        {
            const auto file=assetFile(candidate[i].material.data());if(file.empty()) {feedback_=L"Đường dẫn vật liệu nằm ngoài dự án";return false;}
            const auto relative=std::filesystem::relative(file,std::filesystem::weakly_canonical(assetRoot_)).generic_wstring();
            auto found=std::find_if(materials.begin(),materials.end(),[&](const MaterialState& state){return _wcsicmp(state.path.c_str(),relative.c_str())==0;});
            if(found==materials.end())
            {
                MaterialState state;state.path=relative;
                if(!MaterialResource::load(file,assetRoot_,state.saved,state.stamp)) {feedback_=L"Không nạp được vật liệu dùng chung · Giữ nguyên cảnh";return false;}
                materials.push_back(std::move(state));found=std::prev(materials.end());
            }
            candidate[i].surface=found->saved;wcscpy_s(candidate[i].material.data(),candidate[i].material.size(),relative.c_str());
        }
        materials_=std::move(materials);prefabs_=std::move(links);objects_=candidate;count_=count;worldScene_=world==1;selected_=count?0:-1;historyCount_=0;historyIndex_=0;remember();
        dirty_=false;reloadArmed_=false;feedback_=L"Đã nạp cảnh";return true;
    }
    catch(const std::exception&) {feedback_=L"Không đọc được cảnh · Giữ nguyên cảnh hiện tại";return false;}
}

void SceneEditor::update(const Input& input,float dt,const CloudField& clouds,const Ray& ray,Camera& camera,int support)
{
    if(!input.windowActive()) {finishDrag();orbiting_=false;panning_=false;return;}
    const int x=input.pointerX(),y=input.pointerY();
    const bool viewport=externalUi_?Config::Studio::VIEWPORT.contains(x,y):
        x>=Config::Editor::LEFT_W && x<Config::Editor::RIGHT_X && y>=Config::Editor::TOP && y<Config::Editor::BOTTOM;
    if(!input.leftHeld())finishDrag();
    if(!externalUi_ && input.editorPressed(Input::EditorAction::Save))save(scenePath_);
    if(input.editorPressed(Input::EditorAction::Undo))undo();
    if(input.editorPressed(Input::EditorAction::Redo))redo();
    if(input.editorPressed(Input::EditorAction::Delete))erase();
    bool reload=!prefabDocument_ && input.editorPressed(Input::EditorAction::Load),focus=input.editorPressed(Input::EditorAction::Focus);
    if(count_ && input.uiPressed(Input::UiAction::Up))select((selected_+count_-1)%count_);
    if(count_ && input.uiPressed(Input::UiAction::Down))select((selected_+1)%count_);
    const int fields=externalUi_?propertyCount(inspectorPage_):7;
    if(fields>0 && input.uiPressed(Input::UiAction::NextTab))field_=(field_+1)%fields;
    if(input.uiPressed(Input::UiAction::Left)) {if(externalUi_)adjustProperty(field_,-1);else adjust(field_,-1);}
    if(input.uiPressed(Input::UiAction::Right)) {if(externalUi_)adjustProperty(field_,1);else adjust(field_,1);}
    if(input.leftPressed() && !externalUi_)
    {
        if(y>=20 && y<64)
        {
            if(x>=260 && x<354)save(scenePath_);
            else if(x>=362 && x<456)reload=true;
            else if(x>=464 && x<558)undo();
            else if(x>=566 && x<660)redo();
            else if(x>=668 && x<762)focus=true;
            else if(x>=1110 && x<1264) {finishDrag();open_=false;return;}
        }
        else if(x>=16 && x<224 && y>=Config::Editor::LIST_Y && y<Config::Editor::LIST_Y+Config::Editor::LIST_ROWS*Config::Editor::ROW_H)
        {
            const int index=firstRow()+(y-Config::Editor::LIST_Y)/Config::Editor::ROW_H;
            if(index<count_)select(index);
        }
        else if(x>=16 && x<224 && y>=554 && y<642)
        {
            const int cell=(y>=600?2:0)+(x>=124?1:0);
            add(static_cast<Type>(cell+1),support>=0?support:0);
        }
        else if(x>=Config::Editor::RIGHT_X+12 && x<1264 && y>=Config::Editor::FIELD_Y && y<Config::Editor::FIELD_Y+7*Config::Editor::FIELD_H)
        {
            field_=(y-Config::Editor::FIELD_Y)/Config::Editor::FIELD_H;
            if(x>=1170 && x<1210)adjust(field_,-1);
            if(x>=1220)adjust(field_,1);
        }
        else if(x>=1016 && x<1264 && y>=516 && y<560)erase();
    }
    if(input.leftPressed() && viewport && !input.rightHeld() && !input.middleHeld())
        {
            const int face=externalUi_ && !input.controlHeld() && tool_==Tool::Collider?colliderFaceAt(x,y):-1;
            if(face>=0)beginColliderDrag(face,ray);
            const int axis=face<0 && externalUi_ && !input.controlHeld() && tool_!=Tool::Select?gizmoAxisAt(x,y):-1;
            if(axis>=0) {if(tool_==Tool::Move)beginAxisDrag(axis,ray);else beginPropertyDrag(axis,ray,x,y,clouds);}
            const int hit=axis>=0 || face>=0?-1:pick(ray,clouds);
            if(hit>=0)
            {
                if(externalUi_ && input.controlHeld()){toggleSelected(hit);return;}
                const bool groupDrag=externalUi_ && moveTool() && selectionCount()>1 && isSelected(hit);
                if(!groupDrag)select(hit);
                Vec3 position;
                if(externalUi_ && input.leftDoublePressed())focus=true;
                else if((!externalUi_ || moveTool()) && propertyEditable(0,0) && propertyEditable(0,2) && this->position(at(hit),clouds,clouds.renderTime(),position) && std::abs(ray.direction.y)>0.0001f)
                {
                    const float t=(position.y-ray.origin.y)/ray.direction.y;
                    if(t>0 && beginGroupMove())
                    {
                        dragPlane_=position.y;dragStart_={ray.origin.x+t*ray.direction.x,position.y,ray.origin.z+t*ray.direction.z};
                        axisSnapOrigin_=position;
                        dragOffset_=at(hit).offset;dragTool_=Tool::Move;dragging_=true;dragChanged_=false;
                    }
                }
            }
        }
    if(reload)
    {
        finishDrag();
        if(dirty_ && !reloadArmed_) {reloadArmed_=true;feedback_=L"Có sửa chưa lưu · Bấm Nạp/F7 lần nữa để bỏ sửa";}
        else load(scenePath_);
    }
    if(focus && selected_>=0)focusSelected(clouds,camera);
    if(dragging_ && dragTool_==Tool::Move && viewport && input.leftHeld() && ray.valid)
    {
        auto& object=objects_[static_cast<size_t>(selected_)];
        Vec3 delta{};bool valid=false;
        if(dragAxis_>=0)
        {
            const float denominator=ray.direction.x*axisPlaneNormal_.x+ray.direction.y*axisPlaneNormal_.y+ray.direction.z*axisPlaneNormal_.z;
            if(std::abs(denominator)>Config::Studio::GIZMO_EPSILON)
            {
                const Vec3 relative{axisPlaneOrigin_.x-ray.origin.x,axisPlaneOrigin_.y-ray.origin.y,axisPlaneOrigin_.z-ray.origin.z};
                const float t=(relative.x*axisPlaneNormal_.x+relative.y*axisPlaneNormal_.y+relative.z*axisPlaneNormal_.z)/denominator;
                if(t>0 && std::isfinite(t))
                {
                    const Vec3 movement{ray.origin.x+t*ray.direction.x-dragStart_.x,ray.origin.y+t*ray.direction.y-dragStart_.y,ray.origin.z+t*ray.direction.z-dragStart_.z};
                    float distance=dragAxis_==0?movement.x:dragAxis_==1?movement.y:movement.z;
                    const float start=dragAxis_==0?axisSnapOrigin_.x:dragAxis_==1?axisSnapOrigin_.y:axisSnapOrigin_.z;
                    if(input.sprintHeld() && std::abs(distance)>Config::Studio::GIZMO_EPSILON)distance=std::round((start+distance)/Config::Editor::GRID)*Config::Editor::GRID-start;
                    delta={dragAxis_==0?distance:0,dragAxis_==1?distance:0,dragAxis_==2?distance:0};valid=true;
                }
            }
        }
        else if(std::abs(ray.direction.y)>Config::Studio::GIZMO_EPSILON)
        {
            const float t=(dragPlane_-ray.origin.y)/ray.direction.y;
            if(t>0) {delta={ray.origin.x+t*ray.direction.x-dragStart_.x,0,ray.origin.z+t*ray.direction.z-dragStart_.z};valid=true;}
        }
        if(valid && selectionCount()>1)
        {
            if(input.sprintHeld() && dragAxis_<0 && (delta.x!=0 || delta.z!=0))
            {
                delta.x=std::round((axisSnapOrigin_.x+delta.x)/Config::Editor::GRID)*Config::Editor::GRID-axisSnapOrigin_.x;
                delta.z=std::round((axisSnapOrigin_.z+delta.z)/Config::Editor::GRID)*Config::Editor::GRID-axisSnapOrigin_.z;
            }
            if(applyGroupMove(delta,true)==MoveResult::Moved)
            {
                dragChanged_=true;dirty_=true;reloadArmed_=false;
            }
        }
        else if(valid)
        {
            delta=localMoveDelta(object.parent,delta);
            if(dragAxis_>=0)
            {
                const float fraction=static_cast<float>(allowedMoveFraction(dragOffset_,delta));
                delta={delta.x*fraction,delta.y*fraction,delta.z*fraction};
            }
            float px=dragOffset_.x+delta.x,py=dragOffset_.y+delta.y,pz=dragOffset_.z+delta.z;
            if(input.sprintHeld() && dragAxis_<0) {px=std::round(px/Config::Editor::GRID)*Config::Editor::GRID;pz=std::round(pz/Config::Editor::GRID)*Config::Editor::GRID;}
            px=std::clamp(px,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET);py=std::clamp(py,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET);pz=std::clamp(pz,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET);
            if(std::abs(px-object.offset.x)+std::abs(py-object.offset.y)+std::abs(pz-object.offset.z)>Config::Studio::GIZMO_EPSILON)
                {object.offset={px,py,pz};dragChanged_=true;dirty_=true;reloadArmed_=false;}
        }
    }
    if(dragging_ && dragTool_==Tool::Collider && viewport && input.leftHeld())updateColliderDrag(input,ray);
    if(dragging_ && (dragTool_==Tool::Rotate || dragTool_==Tool::Scale) && viewport && input.leftHeld())updatePropertyDrag(input,ray);
    if(!dragging_)
    {
        if(viewport && input.rightHeld() && orbiting_ && !input.middleHeld())camera.orbit(static_cast<float>(x-previousX_),static_cast<float>(y-previousY_));
        if(externalUi_ && viewport)
        {
            camera.zoomEditor(input.wheel());
            if(input.middleHeld() && panning_)
            {
                const auto offset=camera.editorPan(static_cast<float>(x-previousX_),static_cast<float>(y-previousY_));
                focus_.x+=offset.x;focus_.y+=offset.y;focus_.z+=offset.z;
            }
        }
        const bool navigation=!externalUi_ || viewport;
        auto direction=camera.worldDirection(navigation?input.editorMoveX():0,navigation?input.editorMoveZ():0);
        direction.y=externalUi_ && navigation?input.editorMoveY():0;
        const float length=std::sqrt(direction.x*direction.x+direction.y*direction.y+direction.z*direction.z);
        if(length>1) {direction.x/=length;direction.y/=length;direction.z/=length;}
        const float speed=Config::Editor::CAMERA_SPEED*std::clamp(dt,0.0f,Config::MAX_DT)*(input.sprintHeld()?(externalUi_?Config::Studio::FAST_MULTIPLIER:2.0f):1.0f);
        focus_.x+=direction.x*speed;focus_.z+=direction.z*speed;
        focus_.y+=direction.y*speed;
        camera.update(std::clamp(dt,0.0f,Config::MAX_DT),focus_);
    }
    orbiting_=viewport && input.rightHeld();panning_=externalUi_ && viewport && input.middleHeld();previousX_=x;previousY_=y;
}
