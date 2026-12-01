#pragma once

#include <array>
#include <memory>
#include <filesystem>

#include "Config.h"
#include "Player.h"
#include "DeveloperMode.h"
#include "EnvironmentRegion.h"
#include "SceneEditor.h"
#include <vector>

class Camera;
class CloudField;
class FrameEffects;
class OceanRender;
class SceneEditor;
class EditorApplication;

// Nơi duy nhất gọi hàm vẽ, font và thiết lập 3D của DxLib.
class Render
{
public:
    // Bước khởi tạo bị hỏng, để main báo lỗi đúng nguyên nhân cho người chơi.
    enum class InitError
    {
        None,
        ZBuffer,
        Culling,
        Fog,
        Light,
        Material,
        Font,
        Models,
        Sky
    };

    enum class OpeningStage
    {
        Title,
        Logo,
        GameTitle,
        VeilOut,
        VeilIn,
        Done
    };

    struct OpeningView
    {
        OpeningStage stage = OpeningStage::Title;
        float elapsed = 0.0f;
        float clock = 0.0f;
        int focus = 0;
        int hover = -1;
        bool reducedMotion = false;
    };

    Render();
    ~Render();
    Render(const Render&) = delete;
    Render& operator=(const Render&) = delete;

    static void formatGpuName(const wchar_t* description, wchar_t* out, size_t outSize);

    // Gọi sau DxLib_Init. Trả về InitError::None nếu mọi bước quan trọng đều thành công.
    InitError init(CloudField& clouds, bool deferred = false,bool worldOnly = false);
    InitError advanceLoading(CloudField& clouds);
    bool ready() const { return loadingStep_ >= Config::Effects::LOADING_STEPS; }
    float loadingProgress() const;
    const wchar_t* loadingLabel() const;
    int sceneWidth() const;
    int sceneHeight() const;
    bool postProcessActive() const;
    bool hdrActive() const;
    bool gpuGalaxyActive() const;
    bool halfSkyActive() const;
    float oceanAmount() const {return oceanState_.amount;}
    int oceanFishDraws() const {return oceanFishDraws_;}
    bool oceanReady() const;
    int butterflyPoseUpdates() const { return butterflyPoseUpdates_; }
    void shutdown();
    void onDisplayChanged();
    void toggleCloudShader() { cloudShaderEnabled_=!cloudShaderEnabled_; }
    void setCloudShaderEnabled(bool enabled) { cloudShaderEnabled_=enabled; }
    bool cloudShaderActive() const { return cloudShaderReady_ && cloudShaderEnabled_; }
    void toggleCharacterStyle() { characterStyleEnabled_=!characterStyleEnabled_; }
    void setCharacterStyleEnabled(bool enabled) { characterStyleEnabled_=enabled; }
    bool characterStyleActive() const { return characterStyleEnabled_ && characterStyleReady_; }
    bool seaShaderActive() const { return seaShaderReady_; }
    bool shadowMapActive() const { return characterStyleActive() && shadowMap_!=-1 && witchShadowScreen_!=-1; }
    int characterShadowTriangles() const { return lastShadowTriangles_; }

    void beginOpeningFrame();
    void drawOpening(const OpeningView& view);
    void drawOpeningVeil(float alpha);

    void beginFrame(const Camera& camera);
    void drawWorld(const Player& player, const CloudField& clouds, const Camera& camera, const LandingMarker& marker,int progress=-1,bool guides=true,float oceanBlend=-1.0f);
    void drawSceneWorld(const CloudField& clouds,const Camera& camera,bool editorView);
    void drawWorldStatus(const wchar_t* message);
    void drawHud(int score, float altitude, int checkpointId=-1, int supportCloud=-1);
    void setEditor(SceneEditor* editor) { editor_=editor; }
    void setGameJapanese(bool enabled) { gameJapanese_=enabled; }
    void setGameCameraPreview(bool enabled) { gameCameraPreview_=enabled; }
    void drawEditorPanel(const SceneEditor& editor);
    void drawStudio(const EditorApplication& app);
    void updateEditorGizmo(SceneEditor& scene,const CloudField& clouds,const Camera& camera) const;
    int studioLightCount() const { return studioLightCount_; }
    bool importStudioModel(const std::filesystem::path& source,const std::filesystem::path& projectRoot,std::filesystem::path& relative);
    bool importStudioTexture(const std::filesystem::path& source,const std::filesystem::path& projectRoot,std::filesystem::path& relative);
    bool validateTextureFile(const std::filesystem::path& path);
    bool validateSceneTextures();
    void refreshSceneTextures() { textureRefresh_=true; }
    int selectedTextureGraph() const;
    const wchar_t* textureError() const { return textureError_; }
    const wchar_t* studioImportError() const { return studioImportError_; }
    void clearStudioModels();
    bool validateSceneModels();
    bool fitSelectedCollider(SceneEditor& scene);
    void editorRay(int x,int y,const Camera& camera,Vec3& origin,Vec3& direction) const;
    void setDeveloper(const DeveloperMode* mode) { developer_=mode; }
    void drawDeveloperPanel(const DeveloperMode& mode,const Player& player,const CloudField& clouds,int state);
    void drawReadyMessage();
    void drawOverMessage(int score, bool canRestart,int checkpointId=-1);
    void drawGameplayCard(const Player& player, const CloudField& clouds, const LandingMarker& marker, int checkpointId);
    void drawJourneyGuide(const Player& player,const CloudField& clouds,int checkpointId);
    void drawPausedMessage();
    void drawQuitConfirmMessage();
    void drawNavigation(const Player& player, const CloudField& clouds);
    void drawWonMessage(bool canRestart);
    void drawJumpGuide(const Player& player, const LandingMarker& marker);

private:
    struct StudioLight {Vec3 position{},color{};float range=0,power=0;};
    std::array<StudioLight,Config::Editor::POINT_LIGHTS> studioLights_{};
    std::array<int,Config::Editor::POINT_LIGHTS> studioLightHandles_{};
    std::array<bool,Config::Editor::POINT_LIGHTS> studioLightAttempted_{};
    int studioLightCount_=0;
    void updateStudioLights(const CloudField& clouds,const Camera& camera);
    Vec3 studioLightAt(Vec3 position,Vec3 normal) const;
    void drawStudioHelpers(const CloudField& clouds);
    struct ModelAlpha { int enabled=0,mode=0,reference=0,blend=0,blendParam=255; };
    struct TextureBinding { int slot=-1,graph=-1,frames=0,cutReference=-1,managedMode=0;float originalOpacity=1,opacity=-1;bool captured=false,uvApplied=false;std::vector<int> originals;std::vector<ModelAlpha> alpha;std::array<float,4> uv{{1,1,0,0}}; };
    struct SceneTexture { std::filesystem::path file;int graph=-1,alphaMode=0; };
    std::array<SceneTexture,Config::Editor::MAX_OBJECTS> sceneTextures_{};
    TextureBinding witchTexture_{};
    const SceneEditor* textureScene_=nullptr;
    unsigned long long textureRevision_=0;
    bool textureRefresh_=false,texturesValid_=true;
    const wchar_t* textureError_=L"";
    int loadSurfaceTexture(const std::filesystem::path& path,bool withAlpha=false);
    void syncSceneTextures(bool force=false);
    void clearSceneTextures();
    void releaseTextureGraph(int graph);
    int textureGraph(const SceneEditor::Surface& surface) const;
    int polygonTexture(const SceneEditor::Surface& surface) const;
    static int alphaReference(const SceneEditor::Surface& surface);
    struct SurfaceAlpha { bool active=false,transparent=false;int mode=-1,reference=0,blend=0,blendParam=0; };
    SurfaceAlpha beginSurfaceAlpha(const SceneEditor::Surface& surface,bool shader=false);
    void endSurfaceAlpha(const SurfaceAlpha& state);
    void drawSurfacePolygons(const void* vertices,int count,const SceneEditor::Surface& surface,const wchar_t* label);
    void drawSurfaceIndexed(const void* vertices,int vertexCount,const unsigned short* indices,int count,const SceneEditor::Surface& surface,const wchar_t* label);
    int sourceWhiteTexture();
    int sourceWhiteGraph_=-1;
    void restoreModelAlpha(int model,TextureBinding& binding);
    bool surfacePass(const SceneEditor::Surface& surface) const;
    void drawTransparentWorld(const Player* player,const CloudField& clouds,const Camera& camera);
    bool transparentPass_=false;
    const SceneEditor::Surface* transparentSurface_=nullptr;
    void bindModelTexture(int model,TextureBinding& binding,int graph,const SceneEditor::Surface& surface);
    static std::array<float,2> surfaceUv(Vec3 local,Vec3 normal,const SceneEditor::Surface& surface,bool top=false);
    struct StudioModel { std::filesystem::path file; int handle=-1; float scale=1;Vec3 origin{},half{},center{};std::vector<std::array<float,4>> emissions;TextureBinding texture; };
    SceneEditor::Surface defaultSurface_{};
    const SceneEditor::Surface& surfaceFor(SceneEditor::Type type,int anchor=-1) const;
    static Vec3 surfaceColor(Vec3 source,const SceneEditor::Surface& material,Vec3 normal={},bool baked=false,bool glow=false);
    std::array<StudioModel,Config::Editor::MAX_OBJECTS> studioModels_{};
    unsigned long long studioRevision_=0;
    const wchar_t* studioImportError_=L"Không nhập được model";
    void syncStudioModels();
    void drawStudioModel(int index,const CloudField& clouds);
    SceneEditor* editor_=nullptr;
    bool gameCameraPreview_=false;
    struct EditorMeshes;
    std::unique_ptr<EditorMeshes> editorMeshes_;
    void initEditorMeshes();
    void drawEditorObjects(const CloudField& clouds);
    void drawEditorSelection(const CloudField& clouds);
    std::unique_ptr<FrameEffects> frameEffects_;
    int loadingStep_=0;
    InitError loadingError_=InitError::None;
    std::array<int,Config::CLOUD_MODELS.size()+2> pendingModels_{};
    bool queuedModels_=false;
    int takeModel(const wchar_t* path);
    bool queueModels();
    int renderWidth_=Config::WINDOW_W,renderHeight_=Config::WINDOW_H;
    int sceneMsaa_=Config::MSAA_SAMPLES;
    std::array<std::array<float,4>,6> viewPlanes_{};
    float uiScale_=1,uiOffsetX_=0,uiOffsetY_=0;
    wchar_t gpuLabel_[32]=L"GPU";
    float currentHour_=Config::SKY_START_HOUR;
    float sceneFogStart_=Config::FOG_START,sceneFogEnd_=Config::FOG_END;
    EnvironmentRegion::State oceanState_{};
    std::unique_ptr<OceanRender> ocean_;
    int oceanFishDraws_=0;
    float oceanVisualTime_=0;
    void applyOceanLighting();
    int uiX(int x) const;
    int uiY(int y) const;
    int uiBox(int x,int y,int x2,int y2,unsigned int color,int fill);
    int uiLine(int x,int y,int x2,int y2,unsigned int color);
    int uiCircle(int x,int y,int radius,unsigned int color,int fill);
    int uiRoundRect(int x,int y,int x2,int y2,int rx,int ry,unsigned int color,int fill);
    void uiPanel(int x,int y,int width,int height,int color=Config::Ui::PANEL);
    void uiText(int x,int y,const wchar_t* text,int font,int color=Config::Ui::TEXT,int maxWidth=0);
    void uiKey(int x,int y,int width,const wchar_t* text);
    const DeveloperMode::Settings& devSettings() const { return developer_&&developer_->enabled()?developer_->settings():defaultDeveloperSettings_; }
    double effectTime(double time) const { return developer_&&developer_->enabled()?developer_->effectTime(time):time; }
    bool butterflyRegion(int id) const { return id>=devSettings().firstStair-1 && id<=devSettings().lastStair-1; }
    void drawDeveloperGeometry(const Player& player,const CloudField& clouds);
    DeveloperMode::Settings defaultDeveloperSettings_{};
    const DeveloperMode* developer_=nullptr;
    int butterflyDraws_=0;
    int butterflyPoseUpdates_=0;
    float dreamRegionWeight_=0,dreamAmount_=0;
    int dreamGlowDraws_=0,dreamMoteDraws_=0,dreamWispDraws_=0;
    struct WitchRun;
    struct CloudPuffMesh;
    struct EnvironmentScene;
    struct CloudSurfaceMesh;
    struct SkyScene;
    struct CloudShader;
    struct SeaShader;
    struct OpeningScene;
    struct CharacterVisual;
    struct SceneLighting;
    struct DreamScene;
    std::unique_ptr<DreamScene> dream_;
    std::unique_ptr<CharacterVisual> characterVisual_;
    std::unique_ptr<SceneLighting> sceneLighting_;
    bool characterStyleEnabled_=true,characterStyleReady_=false;
    int lastShadowTriangles_=0;
    int shadowMap_=-1,witchShadowScreen_=-1;
    void initCharacterStyle();
    void applyCharacterStyle();
    void poseWitch(const Player& player);
    void renderShadowPasses(const Player& player,const CloudField& clouds,const Camera& camera);
    void drawCharacterShadow(const Player& player,const CloudField& clouds);
    std::unique_ptr<CloudShader> cloudShader_;
    bool cloudShaderEnabled_=true;
    bool cloudShaderReady_=false;
    void initCloudShader();
    bool drawShaderCloud(size_t variant,const Vec3& position,const SceneEditor::Surface& material);
    std::unique_ptr<SeaShader> seaShader_;
    bool seaShaderReady_=false;
    void initSeaShader();
    bool drawShaderSea(const Vec3& playerPos,double time);
    std::unique_ptr<OpeningScene> openingScene_;
    void initOpeningScene();
    void drawGameTitleArt(int x,int y,int width,int height,int alpha);
    void detectGpuLabel();
    void applyCamera(const Camera& camera);
    void updateSkyAndLighting(const Vec3& playerPos,const Camera& camera,double time);

    bool loadModels(CloudField& clouds, int part=-1);
    bool loadCloudSurface(int model, CloudField& clouds, size_t variant);
    void loadFonts();
    void rebuildFonts();
    const wchar_t* fontFace_ = Config::FONT_FALLBACK_1;
    bool gameJapanese_ = false;
    int createFont(const wchar_t* face, int size, int thick);
    void drawEnvironment(const Vec3& playerPos, const Camera& camera, double time);
    void drawSea(const Vec3& playerPos,double time);
    bool initSky();
    void drawSky(const Vec3& playerPos, const Camera& camera, double time);
    void drawGalaxyParticles(const Camera& camera, double time, float night, const Vec3* anchor=nullptr);
    bool drawGpuGalaxy(const Camera& camera, double time, float night, const Vec3* anchor);
    void initEnvironmentScene();
    void drawEnvironmentScene(const CloudField& clouds, const Player& player, const Camera& camera);
    void initCloudPuffs(CloudField& clouds);
    void initCloudSurfaceMesh(const CloudField& clouds);
    bool initCloudBuffers();
    bool outsideView(const Vec3& position,float radius);
    void drawCloudPuffs(size_t variant);
    void drawRestIsland(const Vec3& position,const SceneEditor::Surface& material);
    void drawStepSignals(const Player& player,const CloudField& clouds);
    bool initRestIsland();
    void drawClouds(const CloudField& clouds, const Vec3& playerPos);
    void drawSceneryClouds(const CloudField& clouds, const Camera& camera, bool transparent);
    // Đĩa bán trong suốt trên mặt mây sẽ đáp, chỉ vẽ khi marker.visible.
    void drawLandingMarker(const LandingMarker& marker);
    void drawWitch(const Player& player);
    bool loadButterfly();
    int butterflyPose(size_t palette, bool rare, int key, double time, const Vec3& position, float dreamAmount=0);
    struct ButterflyPose
    {
        int model=-1, clip=-1;
        long long tick=-1;
        int dreamStep=-1;
    };
    std::array<ButterflyPose,(Config::BUTTERFLY_PALETTES.size()+1)*2*Config::Effects::BUTTERFLY_POSE_PHASES> butterflyPoses_{};
    bool butterflyPosesReady_=false;
    void drawButterflies(const CloudField& clouds, const Vec3& playerPos);
    void drawMothRegion(const CloudField& clouds, const Player& player);
    bool tintButterfly(int model, const Config::RgbF& color, float emission);
    Config::RgbF rareButterflyColor(double time, int key) const;
    Config::RgbF dreamButterflyColor(size_t palette,const Config::RgbF& source,float amount) const;
    void initDreamSprite();
    void queueDreamGlow(const Vec3& position,size_t palette,bool rare,double time,int key);
    void drawDreamAtmosphere(const CloudField& clouds,const Player& player,const Camera& camera,double time);
    void updateRunPose(float runTime);
    void drawCenterLines(const wchar_t* const* lines, const int* fonts, int lineCount,
                         int centerY = Config::WINDOW_H / 2);
    // Ghi log một lần cho mỗi chỗ gọi DxLib bị lỗi, tránh tràn Log.txt mỗi khung.
    void check(int result, const wchar_t* what);

    // Cấp phát một lần khi khởi tạo, dùng lại mọi khung.
    std::unique_ptr<CloudPuffMesh> cloudPuffs_;
    std::unique_ptr<CloudSurfaceMesh> cloudSurfaceMesh_;
    std::unique_ptr<EnvironmentScene> environmentScene_;
    std::unique_ptr<SkyScene> sky_;
    std::array<Vec3, Config::ENVIRONMENT_SITES.size()> environmentCenters_{};
    std::array<bool, Config::ENVIRONMENT_SITES.size()> environmentVisible_{};
    // Font nạp riêng phải được gỡ lại khi đóng game.
    static constexpr int MAX_PRIVATE_FONTS = 16;
    std::array<std::array<wchar_t, 260>, MAX_PRIVATE_FONTS> privateFontPaths_{};
    int privateFontCount_ = 0;
    static constexpr int MAX_LOGGED_ERRORS = 32;
    std::array<const wchar_t*, MAX_LOGGED_ERRORS> loggedErrors_{};
    int loggedErrorCount_ = 0;
    int fontHud_ = -1;
    int fontMsg_ = -1;
    int fontMsgSmall_ = -1;
    int fontCaption_=-1,fontMetric_=-1;
    int fontJapaneseCaption_=-1,fontJapaneseHud_=-1,fontJapaneseTitle_=-1,fontJapaneseMsg_=-1;
    int fillLight_ = -1;
    int witchModel_ = -1;
    int butterflyModel_ = -1;
    int butterflyClip_ = -1;
    int mothModel_ = -1;
    int mothClip_ = -1;
    std::array<int, Config::BUTTERFLY_PALETTES.size()> butterflyPaletteModels_{};
    std::array<int, Config::BUTTERFLY_PALETTES.size()> butterflyPaletteClips_{};
    float butterflyClipTicks_ = 0.0f;
    std::unique_ptr<WitchRun> witchRun_;
    std::array<int, Config::CLOUD_MODELS.size()> cloudModels_{};
    struct WitchClip { int handle = -1; float frames = 0.0f; };
    std::array<WitchClip, static_cast<size_t>(Player::Motion::Count)> witchClips_{};
    Player::Motion activeWitchClip_ = Player::Motion::Idle;
    bool initialized_ = false;
};
