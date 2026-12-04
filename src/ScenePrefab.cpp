#include "SceneEditor.h"
#include "PrefabResource.h"
#include "PrefabOverrides.h"
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <iomanip>
#include <sstream>

namespace
{
    int nodeIndex(const SceneEditor::Objects& objects,int count,std::uint64_t node,std::uint64_t instance=0)
    {
        for(int i=0;i<count;++i)if(objects[i].prefabNode==node && objects[i].prefabInstance==instance)return i;return -1;
    }
    std::uint64_t parentNode(const SceneEditor::Objects& objects,int index)
    {
        const int parent=objects[index].parent;return parent>=0?objects[parent].prefabNode:0;
    }
}

std::shared_ptr<const SceneEditor::PrefabBaseline> SceneEditor::capturePrefab() const
{
    auto base=std::make_shared<PrefabBaseline>();base->objects=objects_;base->count=count_;base->version=prefabVersion_;base->nextNode=prefabNextNode_;base->text=PrefabResource::encode(*this);return base;
}

bool SceneEditor::readPrefabLinks(std::istream& in,const Objects& objects,int count,std::vector<PrefabLink>& links,bool allowLinks)
{
    std::string magic;int version=0,linkCount=0;size_t bytes=0;
    if(!(in>>magic>>version>>linkCount) || magic!="CROW_PREFAB_LINKS" || version!=1 || linkCount<0 || linkCount>Config::Editor::MAX_OBJECTS || (!allowLinks && linkCount!=0))return false;
    for(int i=0;i<linkCount;++i)
    {
        PrefabLink link;std::string path,text;int sourceVersion=0;
        if(!(in>>link.id>>std::quoted(path)>>std::quoted(link.stamp)>>sourceVersion>>std::quoted(text)) || link.id==0 || link.id>Config::Editor::PREFAB_ID_MAX || sourceVersion<1 || sourceVersion>Config::Editor::PREFAB_FORMAT_VERSION || link.stamp.size()!=64 || std::any_of(link.stamp.begin(),link.stamp.end(),[](char c){return !((c>='0' && c<='9') || (c>='a' && c<='f'));}))return false;
        bytes+=text.size();if(bytes>Config::Editor::MAX_PREFAB_BASELINE_BYTES)return false;
        const auto relative=std::filesystem::u8path(path);if(!PrefabResource::extension(relative) || assetFile(relative).empty())return false;
        link.path=relative.generic_wstring();if(link.path.size()>=Config::Editor::PATH_LENGTH)return false;
        for(const auto& old:links)if(old.id==link.id)return false;
        auto data=std::make_unique<SceneEditor>();if(!PrefabResource::decode(text,assetRoot_,*data))return false;
        data->prefabVersion_=sourceVersion;link.base=data->capturePrefab();
        const auto rootNode=link.base->objects[0].prefabNode;int roots=0;
        for(int object=0;object<count;++object)if(objects[object].prefabInstance==link.id)
        {
            if(objects[object].type==Type::Island || gameplay(objects[object].type) || nodeIndex(link.base->objects,link.base->count,objects[object].prefabNode)<0)return false;
            if(objects[object].prefabNode==rootNode)++roots;
            for(int prior=0;prior<object;++prior)if(objects[prior].prefabInstance==link.id && objects[prior].prefabNode==objects[object].prefabNode)return false;
        }
        if(roots!=1)return false;links.push_back(std::move(link));
    }
    for(int i=0;i<count;++i)if(objects[i].prefabInstance && std::none_of(links.begin(),links.end(),[&](const PrefabLink& link){return link.id==objects[i].prefabInstance;}))return false;
    return true;
}

std::uint64_t SceneEditor::nextPrefabInstance() const
{
    std::uint64_t id=1;for(const auto& link:prefabs_)id=std::max(id,link.id+1);return id<=Config::Editor::PREFAB_ID_MAX?id:0;
}

const SceneEditor::PrefabLink* SceneEditor::prefabLink(int index) const
{
    for(int depth=0;index>=0 && index<count_ && depth<=Config::Editor::MAX_NODE_DEPTH;++depth)
    {
        if(at(index).prefabInstance)for(const auto& link:prefabs_)if(link.id==at(index).prefabInstance)return &link;
        index=at(index).parent;
    }
    return nullptr;
}

int SceneEditor::prefabRoot(int index) const
{
    const auto* link=prefabLink(index);return link?nodeIndex(objects_,count_,link->base->objects[0].prefabNode,link->id):-1;
}

bool SceneEditor::prefabBranch(int root,std::vector<int>& branch) const
{
    std::array<bool,Config::Editor::MAX_OBJECTS> visited{};
    auto visit=[&](auto&& self,int index,int depth)->bool {
        if(index<0 || index>=count_ || visited[index] || depth>Config::Editor::MAX_NODE_DEPTH || at(index).type==Type::Island || gameplay(at(index).type) || sceneMarker(at(index).type))return false;
        visited[index]=true;branch.push_back(index);for(int i=0;i<count_;++i)if(at(i).parent==index && !self(self,i,depth+1))return false;return true;
    };
    return visit(visit,root,0);
}

int SceneEditor::prefabChanges(int index,int offset,PrefabChange* output,int capacity) const
{
    const auto* link=prefabLink(index);if(!link)return 0;int count=0;const int root=prefabRoot(index);offset=std::max(0,offset);
    auto append=[&](std::uint64_t node,int object,int base,PrefabField field){if(output && count>=offset && count-offset<capacity)output[count-offset]={link->id,node,revision_,object,base,field};++count;};
    std::array<PrefabField,static_cast<size_t>(PrefabField::PropertyCount)> fields{};
    for(int i=0;i<link->base->count;++i)
    {
        const auto& base=link->base->objects[i];const int current=nodeIndex(objects_,count_,base.prefabNode,link->id);
        if(current<0){append(base.prefabNode,-1,i,PrefabField::Removed);continue;}
        const int changed=PrefabOverrides::properties(at(current),base,i==0,fields.data(),static_cast<int>(fields.size()));
        for(int field=0;field<changed;++field)append(base.prefabNode,current,i,fields[field]);
        if(i>0 && (at(current).parent<0 || at(at(current).parent).prefabInstance!=link->id || at(at(current).parent).prefabNode!=parentNode(link->base->objects,i)))append(base.prefabNode,current,i,PrefabField::Parent);
    }
    for(int i=0;i<count_;++i)if(!at(i).prefabInstance)
    {
        int parent=at(i).parent;for(int depth=0;parent>=0 && depth<=Config::Editor::MAX_NODE_DEPTH;++depth){if(parent==root){append(0,i,-1,PrefabField::Added);break;}parent=at(parent).parent;}
    }
    return count;
}

int SceneEditor::prefabOverrideCount(int index) const {return prefabChanges(index,0,nullptr,0);}

const SceneEditor::Object* SceneEditor::prefabOriginal(const PrefabChange& change) const
{
    if(change.revision!=revision_)return nullptr;
    for(const auto& link:prefabs_)if(link.id==change.instance && change.base>=0 && change.base<link.base->count && link.base->objects[change.base].prefabNode==change.node)return &link.base->objects[change.base];
    return nullptr;
}

bool SceneEditor::restorePrefabChange(const PrefabChange& change)
{
    try
    {
        const auto* link=prefabLink(selected_);const auto* base=prefabOriginal(change);
        if(!link || link->id!=change.instance || change.revision!=revision_){feedback_=L"Danh sách đã đổi · Chọn lại mục cần khôi phục";return false;}
        if(change.field==PrefabField::Added || change.field==PrefabField::Removed){feedback_=L"Thay đổi cây: dùng Khôi phục cụm.";return false;}
        const int current=nodeIndex(objects_,count_,change.node,change.instance);const int root=prefabRoot(selected_);
        if(!base || current<0 || current!=change.object || (change.field==PrefabField::Parent?current==root || change.base<=0:!PrefabOverrides::changed(at(current),*base,change.field,current==root))){feedback_=L"Mục này không còn thay đổi";return false;}
        auto candidate=std::make_unique<SceneEditor>();candidate->copyRuntime(*this);candidate->selected_=current;auto& object=candidate->objects_[current];
        if(change.field==PrefabField::Parent)
        {
            const auto sourceParent=parentNode(link->base->objects,change.base);const int parent=nodeIndex(objects_,count_,sourceParent,link->id);
            if(parent<0){feedback_=L"Cha gốc đã bị xóa · Khôi phục cụm để nhận lại cây";return false;}
            if(object.parent==parent){feedback_=L"Mục này không còn thay đổi";return false;}object.parent=parent;
        }
        else if(change.field==PrefabField::Material && base->material[0])
        {
            if(!candidate->assignMaterial(base->material.data())){feedback_=candidate->feedback();return false;}
        }
        else if(!PrefabOverrides::copy(object,*base,change.field)){feedback_=L"Không khôi phục được thuộc tính này";return false;}
        if(!candidate->validateCandidate() || !candidate->prefabDependencies()){feedback_=L"Khôi phục mục không hợp lệ · Giữ nguyên cảnh";return false;}
        if(at(current).material[0] && _wcsicmp(at(current).material.data(),object.material.data())!=0)
        {
            bool used=false;for(int i=0;i<candidate->count_;++i)if(_wcsicmp(candidate->at(i).material.data(),at(current).material.data())==0){used=true;break;}
            const auto material=std::find_if(materials_.begin(),materials_.end(),[&](const MaterialState& value){return _wcsicmp(value.path.c_str(),at(current).material.data())==0;});
            if(!used && material!=materials_.end() && !MaterialResource::equal(at(current).surface,material->saved)){feedback_=L"Vật liệu còn sửa chưa lưu · Ctrl+S trước khi khôi phục";return false;}
        }
        finishDrag();objects_=candidate->objects_;materials_=std::move(candidate->materials_);dirty_=true;reloadArmed_=false;gizmo_={};colliderGizmo_={};remember();feedback_=L"Đã khôi phục một thuộc tính · Ctrl+Z: hoàn tác";return true;
    }
    catch(const std::exception&){feedback_=L"Không khôi phục được thuộc tính · Giữ nguyên cảnh";return false;}
}

bool SceneEditor::mergePrefabMaterials(SceneEditor& prefab,std::vector<MaterialState>& materials)
{
    for(auto& imported:prefab.materials_)
    {
        auto found=std::find_if(materials.begin(),materials.end(),[&](const MaterialState& state){return _wcsicmp(state.path.c_str(),imported.path.c_str())==0;});
        const Object* shared=nullptr;for(int i=0;i<count_;++i)if(_wcsicmp(at(i).material.data(),imported.path.c_str())==0){shared=&at(i);break;}
        if(shared)
        {
            if(found==materials.end() || found->stamp!=imported.stamp){feedback_=L"Vật liệu đã đổi ngoài editor · Quét lại để nạp, Ctrl+Z để giữ chỉnh sửa";return false;}
            for(int i=0;i<prefab.count_;++i)if(_wcsicmp(prefab.at(i).material.data(),imported.path.c_str())==0)prefab.objects_[i].surface=shared->surface;
        }
        else if(found==materials.end())materials.push_back(imported);else *found=imported;
    }
    return true;
}

bool SceneEditor::validateCandidate() const
{
    std::ostringstream text;writeData(text);if(text.str().size()>Config::Editor::MAX_SCENE_BYTES)return false;
    std::istringstream input(text.str());auto candidate=std::make_unique<SceneEditor>();candidate->setAssetRoot(assetRoot_);return candidate->readData(input,false);
}

bool SceneEditor::pendingMaterialChanges() const
{
    for(int i=0;i<count_;++i)if(at(i).material[0])
    {
        const auto found=std::find_if(materials_.begin(),materials_.end(),[&](const MaterialState& state){return _wcsicmp(state.path.c_str(),at(i).material.data())==0;});
        if(found==materials_.end() || !MaterialResource::equal(at(i).surface,found->saved))return true;
    }
    return false;
}

bool SceneEditor::preparePrefabObject(Object& object,int parent)
{
    if(!prefabDocument_)return true;
    if(prefabNextNode_>=Config::Editor::PREFAB_ID_MAX){feedback_=L"Prefab đã hết mã đối tượng";return false;}
    if(parent<0 || parent>=count_)parent=0;
    const float scale=worldScale(at(parent))*object.scale;
    if(depth(parent)+1>Config::Editor::MAX_NODE_DEPTH || scale<Config::Editor::MIN_WORLD_SCALE || scale>Config::Editor::MAX_WORLD_SCALE){feedback_=L"Không thêm được vật con · Kiểm tra độ sâu và tỉ lệ";return false;}
    object.parent=parent;object.anchor=-1;object.prefabInstance=0;object.prefabNode=prefabNextNode_++;return true;
}

bool SceneEditor::openPrefabDocument(const std::filesystem::path& relative,std::string& stamp)
{
    if(prefabDocument_)return false;
    try
    {
        const auto file=assetFile(relative);auto next=std::make_unique<SceneEditor>();std::string hash;
        if(file.empty() || relative.generic_wstring().size()>=Config::Editor::PATH_LENGTH || !PrefabResource::load(file,assetRoot_,*next,&hash) || !next->prefabDependencies()){feedback_=L"Không mở được prefab · Kiểm tra nguồn và tài nguyên";return false;}
        next->prefabDocument_=true;next->scenePath_.clear();next->selected_=0;next->dirty_=false;
        next->historyCount_=0;next->historyIndex_=0;next->remember();next->dirty_=false;
        *this=std::move(*next);stamp=std::move(hash);feedback_=L"Đang chỉnh prefab riêng · Ctrl+S: lưu nguồn";return true;
    }
    catch(const std::exception&){feedback_=L"Không mở được prefab · Giữ nguyên cảnh";return false;}
}

bool SceneEditor::savePrefabDocument(const std::filesystem::path& relative,std::string& stamp)
{
    if(!prefabDocument_)return false;
    try
    {
        finishDrag();const auto file=assetFile(relative);std::string disk;
        if(file.empty() || stamp.empty() || !PrefabResource::contents(file,disk) || PrefabResource::fingerprint(disk)!=stamp){feedback_=L"Nguồn prefab đã đổi hoặc bị thiếu · Quay lại cảnh rồi mở lại";return false;}
        std::vector<int> branch;if(count_==0 || at(0).parent!=-1 || at(0).offset.x!=0 || at(0).offset.y!=0 || at(0).offset.z!=0 || !prefabBranch(0,branch) || static_cast<int>(branch.size())!=count_ || !prefabs_.empty()){feedback_=L"Prefab phải có một gốc tại vị trí 0 và chứa mọi vật con";return false;}
        auto source=std::make_unique<SceneEditor>();source->makeWorld();source->setAssetRoot(assetRoot_);source->materials_=materials_;source->prefabNextNode_=prefabNextNode_;source->prefabVersion_=Config::Editor::PREFAB_FORMAT_VERSION;
        std::array<int,Config::Editor::MAX_OBJECTS> indices;indices.fill(-1);
        for(int index:branch)
        {
            const int target=source->count_++;indices[index]=target;source->objects_[target]=at(index);auto& object=source->objects_[target];
            if(object.prefabInstance){feedback_=L"Prefab lồng nhau chưa được hỗ trợ trong cảnh chỉnh riêng";return false;}
            object.parent=index==0?-1:indices[object.parent];object.anchor=-1;
        }
        auto checked=std::make_unique<SceneEditor>();if(!PrefabResource::decode(PrefabResource::encode(*source),assetRoot_,*checked) || !source->prefabDependencies()){feedback_=L"Prefab chưa hợp lệ · Kiểm tra cây và tài nguyên";return false;}
        const bool saved=source->saveMaterialResources();materials_=std::move(source->materials_);if(!saved){feedback_=source->feedback();return false;}
        std::string nextStamp;
        if(!PrefabResource::save(file,*source,&stamp,&nextStamp)){feedback_=L"Không lưu được prefab · Kiểm tra xung đột hoặc quyền ghi";return false;}
        stamp=std::move(nextStamp);prefabVersion_=Config::Editor::PREFAB_FORMAT_VERSION;dirty_=false;reloadArmed_=false;
        feedback_=L"Đã lưu prefab · Về cảnh và Cập nhật cụm để nhận bản mới";return true;
    }
    catch(const std::exception&){feedback_=L"Không lưu được prefab · Giữ nguyên bản đang chỉnh";return false;}
}

bool SceneEditor::savePrefab(const std::filesystem::path& relative)
{
    if(!prefabAllowed()){feedback_=L"Chọn gốc nhánh thường để lưu prefab";return false;}
    try
    {
        const auto file=assetFile(relative);if(file.empty() || !PrefabResource::extension(relative) || relative.generic_wstring().size()>=Config::Editor::PATH_LENGTH || std::filesystem::exists(file)){feedback_=L"Không tạo được prefab · Không ghi đè tệp có sẵn";return false;}
        finishDrag();std::vector<int> branch;if(!prefabBranch(selected_,branch))return false;
        auto prefab=std::make_unique<SceneEditor>();prefab->makeWorld();prefab->setAssetRoot(assetRoot_);prefab->materials_=materials_;
        std::array<int,Config::Editor::MAX_OBJECTS> indices;indices.fill(-1);
        for(int source:branch)
        {
            const int target=prefab->count_++;indices[source]=target;auto& object=prefab->objects_[target];object=at(source);object.anchor=-1;object.prefabInstance=0;object.prefabNode=target+1;object.parent=source==selected_?-1:indices[object.parent];if(source==selected_)object.offset={};
        }
        prefab->prefabNextNode_=prefab->count_+1;prefab->prefabVersion_=Config::Editor::PREFAB_FORMAT_VERSION;
        auto checked=std::make_unique<SceneEditor>();if(!PrefabResource::decode(PrefabResource::encode(*prefab),assetRoot_,*checked) || !prefab->prefabDependencies()){feedback_=L"Prefab thiếu tài nguyên hoặc script chưa đăng ký";return false;}
        const bool saved=prefab->saveMaterialResources();materials_=std::move(prefab->materials_);if(!saved){feedback_=prefab->feedback();return false;}
        if(!PrefabResource::save(file,*prefab)){feedback_=L"Không tạo được prefab · Không ghi đè tệp có sẵn";return false;}
        feedback_=L"Đã lưu prefab · Bấm trong kho để đặt lại cụm";return true;
    }
    catch(const std::exception&){feedback_=L"Không tạo được prefab · Không ghi đè tệp có sẵn";return false;}
}

bool SceneEditor::instantiatePrefab(const std::filesystem::path& relative,Vec3 offset,int anchor)
{
    if(prefabDocument_){feedback_=L"Prefab lồng nhau chưa được hỗ trợ trong cảnh chỉnh riêng";return false;}
    try
    {
        auto prefab=std::make_unique<SceneEditor>();std::string stamp;const auto file=assetFile(relative);
        if(file.empty() || !PrefabResource::load(file,assetRoot_,*prefab,&stamp)){feedback_=L"Prefab bị thiếu hoặc hỏng · Giữ nguyên cảnh";return false;}
        if(count_+prefab->count_>Config::Editor::MAX_OBJECTS){feedback_=L"Không đủ chỗ cho toàn bộ prefab · Giữ nguyên cảnh";return false;}
        for(float value:{offset.x,offset.y,offset.z})if(!std::isfinite(value) || std::abs(value)>Config::Editor::MAX_OFFSET){feedback_=L"Vị trí đặt prefab nằm ngoài giới hạn cảnh";return false;}
        if(anchor< -1 || anchor>=Config::STAIR_COUNT)return false;
        if(!worldScene_)for(int i=0;i<prefab->count_;++i)if(prefab->at(i).parent>=0 && prefab->at(prefab->at(i).parent).type!=Type::Group){feedback_=L"Cảnh game chỉ nhận prefab có cha là nhóm";return false;}
        const auto base=prefab->capturePrefab();auto materials=materials_;if(!mergePrefabMaterials(*prefab,materials) || !prefab->prefabDependencies())return false;
        const auto id=nextPrefabInstance();if(!id)return false;
        auto candidate=std::make_unique<SceneEditor>();candidate->copyRuntime(*this);candidate->prefabs_.push_back({id,relative.generic_wstring(),stamp,base});
        const int first=candidate->count_;
        for(int i=0;i<prefab->count_;++i){auto& object=candidate->objects_[candidate->count_++];object=prefab->at(i);object.editorId=0;object.prefabInstance=id;if(object.parent>=0)object.parent+=first;else{object.offset=offset;object.anchor=worldScene_?-1:anchor;}}
        if(!candidate->validateCandidate()){feedback_=L"Nhánh prefab không hợp lệ · Giữ nguyên cảnh";return false;}
        finishDrag();objects_=candidate->objects_;count_=candidate->count_;prefabs_=std::move(candidate->prefabs_);materials_=std::move(materials);selected_=first;dirty_=true;reloadArmed_=false;gizmo_={};colliderGizmo_={};remember();feedback_=L"Đã đặt prefab · Chỉnh riêng từng cụm · Ctrl+Z: hoàn tác";return true;
    }
    catch(const std::exception&){feedback_=L"Prefab bị thiếu hoặc hỏng · Giữ nguyên cảnh";return false;}
}

bool SceneEditor::linkPrefab(const std::filesystem::path& relative)
{
    if(prefabDocument_){feedback_=L"Prefab lồng nhau chưa được hỗ trợ trong cảnh chỉnh riêng";return false;}
    try
    {
        if(!prefabAllowed() || prefabLink(selected_))return false;
        std::vector<int> branch;if(!prefabBranch(selected_,branch))return false;auto source=std::make_unique<SceneEditor>();std::string stamp;
        if(!PrefabResource::load(assetFile(relative),assetRoot_,*source,&stamp) || source->count_!=static_cast<int>(branch.size()) || !source->prefabDependencies()){feedback_=L"Nhánh không khớp prefab · Hãy đặt một bản mới";return false;}
        std::array<int,Config::Editor::MAX_OBJECTS> indices;indices.fill(-1);
        for(size_t i=0;i<branch.size();++i){const auto& object=at(branch[i]);indices[branch[i]]=static_cast<int>(i);if(object.prefabInstance || object.type!=source->at(static_cast<int>(i)).type || std::wcscmp(object.name.data(),source->at(static_cast<int>(i)).name.data())!=0 || (i>0 && indices[object.parent]!=source->at(static_cast<int>(i)).parent)){feedback_=L"Nhánh không khớp prefab · Hãy đặt một bản mới";return false;}}
        const auto id=nextPrefabInstance();if(!id)return false;auto candidate=std::make_unique<SceneEditor>();candidate->copyRuntime(*this);candidate->prefabs_.push_back({id,relative.generic_wstring(),stamp,source->capturePrefab()});
        for(size_t i=0;i<branch.size();++i){candidate->objects_[branch[i]].prefabInstance=id;candidate->objects_[branch[i]].prefabNode=source->at(static_cast<int>(i)).prefabNode;}
        if(!candidate->validateCandidate())return false;finishDrag();objects_=candidate->objects_;prefabs_=std::move(candidate->prefabs_);dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã liên kết prefab · Giữ chỉnh sửa riêng";return true;
    }
    catch(const std::exception&){feedback_=L"Prefab bị thiếu hoặc hỏng · Giữ nguyên cảnh";return false;}
}

bool SceneEditor::unpackPrefab()
{
    const auto* found=prefabLink(selected_);if(!found)return false;const auto id=found->id;finishDrag();for(int i=0;i<count_;++i)if(objects_[i].prefabInstance==id){objects_[i].prefabInstance=0;objects_[i].prefabNode=0;}
    prefabs_.erase(std::remove_if(prefabs_.begin(),prefabs_.end(),[&](const PrefabLink& link){return link.id==id;}),prefabs_.end());dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã tách liên kết prefab · Giữ nguyên cụm";return true;
}

const wchar_t* SceneEditor::planLinearArray(int total,int axis,double spacing,ArrayLayout& layout) const
{
    layout.clear();
    if(selected_<0 || axis<0 || axis>2 || total<2 || total>Config::Editor::MAX_OBJECTS || !std::isfinite(spacing))
        return L"Kiểm tra số cụm, trục và khoảng cách";
    std::vector<int> branch;
    for(int i=0;i<count_;++i)if(selectionRoot(i) && (!hierarchyMovable(i) || !prefabBranch(i,branch)))
        return L"Nhóm chọn có đối tượng cố định";
    if(branch.empty() || branch.size()>static_cast<size_t>((Config::Editor::MAX_OBJECTS-count_)/(total-1)))
        return L"Không đủ chỗ cho toàn bộ nhóm chọn";

    const Vec3 direction{axis==0?1.f:0.f,axis==1?1.f:0.f,axis==2?1.f:0.f};
    layout.reserve(branch.size()*(total-1));
    for(int group=1;group<total;++group)
    {
        std::array<int,Config::Editor::MAX_OBJECTS> mapped;
        mapped.fill(-1);
        for(int source:branch)
        {
            const auto& object=at(source);
            ArrayPlacement place{source,object.parent,object.offset,{}};
            if(place.parent>=0 && mapped[place.parent]>=0)
            {
                const int parentSlot=mapped[place.parent];
                place.parent=count_+parentSlot;
                place.worldShift=layout[parentSlot].worldShift;
            }
            else if(spacing!=0)
            {
                const Vec3 step=localMoveDelta(place.parent,direction);
                const double distance=spacing*group;
                const double x=object.offset.x+step.x*distance,y=object.offset.y+step.y*distance,z=object.offset.z+step.z*distance;
                if(!(std::abs(x)<=Config::Editor::MAX_OFFSET && std::abs(y)<=Config::Editor::MAX_OFFSET && std::abs(z)<=Config::Editor::MAX_OFFSET))
                {
                    layout.clear();
                    return L"Độ dời vượt giới hạn tọa độ của nhóm";
                }
                place.localOffset={static_cast<float>(x),static_cast<float>(y),static_cast<float>(z)};
                // Lấy độ dời sau khi làm tròn để khung xem trước trùng bản sao dưới cha đã biến đổi.
                const Vec3 delta{place.localOffset.x-object.offset.x,place.localOffset.y-object.offset.y,place.localOffset.z-object.offset.z};
                place.worldShift=place.parent<0?delta:transformVector(at(place.parent),delta);
            }
            mapped[source]=static_cast<int>(layout.size());
            layout.push_back(place);
        }
    }
    return nullptr;
}

bool SceneEditor::duplicateLinearArray(int total,int axis,double spacing)
{
    finishDrag();
    ArrayLayout layout;
    if(const auto problem=planLinearArray(total,axis,spacing,layout)){feedback_=problem;return false;}
    auto candidate=std::make_unique<SceneEditor>();
    candidate->copyRuntime(*this);candidate->prefabDocument_=prefabDocument_;
    candidate->prefabNextNode_=prefabNextNode_;
    std::array<int,Config::Editor::MAX_OBJECTS> copies;
    copies.fill(-1);
    for(const auto& place:layout)
    {
        const int source=place.source;
        auto object=at(source);
        object.offset=place.localOffset;
        object.parent=place.parent;
        if(object.prefabInstance)
        {
            const int root=prefabRoot(source);
            if(root==source)
            {
                auto link=*prefabLink(root);link.id=candidate->nextPrefabInstance();
                if(!link.id){feedback_=L"Prefab đã hết mã đối tượng";return false;}
                object.prefabInstance=link.id;candidate->prefabs_.push_back(std::move(link));
            }
            else if(root>=0 && copies[root]>=0)object.prefabInstance=candidate->at(copies[root]).prefabInstance;
            else {object.prefabInstance=0;object.prefabNode=0;}
        }
        if(!candidate->preparePrefabObject(object,object.parent)){feedback_=candidate->feedback_;return false;}
        object.editorId=candidate->nextEditorId_++;
        copies[source]=candidate->count_;
        candidate->objects_[candidate->count_++]=object;
    }
    if(!candidate->validateCandidate()){feedback_=L"Không thể nhân bản nhóm đã chọn";return false;}
    std::vector<std::uint64_t> ids;
    const size_t groupSize=layout.size()/(total-1);
    for(size_t i=layout.size()-groupSize;i<layout.size();++i)
        if(isSelected(layout[i].source))ids.push_back(candidate->at(count_+static_cast<int>(i)).editorId);
    selected_=copies[selected_];anchorId_=candidate->at(selected_).editorId;selectionIds_=std::move(ids);
    objects_=candidate->objects_;count_=candidate->count_;nextEditorId_=candidate->nextEditorId_;
    prefabs_=std::move(candidate->prefabs_);prefabNextNode_=candidate->prefabNextNode_;
    gizmo_={};colliderGizmo_={};dirty_=true;reloadArmed_=false;remember();
    feedback_=L"Đã tạo dãy · Ctrl+Z hoàn tác cả dãy";return true;
}

bool SceneEditor::duplicatePrefab()
{
    const auto* found=prefabLink(selected_);if(!found)return false;const auto link=*found;std::vector<int> branch;if(!prefabBranch(selected_,branch))return false;
    if(count_+branch.size()>Config::Editor::MAX_OBJECTS){feedback_=L"Không đủ chỗ cho toàn bộ prefab · Giữ nguyên cảnh";return false;}
    const auto id=nextPrefabInstance();if(!id)return false;auto candidate=std::make_unique<SceneEditor>();candidate->copyRuntime(*this);auto copy=link;copy.id=id;candidate->prefabs_.push_back(copy);std::array<int,Config::Editor::MAX_OBJECTS> indices;indices.fill(-1);const int first=count_;
    for(int i:branch)
    {
        if(at(i).prefabInstance && at(i).prefabInstance!=link.id){feedback_=L"Cấu trúc liên kết xung đột · Tách liên kết hoặc sửa cây trước";return false;}
        const int next=candidate->count_++;indices[i]=next;auto& object=candidate->objects_[next];object=at(i);object.editorId=0;if(object.prefabInstance)object.prefabInstance=id;
        if(i==selected_)object.offset.x=std::clamp(object.offset.x+Config::Editor::POSITION_STEP,-Config::Editor::MAX_OFFSET,Config::Editor::MAX_OFFSET);else object.parent=indices[object.parent];
    }
    if(!candidate->validateCandidate())return false;objects_=candidate->objects_;count_=candidate->count_;prefabs_=std::move(candidate->prefabs_);selected_=first;dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã nhân bản cả cụm prefab · Ctrl+Z: hoàn tác";return true;
}

bool SceneEditor::replacePrefab(const SceneEditor& source,const PrefabLink& link,bool keepOverrides)
{
    const auto* oldLink=prefabLink(selected_);if(!oldLink)return false;const auto old=*oldLink;const int root=prefabRoot(selected_);
    std::vector<int> branch;if(!prefabBranch(root,branch))return false;std::array<bool,Config::Editor::MAX_OBJECTS> inside{};for(int i:branch)inside[i]=true;
    for(int i=0;i<count_;++i)if((at(i).prefabInstance==old.id && !inside[i]) || (inside[i] && at(i).prefabInstance && at(i).prefabInstance!=old.id)){feedback_=L"Cấu trúc liên kết xung đột · Tách liên kết hoặc sửa cây trước";return false;}
    auto incoming=std::make_unique<SceneEditor>();incoming->copyRuntime(source);auto materials=materials_;if(!mergePrefabMaterials(*incoming,materials))return false;
    struct Entry {Object object;int old=-1,parent=-1;std::uint64_t sourceParent=0;bool oldParent=false;};
    std::vector<Entry> entries;entries.reserve(Config::Editor::MAX_OBJECTS);
    for(int i=0;i<old.base->count;++i)
    {
        const auto& base=old.base->objects[i];const int current=nodeIndex(objects_,count_,base.prefabNode,old.id);
        if(!keepOverrides || current<0 || nodeIndex(source.objects_,source.count_,base.prefabNode)>=0)continue;
        int changes=0;PrefabOverrides::merge(at(current),base,base,i==0,true,&changes);
        if(i==0 || changes || (at(current).parent>=0 && (at(at(current).parent).prefabInstance!=old.id || at(at(current).parent).prefabNode!=parentNode(old.base->objects,i)))){feedback_=L"Nguồn xóa vật có chỉnh riêng · Giữ nguyên cụm";return false;}
    }
    for(int i=0;i<incoming->count_;++i)
    {
        const auto& node=incoming->at(i);const int base=nodeIndex(old.base->objects,old.base->count,node.prefabNode),current=nodeIndex(objects_,count_,node.prefabNode,old.id);
        bool removed=false;
        if(keepOverrides)for(int ancestor=i;ancestor>=0;ancestor=incoming->at(ancestor).parent)
        {
            const auto id=incoming->at(ancestor).prefabNode;if(nodeIndex(old.base->objects,old.base->count,id)>=0 && nodeIndex(objects_,count_,id,old.id)<0){removed=true;break;}
        }
        if(removed)continue;
        Entry entry;entry.object=base>=0 && current>=0?PrefabOverrides::merge(at(current),old.base->objects[base],node,i==0,keepOverrides):node;entry.object.editorId=current>=0?at(current).editorId:0;entry.object.prefabInstance=old.id;entry.object.prefabNode=node.prefabNode;entry.old=current;
        if(i==0){entry.old=root;entry.object.offset=at(root).offset;entry.object.anchor=at(root).anchor;entry.parent=at(root).parent;entry.oldParent=true;}
        else if(keepOverrides && base>=0 && current>=0 && (at(current).parent<0 || at(at(current).parent).prefabInstance!=old.id || at(at(current).parent).prefabNode!=parentNode(old.base->objects,base))){entry.parent=at(current).parent;entry.oldParent=true;}
        else entry.sourceParent=parentNode(incoming->objects_,i);
        entries.push_back(std::move(entry));
    }
    if(keepOverrides)for(int i:branch)if(!at(i).prefabInstance){Entry entry;entry.object=at(i);entry.object.prefabNode=0;entry.old=i;entry.parent=at(i).parent;entry.oldParent=true;entries.push_back(std::move(entry));}
    if(count_-static_cast<int>(branch.size())+entries.size()>Config::Editor::MAX_OBJECTS){feedback_=L"Không đủ chỗ cho toàn bộ prefab · Giữ nguyên cảnh";return false;}
    auto candidate=std::make_unique<SceneEditor>();candidate->copyRuntime(*this);candidate->count_=0;candidate->materials_=std::move(materials);for(auto& value:candidate->prefabs_)if(value.id==old.id)value=link;
    std::array<int,Config::Editor::MAX_OBJECTS> indices;indices.fill(-1);
    for(int i=0;i<count_;++i)if(!inside[i]){indices[i]=candidate->count_;candidate->objects_[candidate->count_++]=at(i);}
    const int first=candidate->count_;
    for(size_t i=0;i<entries.size();++i){if(entries[i].old>=0)indices[entries[i].old]=candidate->count_;candidate->objects_[candidate->count_++]=entries[i].object;}
    for(int i=0;i<first;++i)if(candidate->objects_[i].parent>=0){const int parent=indices[candidate->objects_[i].parent];if(parent<0)return false;candidate->objects_[i].parent=parent;}
    for(size_t i=0;i<entries.size();++i)
    {
        auto& object=candidate->objects_[first+i];const auto& entry=entries[i];
        if(entry.oldParent){object.parent=entry.parent<0?-1:indices[entry.parent];if(entry.parent>=0 && object.parent<0){feedback_=L"Nguồn xóa cha của vật chỉnh riêng · Giữ nguyên cụm";return false;}}
        else {object.parent=nodeIndex(candidate->objects_,candidate->count_,entry.sourceParent,old.id);if(object.parent<0){feedback_=L"Cha của vật mới không còn trong cụm · Giữ nguyên cảnh";return false;}}
    }
    for(int i:branch)if(at(i).material[0])
    {
        const auto& object=at(i);bool used=false;
        for(int current=0;current<candidate->count_;++current)if(_wcsicmp(candidate->at(current).material.data(),object.material.data())==0) {used=true;break;}
        if(used)continue;
        const auto material=std::find_if(materials_.begin(),materials_.end(),[&](const MaterialState& value){return _wcsicmp(value.path.c_str(),object.material.data())==0;});
        if(material!=materials_.end() && !MaterialResource::equal(object.surface,material->saved)) {feedback_=L"Vật liệu còn sửa chưa lưu · Ctrl+S trước khi cập nhật";return false;}
    }
    if(!candidate->validateCandidate() || !candidate->prefabDependencies()){feedback_=L"Cập nhật prefab không hợp lệ · Giữ nguyên cụm";return false;}
    if(!candidate->validateMaterialResources()){feedback_=candidate->feedback();return false;}
    finishDrag();const int selection=selected_>=0?indices[selected_]:-1;objects_=candidate->objects_;count_=candidate->count_;materials_=std::move(candidate->materials_);prefabs_=std::move(candidate->prefabs_);selected_=selection>=0?selection:first;gizmo_={};colliderGizmo_={};dirty_=true;reloadArmed_=false;remember();feedback_=keepOverrides?L"Đã cập nhật prefab · Giữ chỉnh sửa riêng":L"Đã khôi phục cụm từ prefab · Ctrl+Z: hoàn tác";return true;
}

bool SceneEditor::updatePrefab(bool keepOverrides)
{
    try
    {
        const auto* found=prefabLink(selected_);if(!found)return false;auto link=*found;auto source=std::make_unique<SceneEditor>();std::string stamp;
        if(!PrefabResource::load(assetFile(link.path),assetRoot_,*source,&stamp)){feedback_=L"Prefab bị thiếu hoặc hỏng · Giữ nguyên cảnh";return false;}
        if(keepOverrides && stamp==link.stamp){feedback_=L"Prefab đã ở bản mới · Giữ chỉnh sửa riêng";return true;}
        if(keepOverrides && source->prefabVersion_==1 && stamp!=link.stamp){feedback_=L"Nguồn v1 đã đổi · Khôi phục cụm hoặc lưu nguồn v2";return false;}
        if(keepOverrides && source->at(0).prefabNode!=link.base->objects[0].prefabNode){feedback_=L"Định danh gốc prefab đã đổi · Hãy khôi phục cụm";return false;}
        link.stamp=stamp;link.base=source->capturePrefab();return replacePrefab(*source,link,keepOverrides);
    }
    catch(const std::exception&){feedback_=L"Cập nhật prefab không hợp lệ · Giữ nguyên cụm";return false;}
}

bool SceneEditor::applyPrefab()
{
    try
    {
        const auto* found=prefabLink(selected_);if(!found)return false;auto link=*found;const int root=prefabRoot(selected_);auto disk=std::make_unique<SceneEditor>();std::string stamp;
        if(!PrefabResource::load(assetFile(link.path),assetRoot_,*disk,&stamp) || stamp!=link.stamp){feedback_=L"Nguồn prefab đã đổi · Cập nhật trước khi lưu lên nguồn";return false;}
        std::vector<int> branch;if(!prefabBranch(root,branch))return false;
        for(int i=0;i<count_;++i)if(at(i).prefabInstance==link.id && std::find(branch.begin(),branch.end(),i)==branch.end()){feedback_=L"Cấu trúc liên kết xung đột · Tách liên kết hoặc sửa cây trước";return false;}
        auto source=std::make_unique<SceneEditor>();source->makeWorld();source->setAssetRoot(assetRoot_);source->materials_=materials_;source->prefabNextNode_=disk->prefabNextNode_;source->prefabVersion_=Config::Editor::PREFAB_FORMAT_VERSION;
        std::array<int,Config::Editor::MAX_OBJECTS> indices;indices.fill(-1);
        for(int current:branch)
        {
            if(at(current).prefabInstance && at(current).prefabInstance!=link.id){feedback_=L"Cấu trúc liên kết xung đột · Tách liên kết hoặc sửa cây trước";return false;}
            const int next=source->count_++;indices[current]=next;auto& object=source->objects_[next];object=at(current);object.prefabNode=object.prefabInstance==link.id?object.prefabNode:source->prefabNextNode_++;object.prefabInstance=0;object.anchor=-1;object.parent=current==root?-1:indices[object.parent];if(current==root)object.offset={};
        }
        auto checked=std::make_unique<SceneEditor>();if(!PrefabResource::decode(PrefabResource::encode(*source),assetRoot_,*checked) || !source->prefabDependencies()){feedback_=L"Cập nhật prefab không hợp lệ · Giữ nguyên cụm";return false;}
        auto candidate=std::make_unique<SceneEditor>();candidate->copyRuntime(*this);auto next=link;next.base=source->capturePrefab();next.stamp=PrefabResource::fingerprint(next.base->text);
        for(size_t i=0;i<branch.size();++i){candidate->objects_[branch[i]].prefabInstance=link.id;candidate->objects_[branch[i]].prefabNode=source->at(static_cast<int>(i)).prefabNode;}
        for(auto& value:candidate->prefabs_)if(value.id==link.id)value=next;if(!candidate->validateCandidate())return false;
        const bool saved=source->saveMaterialResources();materials_=std::move(source->materials_);if(!saved){feedback_=source->feedback();return false;}
        if(!PrefabResource::save(assetFile(link.path),*source,&link.stamp,&next.stamp)){feedback_=L"Không lưu được nguồn prefab · Kiểm tra xung đột hoặc quyền ghi";return false;}
        for(auto& value:candidate->prefabs_)if(value.id==link.id)value=next;finishDrag();objects_=candidate->objects_;prefabs_=std::move(candidate->prefabs_);dirty_=true;reloadArmed_=false;remember();feedback_=L"Đã lưu lên nguồn · Cập nhật các cụm khác để nhận thay đổi";return true;
    }
    catch(const std::exception&){feedback_=L"Không lưu được nguồn prefab · Kiểm tra xung đột hoặc quyền ghi";return false;}
}
