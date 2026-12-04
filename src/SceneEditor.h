#pragma once
#include <array>
#include <filesystem>
#include <memory>
#include "Config.h"
#include "Player.h"
#include "Camera.h"
#include "MaterialResource.h"
#include <vector>
#include <iosfwd>
#include <cstdint>

class Input;
class CloudField;

// Cảnh gồm trang trí, độ lệch mây gameplay và điểm sinh nhân vật.
class SceneEditor
{
public:
    enum class Tool { Select, Move, Rotate, Scale, Collider };
    enum class Component { Visual, Collider, Light, Behaviour };
    enum class Type { Island, Tree, Lamp, Crystal, Cloud, Model, Group, CourseCloud, PlayerStart, Cube, Camera, FollowCamera, Sea, Portal, Spawn };
    enum class ColliderKind { Box, Capsule, Trigger };
    enum class TriggerAction { Event, Pickup, Checkpoint };
    struct Collider
    {
        bool enabled=false;
        Vec3 half{1,1,1},center{0,1,0};
        ColliderKind kind=ColliderKind::Box;
        TriggerAction action=TriggerAction::Event;
        float radius=Config::ScenePhysics::BODY_RADIUS,height=Config::ScenePhysics::BODY_HEIGHT;
        bool sameShape(const Collider& other) const
        {
            return kind==other.kind && action==other.action && radius==other.radius && height==other.height;
        }
        bool validShape() const;
    };
    struct PointLight { bool enabled=false;float power=Config::Editor::LIGHT_POWER,range=Config::Editor::LIGHT_RANGE;Vec3 color{1,.8f,.55f},center{0,2,0}; };
    struct Behaviour {bool enabled=false;std::array<wchar_t,Config::Editor::NAME_LENGTH> className{};Vec3 values{0,Config::Editor::DEFAULT_SPIN_SPEED,0};float rate=Config::Editor::DEFAULT_SCRIPT_RATE;};
    enum class AnimationState { Idle, Move, Jump, Fly, Fall, Land, Count, None=Count };
    static constexpr int ANIMATION_STATES=static_cast<int>(AnimationState::Count);
    struct Animator
    {
        bool enabled=false;
        float blend=Config::Editor::ANIMATOR_BLEND_DEFAULT;
        std::array<int,ANIMATION_STATES> clips{{-1,-1,-1,-1,-1,-1}};
        bool operator==(const Animator& other) const
        {
            return enabled==other.enabled && blend==other.blend && clips==other.clips;
        }
        bool valid() const;
    };
    struct AnimationMotion { AnimationState state=AnimationState::None; unsigned int landings=0; };
    using Surface=MaterialResource::Surface;
    enum class PrefabField { Visual,PositionX,PositionY,PositionZ,Yaw,Pitch,Roll,Scale,Visible,Name,ColliderEnabled,ColliderHalfX,ColliderHalfY,ColliderHalfZ,ColliderCenterX,ColliderCenterY,ColliderCenterZ,LightEnabled,LightPower,LightRange,LightRed,LightGreen,LightBlue,LightCenterX,LightCenterY,LightCenterZ,ScriptEnabled,ScriptClass,ScriptX,ScriptY,ScriptZ,ScriptRate,Material,Shader,TintRed,TintGreen,TintBlue,Emission,Effect,Speed,Texture,TileU,TileV,OffsetU,OffsetV,AlphaMode,AlphaCutoff,Opacity,ModelAnimation,Animator,ColliderShape,CameraFollow,PropertyCount,Parent,Added,Removed };
    struct PrefabChange {std::uint64_t instance=0,node=0,revision=0;int object=-1,base=-1;PrefabField field=PrefabField::Visual;};
    struct Object
    {
        // Chỉ dùng trong phiên editor; không ghi vào scene/prefab.
        std::uint64_t editorId=0;
        std::uint64_t prefabInstance=0,prefabNode=0;
        Type type=Type::Tree;
        int anchor=0, site=-1;
        int portalScene=-1, spawnId=0;
        Vec3 offset{};
        float yaw=0, scale=1;
        bool visible=true;
        int parent=-1;
        float pitch=0,roll=0;
        std::array<wchar_t,Config::Editor::NAME_LENGTH> name{};
        std::array<wchar_t,Config::Editor::PATH_LENGTH> model{};
        int modelAnimation=-1;
        Animator animator{};
        Camera::FollowSettings cameraFollow{};
        Collider collider{};
        PointLight light{};
        Behaviour behaviour{};
        Vec3 gameplayFactors{1,1,1};
        float gameplayRate=1;
        Surface surface{};
        std::array<wchar_t,Config::Editor::PATH_LENGTH> material{};
    };
    struct Ray { Vec3 origin{}, direction{}; bool valid=false; };
    struct ScreenPoint { float x=0,y=0; };
    struct Gizmo
    {
        Tool tool=Tool::Select;
        bool valid=false;
        int selected=-1;
        Vec3 origin{},pivot{};
        ScreenPoint center{};
        std::array<ScreenPoint,3> ends{};
        std::array<bool,3> axes{};
        float length=0;
        std::array<Vec3,3> directions{};
        std::array<std::array<ScreenPoint,Config::Studio::ROTATION_SEGMENTS+1>,3> rings{};
        std::array<std::array<bool,Config::Studio::ROTATION_SEGMENTS+1>,3> ringPoints{};
    };
    struct ColliderGizmo
    {
        bool valid=false;int selected=-1;
        Vec3 center{};ScreenPoint screenCenter{};
        std::array<Vec3,6> faces{};
        std::array<ScreenPoint,6> points{};
        std::array<float,6> depths{};
        std::array<bool,6> visible{};
    };
    using Objects=std::array<Object,Config::Editor::MAX_OBJECTS>;
    struct PrefabBaseline { Objects objects{};int count=0,version=0;std::uint64_t nextNode=1;std::string text; };
    struct PrefabLink {std::uint64_t id=0;std::wstring path;std::string stamp;std::shared_ptr<const PrefabBaseline> base;};
    SceneEditor();
    void makeWorld();
    bool worldScene() const { return worldScene_; }
    void copyRuntime(const SceneEditor& source);
    Object& runtimeObject(int index) { return objects_[static_cast<size_t>(index)]; }
    bool setBehaviour(const wchar_t* className);
    bool ensureGameplayNodes(int startCloud);
    static bool gameplay(Type type) { return type==Type::CourseCloud || type==Type::PlayerStart || type==Type::FollowCamera || type==Type::Sea; }
    static bool tunable(Type type) { return type==Type::PlayerStart || type==Type::FollowCamera; }
    static bool sceneMarker(Type type) { return type==Type::Portal || type==Type::Spawn; }
    int spawnPoint(int id) const;
    bool setPortalLink(int scene,int spawn);
    int typeIndex(Type type) const;
    float seaLevel() const;
    void configureGameplay(Player& player,Camera& camera) const;
    bool propertyEditable(int page,int field) const;
    static bool formatNumber(float value,wchar_t* output,size_t capacity);
    static bool groupLightField(int field) {return field>=1 && field<=8;}
    int selectedLightState(bool& enabled,bool& mixed) const;
    bool setSelectedLightsEnabled(bool enabled);
    bool canApplySelectedLight() const;
    bool applySelectedLight();
    int selectedLightNumber(int field,float& value,bool& mixed) const;
    int selectedLightPower(float& value,bool& mixed) const;
    bool propertyNumber(int page,int field,float& value) const;
    bool propertyNumberRange(int page,int field,float& minimum,float& maximum) const;
    bool setPropertyNumber(int page,int field,double value);
    bool setObjectName(const wchar_t* name);
    int propertyCount(int page) const;
    static bool surfaceAllowed(Type type) { return type!=Type::Group && type!=Type::Camera && type!=Type::FollowCamera && !sceneMarker(type); }
    bool resetSurface();
    bool assignMaterial(const std::filesystem::path& relative);
    bool saveMaterialAs(const std::filesystem::path& relative);
    bool detachMaterial();
    int materialUsers(int index) const;
    bool validateMaterialResources();
    bool reloadMaterialResources();
    bool setTexture(const std::filesystem::path& relative);
    std::filesystem::path textureFile(const Surface& surface) const;
    void applyCloudOffsets(CloudField& clouds) const;
    int playerStartIndex() const;
    int spawnAnchor(int fallback) const;
    void setSpawnAnchor(int anchor);
    void placePlayer(Player& player,const CloudField& clouds,int fallback) const;
    void toggle(const Vec3& focus, Camera& camera);
    void update(const Input& input,float dt,const CloudField& clouds,const Ray& ray,Camera& camera,int support);
    bool save(const std::filesystem::path& path=Config::Editor::SCENE_PATH);
    bool load(const std::filesystem::path& path=Config::Editor::SCENE_PATH);
    void finishDrag();
    void add(Type type,int anchor);
    bool prefabAllowed() const { return componentAllowed(); }
    bool savePrefab(const std::filesystem::path& relative);
    bool openPrefabDocument(const std::filesystem::path& relative,std::string& stamp);
    bool savePrefabDocument(const std::filesystem::path& relative,std::string& stamp);
    bool prefabDocument() const {return prefabDocument_;}
    bool pendingMaterialChanges() const;
    bool instantiatePrefab(const std::filesystem::path& relative,Vec3 offset={},int anchor=-1);
    int prefabRoot(int index) const;
    const PrefabLink* prefabLink(int index) const;
    int prefabOverrideCount(int index) const;
    int prefabChanges(int index,int offset,PrefabChange* output,int capacity) const;
    const Object* prefabOriginal(const PrefabChange& change) const;
    bool restorePrefabChange(const PrefabChange& change);
    bool linkPrefab(const std::filesystem::path& relative);
    bool updatePrefab(bool keepOverrides=true);
    bool applyPrefab();
    bool unpackPrefab();
    bool addModel(const std::filesystem::path& relative,int anchor,int animation=-1);
    bool attachModel(const std::filesystem::path& relative,int animation=-1);
    bool setModelAnimation(int animation);
    bool setAnimator(const Animator& settings);
    bool cameraFollowAllowed() const {return worldScene_ && selected_>=0 && at(selected_).type==Type::Camera;}
    bool setCameraFollow(const Camera::FollowSettings& settings);
    static bool groundedAnimation(AnimationState state) {return state==AnimationState::Idle || state==AnimationState::Move;}
    const AnimationMotion& animationMotion(int index) const {return animationMotion_[static_cast<size_t>(index)];}
    void clearAnimationMotion() {animationMotion_.fill({});}
    void setAnimationMotion(int index,AnimationState state);
    bool fitCollider(Vec3 half,Vec3 center);
    bool setColliderShape(ColliderKind kind,float radius,float height,TriggerAction action=TriggerAction::Event);
    bool componentAllowed() const;
    bool hasVisual() const;
    bool attachComponent(Component component);
    bool removeComponent(Component component);
    void duplicate();
    struct ArrayPlacement { int source,parent;Vec3 localOffset,worldShift; };
    using ArrayLayout=std::vector<ArrayPlacement>;
    const wchar_t* planLinearArray(int total,int axis,double spacing,ArrayLayout& layout) const;
    bool duplicateLinearArray(int total,int axis,double spacing);
    enum class PlacementMode { Align, Distribute, Drop };
    using PlacementBounds=std::array<Collider,Config::Editor::MAX_OBJECTS>;
    struct PlacementPlan
    {
        ArrayLayout layout;
        unsigned long long revision=0;
        int primary=-1;
        std::vector<std::uint64_t> selection;
        const wchar_t* problem=nullptr;
    };
    PlacementPlan planPlacement(PlacementMode mode,int axis,const CloudField& clouds,const PlacementBounds& visuals) const;
    bool currentPlacement(const PlacementPlan& plan) const;
    bool applyPlacement(const PlacementPlan& plan);
    void select(int index);
    bool isSelected(int index) const;
    int selectionCount() const { return selectionIds_.empty() ? (selected_ >= 0 ? 1 : 0) : static_cast<int>(selectionIds_.size()); }
    int selectionAnchor() const;
    using SelectionMask = std::array<bool,Config::Editor::MAX_OBJECTS>;
    void setSelection(const SelectionMask& mask,int active,int anchor);
    void toggleSelected(int index);
    void focusSelected(const CloudField& clouds,Camera& camera);
    void setExternalUi(bool external) { externalUi_=external; }
    void setTool(Tool tool) { finishDrag();tool_=tool;gizmo_.valid=false;colliderGizmo_.valid=false; }
    Tool tool() const { return tool_; }
    void setMoveTool(bool move) { setTool(move?Tool::Move:Tool::Select); }
    bool moveTool() const { return tool_==Tool::Move; }
    Vec3 rotationAxis(int axis) const;
    bool usesGroupPivot() const { return selectionCount()>1 && (tool_==Tool::Rotate || tool_==Tool::Scale); }
    const auto& selectedGroupIds() const { return selectionIds_; }
    bool moveGroupByDistance(int axis,double distance);
    bool rotateGroupDegrees(const CloudField& clouds,int axis,double degrees);
    bool setGroupScalePercent(const CloudField& clouds,double percent);
    bool groupPivot(const CloudField& clouds,Vec3& pivot) const;
    bool groupRotationPivot(const CloudField& clouds,Vec3& pivot) const { return groupPivot(clouds,pivot); }
    bool externalUi() const { return externalUi_; }
    void setGizmo(const Gizmo& gizmo) { gizmo_=gizmo; }
    const Gizmo& gizmo() const { return gizmo_; }
    void setColliderGizmo(const ColliderGizmo& gizmo) {colliderGizmo_=gizmo;}
    const ColliderGizmo& colliderGizmo() const {return colliderGizmo_;}
    int colliderFaceAt(int x,int y) const;
    int gizmoAxisAt(int x,int y) const;
    int draggingAxis() const { return dragging_?dragAxis_:-1; }
    void setScenePath(const std::filesystem::path& path) { scenePath_=path; }
    void setAssetRoot(const std::filesystem::path& path) { assetRoot_=path; }
    const std::filesystem::path& scenePath() const { return scenePath_; }
    std::filesystem::path modelFile(const Object& object) const;
    const wchar_t* objectName(int index) const;
    unsigned long long revision() const { return revision_; }
    bool hierarchyMovable(int index) const;
    const wchar_t* reparentProblem(int index,int parent,const CloudField& clouds) const;
    bool reparent(int index,int parent,const CloudField& clouds);
    int depth(int index) const;
    int treeIndex(int row) const;
    Vec3 transformVector(const Object& object,Vec3 vector) const;
    float worldScale(const Object& object) const;
    bool visible(const Object& object) const;
    const wchar_t* eraseProblem() const;
    void erase();
    void adjust(int field,float direction);
    void adjustProperty(int field,float direction);
    void setInspectorPage(int page) { if(page>=0 && page<=Config::Studio::CAMERA_PAGE) {if(page!=1 && tool_==Tool::Collider)setTool(Tool::Select);inspectorPage_=page;field_=0;} }
    int inspectorPage() const { return inspectorPage_; }
    void undo();
    void redo();
    bool open() const { return open_; }
    bool dirty() const { return dirty_; }
    int count() const { return count_; }
    int selected() const { return selected_; }
    int field() const { return field_; }
    void selectField(int field) { if(field>=0 && field<Config::Editor::STUDIO_FIELDS)field_=field; }
    int firstRow() const;
    const Object& at(int index) const { return objects_[static_cast<size_t>(index)]; }
    const wchar_t* feedback() const { return feedback_; }
    void setPresentationOffset(double offset) { presentationOffset_=offset; }
    const wchar_t* typeName(Type type) const;
    const Object* island(int site) const;
    bool position(const Object& object,const CloudField& clouds,double time,Vec3& result) const;
    static bool islandBase(int site,const CloudField& clouds,double time,Vec3& center,float& yaw);
    float radius(const Object& object) const;
    int pick(const Ray& ray,const CloudField& clouds) const;
private:
    struct MaterialState;
    friend class PrefabResource;
    void writeData(std::ostream& out) const;
    bool readData(std::istream& in,bool resolveMaterials=true,bool allowLinks=true);
    bool readPrefabLinks(std::istream& in,const Objects& objects,int count,std::vector<PrefabLink>& links,bool allowLinks);
    bool validateCandidate() const;
    bool mergePrefabMaterials(SceneEditor& prefab,std::vector<MaterialState>& materials);
    std::shared_ptr<const PrefabBaseline> capturePrefab() const;
    std::uint64_t nextPrefabInstance() const;
    bool prefabBranch(int root,std::vector<int>& branch) const;
    bool duplicatePrefab();
    bool replacePrefab(const SceneEditor& source,const PrefabLink& link,bool keepOverrides);
    std::vector<PrefabLink> prefabs_;
    int prefabVersion_=0;
    std::uint64_t prefabNextNode_=1;
    bool prefabDependencies() const;
    bool preparePrefabObject(Object& object,int parent);
    const wchar_t* prepareReparent(int index,int parent,const CloudField& clouds,Object& result) const;
    std::filesystem::path assetFile(const std::filesystem::path& relative) const;
    struct MaterialState { std::wstring path;Surface saved{};std::string stamp; };
    std::vector<MaterialState> materials_;
    void propagateSurface();
    bool saveMaterialResources();
    struct Snapshot { Objects objects{}; int count=0,selected=-1;std::vector<PrefabLink> prefabs; std::vector<std::uint64_t> selectionIds; std::uint64_t anchorId=0; };
    void remember();
    void recordSelection();
    bool selectionRoot(int index) const;
    bool isSelectedLightObject(int index) const;
    bool isSelectedLight(int index) const;
    void changeSelectedLightNumber(int field,float value,bool relative);
    const wchar_t* prepareErase(SelectionMask& removed,SelectionMask& hidden) const;
    Vec3 localMoveDelta(int parent,Vec3 delta) const;
    static double allowedMoveFraction(Vec3 start,Vec3 delta);
    bool beginGroupMove();
    enum class MoveResult { Blocked, Unchanged, Moved };
    MoveResult applyGroupMove(Vec3 delta,bool allowPartial);
    struct TransformMember
    {
        int index=-1;
        Vec3 offset{},angles{},arm{},axis{};
        float scale=1;
        std::array<Vec3,3> basis{};
        Vec3 nextOffset{},nextAngles{};
    };
    std::vector<TransformMember> transformMembers_;
    bool dirtyBeforeTransform_=false;
    float appliedRotation_=0;
    bool beginGroupTransform(const CloudField& clouds,Tool operation);
    bool updateGroupRotation(float radians);
    void measureGroupScaleLimits();
    void finishNumericGroupTransform(bool changed);
    bool updateGroupScale(double factor);
    double minGroupFactor_=1,maxGroupFactor_=1,appliedGroupFactor_=1;
    std::vector<std::uint64_t> selectionIds_;
    std::uint64_t anchorId_=0;
    SelectionMask movingRoots_{};
    std::array<Vec3,Config::Editor::MAX_OBJECTS> groupStart_{};
    void restore(const Snapshot& state);
    bool beginAxisDrag(int axis,const Ray& ray);
    static bool rayPlaneDirection(const Ray& ray,Vec3 center,Vec3 normal,Vec3& direction);
    bool beginPropertyDrag(int handle,const Ray& ray,int x,int y,const CloudField& clouds);
    void updatePropertyDrag(const Input& input,const Ray& ray);
    bool beginColliderDrag(int face,const Ray& ray);
    void updateColliderDrag(const Input& input,const Ray& ray);
    Objects objects_{};
    std::array<AnimationMotion,Config::Editor::MAX_OBJECTS> animationMotion_{};
    std::unique_ptr<std::array<Snapshot,Config::Editor::HISTORY>> history_;
    int historyCount_=0,historyIndex_=0;
    int count_=0,selected_=-1,field_=0;
    int inspectorPage_=0;
    bool open_=false,dirty_=false,reloadArmed_=false,dragging_=false,dragChanged_=false;
    Vec3 dragStart_{},dragOffset_{},focus_{};
    float dragPlane_=0;
    Gizmo gizmo_{};
    ColliderGizmo colliderGizmo_{};
    Collider dragCollider_{};
    Vec3 colliderDirection_{};
    int dragAxis_=-1;
    Vec3 axisPlaneOrigin_{},axisPlaneNormal_{},axisSnapOrigin_{};
    int previousX_=0,previousY_=0;
    bool orbiting_=false;
    double presentationOffset_=0;
    bool externalUi_=false;
    bool worldScene_=false,prefabDocument_=false;
    Tool tool_=Tool::Select,dragTool_=Tool::Select;
    bool panning_=false,rotationScreenFallback_=false;
    Vec3 dragAngles_{},rotationStart_{};
    ScreenPoint transformMouseStart_{},rotationScreenDirection_{};
    float dragScale_=1,rotationPrevious_=0,rotationAccumulated_=0,rotationPixelRate_=1;
    std::uint64_t nextEditorId_=1;
    unsigned long long revision_=1;
    std::filesystem::path scenePath_=Config::Editor::SCENE_PATH,assetRoot_=std::filesystem::current_path();
    const wchar_t* feedback_=L"F4: chỉnh cảnh · F5: lưu cảnh";
};
