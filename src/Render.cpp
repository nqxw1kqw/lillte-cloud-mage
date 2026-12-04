#include "Render.h"
#include "OceanRender.h"
#include "ButterflyLod.h"
#include "StudioText.h"

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <random>
#include <vector>
#include <cstring>
#include <dxgi.h>

#include "DxLib.h"
#include "Camera.h"
#include "Cloud.h"
#include "FrameEffects.h"
#include "SceneEditor.h"

namespace
{
    constexpr float PI_F = 3.14159265358979f;

    unsigned int hexColor(int c)
    {
        return GetColor((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
    }

    COLOR_U8 hexColorU8(int c)
    {
        return GetColorU8((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff, 255);
    }

    COLOR_F colorF(float r, float g, float b)
    {
        return GetColorF(r, g, b, 1.0f);
    }

    COLOR_F colorF(const Config::RgbF& c)
    {
        return colorF(c.r, c.g, c.b);
    }

    MATERIALPARAM makeMaterial(COLOR_F emissive)
    {
        MATERIALPARAM m{};
        m.Diffuse = colorF(1.0f, 1.0f, 1.0f);
        m.Ambient = colorF(1.0f, 1.0f, 1.0f);
        m.Specular = colorF(0.0f, 0.0f, 0.0f);
        m.Emissive = emissive;
        m.Power = 1.0f;
        return m;
    }


}

struct Render::WitchRun
{
    std::array<int, 4> bones{};
    std::array<MATRIX, 4> rest{};
    bool applied = false;
};

struct Render::CloudPuffMesh
{
    CloudPuffMesh() { buffers.fill(-1); }
    std::array<int,Config::CLOUD_PLATFORM_COUNT> buffers;
    int indexBuffer=-1;
    static constexpr int verticesPerPuff = (Config::CLOUD_PUFF_RINGS - 1) * Config::CLOUD_PUFF_SLICES + 2;
    static constexpr int trianglesPerPuff = 2 * (Config::CLOUD_PUFF_RINGS - 1) * Config::CLOUD_PUFF_SLICES;
    static constexpr size_t vertexCount = Config::CLOUD_PUFFS.size() * verticesPerPuff;
    static_assert(vertexCount < 65536, "DxLib dùng chỉ số đỉnh 16 bit");

    std::array<std::array<VERTEX3D, vertexCount>, Config::CLOUD_PLATFORM_COUNT> local{};
    std::array<VERTEX3D, vertexCount> world{};
    std::array<unsigned short, Config::CLOUD_PUFFS.size() * trianglesPerPuff * 3> indices{};
};

struct Render::CloudSurfaceMesh
{
    CloudSurfaceMesh() { buffers.fill(-1); }
    std::array<int,Config::CLOUD_PLATFORM_COUNT> buffers;
    std::array<std::vector<VERTEX3D>,Config::CLOUD_PLATFORM_COUNT> local;
    std::array<std::vector<VERTEX3D>,Config::CLOUD_PLATFORM_COUNT> materialWorld;
};

struct Render::CloudShader
{
    struct Frame { MATRIX wvp,world,shadowWvp; FLOAT4 eyeFog,lightNight,fogColor,crown,underside,shape,nightTint,sunTintCaster;
        std::array<FLOAT4,Config::Editor::POINT_LIGHTS> pointPosition,pointColor;FLOAT4 materialTintEmission,materialOptions,textureUv,textureOptions,ocean; };
    int vertex=-1,pixel=-1,constants=-1;
    std::array<int,Config::CLOUD_PLATFORM_COUNT> tops{},bottoms{};
    VECTOR eye{};
    CloudShader() { tops.fill(-1);bottoms.fill(-1); }
};

struct Render::SeaShader
{
    struct Frame { MATRIX wvp; FLOAT4 eyeTime,seaColorHaze,horizonColor,materialTintEmission,materialOptions,textureUv,textureOptions; };
    int vertex=-1,pixel=-1,constants=-1;
};

struct Render::OpeningScene
{
    int logoGraph=-1,gameTitleGraph=-1;
    struct Panel {int graph=-1,width=0,height=0;};
    std::array<Panel,Config::Opening::STORY_PANELS.size()> panels{};
};

struct Render::SceneLighting
{
    VECTOR lightDir{0.44f,-0.85f,-0.28f};
    COLOR_F mainDiffuse{},ambient{},fillDiffuse{},witchLight{};
    FLOAT4 sunTint{1,1,1,0},horizonSrgb{0.55f,0.65f,0.80f,1};
    MATRIX shadowWvp{};
    float night=0.0f,shadowFade=0.0f,casterY=0.0f;
    bool silhouetteValid=false;
};

struct Render::SkyScene
{
    struct Constants
    {
        FLOAT4 forward, right, up, top, horizon, bottom, sun, sunColor, weather, wind, galaxy, galaxyMotion, galaxyPlacement, domeView, domeShape, noiseParams;
    };
    static_assert(sizeof(Constants)==256, "Bo dem HLSL phai khop 16 float4");
    int shader=-1, buffer=-1;
    int baseShader=-1,detailShader=-1,halfTarget=-1,halfWidth=0,halfHeight=0;
    bool halfFailed=false;
    int galaxyVertex=-1,galaxyPixel=-1,galaxyBuffer=-1,galaxyVertices=-1;
    struct GalaxyConstants { MATRIX viewProjection; FLOAT4 originTime,rightNight,upAlpha,shape,size; };
    int sprite=-1;
    int noiseTexture=-1;
    int noiseTextureSize=0;
    struct Particle { float ratio, longitude, latitude, size, distance; bool band; COLOR_U8 color; };
    std::array<Particle,Config::SKY_GALAXY_PARTICLES> particles{};
    std::vector<VERTEX3D> vertices;
    std::array<VERTEX2DSHADER,6> quad{};
};

struct Render::DreamScene
{
    struct Glow {Vec3 position;size_t palette;float size,alpha;};
    int sprite=-1,glowCount=0;
    std::array<int,Config::Dream::LANDMARK_COUNT> models{};
    int seatFrame=-1, watcherClip=-1;
    MATRIX seatRest{};
    float watcherDuration=0;
    DreamScene() { models.fill(-1); }
    std::array<Glow,Config::Dream::MAX_GLOWS> glows{};
    std::array<VERTEX3D,(Config::Dream::MAX_GLOWS+Config::Dream::MAX_MOTES+Config::Dream::MAX_WISPS)*6> vertices{};
};

struct Render::CharacterVisual
{
    struct Material {
        int type,gradient,blend;
        COLOR_F ambient,emission,specular,outline;
        float outlineWidth,outlinePixels;
    };
    std::vector<Material> originals;
    int ramp=-1,rampIndex=-1;
    std::array<VERTEX3D,Config::WITCH_SHADOW_RINGS*Config::WITCH_SHADOW_SEGMENTS*6> shadow{};
    bool applied=false;
};

struct Render::EnvironmentScene
{
    struct Mesh
    {
        std::vector<VERTEX3D> local, world;

        void triangle(VECTOR a, VECTOR b, VECTOR c, int color, bool glow=false)
        {
            const VECTOR cross=VCross(VSub(b,a),VSub(c,a));
            if (VSquareSize(cross)<1e-8f) return;
            const VECTOR normal=VNorm(cross);
            const float light=std::clamp(0.5f+0.4f*normal.y+0.18f*normal.x-0.15f*normal.z,0.25f,1.0f);
            const float shade=glow ? 0.75f+0.25f*light : light;
            VERTEX3D v{};
            v.norm=normal;
            v.dif=GetColorU8(static_cast<int>(((color>>16)&255)*shade),
                              static_cast<int>(((color>>8)&255)*shade),
                              static_cast<int>((color&255)*shade),255);
            v.pos=a; local.push_back(v); v.pos=b; local.push_back(v); v.pos=c; local.push_back(v);
        }
        void quad(VECTOR a,VECTOR b,VECTOR c,VECTOR d,int color,bool glow=false)
        {
            triangle(a,b,c,color,glow); triangle(a,c,d,color,glow);
        }
        void block(float x,float y,float z,float rx,float ry,float rz,int color)
        {
            const VECTOR a=VGet(x-rx,y-ry,z-rz),b=VGet(x+rx,y-ry,z-rz);
            const VECTOR c=VGet(x+rx,y+ry,z-rz),d=VGet(x-rx,y+ry,z-rz);
            const VECTOR e=VGet(x-rx,y-ry,z+rz),f=VGet(x+rx,y-ry,z+rz);
            const VECTOR g=VGet(x+rx,y+ry,z+rz),h=VGet(x-rx,y+ry,z+rz);
            quad(a,d,c,b,color);quad(e,f,g,h,color);quad(d,h,g,c,color);
            quad(a,b,f,e,color);quad(b,c,g,f,color);quad(a,e,h,d,color);
        }
        void branch(VECTOR from,VECTOR to,float bottom,float top,int color)
        {
            const VECTOR axis=VNorm(VSub(to,from));
            VECTOR right=VCross(axis,VGet(0,1,0));
            right=VSquareSize(right)<1e-6f ? VGet(1,0,0) : VNorm(right);
            const VECTOR across=VCross(axis,right);
            auto point=[&](VECTOR center,float radius,float angle) {
                return VAdd(center,VAdd(VScale(right,radius*std::cos(angle)),VScale(across,radius*std::sin(angle))));
            };
            for (int i=0;i<Config::ENV_BRANCH_SIDES;++i)
            {
                const float a=Config::FULL_TURN*i/Config::ENV_BRANCH_SIDES;
                const float b=Config::FULL_TURN*(i+1)/Config::ENV_BRANCH_SIDES;
                const VECTOR p=point(from,bottom,a),q=point(from,bottom,b);
                const VECTOR r=point(to,top,b),s=point(to,top,a);
                quad(p,q,r,s,color);triangle(to,s,r,color);
            }
        }
        void canopy(const Config::EnvironmentCanopy& spec)
        {
            constexpr int slices=8, rings=4;
            auto point=[&](int r,int s) {
                const float polar=PI_F*r/rings, angle=Config::FULL_TURN*s/slices;
                return VGet(spec.x+spec.rx*std::sin(polar)*std::cos(angle),
                            spec.y+spec.ry*std::cos(polar),spec.z+spec.rz*std::sin(polar)*std::sin(angle));
            };
            for (int r=0;r<rings;++r) for(int s=0;s<slices;++s)
                quad(point(r,s),point(r+1,s),point(r+1,s+1),point(r,s+1),spec.color,true);
        }
    };
    Mesh solid, glow, rest, restProps, restGlow;
    int restBuffer=-1,restPropsBuffer=-1,restGlowBuffer=-1;
    std::array<VERTEX3D,(Config::ENV_SPARK_COUNT+Config::ENV_CANOPIES.size())*Config::ENV_SPARK_SEGMENTS*3> sparks{};
};

struct Render::EditorMeshes
{
    std::array<EnvironmentScene::Mesh,5> meshes;
};

Render::Render()
{
    studioLightHandles_.fill(-1);
    pendingModels_.fill(-1);
    cloudModels_.fill(-1);
    butterflyPaletteModels_.fill(-1);
    butterflyPaletteClips_.fill(-1);
}

Render::~Render()
{
    shutdown();
}

void Render::check(int result, const wchar_t* what)
{
    if (result != -1)
    {
        return;
    }
    for (int i = 0; i < loggedErrorCount_; ++i)
    {
        if (loggedErrors_[static_cast<size_t>(i)] == what)
        {
            return;
        }
    }
    // Hết chỗ ghi nhớ thì thôi không ghi nữa, chấp nhận mất bớt log còn hơn ghi mỗi khung.
    if (loggedErrorCount_ >= MAX_LOGGED_ERRORS)
    {
        return;
    }
    loggedErrors_[static_cast<size_t>(loggedErrorCount_++)] = what;
    // Ghi log lỗi mà lỗi tiếp thì không còn cách báo nào khác, nên bỏ qua kết quả.
    static_cast<void>(ErrorLogFmtAdd(L"Lỗi DxLib: %s thất bại.\n", what));
}

Render::InitError Render::init(CloudField& clouds, bool deferred,bool worldOnly)
{
    // Dọn được shader/bộ đệm ngay cả khi các bước sau khởi tạo thất bại.
    initialized_ = true;
    sceneLighting_ = std::make_unique<SceneLighting>();
    detectGpuLabel();
    if(GetDrawScreenSize(&renderWidth_,&renderHeight_)==-1 || renderWidth_<=0 || renderHeight_<=0) return InitError::Sky;
    uiScale_=std::min(static_cast<float>(renderWidth_)/Config::WINDOW_W,static_cast<float>(renderHeight_)/Config::WINDOW_H);
    uiOffsetX_=(renderWidth_-Config::WINDOW_W*uiScale_)*.5f;
    uiOffsetY_=(renderHeight_-Config::WINDOW_H*uiScale_)*.5f;

    if (!worldOnly && !initSky()) return InitError::Sky;

    if (SetUseZBuffer3D(TRUE) == -1 || SetWriteZBuffer3D(TRUE) == -1)
    {
        ErrorLogAdd(L"Không bật được Z-buffer 3D.\n");
        return InitError::ZBuffer;
    }
    if (SetUseBackCulling(DX_CULLING_NONE) == -1)
    {
        ErrorLogAdd(L"Không tắt được back-face culling.\n");
        return InitError::Culling;
    }
    if (SetFogEnable(TRUE) == -1 ||
        SetFogMode(DX_FOGMODE_LINEAR) == -1 ||
        SetFogColor((Config::FOG_COLOR >> 16) & 0xff, (Config::FOG_COLOR >> 8) & 0xff, Config::FOG_COLOR & 0xff) == -1 ||
        SetFogStartEnd(Config::FOG_START, Config::FOG_END) == -1)
    {
        ErrorLogAdd(L"Không thiết lập được sương mù.\n");
        return InitError::Fog;
    }

    // Bản gốc dùng HemisphereLight + ánh trăng; ở đây xấp xỉ bằng ambient xanh nhạt + đèn hướng.
    // Ambient của DxLib không lấy màu đỉnh nên làm mọi thứ xám đều; giữ ambient thấp
    // và thêm đèn phụ hướng từ phía camera để mặt sau vẫn thấy rõ màu.
    if (SetUseLighting(TRUE) == -1 ||
        SetLightDirection(VNorm(VGet(Config::LIGHT_DIR_X, Config::LIGHT_DIR_Y, Config::LIGHT_DIR_Z))) == -1 ||
        SetLightDifColor(colorF(Config::LIGHT_DIFFUSE)) == -1 ||
        SetLightAmbColor(colorF(0.0f, 0.0f, 0.0f)) == -1 ||
        SetGlobalAmbientLight(colorF(Config::GLOBAL_AMBIENT)) == -1)
    {
        ErrorLogAdd(L"Không thiết lập được ánh sáng.\n");
        return InitError::Light;
    }

    // Đèn phụ chỉ làm cảnh đẹp hơn; thiếu nó game vẫn chơi được nên chỉ cảnh báo.
    fillLight_ = CreateDirLightHandle(VNorm(VGet(Config::FILL_LIGHT_DIR_X, Config::FILL_LIGHT_DIR_Y, Config::FILL_LIGHT_DIR_Z)));
    if (fillLight_ == -1)
    {
        ErrorLogAdd(L"Cảnh báo: không tạo được đèn phụ, cảnh sẽ tối hơn.\n");
    }
    else if (SetLightDifColorHandle(fillLight_, colorF(Config::FILL_LIGHT_DIFFUSE)) == -1 ||
             SetLightAmbColorHandle(fillLight_, colorF(0.0f, 0.0f, 0.0f)) == -1 ||
             SetLightSpcColorHandle(fillLight_, colorF(0.0f, 0.0f, 0.0f)) == -1)
    {
        ErrorLogAdd(L"Cảnh báo: không đặt được màu đèn phụ.\n");
    }
    if (fillLight_ != -1)
    {
        // Đèn bù làm dịu vùng tối giống SoftFill bên Crow Engine, không bị cắt bởi shadow map.
        check(SetLightUseShadowMapHandle(fillLight_, 0, FALSE), L"Tắt shadow map cho đèn phụ");
    }
    check(SetLightUseShadowMap(0, TRUE), L"Bật shadow map cho đèn chính");

    if (SetMaterialParam(makeMaterial(colorF(0.0f, 0.0f, 0.0f))) == -1)
    {
        ErrorLogAdd(L"Không thiết lập được vật liệu 3D.\n");
        return InitError::Material;
    }
    // Sai màu nền chỉ làm khác màu trời, không chặn việc chơi.
    if (SetBackgroundColor((Config::BG_COLOR >> 16) & 0xff, (Config::BG_COLOR >> 8) & 0xff, Config::BG_COLOR & 0xff) == -1)
    {
        ErrorLogAdd(L"Cảnh báo: không đặt được màu nền.\n");
    }

    loadFonts();
    if(!worldOnly)initOpeningScene();
    if (fontHud_ == -1 || fontMsg_ == -1 || fontMsgSmall_ == -1 || fontCaption_==-1 || fontMetric_==-1 ||
        fontJapaneseTitle_==-1 || fontJapaneseMsg_==-1 || fontVietnamese_==-1)
    {
        ErrorLogAdd(L"Không tạo được font.\n");
        return InitError::Font;
    }
    if(worldOnly) {initEditorMeshes();loadingStep_=Config::Effects::LOADING_STEPS;return InitError::None;}
    frameEffects_ = std::make_unique<FrameEffects>();
    if (!deferred)
    {
        loadingStep_ = 2;
        while (!ready())
        {
            const auto result = advanceLoading(clouds);
            if (result != InitError::None) return result;
        }
    }
    return InitError::None;
}

float Render::loadingProgress() const
{
    if (loadingStep_ != 1) return static_cast<float>(loadingStep_) / Config::Effects::LOADING_STEPS;
    int completed=0;
    for (int model : pendingModels_) if (model >= 0 && CheckHandleASyncLoad(model)==FALSE) ++completed;
    return (1.0f+static_cast<float>(completed)/static_cast<float>(pendingModels_.size())) / Config::Effects::LOADING_STEPS;
}

const wchar_t* Render::loadingLabel() const
{
    if (ready()) return L"空の準備ができました";
    if (loadingStep_ <= 1) return L"モデルを読み込み中…";
    if (loadingStep_ <= 12) return L"雲の階段を作成中…";
    if (loadingStep_ <= 15) return L"蝶と雲を準備中…";
    return L"光と風景を仕上げています…";
}

int Render::sceneWidth() const { return frameEffects_ && frameEffects_->width()>0 ? frameEffects_->width() : renderWidth_; }
int Render::sceneHeight() const { return frameEffects_ && frameEffects_->height()>0 ? frameEffects_->height() : renderHeight_; }
bool Render::postProcessActive() const { return frameEffects_ && frameEffects_->postActive(); }
bool Render::hdrActive() const { return frameEffects_ && frameEffects_->hdr(); }
bool Render::gpuGalaxyActive() const { return sky_ && sky_->galaxyVertices>=0 && devSettings().optimizeSky; }
bool Render::oceanReady() const {return ocean_ && ocean_->ready();}

bool Render::halfSkyActive() const { return sky_ && sky_->halfTarget>=0 && !sky_->halfFailed && devSettings().optimizeSky; }

bool Render::queueModels()
{
    const int previous = GetUseASyncLoadFlag();
    if (previous < 0 || SetUseASyncLoadFlag(TRUE)==-1) return false;
    bool ok=true;
    pendingModels_[0]=MV1LoadModel(Config::WITCH_MODEL_PATH);
    for (size_t i=0; i<Config::CLOUD_MODELS.size(); ++i)
        pendingModels_[i+1]=MV1LoadModel(Config::CLOUD_MODELS[i].path);
    pendingModels_.back()=MV1LoadModel(Config::BUTTERFLY_MODEL_PATH);
    for (int handle : pendingModels_) ok=(handle>=0)&&ok;
    ok=(SetUseASyncLoadFlag(previous)!=-1)&&ok;
    queuedModels_=true;
    return ok;
}

int Render::takeModel(const wchar_t* path)
{
    if (!queuedModels_) return MV1LoadModel(path);
    size_t index=0;
    if (std::wcscmp(path,Config::BUTTERFLY_MODEL_PATH)==0) index=pendingModels_.size()-1;
    else if (std::wcscmp(path,Config::WITCH_MODEL_PATH)!=0)
    {
        for (size_t i=0;i<Config::CLOUD_MODELS.size();++i)
            if (std::wcscmp(path,Config::CLOUD_MODELS[i].path)==0) { index=i+1;break; }
    }
    const int model=pendingModels_[index];
    pendingModels_[index]=-1;
    return model;
}

Render::InitError Render::advanceLoading(CloudField& clouds)
{
    if (ready() || loadingError_!=InitError::None) return loadingError_;
    bool ok=true;
    if (loadingStep_==0) ok=queueModels();
    else if (loadingStep_==1)
    {
        bool pending=false;
        for (int model : pendingModels_)
        {
            const int state=model>=0 ? CheckHandleASyncLoad(model) : -1;
            if (state==-1) { ok=false;break; }
            if (state==TRUE) pending=true;
            else if (GetHandleASyncLoadResult(model)==-1) { ok=false;break; }
        }
        if (pending && ok) return InitError::None;
    }
    else if (loadingStep_==2) ok=loadModels(clouds,0);
    else if (loadingStep_<=12) ok=loadModels(clouds,loadingStep_-2);
    else if (loadingStep_==13) ok=loadButterfly();
    else if (loadingStep_==14) initCloudPuffs(clouds);
    else if (loadingStep_==15) initCloudSurfaceMesh(clouds);
    else if (loadingStep_==16) { ok=initCloudBuffers();initCloudShader();initSeaShader(); }
    else if (loadingStep_==17) initCharacterStyle();
    else if (loadingStep_==18) initEnvironmentScene();
    else if (loadingStep_==19) ok=initRestIsland();
    else if (loadingStep_==20) {ocean_=std::make_unique<OceanRender>();ok=ocean_->load();}
    else if (loadingStep_==21) ok=loadDreamLandmarks();
    if (!ok) { loadingError_=InitError::Models;return loadingError_; }
    ++loadingStep_;
    return InitError::None;
}

bool Render::loadModels(CloudField& clouds, int part)
{
    auto loadModel = [this](const wchar_t* path) {
        const int handle = takeModel(path);
        if (handle == -1)
        {
            check(handle, path);
            return -1;
        }

        const int textures = MV1GetTextureNum(handle);
        bool ready = textures > 0;
        for (int i = 0; i < textures; ++i)
        {
            ready = MV1GetTextureGraphHandle(handle, i) != -1 && ready;
            static_cast<void>(MV1SetTextureSampleFilterMode(handle, i, DX_DRAWMODE_ANISOTROPIC));
        }
        if (ready && MV1SetUseZBuffer(handle, TRUE) != -1 && MV1SetWriteZBuffer(handle, TRUE) != -1)
        {
            return handle;
        }

        check(-1, path);
        check(MV1DeleteModel(handle), L"MV1DeleteModel (model lỗi)");
        return -1;
    };

    if (part <= 0)
    {
    witchModel_ = loadModel(Config::WITCH_MODEL_PATH);
    if (witchModel_ == -1)
    {
        return false;
    }

    witchRun_ = std::make_unique<WitchRun>();
    constexpr std::array legs{L"upper_leg_L", L"lower_leg_L", L"upper_leg_R", L"lower_leg_R"};
    for (size_t i = 0; i < legs.size(); ++i)
    {
        const int bone = MV1SearchFrame(witchModel_, legs[i]);
        if (bone == -1)
        {
            check(-1, legs[i]);
            return false;
        }
        witchRun_->bones[i] = bone;
        witchRun_->rest[i] = MV1GetFrameLocalMatrix(witchModel_, bone);
    }

    constexpr std::array names{L"idle", L"fly", L"jump", L"fall", L"land", L"bounce"};
    static_assert(names.size() == static_cast<size_t>(Player::Motion::Count));
    const int animationCount = MV1GetAnimNum(witchModel_);
    for (int i = 0; i < animationCount; ++i)
    {
        const wchar_t* name = MV1GetAnimName(witchModel_, i);
        if (name == nullptr)
        {
            check(-1, L"MV1GetAnimName");
            return false;
        }

        const auto found = std::find_if(names.begin(), names.end(), [name](const wchar_t* clip) {
            return std::wcscmp(name, clip) == 0;
        });
        if (found == names.end())
        {
            continue;
        }

        const size_t index = static_cast<size_t>(found - names.begin());
        WitchClip& clip = witchClips_[index];
        if (clip.handle != -1)
        {
            check(-1, L"Animation phù thủy trùng tên");
            return false;
        }
        clip.handle = MV1AttachAnim(witchModel_, i);
        if (clip.handle == -1)
        {
            check(-1, L"MV1AttachAnim");
            return false;
        }
        clip.frames = MV1GetAttachAnimTotalTime(witchModel_, clip.handle);
        const float blend = index == static_cast<size_t>(activeWitchClip_) ? 1.0f : 0.0f;
        if (clip.frames <= 0.0f || MV1SetAttachAnimBlendRate(witchModel_, clip.handle, blend) == -1)
        {
            check(-1, L"Khởi tạo animation phù thủy");
            return false;
        }
    }

    for (const WitchClip& clip : witchClips_)
    {
        if (clip.handle == -1)
        {
            check(-1, L"Thiếu animation phù thủy");
            return false;
        }
    }

    }
    for (size_t i = 0; i < cloudModels_.size(); ++i)
    {
        if (part >= 0 && part != static_cast<int>(i)+1) continue;
        const auto& spec = Config::CLOUD_MODELS[i];
        const int model = loadModel(spec.path);
        cloudModels_[i] = model;
        if (model == -1 || (i < Config::CLOUD_PLATFORM_COUNT && !loadCloudSurface(model, clouds, i)))
        {
            return false;
        }
        if (MV1SetScale(model, VGet(spec.scaleX, spec.scaleY, spec.scaleZ)) == -1)
        {
            check(-1, L"MV1SetScale (mây)");
            return false;
        }

        if (spec.alphaMaterial != nullptr)
        {
            const int count = MV1GetMaterialNum(model);
            bool applied = false;
            for (int j = 0; j < count; ++j)
            {
                const wchar_t* name = MV1GetMaterialName(model, j);
                if (name != nullptr && std::wcscmp(name, spec.alphaMaterial) == 0)
                {
                    applied = MV1SetMaterialDrawBlendMode(model, j, DX_BLENDMODE_ALPHA) != -1 &&
                        MV1SetMaterialDrawBlendParam(model, j, 255) != -1;
                    break;
                }
            }

            bool meshReady = true;
            const int meshes = MV1GetMeshNum(model);
            for (int j = 0; j < meshes; ++j)
            {
                meshReady = MV1SetMeshBackCulling(model, j, DX_CULLING_LEFT) != -1 && meshReady;
            }
            if (!applied || !meshReady || meshes <= 0 || MV1SetWriteZBuffer(model, FALSE) == -1)
            {
                check(-1, spec.path);
                return false;
            }
        }
    }
    return true;
}

bool Render::loadCloudSurface(int model, CloudField& clouds, size_t variant)
{
    // Lấy tọa độ đã áp dụng transform của file .x khi model vẫn ở gốc.
    if (MV1SetupReferenceMesh(model, -1, TRUE) == -1)
    {
        check(-1, L"MV1SetupReferenceMesh (mây)");
        return false;
    }

    CloudSurface& surface = clouds.surface(variant);
    const auto& spec = Config::CLOUD_MODELS[variant];
    auto scaled = [&spec](const VECTOR& v) {
        return Vec3{v.x * spec.scaleX, v.y * spec.scaleY, v.z * spec.scaleZ};
    };
    const MV1_REF_POLYGONLIST mesh = MV1GetReferenceMesh(model, -1, TRUE);
    if (mesh.Polygons != nullptr && mesh.Vertexs != nullptr)
    {
        for (int i = 0; i < mesh.PolygonNum; ++i)
        {
            const MV1_REF_POLYGON& polygon = mesh.Polygons[i];
            const auto& a = mesh.Vertexs[polygon.VIndex[0]];
            const auto& b = mesh.Vertexs[polygon.VIndex[1]];
            const auto& c = mesh.Vertexs[polygon.VIndex[2]];
            surface.addTriangle(scaled(a.Position), scaled(b.Position), scaled(c.Position));
        }
    }
    const int released = MV1TerminateReferenceMesh(model, -1, TRUE);
    // Lấp các khe giữa múi, cho đứng trên toàn hình chiếu của đám mây.
    surface.buildFootprint();
    CloudContact center;
    if (released == -1 ||
        !surface.cross({0.0f, Config::CLOUD_TOP_OFFSET, 0.0f}, {0.0f, Config::CLOUD_BOTTOM_OFFSET, 0.0f}, center))
    {
        check(-1, L"Nạp mặt đáp của mây");
        return false;
    }
    return true;
}

void Render::loadFonts()
{
    // Nạp mọi font .ttf/.otf trong assets/fonts chỉ cho tiến trình này (FR_PRIVATE).
    const wchar_t* patterns[] = { L"*.ttf", L"*.otf" };
    for (const wchar_t* pattern : patterns)
    {
        wchar_t search[260];
        swprintf_s(search, gameString(L"%s%s"), Config::FONT_DIR, pattern);
        WIN32_FIND_DATAW fd{};
        HANDLE h = FindFirstFileW(search, &fd);
        if (h == INVALID_HANDLE_VALUE)
        {
            continue;
        }
        do
        {
            if (privateFontCount_ >= MAX_PRIVATE_FONTS)
            {
                break;
            }
            auto& path = privateFontPaths_[static_cast<size_t>(privateFontCount_)];
            swprintf_s(path.data(), path.size(), L"%s%s", Config::FONT_DIR, fd.cFileName);
            if (AddFontResourceExW(path.data(), FR_PRIVATE, nullptr) > 0)
            {
                ++privateFontCount_;
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }

    const wchar_t* face = nullptr;
    const wchar_t* preferred = gameJapanese_ ? Config::FONT_FACE : Config::STUDIO_FONT_FACE;
    if (privateFontCount_ > 0 && CheckFontName(preferred) == TRUE)
    {
        face = preferred;
    }
    else
    {
        ErrorLogAdd(L"Cảnh báo: không tìm thấy font đóng gói trong assets/fonts, dùng font hệ thống.\n");
        const wchar_t* fallback = gameJapanese_ ? Config::FONT_FALLBACK_1 : L"Segoe UI";
        if (CheckFontName(fallback) == TRUE)
        {
            face = fallback;
        }
        else
        {
            face = gameJapanese_ ? Config::FONT_FALLBACK_2 : L"Arial";
        }
    }

    fontFace_ = face;
    rebuildFonts();
}

void Render::rebuildFonts()
{
    for (int* f : { &fontHud_, &fontMsg_, &fontMsgSmall_, &fontCaption_, &fontMetric_, &fontJapaneseCaption_, &fontJapaneseHud_, &fontJapaneseTitle_, &fontJapaneseMsg_, &fontVietnamese_ })
    {
        if (*f != -1)
        {
            check(DeleteFontToHandle(*f), L"DeleteFontToHandle (resize)");
            *f = -1;
        }
    }
    fontHud_ = createFont(fontFace_, Config::FONT_SIZE_HUD, 4);
    fontMsg_ = createFont(fontFace_, Config::FONT_SIZE_MSG, 5);
    fontMsgSmall_ = createFont(fontFace_, Config::FONT_SIZE_MSG_SMALL, 3);
    fontCaption_ = createFont(fontFace_, Config::Ui::CAPTION_SIZE, 3);
    const wchar_t* japanese=CheckFontName(Config::FONT_FACE)==TRUE?Config::FONT_FACE:
        CheckFontName(Config::Studio::JAPANESE_FONT)==TRUE?Config::Studio::JAPANESE_FONT:Config::Studio::JAPANESE_FONT_FALLBACK;
    fontJapaneseCaption_=createFont(japanese,Config::Ui::CAPTION_SIZE,3);
    fontJapaneseHud_=createFont(japanese,Config::FONT_SIZE_HUD,4);
    fontJapaneseTitle_=createFont(japanese,Config::Opening::GAME_TITLE_FONT_SIZE,4);
    fontJapaneseMsg_=createFont(japanese,Config::FONT_SIZE_MSG,4);
    check(fontJapaneseCaption_,L"Font Nhật cho Studio");check(fontJapaneseHud_,L"Font tiêu đề Nhật cho Studio");
    fontMetric_ = createFont(Config::STUDIO_FONT_FACE, Config::Ui::METRIC_SIZE, 8);
    fontVietnamese_=createFont(Config::STUDIO_FONT_FACE,Config::FONT_SIZE_HUD,4);
    check(fontVietnamese_,L"Font Việt cho bộ chọn ngôn ngữ");

}

void Render::onDisplayChanged()
{
    if (GetDrawScreenSize(&renderWidth_, &renderHeight_) == -1 || renderWidth_ <= 0 || renderHeight_ <= 0) return;
    uiScale_ = std::min(static_cast<float>(renderWidth_) / Config::WINDOW_W, static_cast<float>(renderHeight_) / Config::WINDOW_H);
    uiOffsetX_ = (renderWidth_ - Config::WINDOW_W * uiScale_) * 0.5f;
    uiOffsetY_ = (renderHeight_ - Config::WINDOW_H * uiScale_) * 0.5f;
    const float uv[6][2] = {{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};
    if (sky_)
    {
        for (size_t i = 0; i < sky_->quad.size(); ++i)
        {
            sky_->quad[i].pos = VGet(uv[i][0] * renderWidth_, uv[i][1] * renderHeight_, 0.0f);
        }
    }
    rebuildFonts();
    check(SetUseZBuffer3D(TRUE), L"Khôi phục Z-buffer sau đổi màn hình");
    check(SetWriteZBuffer3D(TRUE), L"Khôi phục ghi Z-buffer sau đổi màn hình");
    check(SetUseBackCulling(DX_CULLING_NONE), L"Khôi phục culling sau đổi màn hình");
    check(SetFogEnable(devSettings().fog ? TRUE : FALSE), L"Khôi phục sương sau đổi màn hình");
    check(SetFogMode(DX_FOGMODE_LINEAR), L"Khôi phục kiểu sương sau đổi màn hình");
    check(SetFogStartEnd(Config::FOG_START, Config::FOG_END), L"Khôi phục cự ly sương sau đổi màn hình");
}

int Render::createFont(const wchar_t* face, int size, int thick)
{
    // Chữ sạch trên thẻ tối; không dùng viền đen dày làm dính nét tiếng Việt.
    return CreateFontToHandle(face, static_cast<int>(std::lround(size*uiScale_)), thick, DX_FONTTYPE_ANTIALIASING_4X4, DX_CHARSET_DEFAULT);
}

void Render::shutdown()
{
    ocean_.reset();oceanState_={};oceanFishDraws_=0;
    for(auto& light:studioLightHandles_) {if(light>=0)check(DeleteLightHandle(light),L"Dọn đèn điểm của cảnh");light=-1;}
    studioLightAttempted_.fill(false);studioLightCount_=0;
    clearStudioModels();
    editorMeshes_.reset();
    frameEffects_.reset();
    for (int& model : pendingModels_)
    {
        if (model >= 0) check(MV1DeleteModel(model),L"Dọn model đang tải");
        model = -1;
    }
    if (!initialized_)
    {
        return;
    }
    if (sky_)
    {
        if (sky_->halfTarget>=0) check(DeleteGraph(sky_->halfTarget),L"Dọn nền trời nửa cỡ");
        for (int shader : {sky_->baseShader,sky_->detailShader,sky_->galaxyVertex,sky_->galaxyPixel})
            if (shader>=0) check(DeleteShader(shader),L"Dọn shader trời tối ưu");
        if (sky_->galaxyBuffer>=0) check(DeleteShaderConstantBuffer(sky_->galaxyBuffer),L"Dọn hằng số hạt sao GPU");
        if (sky_->galaxyVertices>=0) check(DeleteVertexBuffer(sky_->galaxyVertices),L"Dọn đỉnh hạt sao GPU");
        if(cloudShader_){
            for(int handle:cloudShader_->tops)if(handle!=-1)check(DeleteVertexBuffer(handle),L"Xóa đỉnh shader mặt mây");
            for(int handle:cloudShader_->bottoms)if(handle!=-1)check(DeleteVertexBuffer(handle),L"Xóa đỉnh shader bụng mây");
            if(cloudShader_->vertex!=-1)check(DeleteShader(cloudShader_->vertex),L"Xóa vertex shader mây");
            if(cloudShader_->pixel!=-1)check(DeleteShader(cloudShader_->pixel),L"Xóa pixel shader mây");
            if(cloudShader_->constants!=-1)check(DeleteShaderConstantBuffer(cloudShader_->constants),L"Xóa bộ đệm shader mây");
            cloudShader_.reset();cloudShaderReady_=false;
        }
        if (sky_->shader!=-1) check(DeleteShader(sky_->shader),L"Xóa shader trời");
        if (sky_->buffer!=-1) check(DeleteShaderConstantBuffer(sky_->buffer),L"Xóa bộ đệm trời");
        if (sky_->sprite!=-1) check(DeleteGraph(sky_->sprite),L"Xóa ảnh hạt thiên hà");
        if (sky_->noiseTexture!=-1) check(DeleteGraph(sky_->noiseTexture),L"Xóa bảng nhiễu bầu trời");
        sky_.reset();
    }
    if(dream_)
    {
        for (int model : dream_->models)
            if (model >= 0) check(MV1DeleteModel(model), L"Dọn mô hình Dream Core");
        if(dream_->sprite>=0)check(DeleteGraph(dream_->sprite),L"Dọn quầng sáng miền mơ");
        dream_.reset();
    }
    dreamAmount_=0;dreamRegionWeight_=0;
    if (seaShader_)
    {
        if (seaShader_->vertex != -1) check(DeleteShader(seaShader_->vertex), L"Xóa vertex shader biển");
        if (seaShader_->pixel != -1) check(DeleteShader(seaShader_->pixel), L"Xóa pixel shader biển");
        if (seaShader_->constants != -1) check(DeleteShaderConstantBuffer(seaShader_->constants), L"Xóa bộ đệm biển");
        seaShader_.reset();
        seaShaderReady_ = false;
    }
    if (openingScene_)
    {
        if (openingScene_->logoGraph != -1) check(DeleteGraph(openingScene_->logoGraph), L"Xóa ảnh logo 4CrownStudio");
        if (openingScene_->gameTitleGraph != -1) check(DeleteGraph(openingScene_->gameTitleGraph), L"Xóa ảnh tên game");
        for(auto& panel:openingScene_->panels)if(panel.graph>=0)check(DeleteGraph(panel.graph),L"Xóa khung truyện mở đầu");
        openingScene_.reset();
    }
    if (shadowMap_ != -1)
    {
        check(DeleteShadowMap(shadowMap_), L"Xóa shadow map");
        shadowMap_ = -1;
    }
    if (witchShadowScreen_ != -1)
    {
        check(DeleteGraph(witchShadowScreen_), L"Xóa bộ đệm bóng hình dáng");
        witchShadowScreen_ = -1;
    }
    sceneLighting_.reset();
    if (witchModel_ != -1)
    {
        check(MV1DeleteModel(witchModel_), L"MV1DeleteModel (phù thủy)");
        witchModel_ = -1;
        witchTexture_={};
        if(characterVisual_ && characterVisual_->ramp!=-1)check(DeleteGraph(characterVisual_->ramp),L"Xóa dải sáng toon");
        characterVisual_.reset();characterStyleReady_=false;
    }
    if(sourceWhiteGraph_>=0) {check(DeleteGraph(sourceWhiteGraph_),L"Dọn texture trung tính");sourceWhiteGraph_=-1;}
    butterflyLod_.reset();
    distantButterfliesDrawn_=0;
    if (butterflyModel_ != -1)
    {
        check(MV1DeleteModel(butterflyModel_), L"Xóa model bướm");
        butterflyModel_ = -1;
        butterflyClip_ = -1;
        butterflyClipTicks_ = 0.0f;
    }
    if (mothModel_ != -1)
    {
        check(MV1DeleteModel(mothModel_), L"Xóa bướm đêm");
        mothModel_ = -1;
        mothClip_ = -1;
    }
    for (int& model : cloudModels_)
    {
        if (model != -1)
        {
            check(MV1DeleteModel(model), L"MV1DeleteModel (mây)");
            model = -1;
        }
    }
    for (int& model : butterflyPaletteModels_)
    {
        if (model != -1)
        {
            check(MV1DeleteModel(model), L"Xóa bảng màu bướm");
            model = -1;
        }
    }
    butterflyPaletteClips_.fill(-1);
    for (auto& pose : butterflyPoses_)
    {
        if (pose.model>=0) check(MV1DeleteModel(pose.model),L"Dọn bộ đệm pose bướm");
        pose=ButterflyPose{};
    }
    butterflyPosesReady_=false;
    if(environmentScene_)
    {
        if(environmentScene_->restBuffer!=-1) check(DeleteVertexBuffer(environmentScene_->restBuffer),L"Xóa đảo nghỉ GPU");
        if(environmentScene_->restPropsBuffer!=-1) check(DeleteVertexBuffer(environmentScene_->restPropsBuffer),L"Xóa vật thể đảo nghỉ GPU");
        if(environmentScene_->restGlowBuffer!=-1) check(DeleteVertexBuffer(environmentScene_->restGlowBuffer),L"Xóa đèn nghỉ GPU");
    }
    environmentScene_.reset();
    if(cloudSurfaceMesh_)
        for(int handle:cloudSurfaceMesh_->buffers) if(handle!=-1) check(DeleteVertexBuffer(handle),L"Xóa đỉnh mặt mây GPU");
    if(cloudPuffs_)
    {
        for(int handle:cloudPuffs_->buffers) if(handle!=-1) check(DeleteVertexBuffer(handle),L"Xóa đỉnh bụng mây GPU");
        if(cloudPuffs_->indexBuffer!=-1) check(DeleteIndexBuffer(cloudPuffs_->indexBuffer),L"Xóa chỉ số bụng mây GPU");
    }
    cloudSurfaceMesh_.reset();
    cloudPuffs_.reset();
    if(!transparentPass_)environmentVisible_.fill(false);
    for (int* f : { &fontHud_, &fontMsg_, &fontMsgSmall_, &fontCaption_, &fontMetric_, &fontJapaneseCaption_, &fontJapaneseHud_, &fontJapaneseTitle_, &fontJapaneseMsg_, &fontVietnamese_ })
    {
        if (*f != -1)
        {
            check(DeleteFontToHandle(*f), L"DeleteFontToHandle");
            *f = -1;
        }
    }
    for (int i = 0; i < privateFontCount_; ++i)
    {
        RemoveFontResourceExW(privateFontPaths_[static_cast<size_t>(i)].data(), FR_PRIVATE, nullptr);
    }
    privateFontCount_ = 0;
    if (fillLight_ != -1)
    {
        check(DeleteLightHandle(fillLight_), L"DeleteLightHandle");
        fillLight_ = -1;
    }
    initialized_ = false;
}

void Render::applyCamera(const Camera& camera)
{
    check(SetCameraNearFar(Config::CAMERA_NEAR, Config::CAMERA_FAR), L"SetCameraNearFar");
    check(SetupCamera_Perspective(Config::CAMERA_FOV_DEG * PI_F / 180.0f), L"SetupCamera_Perspective");
    const Vec3& p = camera.position();
    const Vec3& t = camera.target();
    if(cloudShader_)cloudShader_->eye=VGet(p.x,p.y,p.z);
    check(SetCameraPositionAndTarget_UpVecY(VGet(p.x, p.y, p.z), VGet(t.x, t.y, t.z)), L"SetCameraPositionAndTarget_UpVecY");
    const VECTOR forward=VNorm(VGet(t.x-p.x,t.y-p.y,t.z-p.z));
    const VECTOR right=VNorm(VCross(VGet(0,1,0),forward)),up=VCross(forward,right);
    const float tanY=std::tan(Config::CAMERA_FOV_DEG*PI_F/360);
    const float tanX=tanY*static_cast<float>(sceneWidth())/sceneHeight();
    auto plane=[&](size_t index,VECTOR normal,float offset=0.0f) {
        viewPlanes_[index]={normal.x,normal.y,normal.z,
            offset-normal.x*p.x-normal.y*p.y-normal.z*p.z};
    };
    plane(0,forward,-Config::CAMERA_NEAR);
    plane(1,VScale(forward,-1),Config::CAMERA_FAR);
    plane(2,VAdd(VScale(forward,tanX),right));
    plane(3,VSub(VScale(forward,tanX),right));
    plane(4,VAdd(VScale(forward,tanY),up));
    plane(5,VSub(VScale(forward,tanY),up));
}

void Render::beginOpeningFrame()
{
    check(ClearDrawScreen(), L"ClearDrawScreen (opening)");
}

void Render::beginFrame(const Camera& camera)
{
    if (frameEffects_)
    {
        const auto& settings = devSettings();
        frameEffects_->configure(renderWidth_,renderHeight_,settings.preferFps,GetWindowModeFlag()==FALSE,settings.postProcess,sceneMsaa_);
        check(frameEffects_->begin()?0:-1,L"Bắt đầu bộ đệm cảnh 3D");
    }
    check(ClearDrawScreen(), L"ClearDrawScreen");
    applyCamera(camera);
}

void Render::drawWorld(const Player& player, const CloudField& clouds, const Camera& camera, const LandingMarker& marker,int progress,bool guides,float oceanBlend,const EnvironmentRegion* environment)
{
    transparentPass_=false;transparentSurface_=nullptr;syncSceneTextures();
    butterflyDraws_=0;
    butterflyPoseUpdates_=0;
    distantButterfliesDrawn_=0;
    dreamGlowDraws_=0;dreamMoteDraws_=0;dreamWispDraws_=0;
    dreamLandmarkDraws_=0;
    environmentVisible_.fill(false);
    if(dream_)dream_->glowCount=0;
    const auto& settings=devSettings();
    const double sampleTime = clouds.renderTime();
    const double fxTime = effectTime(sampleTime);
    oceanVisualTime_=static_cast<float>(std::fmod(fxTime,3600.0));
    if(editor_)editor_->setPresentationOffset(fxTime-sampleTime);
    const bool freeEditor=editor_ && editor_->open() && !gameCameraPreview_;
    oceanState_=EnvironmentRegion::sample(clouds,freeEditor?camera.target():player.position(),editor_?editor_->seaLevel():Config::SEA_Y,freeEditor?-1.0f:oceanBlend);
    oceanState_.observer=player.position();
    if(environment)environment->applyEncounter(oceanState_,clouds,fxTime);
    if(progress<0)progress=player.supportingCloud();
    const bool showButterflies=settings.butterflies && (settings.region==1 || (environment && environment->dreamAmount()>0) || (player.courseCloud()>=settings.firstStair-1 && player.courseCloud()<settings.lastStair) ||
        (player.supportingCloud()==Config::Ocean::FIRST_STAIR-1 && oceanState_.amount<Config::Ocean::SEA_HIDE_AMOUNT));
    dreamRegionWeight_=showButterflies && settings.region!=2 &&
        (settings.region==1 || (environment && environment->dreamAmount()>0) || player.courseCloud()>=settings.firstStair-1) ? (environment?environment->dreamAmount():1-oceanState_.amount) : 0;
    updateSkyAndLighting(player.position(), camera, fxTime);
    applyOceanLighting();
    updateStudioLights(clouds,camera);
    renderShadowPasses(player, clouds, camera);
    check(SetFogEnable(settings.fog?TRUE:FALSE),L"Sương môi trường theo thiết lập");
    const Vec3 environmentFocus = freeEditor ? camera.target() : player.position();
    const bool dreamStage=Config::inButterflyRegion(player.courseCloud());
    const float dreamVisibility=environment?environment->dreamAmount():dreamStage?1-oceanState_.amount:0.f;
    const bool showGenericScenery=freeEditor || (!dreamStage && dreamVisibility<=0);
    const bool showEnvironmentIslands=settings.islands && showGenericScenery;
    const float landmarkOpacity=settings.islands && settings.region!=2?dreamVisibility:0.f;
    drawSky(environmentFocus, camera, fxTime);
    if (landmarkOpacity > 0) drawDreamWatcher(clouds, player.position(), fxTime, landmarkOpacity);
    drawSea(environmentFocus, fxTime);
    if(ocean_)check(ocean_->background(oceanState_,camera,fxTime,sceneLighting_?sceneLighting_->night:0,currentHour_,sceneWidth(),sceneHeight())?0:-1,L"Nền nước của miền đại dương");
    if(showEnvironmentIslands) drawEnvironmentScene(clouds,player,camera);
    if (landmarkOpacity > 0) drawDreamLandmarks(clouds, player.position(), fxTime, landmarkOpacity);
    check(SetUseLighting(FALSE), L"SetUseLighting(FALSE) (model)");
    drawClouds(clouds, editor_ && editor_->open()?camera.target():player.position());
    if(settings.scenery && showGenericScenery) drawSceneryClouds(clouds, camera, false);
    drawCharacterShadow(player,clouds);
    drawWitch(player);
    if(showButterflies)
    {
        if(butterflyLod_)
        {
            const float focalPixels=sceneHeight()/(2*std::tan(Config::CAMERA_FOV_DEG*PI_F/360));
            butterflyLod_->begin(sampleTime,viewPlanes_[0],focalPixels,dreamAmount_,
                                 settings.region==1 || oceanState_.amount<=0);
        }
        drawButterflies(clouds,player.position());
        drawMothRegion(clouds,player);
        flushButterflyLod(fxTime);
    }
    if(settings.scenery && showGenericScenery) drawSceneryClouds(clouds, camera, true);
    drawEditorObjects(clouds);
    drawDreamAtmosphere(clouds,player,camera,fxTime);
    if(ocean_){check(ocean_->life(oceanState_,camera,fxTime,sceneLighting_?sceneLighting_->night:0)?0:-1,L"Sinh vật trong miền đại dương");oceanFishDraws_=ocean_->fishDraws();}
    // Viền thuộc cảnh 3D để mây che được và cùng nhận sương, nước, hậu kỳ.
    if(guides && (!editor_ || !editor_->open() || gameCameraPreview_)) drawStepSignals(player,clouds);
    if(environment && (!editor_ || !editor_->open()))drawEncounter(*environment,clouds);
    drawTransparentWorld(&player,clouds,camera,showEnvironmentIslands);
    if constexpr(Config::LANDING_MARKER_ENABLED)drawLandingMarker(marker);
    check(SetUseLighting(TRUE), L"SetUseLighting(TRUE) (model)");
    if(settings.collisions) drawDeveloperGeometry(player,clouds);
    if(editor_ && editor_->open() && !gameCameraPreview_)drawEditorSelection(clouds);
    if(editor_ && editor_->open() && !gameCameraPreview_)drawStudioHelpers(clouds);
    if(ocean_)check(ocean_->veil(oceanState_,camera,fxTime,sceneLighting_?sceneLighting_->night:0,currentHour_,sceneWidth(),sceneHeight())?0:-1,L"Cảm giác nước trước HUD");
    if (frameEffects_) check(frameEffects_->finish()?0:-1,L"Ghép cảnh 3D trước HUD");
    if(editor_ && editor_->externalUi() && !gameCameraPreview_)updateEditorGizmo(*editor_,clouds,camera);
}

void Render::initEditorMeshes()
{
    editorMeshes_=std::make_unique<EditorMeshes>();
    auto& tree=editorMeshes_->meshes[0];
    tree.branch(VGet(0,0,0),VGet(0,4,0),.45f,.18f,Config::ENV_WOOD_COLOR);
    tree.canopy({0,4,0,2.1f,1.8f,1.8f,Config::ENV_GRASS_COLOR});
    auto& lamp=editorMeshes_->meshes[1];
    lamp.block(0,.1f,0,.6f,.1f,.6f,Config::ENV_STONE_COLOR);
    lamp.branch(VGet(0,.2f,0),VGet(0,3.4f,0),.16f,.12f,Config::ENV_WOOD_COLOR);
    lamp.canopy({0,3.6f,0,.65f,.8f,.65f,Config::Ui::GOLD});
    auto& crystal=editorMeshes_->meshes[2];
    for(int i=0;i<6;++i)
    {
        const float a=Config::FULL_TURN*i/6,b=Config::FULL_TURN*(i+1)/6;
        const auto p=VGet(std::cos(a),1,std::sin(a)),q=VGet(std::cos(b),1,std::sin(b));
        crystal.triangle(VGet(0,3.4f,0),q,p,Config::ENV_CRYSTAL_COLOR,true);
        crystal.triangle(VGet(0,0,0),p,q,Config::ENV_CRYSTAL_COLOR,true);
    }
    auto& cloud=editorMeshes_->meshes[3];
    cloud.canopy({0,0,0,2.6f,1.0f,1.6f,0xdedcf5});
    cloud.canopy({-1.5f,.2f,0,1.6f,1.1f,1.4f,0xe6e5fa});
    cloud.canopy({1.4f,.4f,0,1.5f,1.2f,1.4f,0xf2eefb});
    editorMeshes_->meshes[4].block(0,0,0,1,1,1,Config::Studio::ACCENT);
    for(auto& mesh:editorMeshes_->meshes)
    {
        // Phép chiếu UV cục bộ chỉ phụ thuộc hình gốc của mesh.
        for(auto& vertex:mesh.local)
        {
            const auto uv=surfaceUv({vertex.pos.x,vertex.pos.y,vertex.pos.z},
                                    {vertex.norm.x,vertex.norm.y,vertex.norm.z},defaultSurface_);
            vertex.u=uv[0];vertex.v=uv[1];
        }
        mesh.world.resize(mesh.local.size());
    }
}

const SceneEditor::Surface& Render::surfaceFor(SceneEditor::Type type,int anchor) const
{
    if(editor_)for(int i=0;i<editor_->count();++i)
    {
        const auto& object=editor_->at(i);
        if(object.type==type && (anchor<0 || object.anchor==anchor))return object.surface;
    }
    return defaultSurface_;
}

Vec3 Render::surfaceColor(Vec3 source,const SceneEditor::Surface& material,Vec3 normal,bool baked,bool glow)
{
    float shade=1;
    if(baked && material.shader==1)
    {
        shade=std::clamp(.5f+.4f*normal.y+.18f*normal.x-.15f*normal.z,.25f,1.0f);
        if(glow)shade=.75f+.25f*shade;
    }
    return {std::clamp((source.x/shade+material.emission)*material.tint.x,0.0f,1.0f),
        std::clamp((source.y/shade+material.emission)*material.tint.y,0.0f,1.0f),
        std::clamp((source.z/shade+material.emission)*material.tint.z,0.0f,1.0f)};
}

SceneEditor::PlacementBounds Render::placementBounds()
{
    SceneEditor::PlacementBounds bounds{};
    if(!editor_ || !editorMeshes_)return bounds;
    syncStudioModels();
    using Type=SceneEditor::Type;
    for(int i=0;i<editor_->count();++i)
    {
        const auto type=editor_->at(i).type;
        if(type==Type::Model)
        {
            const auto& model=studioModels_[i];
            if(model.handle>=0)
            {
                const auto& source=*model.source;
                if(source.half.x>0 || source.half.y>0 || source.half.z>0)
                    bounds[i]={true,source.half,source.center};
            }
        }
        else if(type>=Type::Tree && type<=Type::Cloud)
        {
            const auto& vertices=editorMeshes_->meshes[static_cast<size_t>(type)-1].local;
            if(vertices.empty())continue;
            auto low=vertices.front().pos,high=low;
            for(const auto& vertex:vertices)
            {
                const auto p=vertex.pos;
                low=VGet(std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z));
                high=VGet(std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z));
            }
            bounds[i]={true,{(high.x-low.x)*.5f,(high.y-low.y)*.5f,(high.z-low.z)*.5f},
                            {(high.x+low.x)*.5f,(high.y+low.y)*.5f,(high.z+low.z)*.5f}};
        }
    }
    return bounds;
}

void Render::drawArrayPreview(const CloudField& clouds)
{
    if(!editor_ || !editorMeshes_ || !arrayPreview_ || arrayPreview_->empty())return;
    using Type=SceneEditor::Type;
    const auto color=hexColor(Config::Studio::ARRAY_GHOST_COLOR);
    check(SetUseLighting(FALSE),L"Màu bản xem trước");
    check(SetWriteZBuffer3D(FALSE),L"Giữ độ sâu của cảnh khi xem trước");
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,Config::Studio::ARRAY_GHOST_ALPHA),L"Độ mờ bản xem trước");
    for(const auto& place:*arrayPreview_)
    {
        const auto& object=editor_->at(place.source);
        Vec3 origin;
        if(!editor_->visible(object) || !editor_->position(object,clouds,clouds.renderTime(),origin))continue;
        const Vec3 p{origin.x+place.worldShift.x,origin.y+place.worldShift.y,origin.z+place.worldShift.z};
        const auto x=editor_->transformVector(object,{1,0,0});
        const auto y=editor_->transformVector(object,{0,1,0});
        const auto z=editor_->transformVector(object,{0,0,1});
        auto point=[&](float a,float b,float c){
            return VGet(p.x+a*x.x+b*y.x+c*z.x,p.y+a*x.y+b*y.y+c*z.y,p.z+a*x.z+b*y.z+c*z.z);
        };
        if(object.type==Type::Model || object.type==Type::Camera || object.type==Type::Group || SceneEditor::sceneMarker(object.type))
        {
            Vec3 center{},half{.5f,.5f,.5f};
            const auto& model=studioModels_[place.source];
            if(object.type==Type::Model && model.handle>=0){center=model.source->center;half=model.source->half;}
            if(object.type==Type::Camera){center.z=.5f;half={.7f,.45f,.5f};}
            if(object.type==Type::Portal)
            {
                const auto& size=Config::Editor::PORTAL_HALF;
                half={size[0],size[1],size[2]};
            }
            std::array<VECTOR,8> corners{};
            for(int i=0;i<8;++i)corners[i]=point(center.x+(i&1?half.x:-half.x),center.y+(i&2?half.y:-half.y),center.z+(i&4?half.z:-half.z));
            for(int i=0;i<8;++i)for(int bit:{1,2,4})if(!(i&bit))
                check(DrawLine3D(corners[i],corners[i|bit],color),L"Khung bản xem trước");
            continue;
        }
        auto& mesh=editorMeshes_->meshes[object.type==Type::Cube?4:static_cast<size_t>(object.type)-1];
        for(size_t i=0;i<mesh.local.size();++i)
        {
            const auto& local=mesh.local[i];
            auto& v=mesh.world[i];
            v=local;v.pos=point(local.pos.x,local.pos.y,local.pos.z);
            v.dif=GetColorU8((Config::Studio::ARRAY_GHOST_COLOR>>16)&255,(Config::Studio::ARRAY_GHOST_COLOR>>8)&255,Config::Studio::ARRAY_GHOST_COLOR&255,255);
        }
        check(DrawPolygon3D(mesh.world.data(),static_cast<int>(mesh.world.size()/3),DX_NONE_GRAPH,TRUE),L"Hình bản xem trước");
    }
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục chế độ hòa màu");
    check(SetWriteZBuffer3D(TRUE),L"Khôi phục ghi độ sâu");
    check(SetUseLighting(TRUE),L"Khôi phục đèn sau xem trước");
}

void Render::drawEditorObjects(const CloudField& clouds)
{
    if(!editor_ || !editorMeshes_)return;
    syncStudioModels();
    check(SetUseLighting(FALSE),L"Màu đã tính sẵn cho đồ trang trí editor");
    const double time=clouds.renderTime();
    for(int index=0;index<editor_->count();++index)
    {
        const auto& object=editor_->at(index);
        if(!surfacePass(object.surface))continue;
        if(object.type==SceneEditor::Type::Island || object.type==SceneEditor::Type::Group || SceneEditor::sceneMarker(object.type) ||
            object.type==SceneEditor::Type::Camera || SceneEditor::gameplay(object.type))continue;
        Vec3 position;
        if(editor_->visible(object) && editor_->position(object,clouds,time,position))
            drawEditorObject(index,position);
    }
}

void Render::drawEditorObject(int index,const Vec3& position)
{
    if(!editorMeshes_)return;
    using Type=SceneEditor::Type;
    const auto& object=editor_->at(index);
    if(object.type==Type::Model)
    {
        drawStudioModel(index,position);
        return;
    }
    if(outsideView(position,editor_->radius(object)*2))return;

    // Tính hệ trục của vật sau khi gộp phép biến đổi cha con một lần cho cả mesh.
    const auto basisX=editor_->transformVector(object,{1,0,0});
    const auto basisY=editor_->transformVector(object,{0,1,0});
    const auto basisZ=editor_->transformVector(object,{0,0,1});
    const auto transform=[&](VECTOR v) -> VECTOR
    {
        return {v.x*basisX.x+v.y*basisY.x+v.z*basisZ.x,
                v.x*basisX.y+v.y*basisY.y+v.z*basisZ.y,
                v.x*basisX.z+v.y*basisY.z+v.z*basisZ.z};
    };
    // Các cấp chỉ dùng tỉ lệ đồng nhất và pháp tuyến gốc đã có độ dài 1.
    const float inverseScale=1.0f/editor_->worldScale(object);
    const auto& surface=object.surface;
    const bool lit=surface.shader==0 && studioLightCount_>0;
    const bool custom=surface.custom();
    auto& mesh=editorMeshes_->meshes[object.type==Type::Cube?4:static_cast<size_t>(object.type)-1];
    for(size_t i=0;i<mesh.local.size();++i)
    {
        const auto& local=mesh.local[i];
        auto& vertex=mesh.world[i];
        vertex=local;
        const auto p=transform(local.pos),n=transform(local.norm);
        vertex.pos={position.x+p.x,position.y+p.y,position.z+p.z};
        vertex.norm={n.x*inverseScale,n.y*inverseScale,n.z*inverseScale};
        if(lit)
        {
            const auto light=studioLightAt({vertex.pos.x,vertex.pos.y,vertex.pos.z},{vertex.norm.x,vertex.norm.y,vertex.norm.z});
            vertex.dif.r=static_cast<unsigned char>(std::min(255.0f,vertex.dif.r+light.x*255));
            vertex.dif.g=static_cast<unsigned char>(std::min(255.0f,vertex.dif.g+light.y*255));
            vertex.dif.b=static_cast<unsigned char>(std::min(255.0f,vertex.dif.b+light.z*255));
        }
        if(custom)
        {
            const auto color=surfaceColor({vertex.dif.r/255.f,vertex.dif.g/255.f,vertex.dif.b/255.f},surface,
                                          {local.norm.x,local.norm.y,local.norm.z},true);
            vertex.dif=GetColorU8(static_cast<int>(std::lround(color.x*255)),static_cast<int>(std::lround(color.y*255)),
                                 static_cast<int>(std::lround(color.z*255)),255);
        }
        vertex.u=local.u*surface.uv[0]+surface.uv[2];
        vertex.v=local.v*surface.uv[1]+surface.uv[3];
    }
    check(SetTextureAddressMode(DX_TEXADDRESS_WRAP),L"UV lặp của vật thể");
    drawSurfacePolygons(mesh.world.data(),static_cast<int>(mesh.world.size()/3),surface,textureGraph(surface),L"Vẽ vật thể editor");
}

void Render::drawEditorSelection(const CloudField& clouds)
{
    if(!editor_ || editor_->selected()<0)return;
    check(SetUseLighting(FALSE),L"Tắt đèn đường chọn editor");
    check(SetUseZBuffer3D(FALSE),L"Hiện trục editor qua vật thể");
    const int active=editor_->selected();
    const bool group=editor_->selectionCount()>1;
    for(int index=group?0:active;index<(group?editor_->count():active+1);++index)
    {
        if(group && !editor_->isSelected(index))continue;
        const auto& object=editor_->at(index);
        Vec3 p;if(!editor_->position(object,clouds,clouds.renderTime(),p))continue;
        const float size=editor_->radius(object);
        const auto color=hexColor(index==active?Config::Ui::GOLD:Config::Studio::ACCENT);
        for(int segment=0;segment<Config::Editor::SELECTION_SEGMENTS;++segment)
        {
            const float a=Config::FULL_TURN*segment/Config::Editor::SELECTION_SEGMENTS;
            const float b=Config::FULL_TURN*(segment+1)/Config::Editor::SELECTION_SEGMENTS;
            check(DrawLine3D(VGet(p.x+size*std::cos(a),p.y,p.z+size*std::sin(a)),
                VGet(p.x+size*std::cos(b),p.y,p.z+size*std::sin(b)),color),L"Vòng chọn editor");
        }
        if(!editor_->externalUi())
        {
            check(DrawLine3D(VGet(p.x,p.y,p.z),VGet(p.x+size*2,p.y,p.z),hexColor(0xf38c93)),L"Trục X editor");
            check(DrawLine3D(VGet(p.x,p.y,p.z),VGet(p.x,p.y+size*2,p.z),hexColor(0xa7d4bd)),L"Trục Y editor");
            check(DrawLine3D(VGet(p.x,p.y,p.z),VGet(p.x,p.y,p.z+size*2),hexColor(0x93bdfa)),L"Trục Z editor");
        }
    }
    check(SetUseZBuffer3D(TRUE),L"Khôi phục độ sâu sau chọn vật thể");
    check(SetUseLighting(TRUE),L"Khôi phục đèn sau chọn vật thể");
}

void Render::editorRay(int x,int y,const Camera& camera,Vec3& origin,Vec3& direction) const
{
    // Tọa độ UI đã bỏ letterbox; đổi lại theo cùng viewport với cảnh hậu kỳ.
    const float nx=2.0f*(uiOffsetX_+x*uiScale_)/renderWidth_-1.0f;
    const float ny=1.0f-2.0f*(uiOffsetY_+y*uiScale_)/renderHeight_;
    const auto p=camera.position(),t=camera.target();origin=p;
    const auto forward=VNorm(VGet(t.x-p.x,t.y-p.y,t.z-p.z));
    const auto right=VNorm(VCross(VGet(0,1,0),forward)),up=VCross(forward,right);
    const float tangent=std::tan(Config::CAMERA_FOV_DEG*Config::FULL_TURN/720.0f);
    const auto ray=VNorm(VAdd(forward,VAdd(VScale(right,nx*tangent*static_cast<float>(renderWidth_)/renderHeight_),VScale(up,ny*tangent))));
    direction={ray.x,ray.y,ray.z};
}

void Render::drawEditorPanel(const SceneEditor& editor)
{
    using namespace Config;
    StudioText language;
    language.setJapanese(true);
    uiPanel(0,0,WINDOW_W,Editor::TOP);
    uiPanel(0,Editor::TOP,Editor::LEFT_W,Editor::BOTTOM-Editor::TOP);
    uiPanel(Editor::RIGHT_X,Editor::TOP,WINDOW_W-Editor::RIGHT_X,Editor::BOTTOM-Editor::TOP);
    uiPanel(0,Editor::BOTTOM,WINDOW_W,WINDOW_H-Editor::BOTTOM);
    uiText(20,24,L"3Dシーン編集",fontHud_,Ui::GOLD);
    auto button=[&](int x,int y,int width,const wchar_t* label,bool active=false) {
        check(uiRoundRect(x,y,x+width,y+44,8,8,hexColor(active?Ui::HOVER:Ui::SURFACE),TRUE),L"Nút editor");
        if(std::wcscmp(label,L"+")==0 || std::wcscmp(label,L"-")==0)
        {
            check(uiLine(x+14,y+22,x+26,y+22,hexColor(Ui::TEXT)),L"Nét trừ editor");
            if(label[0]==L'+')check(uiLine(x+20,y+16,x+20,y+28,hexColor(Ui::TEXT)),L"Nét cộng editor");
        }
        else uiText(x+10,y+12,label,fontCaption_,active?Ui::GOLD:Ui::TEXT,width-16);
    };
    button(260,20,94,L"保存 · F5");button(362,20,94,L"読込 · F7");
    button(464,20,94,L"元に戻す");button(566,20,94,L"やり直す");button(668,20,94,L"注視 · F");
    button(1110,20,154,L"再開 · F4");
    uiText(780,34,editor.dirty()?L"未保存の変更あり":L"変更なし",fontCaption_,editor.dirty()?Ui::WARNING:Ui::SUCCESS,300);
    wchar_t line[128];swprintf_s(line,gameString(L"オブジェクト · %d/%d"),editor.count(),Editor::MAX_OBJECTS);
    uiText(16,96,line,fontCaption_,Ui::MUTED);
    for(int row=0;row<Editor::LIST_ROWS && editor.firstRow()+row<editor.count();++row)
    {
        const int index=editor.firstRow()+row,y=Editor::LIST_Y+row*Editor::ROW_H;
        const auto& o=editor.at(index);
        if(index==editor.selected())check(uiRoundRect(12,y,228,y+30,6,6,hexColor(Ui::HOVER),TRUE),L"Dòng chọn editor");
        swprintf_s(line,gameString(L"%02d  %s%s"),index+1,language.get(editor.typeName(o.type)),o.visible?L"":L"（非表示）");
        uiText(20,y+7,line,fontCaption_,index==editor.selected()?Ui::GOLD:Ui::TEXT,200);
    }
    button(16,554,100,L"+ 木");button(124,554,100,L"+ ライト");
    button(16,600,100,L"+ 結晶");button(124,600,100,L"+ 雲");
    uiText(1016,96,L"プロパティ",fontCaption_,Ui::GOLD);
    if(editor.selected()>=0)
    {
        const auto& o=editor.at(editor.selected());
        const wchar_t* labels[]={L"位置 X",L"位置 Y",L"位置 Z",L"回転 Y",L"スケール",L"基準の段",L"表示"};
        const float values[]={o.offset.x,o.offset.y,o.offset.z,o.yaw,o.scale,static_cast<float>(o.anchor+1),o.visible?1.0f:0.0f};
        for(int field=0;field<7;++field)
        {
            const int y=Editor::FIELD_Y+field*Editor::FIELD_H;
            if(field==editor.field())check(uiRoundRect(1008,y,1272,y+44,6,6,hexColor(Ui::HOVER),TRUE),L"Thuộc tính chọn editor");
            uiText(1016,y+3,labels[field],fontCaption_,Ui::MUTED);
            if(field==6)swprintf_s(line,gameString(L"%s"),o.visible?L"表示":L"非表示");
            else swprintf_s(line,field==5?L"%.0f":L"%.1f",static_cast<double>(values[field]));
            uiText(1016,y+23,line,fontCaption_,Ui::TEXT,148);
            button(1170,y,40,L"-");button(1220,y,40,L"+");
        }
        button(1016,516,248,o.type==SceneEditor::Type::Island?L"島を非表示 · Delete":L"削除 · Delete");
        uiText(1016,580,L"当たり判定・照明はCrow Engineで編集。",fontCaption_,Ui::MUTED,248);
        uiText(1016,606,L"F4は保存済みシーンを共有します。",fontCaption_,Ui::MUTED,248);
    }
    uiText(20,660,language.get(editor.feedback()),fontCaption_,Ui::GOLD,1240);
    uiText(20,690,L"左ドラッグ：X/Z移動 · Shift：グリッド · 右ドラッグ：回転 · WASD：移動 · Tab：項目 · 矢印：選択・調整 · Ctrl+Z/Y：元に戻す・やり直す",fontCaption_,Ui::TEXT,1240);
}

void Render::initEnvironmentScene()
{
    initEditorMeshes();
    environmentScene_=std::make_unique<EnvironmentScene>();
    auto& solid=environmentScene_->solid;
    auto& glow=environmentScene_->glow;
    solid.local.reserve(10000); glow.local.reserve(6000);
    std::array<VECTOR,Config::ENV_ISLAND_SEGMENTS> rim{},middle{},lower{};
    for (int i=0;i<Config::ENV_ISLAND_SEGMENTS;++i)
    {
        const float a=Config::FULL_TURN*i/Config::ENV_ISLAND_SEGMENTS;
        const float rough=1.0f+0.09f*std::sin(i*2.7f)+0.04f*std::cos(i*5.4f);
        const float x=Config::ENV_ISLAND_RADIUS*rough*std::cos(a);
        const float z=Config::ENV_ISLAND_RADIUS*rough*Config::ENV_ISLAND_DEPTH_RATIO*std::sin(a);
        rim[static_cast<size_t>(i)]=VGet(x,0,z);
        middle[static_cast<size_t>(i)]=VGet(x*.82f,-3.2f+std::sin(i*1.9f),z*.82f);
        lower[static_cast<size_t>(i)]=VGet(x*.43f,-Config::ENV_ISLAND_DROP*.62f+std::cos(i*2.2f),z*.43f);
    }
    for (size_t i=0;i<rim.size();++i)
    {
        const size_t j=(i+1)%rim.size();
        solid.triangle(VGet(0,.15f,0),rim[j],rim[i],Config::ENV_GRASS_COLOR);
        solid.quad(rim[i],rim[j],middle[j],middle[i],Config::ENV_SOIL_COLOR);
        solid.quad(middle[i],middle[j],lower[j],lower[i],Config::ENV_SOIL_COLOR);
        solid.triangle(lower[i],lower[j],VGet(1.0f,-Config::ENV_ISLAND_DROP,-.5f),Config::ENV_SOIL_COLOR);
    }
    const float ax=Config::ENV_ARCH_X, az=Config::ENV_ARCH_Z, height=Config::ENV_ARCH_HEIGHT;
    for (int side : {-1,1})
    {
        const float x=ax+side*(Config::ENV_ARCH_INNER_RADIUS+Config::ENV_ARCH_OUTER_RADIUS)*.5f;
        solid.block(x,.35f,az,1.05f,.35f,1.15f,Config::ENV_STONE_COLOR);
        for (int tier=0;tier<3;++tier)
            solid.block(x+side*.05f*tier,.7f+(tier+.5f)*(height-.7f)/3,az,
                        .63f,(height-.7f)/6-.06f,.72f,Config::ENV_STONE_COLOR);
    }
    for (int i=0;i<Config::ENV_ARCH_SEGMENTS;++i)
    {
        // Chừa một đoạn vỡ để cổng trông như tàn tích thay vì công trình mới.
        if (i==2) continue;
        const float a=PI_F*i/Config::ENV_ARCH_SEGMENTS+.018f;
        const float b=PI_F*(i+1)/Config::ENV_ARCH_SEGMENTS-.018f;
        const float r=Config::ENV_ARCH_OUTER_RADIUS, t=Config::ENV_ARCH_INNER_RADIUS;
        const float z=az-Config::ENV_ARCH_HALF_DEPTH, back=az+Config::ENV_ARCH_HALF_DEPTH;
        const VECTOR p=VGet(ax+r*std::cos(a),height+r*std::sin(a),z);
        const VECTOR q=VGet(ax+r*std::cos(b),height+r*std::sin(b),z);
        const VECTOR u=VGet(ax+t*std::cos(b),height+t*std::sin(b),z);
        const VECTOR v=VGet(ax+t*std::cos(a),height+t*std::sin(a),z);
        auto rear=[back](VECTOR point){point.z=back;return point;};
        solid.quad(p,q,u,v,Config::ENV_STONE_COLOR);
        solid.quad(rear(q),rear(p),rear(v),rear(u),Config::ENV_STONE_COLOR);
        solid.quad(p,rear(p),rear(q),q,Config::ENV_STONE_COLOR);
        solid.quad(v,u,rear(u),rear(v),Config::ENV_STONE_COLOR);
        solid.quad(q,rear(q),rear(u),u,Config::ENV_STONE_COLOR);
        solid.quad(p,v,rear(v),rear(p),Config::ENV_STONE_COLOR);
    }
    solid.block(-8.5f,.45f,4.0f,1.1f,.45f,.7f,Config::ENV_STONE_COLOR);
    solid.block(-9.1f,1.25f,3.7f,.8f,.35f,.6f,Config::ENV_STONE_COLOR);
    solid.block(-1.5f,.3f,5.0f,1.2f,.3f,.9f,Config::ENV_STONE_COLOR);
    solid.branch(VGet(4,.2f,-2),VGet(4.4f,7.5f,-2.1f),.72f,.27f,Config::ENV_WOOD_COLOR);
    for (const auto& canopy : Config::ENV_CANOPIES)
    {
        solid.branch(VGet(4.3f,4.2f,-2.0f),VGet(canopy.x,canopy.y-.4f,canopy.z),.29f,.1f,Config::ENV_WOOD_COLOR);
        glow.canopy(canopy);
    }
    const std::array<VECTOR,4> crystals{VGet(-10.2f,1.5f,1),VGet(1,1.7f,6.5f),VGet(9,1.4f,3.5f),
                                         VGet(ax,height-.9f,az)};
    for (VECTOR p : crystals)
    {
        const VECTOR top=VAdd(p,VGet(0,1.3f,0)),bottom=VAdd(p,VGet(0,-.8f,0));
        for (int i=0;i<4;++i)
        {
            const float a=Config::FULL_TURN*i/4, b=Config::FULL_TURN*(i+1)/4;
            const VECTOR q=VAdd(p,VGet(.48f*std::cos(a),0,.48f*std::sin(a)));
            const VECTOR r=VAdd(p,VGet(.48f*std::cos(b),0,.48f*std::sin(b)));
            glow.triangle(top,q,r,Config::ENV_CRYSTAL_COLOR,true);
            glow.triangle(bottom,r,q,Config::ENV_CRYSTAL_COLOR,true);
        }
    }
    solid.world.resize(solid.local.size());
    glow.world.resize(glow.local.size());
}

void Render::drawEnvironmentScene(const CloudField& clouds, const Player& player, const Camera& camera)
{
    if (!environmentScene_) return;
    const Vec3 playerPos=player.position();
    const double sampleTime=clouds.renderTime();
    const double time=effectTime(sampleTime);
    const Vec3 eye=camera.position(),look=camera.target();
    const VECTOR forward=VNorm(VGet(look.x-eye.x,look.y-eye.y,look.z-eye.z));
    VECTOR right=VCross(forward,VGet(0,1,0));
    right=VSquareSize(right)<1e-6f ? VGet(1,0,0) : VNorm(right);
    const VECTOR up=VCross(right,forward);
    for (size_t siteIndex=0;siteIndex<Config::ENVIRONMENT_SITES.size();++siteIndex)
    {
        const auto& site=Config::ENVIRONMENT_SITES[siteIndex];
        Vec3 center{};float baseYaw=0;
        if(!SceneEditor::islandBase(static_cast<int>(siteIndex),clouds,time,center,baseYaw))continue;
        const auto* edit=editor_?editor_->island(static_cast<int>(siteIndex)):nullptr;
        if(edit && !edit->visible)continue;
        const auto& surface=edit?edit->surface:defaultSurface_;if(!surfacePass(surface))continue;
        if(edit) {center.x+=edit->offset.x;center.y+=edit->offset.y;center.z+=edit->offset.z;}
        environmentCenters_[siteIndex]=center;
        if (!editor_ || !editor_->open())
            if (std::hypot(center.x-playerPos.x,center.z-playerPos.z)>Config::ENV_DRAW_DISTANCE) continue;
        environmentVisible_[siteIndex]=true;
        const int texture=textureGraph(surface);
        const auto islandAlpha=surface.alphaMode==2?beginSurfaceAlpha(surface,texture):SurfaceAlpha{};
        const float yaw=baseYaw+(edit?edit->yaw*Config::FULL_TURN/360.0f:0);
        const float s=std::sin(yaw),c=std::cos(yaw),scale=site.scale*(edit?edit->scale:1);
        auto world=[&](VECTOR v) {
            return VGet(center.x+(v.x*c+v.z*s)*scale,center.y+v.y*scale,
                        center.z+(-v.x*s+v.z*c)*scale);
        };
        auto worldNorm=[&](VECTOR n) {
            return VNorm(VGet(n.x*c+n.z*s,n.y,-n.x*s+n.z*c));
        };
        // Khối đất đá nhận đèn mặt trời/trăng theo giờ, còn tán cây và pha lê giữ sáng tự phát.
        auto tintVertex=[&](VERTEX3D& vertex,const VERTEX3D& local,bool glow) {
            if(!surface.custom())return;
            const auto color=surfaceColor({local.dif.r/255.f,local.dif.g/255.f,local.dif.b/255.f},surface,{local.norm.x,local.norm.y,local.norm.z},true,glow);
            vertex.dif=GetColorU8(static_cast<int>(std::lround(color.x*255)),static_cast<int>(std::lround(color.y*255)),static_cast<int>(std::lround(color.z*255)),255);
            const auto uv=surfaceUv({local.pos.x,local.pos.y,local.pos.z},{local.norm.x,local.norm.y,local.norm.z},surface);vertex.u=uv[0];vertex.v=uv[1];
        };
        check(SetTextureAddressMode(DX_TEXADDRESS_WRAP),L"UV lặp đảo nền");
        check(SetUseLighting(surface.shader==0?TRUE:FALSE),L"Ánh sáng đảo nổi");
        for (size_t i=0;i<environmentScene_->solid.local.size();++i)
        {
            environmentScene_->solid.world[i]=environmentScene_->solid.local[i];
            environmentScene_->solid.world[i].pos=world(environmentScene_->solid.local[i].pos);
            environmentScene_->solid.world[i].norm=worldNorm(environmentScene_->solid.local[i].norm);
            tintVertex(environmentScene_->solid.world[i],environmentScene_->solid.local[i],false);
        }
        drawSurfacePolygons(environmentScene_->solid.world.data(),static_cast<int>(environmentScene_->solid.world.size()/3),surface,texture,L"Vẽ mesh cảnh đảo nổi");
        check(SetUseLighting(FALSE),L"Màu phát sáng đảo nổi");
        for (size_t i=0;i<environmentScene_->glow.local.size();++i)
        {
            environmentScene_->glow.world[i]=environmentScene_->glow.local[i];
            environmentScene_->glow.world[i].pos=world(environmentScene_->glow.local[i].pos);
            tintVertex(environmentScene_->glow.world[i],environmentScene_->glow.local[i],true);
        }
        drawSurfacePolygons(environmentScene_->glow.world.data(),static_cast<int>(environmentScene_->glow.world.size()/3),surface,texture,L"Vẽ tán sáng đảo nổi");
        for (int i=0;i<Config::ENV_RUNE_SEGMENTS;++i)
        {
            const float a=Config::FULL_TURN*i/Config::ENV_RUNE_SEGMENTS+static_cast<float>(time*Config::ENV_RUNE_SPEED);
            const float b=a+Config::FULL_TURN/Config::ENV_RUNE_SEGMENTS*.65f;
            const float radius=Config::ENV_ISLAND_RADIUS;
            check(DrawLine3D(world(VGet(radius*std::cos(a),-2.0f,radius*Config::ENV_ISLAND_DEPTH_RATIO*std::sin(a))),
                             world(VGet(radius*std::cos(b),-2.0f,radius*Config::ENV_ISLAND_DEPTH_RATIO*std::sin(b))),
                             hexColor(Config::ENV_RUNE_COLOR)),L"Vòng phép quanh đảo");
        }
        auto& sparks=environmentScene_->sparks;
        size_t vertex=0;
        auto disk=[&](VECTOR p,float size,COLOR_U8 bright) {
            for (int k=0;k<Config::ENV_SPARK_SEGMENTS;++k)
            {
                const float a1=Config::FULL_TURN*k/Config::ENV_SPARK_SEGMENTS;
                const float a2=Config::FULL_TURN*(k+1)/Config::ENV_SPARK_SEGMENTS;
                VERTEX3D v{};v.pos=p;v.dif=bright;sparks[vertex++]=v;
                v.dif.a=0;v.pos=VAdd(p,VAdd(VScale(right,size*std::cos(a1)),VScale(up,size*std::sin(a1))));sparks[vertex++]=v;
                v.pos=VAdd(p,VAdd(VScale(right,size*std::cos(a2)),VScale(up,size*std::sin(a2))));sparks[vertex++]=v;
            }
        };
        for (int i=0;i<Config::ENV_SPARK_COUNT;++i)
        {
            const float phase=i*Config::BUTTERFLY_PHASE+static_cast<float>(siteIndex);
            const float a=phase+static_cast<float>(time*.15);
            const float radius=3.0f+static_cast<float>(i%7)*1.3f;
            const float y=static_cast<float>(std::fmod(time*Config::ENV_SPARK_RISE_SPEED+i*.41,Config::ENV_SPARK_HEIGHT));
            const VECTOR p=world(VGet(radius*std::cos(a),y,radius*.7f*std::sin(a)));
            const float size=Config::ENV_SPARK_RADIUS*(1.0f+.4f*std::sin(phase+static_cast<float>(time)));
            const COLOR_U8 bright=hexColorU8(i%2==0 ? Config::ENV_CRYSTAL_COLOR : Config::MOTH_COLOR);
            disk(p,size,bright);
        }
        for (const auto& canopy : Config::ENV_CANOPIES)
        {
            COLOR_U8 color=hexColorU8(canopy.color);
            color.a=Config::ENV_CANOPY_HALO_ALPHA;
            disk(world(VGet(canopy.x,canopy.y,canopy.z)),
                 std::max(canopy.rx,canopy.rz)*scale*Config::ENV_CANOPY_HALO_SCALE,color);
        }
        check(SetWriteZBuffer3D(FALSE),L"Không ghi độ sâu bụi phép");
        check(SetDrawBlendMode(DX_BLENDMODE_ADD,surface.alphaMode==2?static_cast<int>(surface.opacity*Config::Editor::ALPHA_CHANNEL_MAX):255),L"Sáng cộng bụi phép");
        check(DrawPolygon3D(sparks.data(),static_cast<int>(vertex/3),DX_NONE_GRAPH,TRUE),L"Bụi phép trên đảo");
        check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,255),L"Khôi phục hòa màu sau bụi phép");
        check(SetWriteZBuffer3D(transparentPass_?FALSE:TRUE),L"Khôi phục độ sâu sau bụi phép");
        endSurfaceAlpha(islandAlpha);
    }
    check(SetUseLighting(TRUE),L"Khôi phục đèn sau cảnh đảo");
}

bool Render::loadButterfly()
{
    // Model dùng màu vật liệu, không áp dụng điều kiện phải có texture của witch/cloud.
    butterflyModel_ = takeModel(Config::BUTTERFLY_MODEL_PATH);
    if (butterflyModel_ == -1)
    {
        check(-1, L"Nạp model bướm");
        return false;
    }
    butterflyClip_ = MV1AttachAnim(butterflyModel_, Config::BUTTERFLY_FLY_CLIP);
    if (butterflyClip_ == -1)
    {
        check(-1, L"Nạp animation bướm");
        return false;
    }
    butterflyClipTicks_ = MV1GetAttachAnimTotalTime(butterflyModel_, butterflyClip_);
    if (butterflyClipTicks_ <= 0.0f ||
        MV1SetUseVertDifColor(butterflyModel_, FALSE) == -1 ||
        MV1SetUseZBuffer(butterflyModel_, TRUE) == -1 ||
        MV1SetWriteZBuffer(butterflyModel_, TRUE) == -1 ||
        MV1SetScale(butterflyModel_, VGet(Config::BUTTERFLY_SCALE, Config::BUTTERFLY_SCALE,
                                         Config::BUTTERFLY_SCALE)) == -1)
    {
        check(-1, L"Thiết lập bướm");
        return false;
    }
    mothModel_ = MV1DuplicateModel(butterflyModel_);
    if (mothModel_ == -1)
    {
        check(-1,L"Nạp bướm đêm");
        return false;
    }
    mothClip_ = MV1AttachAnim(mothModel_,Config::BUTTERFLY_FLY_CLIP);
    if (mothClip_ == -1 || MV1SetUseVertDifColor(mothModel_,FALSE)==-1 ||
        MV1SetScale(mothModel_,VGet(Config::MOTH_SCALE,Config::MOTH_SCALE,Config::MOTH_SCALE))==-1 ||
        MV1SetUseZBuffer(mothModel_,TRUE)==-1 || MV1SetWriteZBuffer(mothModel_,TRUE)==-1)
    {
        check(-1,L"Thiết lập bướm đêm");
        return false;
    }
    for (size_t i=0;i<butterflyPaletteModels_.size();++i)
    {
        int& model=butterflyPaletteModels_[i];
        model=MV1DuplicateModel(butterflyModel_);
        if (model==-1) { check(-1,L"Nạp biến thể màu bướm"); return false; }
        butterflyPaletteClips_[i]=MV1AttachAnim(model,Config::BUTTERFLY_FLY_CLIP);
        const int color=Config::BUTTERFLY_PALETTES[i];
        const Config::RgbF rgb{((color>>16)&255)/255.0f,((color>>8)&255)/255.0f,(color&255)/255.0f};
        if (butterflyPaletteClips_[i]==-1 || MV1SetUseVertDifColor(model,FALSE)==-1 ||
            MV1SetUseZBuffer(model,TRUE)==-1 || MV1SetWriteZBuffer(model,TRUE)==-1 ||
            !tintButterfly(model,rgb,Config::BUTTERFLY_EMISSION))
        {
            check(-1,L"Thiết lập biến thể màu bướm");
            return false;
        }
    }
    butterflyPosesReady_=true;
    constexpr size_t stride=2*Config::Effects::BUTTERFLY_POSE_PHASES;
    for (size_t i=0;i<butterflyPoses_.size();++i)
    {
        auto& pose=butterflyPoses_[i];
        const size_t palette=i/stride;
        const int source=palette<butterflyPaletteModels_.size()?butterflyPaletteModels_[palette]:mothModel_;
        pose.model=MV1DuplicateModel(source);
        if(pose.model>=0) pose.clip=MV1AttachAnim(pose.model,Config::BUTTERFLY_FLY_CLIP);
        if(pose.model<0 || pose.clip<0) {butterflyPosesReady_=false;break;}
        if (MV1SetUseVertDifColor(pose.model,FALSE)==-1 || MV1SetUseZBuffer(pose.model,TRUE)==-1 || MV1SetWriteZBuffer(pose.model,TRUE)==-1)
        { butterflyPosesReady_=false;break; }
        if (palette<Config::BUTTERFLY_PALETTES.size())
        {
            const int color=Config::BUTTERFLY_PALETTES[palette];
            const Config::RgbF tint{((color>>16)&255)/255.0f,((color>>8)&255)/255.0f,(color&255)/255.0f};
            if (!tintButterfly(pose.model,tint,Config::BUTTERFLY_EMISSION)) {butterflyPosesReady_=false;break;}
        }
    }
    if(!butterflyPosesReady_) check(-1,L"Butterfly pose cache unavailable; original animation retained");
    else
    {
        auto lod=std::make_unique<ButterflyLod>();
        if(lod->load(butterflyModel_,butterflyClipTicks_))butterflyLod_=std::move(lod);
        else check(-1,L"Nạp bướm xa, dùng model gốc");
    }
    return true;
}

int Render::butterflyPose(size_t palette, bool rare, int key, double time, const Vec3& position,float dreamAmount)
{
    constexpr int phases=Config::Effects::BUTTERFLY_POSE_PHASES;
    const bool isNear=cloudShader_ && std::hypot(std::hypot(position.x-cloudShader_->eye.x,position.z-cloudShader_->eye.z),position.y-cloudShader_->eye.y)<Config::Effects::BUTTERFLY_NEAR_DISTANCE;
    const int hz=isNear?Config::Effects::BUTTERFLY_NEAR_HZ:Config::Effects::BUTTERFLY_FAR_HZ;
    const int phase=ButterflyAnimation::phase(key,butterflyClipTicks_);
    const size_t group=rare?Config::BUTTERFLY_PALETTES.size():palette;
    auto& pose=butterflyPoses_[(group*2+(isNear?0:1))*phases+static_cast<size_t>(phase)];
    const int dreamStep=static_cast<int>(std::lround(std::clamp(dreamAmount,0.0f,1.0f)*Config::Dream::TINT_STEPS));
    if(!rare && pose.dreamStep!=dreamStep)
    {
        const int color=Config::BUTTERFLY_PALETTES[palette];
        const Config::RgbF day{((color>>16)&255)/255.f,((color>>8)&255)/255.f,(color&255)/255.f};
        const float amount=dreamStep/static_cast<float>(Config::Dream::TINT_STEPS);
        if(tintButterfly(pose.model,dreamButterflyColor(palette,day,amount),Config::BUTTERFLY_EMISSION+
            (Config::Dream::EMISSION-Config::BUTTERFLY_EMISSION)*amount))pose.dreamStep=dreamStep;
    }
    const long long tick=static_cast<long long>(std::floor(time*hz));
    if (pose.tick!=tick)
    {
        const float frame=ButterflyAnimation::frame(tick,hz,phase,butterflyClipTicks_);
        const int result=MV1SetAttachAnimTime(pose.model,pose.clip,frame);
        check(result,L"Cập nhật pose bướm theo khoảng cách");
        if (result!=-1) { pose.tick=tick;++butterflyPoseUpdates_; }
    }
    return pose.model;
}

bool Render::tintButterfly(int model, const Config::RgbF& color, float emission)
{
    const int materials=MV1GetMaterialNum(butterflyModel_);
    if (materials<=0) { check(-1,L"Đọc vật liệu bướm"); return false; }
    for (int i=0;i<materials;++i)
    {
        // Luôn lấy màu nguồn bất biến: đổi màu không tích lũy làm cánh tối dần.
        const COLOR_F source=MV1GetMaterialDifColor(butterflyModel_,i);
        const float light=std::max({source.r,source.g,source.b});
        const float dark=std::min({source.r,source.g,source.b});
        COLOR_F tint=source;
        if (light>0.5f && light-dark>light*0.35f)
            tint=GetColorF(color.r*light,color.g*light,color.b*light,1);
        if (MV1SetMaterialDifColor(model,i,tint)==-1 ||
            MV1SetMaterialEmiColor(model,i,GetColorF(tint.r*emission,tint.g*emission,tint.b*emission,1))==-1)
        {
            check(-1,L"Đổi màu cánh bướm");
            return false;
        }
    }
    return true;
}

Config::RgbF Render::rareButterflyColor(double time, int key) const
{
    const double phase=time/Config::RARE_BUTTERFLY_PERIOD*Config::FULL_TURN+key*Config::BUTTERFLY_PHASE;
    auto channel=[phase](double offset) {
        const float wave=static_cast<float>((1.0+std::cos(phase+offset))*0.5);
        return Config::RARE_BUTTERFLY_COLOR_MIN+(1.0f-Config::RARE_BUTTERFLY_COLOR_MIN)*wave;
    };
    return {channel(0),channel(Config::FULL_TURN/3),channel(2*Config::FULL_TURN/3)};
}

Config::RgbF Render::dreamButterflyColor(size_t palette,const Config::RgbF& source,float amount) const
{
    const int color=Config::Dream::PALETTES[palette%Config::Dream::PALETTES.size()];
    return {source.r+(((color>>16)&255)/255.f-source.r)*amount,
        source.g+(((color>>8)&255)/255.f-source.g)*amount,source.b+((color&255)/255.f-source.b)*amount};
}

void Render::initDreamSprite()
{
    if (!dream_) dream_=std::make_unique<DreamScene>();
    BASEIMAGE image{};
    constexpr int size=Config::Dream::SPRITE_SIZE;
    if(CreateARGB8ColorBaseImage(size,size,&image)==-1){check(-1,L"Tạo ảnh quầng sáng miền mơ");return;}
    bool ok=true;
    for(int y=0;y<size;++y)for(int x=0;x<size;++x)
    {
        const float dx=(x+.5f)/size*2-1,dy=(y+.5f)/size*2-1,r2=dx*dx+dy*dy;
        const float alpha=std::max(0.0f,(std::exp(-4*r2)-std::exp(-4.f))/(1-std::exp(-4.f)));
        ok=(SetPixelBaseImage(&image,x,y,255,255,255,static_cast<int>(255*alpha))!=-1)&&ok;
    }
    if(ok)dream_->sprite=CreateGraphFromBaseImage(&image);
    check(ReleaseBaseImage(&image),L"Dọn ảnh quầng sáng tạm");
    check(dream_->sprite,L"Nạp quầng sáng miền mơ");
}

bool Render::loadDreamLandmarks()
{
    using namespace Config::Dream;
    if (!dream_) dream_ = std::make_unique<DreamScene>();
    for (size_t i = 0; i < LANDMARKS.size(); ++i)
    {
        const auto& spec = LANDMARKS[i];
        const int model = MV1LoadModel(spec.path);
        dream_->models[i] = model;
        if (model < 0 || MV1SetUseVertDifColor(model, FALSE) < 0 ||
            MV1SetScale(model, VGet(spec.scale, spec.scale, spec.scale)) < 0 ||
            MV1SetRotationXYZ(model, VGet(0, spec.yaw, 0)) < 0)
        {
            check(-1, spec.path);
            return false;
        }
        // Mặt sân đã nhận đủ ánh sáng từ trên. Chỉ bù cho các đạo cụ dựng đứng.
        if (i != DOOR && i != SWING && i != WATCHER && i != TV) continue;
        const float minimumEmission = i == WATCHER ? WATCHER_FILL : LANDMARK_FILL;
        const int materials = MV1GetMaterialNum(model);
        if (materials <= 0) { check(-1, spec.path); return false; }
        for (int material = 0; material < materials; ++material)
        {
            const auto original = MV1GetMaterialEmiColor(model, material);
            const auto fill = GetColorF(std::max(original.r, minimumEmission),
                std::max(original.g, minimumEmission), std::max(original.b, minimumEmission), 1);
            if (MV1SetMaterialEmiColor(model, material, fill) < 0) { check(-1, spec.path); return false; }
        }
    }
    const int rune = dream_->models[RUNE];
    if (MV1SetMaterialDrawBlendModeAll(rune, DX_BLENDMODE_ADD) < 0 ||
        MV1SetMaterialDrawBlendModeAll(dream_->models[WATER], DX_BLENDMODE_ALPHA) < 0)
    {
        check(-1, L"Ánh sáng vòng cổ ngữ Dream Core");
        return false;
    }
    const int door = dream_->models[DOOR], swing = dream_->models[SWING], watcher = dream_->models[WATCHER];
    const int leaf = MV1SearchFrame(door, L"door_leaf");
    dream_->seatFrame = MV1SearchFrame(swing, L"swing_seat");
    const int idle = MV1GetAnimIndex(watcher, L"idle");
    if (leaf < 0 || dream_->seatFrame < 0 || idle < 0)
    {
        check(-1, L"Thiếu khớp hoặc chuyển động của cụm Dream Core");
        return false;
    }
    dream_->seatRest = MV1GetFrameBaseLocalMatrix(swing, dream_->seatFrame);
    const MATRIX opened = MMult(MGetRotY(DOOR_OPEN_ANGLE), MV1GetFrameBaseLocalMatrix(door, leaf));
    dream_->watcherClip = MV1AttachAnim(watcher, idle);
    if (MV1SetFrameUserLocalMatrix(door, leaf, opened) < 0 || dream_->watcherClip < 0)
    {
        check(-1, L"Chuẩn bị cửa và con mắt Dream Core");
        return false;
    }
    dream_->watcherDuration = MV1GetAttachAnimTotalTime(watcher, dream_->watcherClip);
    if (dream_->watcherDuration > 0) return true;
    check(-1, L"Thời lượng chuyển động con mắt Dream Core");
    return false;
}

void Render::drawDreamWatcher(const CloudField& clouds, const Vec3& player, double time, float opacity)
{
    using namespace Config::Dream;
    if (!dream_ || clouds.count() <= Config::MOTH_LAST_CLOUD_ID) return;
    // Neo vào cuối đường mây. Quay camera không làm đổi vị trí hoặc hướng nhìn của mắt.
    const auto& anchor = clouds.at(Config::MOTH_LAST_CLOUD_ID);
    const float bob = WATCHER_BOB * static_cast<float>(std::sin(time * WATCHER_RATE));
    const Vec3 center{anchor.x + WATCHER_SIDE, anchor.y + WATCHER_HEIGHT + bob, anchor.z + WATCHER_DEPTH};
    const float dx = player.x - center.x, dy = player.y - center.y, dz = player.z - center.z;
    const float yaw = std::atan2(dx, dz), pitch = -std::atan2(dy, std::hypot(dx, dz));
    const float phase = static_cast<float>(std::fmod(time, WATCHER_PERIOD) / WATCHER_PERIOD);
    const int model = dream_->models[WATCHER];

    check(SetCameraNearFar(Config::CAMERA_NEAR, WATCHER_FAR), L"Tầm nhìn tới con mắt");
    check(SetFogStartEnd(WATCHER_FOG_START, WATCHER_FOG_END), L"Sương phía chân trời Dream Core");
    check(SetUseLighting(TRUE), L"Ánh sáng con mắt");
    check(MV1SetPosition(model, VGet(center.x, center.y, center.z)), L"Vị trí con mắt");
    check(MV1SetRotationXYZ(model, VGet(pitch, yaw, 0)), L"Con mắt nhìn phù thủy");
    check(MV1SetAttachAnimTime(model, dream_->watcherClip, phase * dream_->watcherDuration), L"Vành sáng và cánh con mắt");
    check(MV1SetOpacityRate(model, opacity), L"Con mắt mờ ở cửa biển");
    check(MV1DrawModel(model), LANDMARKS[WATCHER].path);
    // Mắt tự che khuất trong lớp trời. Cảnh gần bắt đầu bằng độ sâu và phép chiếu của game.
    check(ClearDrawScreenZBuffer(), L"Dọn độ sâu lớp trời");
    check(SetCameraNearFar(Config::CAMERA_NEAR, Config::CAMERA_FAR), L"Khôi phục tầm nhìn đường mây");
    check(SetFogStartEnd(sceneFogStart_, sceneFogEnd_), L"Khôi phục sương đường mây");
}

void Render::drawDreamLandmarks(const CloudField& clouds, const Vec3& observer, double time, float opacity)
{
    using namespace Config::Dream;
    if (!dream_) return;
    const float angle = SWING_ANGLE * static_cast<float>(std::sin(time * SWING_RATE));
    check(MV1SetFrameUserLocalMatrix(dream_->models[SWING], dream_->seatFrame,
          MMult(MGetRotX(angle), dream_->seatRest)), L"Nhịp xích đu Dream Core");
    const float runeAngle = static_cast<float>(std::fmod(time * RUNE_SPIN, Config::FULL_TURN));
    check(SetUseLighting(TRUE), L"Ánh sáng vật thể quanh mây");
    struct VisibleSite { const Site* site; EnvironmentRegion::DreamSitePose pose; float distance; };
    std::array<VisibleSite,SITES.size()> visible{};
    size_t count=0;
    for(const auto& site:SITES)
    {
        EnvironmentRegion::DreamSitePose pose;
        if(!EnvironmentRegion::dreamSitePose(site,clouds,pose))continue;
        const float distance=std::hypot(observer.x-pose.center.x,observer.z-pose.center.z);
        if(distance>=LANDMARK_DRAW_DISTANCE || outsideView(pose.center,site.radius))continue;
        visible[count++]={&site,pose,distance};
    }
    std::sort(visible.begin(),visible.begin()+count,[](const auto& a,const auto& b){return a.distance>b.distance;});
    for(size_t index=0;index<count;++index)
    {
        const auto& entry=visible[index];
        const auto& center=entry.pose.center;
        const auto& forward=entry.pose.forward;
        const float yaw=std::atan2(forward.x,forward.z);
        const float fade = std::clamp((LANDMARK_DRAW_DISTANCE - entry.distance) /
            (LANDMARK_DRAW_DISTANCE - PROP_FADE_START), 0.0f, 1.0f) * opacity;
        for(const auto& prop:entry.site->props)
        {
            const auto kind=prop.model;
            if(kind==LANDMARK_COUNT)continue;
            const int model=dream_->models[kind];
            const Vec3 position{center.x+forward.x*prop.ahead+forward.z*prop.side,
                center.y+prop.height,center.z+forward.z*prop.ahead-forward.x*prop.side};
            check(MV1SetPosition(model,VGet(position.x,position.y,position.z)),L"Vị trí cố định của cụm Dream Core");
            if(kind==RUNE)
                check(MV1SetRotationMatrix(model,MMult(MGetRotY(runeAngle+yaw),MGetRotX(RUNE_TILT))),L"Vòng cổ ngữ Dream Core");
            else
                check(MV1SetRotationXYZ(model,VGet(0,yaw+LANDMARKS[kind].yaw,0)),L"Hướng cụm Dream Core theo đường mây");
            check(MV1SetOpacityRate(model,fade),L"Độ hiện vật thể Dream Core");
            check(MV1SetWriteZBuffer(model,kind!=WATER && kind!=RUNE && fade>=1.0f),L"Độ sâu vật thể Dream Core");
            const int result=MV1DrawModel(model);
            check(result,LANDMARKS[kind].path);
            if(result!=-1)++dreamLandmarkDraws_;
        }
    }
}

void Render::queueDreamGlow(const Vec3& position,size_t palette,bool rare,double time,int key)
{
    if(!dream_ || dream_->sprite<0 || dreamAmount_<=0 || dream_->glowCount>=Config::Dream::MAX_GLOWS)return;
    const float pulse=.86f+.14f*std::sin(static_cast<float>(time)*Config::Dream::PULSE_RATE+key*Config::BUTTERFLY_PHASE);
    dream_->glows[static_cast<size_t>(dream_->glowCount++)]={position,palette,
        Config::Dream::GLOW_RADIUS*(rare?Config::Dream::RARE_GLOW_SCALE:1),Config::Dream::GLOW_ALPHA*pulse*dreamAmount_};
}

void Render::drawDreamAtmosphere(const CloudField& clouds,const Player& player,const Camera& camera,double time)
{
    if(!dream_ || dream_->sprite<0 || dreamAmount_<=0)return;
    const auto eye=camera.position(),target=camera.target();
    const auto forward=VNorm(VGet(target.x-eye.x,target.y-eye.y,target.z-eye.z));
    const auto right=VNorm(VCross(VGet(0,1,0),forward)),up=VCross(forward,right);
    const float uv[6][2]={{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};
    size_t vertex=0;
    auto quad=[&](Vec3 p,float width,float height,size_t palette,float alpha)
    {
        if(vertex+6>dream_->vertices.size() || alpha<=0 || outsideView(p,std::max(width,height)))return false;
        const int color=Config::Dream::PALETTES[palette%Config::Dream::PALETTES.size()];
        const float nearFade=std::clamp((std::sqrt((p.x-eye.x)*(p.x-eye.x)+(p.y-eye.y)*(p.y-eye.y)+(p.z-eye.z)*(p.z-eye.z))-2)/4,0.0f,1.0f);
        for(const auto& tex:uv)
        {
            auto& v=dream_->vertices[vertex++];v={};
            v.pos=VAdd(VGet(p.x,p.y,p.z),VAdd(VScale(right,(tex[0]-.5f)*width),VScale(up,(.5f-tex[1])*height)));
            v.norm=VScale(forward,-1);v.dif=GetColorU8((color>>16)&255,(color>>8)&255,color&255,
                static_cast<int>(std::clamp(alpha*nearFade*255,0.0f,255.0f)));v.u=tex[0];v.v=tex[1];
        }
        return true;
    };
    for(int i=0;i<dream_->glowCount;++i)
    {
        const auto& glow=dream_->glows[static_cast<size_t>(i)];
        if(quad(glow.position,glow.size*2,glow.size*1.4f,glow.palette,glow.alpha))++dreamGlowDraws_;
    }
    const auto playerPos=player.position();const auto& settings=devSettings();
    for(int c=0;c<clouds.count();++c)
    {
        const auto& cloud=clouds.at(c);
        if(settings.region==1?std::abs(cloud.id-player.supportingCloud())>1:!butterflyRegion(cloud.id))continue;
        const Vec3 center{cloud.x,cloud.y,cloud.z};
        const float distance=std::hypot(center.x-playerPos.x,center.z-playerPos.z);
        if(distance>Config::Dream::DRAW_DISTANCE)continue;
        const float fade=std::clamp(1-distance/Config::Dream::DRAW_DISTANCE,0.0f,1.0f)*dreamAmount_;
        if(settings.fog && dreamWispDraws_<Config::Dream::MAX_WISPS)
        {
            const float phase=static_cast<float>(time)*.07f+cloud.id*Config::BUTTERFLY_PHASE;
            const Vec3 wisp{center.x+std::sin(phase)*5,center.y+Config::Dream::WISP_Y,center.z+std::cos(phase)*5};
            if(quad(wisp,Config::Dream::WISP_WIDTH,Config::Dream::WISP_HEIGHT,static_cast<size_t>(cloud.id),Config::Dream::WISP_ALPHA*fade))++dreamWispDraws_;
        }
        for(int i=0;i<Config::Dream::MOTES_PER_CLOUD && dreamMoteDraws_<Config::Dream::MAX_MOTES;++i)
        {
            const int key=cloud.id*Config::Dream::MOTES_PER_CLOUD+i;
            const double phase=key*.61803398875+time*Config::Dream::MOTE_RISE;
            const float rise=static_cast<float>(phase-std::floor(phase)),angle=key*Config::BUTTERFLY_PHASE+static_cast<float>(time)*.025f;
            const float radius=Config::Dream::MOTE_ORBIT*(.3f+.7f*(i%7)/6.f);
            const Vec3 position{center.x+std::sin(angle)*radius,center.y+Config::Dream::MOTE_MIN_Y+rise*Config::Dream::MOTE_HEIGHT,
                center.z+std::cos(angle)*radius*.8f};
            const float envelope=std::sin(rise*PI_F);
            const float size=Config::Dream::MOTE_RADIUS*(1+(i%3)*.35f);
            if(quad(position,size*2,size*2,static_cast<size_t>(key),Config::Dream::MOTE_ALPHA*envelope*envelope*fade))++dreamMoteDraws_;
        }
    }
    if(vertex==0)return;
    const int drawMode=GetDrawMode();check(drawMode,L"Đọc lọc quầng sáng");
    check(SetUseLighting(FALSE),L"Hạt mơ tự phát sáng");
    check(SetUseZBuffer3D(TRUE),L"Hạt mơ bị cảnh che khuất");
    check(SetWriteZBuffer3D(FALSE),L"Hạt mơ không ghi đè độ sâu");
    check(SetDrawMode(DX_DRAWMODE_BILINEAR),L"Lọc mềm quầng sáng");
    check(SetDrawBlendMode(DX_BLENDMODE_ADD,255),L"Cộng sáng dịu miền mơ");
    check(DrawPolygon3D(dream_->vertices.data(),static_cast<int>(vertex/3),dream_->sprite,TRUE),L"Vẽ quầng bướm và bụi mơ");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục hòa trộn sau miền mơ");
    if(drawMode>=0)check(SetDrawMode(drawMode),L"Khôi phục lọc sau miền mơ");
    check(SetWriteZBuffer3D(TRUE),L"Khôi phục độ sâu sau miền mơ");
    check(SetUseLighting(TRUE),L"Khôi phục đèn sau miền mơ");
}

void Render::drawButterfly(const ButterflyInstance& instance,double time,float opacity)
{
    if(butterflyLod_ && butterflyLod_->queue(instance))return;
    drawNativeButterfly(instance,time,opacity);
}

void Render::drawNativeButterfly(const ButterflyInstance& instance,double time,float opacity)
{
    const auto& p=instance.position;
    const auto palette=instance.palette;
    const bool rare=instance.rare;
    const int model=butterflyPosesReady_?butterflyPose(palette,rare,instance.key,time,p,dreamAmount_):
        (rare?mothModel_:butterflyPaletteModels_[palette]);
    if(rare)
        static_cast<void>(tintButterfly(model,dreamButterflyColor(palette,rareButterflyColor(time,instance.key),dreamAmount_),
            Config::RARE_BUTTERFLY_EMISSION+(Config::Dream::RARE_EMISSION-Config::RARE_BUTTERFLY_EMISSION)*dreamAmount_));
    else if(instance.moth && !butterflyPosesReady_)
    {
        const int color=Config::BUTTERFLY_PALETTES[palette];
        const Config::RgbF day{((color>>16)&255)/255.f,((color>>8)&255)/255.f,(color&255)/255.f};
        static_cast<void>(tintButterfly(model,dreamButterflyColor(palette,day,dreamAmount_),
            Config::BUTTERFLY_EMISSION+(Config::Dream::EMISSION-Config::BUTTERFLY_EMISSION)*dreamAmount_));
    }
    check(MV1SetScale(model,VGet(instance.scale,instance.scale,instance.scale)),L"Cỡ bướm");
    check(MV1SetPosition(model,VGet(p.x,p.y,p.z)),L"Vị trí bướm");
    check(MV1SetRotationXYZ(model,VGet(0,instance.yaw,instance.roll)),L"Hướng bay bướm");
    check(MV1SetOpacityRate(model,opacity),L"Bướm mờ dần khi chuyển miền");
    check(MV1SetWriteZBuffer(model,opacity>=Config::Ocean::SEA_HIDE_AMOUNT?TRUE:FALSE),L"Độ sâu bướm khi chuyển miền");
    if(!butterflyPosesReady_)
    {
        const int clip=rare?mothClip_:butterflyPaletteClips_[palette];
        const float phase=instance.key*Config::BUTTERFLY_PHASE;
        const float tick=static_cast<float>(std::fmod(time*Config::BUTTERFLY_ANIMATION_FPS+
            phase*Config::BUTTERFLY_ANIMATION_FPS,static_cast<double>(butterflyClipTicks_)));
        check(MV1SetAttachAnimTime(model,clip,tick),L"Vỗ cánh bướm");
    }
    const int result=MV1DrawModel(model);
    check(result,L"Vẽ bướm");
    if(result!=-1)
    {
        ++butterflyDraws_;
        queueDreamGlow(p,palette,rare,time,instance.key);
    }
}

void Render::flushButterflyLod(double time)
{
    if(!butterflyLod_ || !butterflyLod_->count())return;
    const int count=butterflyLod_->count();
    if(butterflyLod_->draw(time,butterflyClipTicks_))
    {
        distantButterfliesDrawn_=count;
        butterflyDraws_+=count;
        for(int i=0;i<count;++i)
        {
            const auto& instance=butterflyLod_->at(i);
            queueDreamGlow(instance.position,instance.palette,false,time,instance.key);
        }
        return;
    }

    check(-1,L"Vẽ đàn bướm xa, dùng lại model gốc");
    for(int i=0;i<count;++i)drawNativeButterfly(butterflyLod_->at(i),time,1);
    butterflyLod_.reset();
}

void Render::drawMothRegion(const CloudField& clouds, const Player& player)
{
    const auto& settings=devSettings();
    if(settings.region==2) return;
    const Vec3 playerPos=player.position();
    const double sampleTime=clouds.renderTime();
    const double time=effectTime(sampleTime);
    const float opacity=settings.region==1?1.0f:1-oceanState_.amount;
    check(SetUseLighting(TRUE),L"Ánh sáng vùng bướm");
    for (int c=0;c<clouds.count();++c)
    {
        const Cloud& cloud=clouds.at(c);
        if (settings.region==1 ? std::abs(cloud.id-player.supportingCloud())>1 : !butterflyRegion(cloud.id)) continue;
        const Vec3 center{cloud.x,cloud.y,cloud.z};
        if (std::hypot(playerPos.x-center.x,playerPos.z-center.z)>Config::MOTH_DRAW_DISTANCE) continue;
        for (int i=0;i<settings.mothCount;++i)
        {
            const int key=(settings.region==1?cloud.id:cloud.id-settings.firstStair+1)*Config::MOTH_COUNT+i;
            const float phase=key*Config::BUTTERFLY_PHASE;
            const float radius=Config::MOTH_ORBIT_MIN+Config::MOTH_ORBIT_SPREAD*(i%7)/6.0f;
            const float a=static_cast<float>(time*Config::MOTH_SPEED)+phase;
            const float orbit=a+dreamAmount_*Config::Dream::ORBIT_SWAY*std::sin(static_cast<float>(time)*Config::Dream::ORBIT_SWAY_RATE+phase);
            const float bobScale=1+(Config::Dream::BOB_SCALE-1)*dreamAmount_;
            const float y=center.y+Config::MOTH_HEIGHT_MIN+Config::MOTH_HEIGHT_SPREAD*(i%5)/4.0f+
                          Config::BUTTERFLY_BOB*bobScale*std::sin(orbit*Config::BUTTERFLY_BOB_RATE);
            const Vec3 butterflyPos{center.x+radius*std::cos(orbit),y,center.z+radius*std::sin(orbit)};
            if(outsideView(butterflyPos,Config::BUTTERFLY_CULL_RADIUS)) continue;
            const size_t palette=static_cast<size_t>(key)%butterflyPaletteModels_.size();
            const bool rare=settings.rare && (key%Config::RARE_BUTTERFLY_INTERVAL==Config::RARE_BUTTERFLY_OFFSET||(settings.region==1&&i==0));
            const float yaw=std::atan2(std::sin(orbit),-std::cos(orbit));
            const float roll=Config::BUTTERFLY_BANK*(1+(Config::Dream::BANK_SCALE-1)*dreamAmount_)*std::sin(orbit);
            drawButterfly({butterflyPos,key,cloud.id*Config::MOTH_COUNT+i,palette,yaw,roll,Config::MOTH_SCALE,true,rare},
                          time,opacity);
        }
    }
}

void Render::drawButterflies(const CloudField& clouds, const Vec3& playerPos)
{
    if (butterflyModel_ == -1 || butterflyClipTicks_ <= 0.0f)
    {
        return;
    }
    const double sampleTime = clouds.renderTime();
    const double time = effectTime(sampleTime);
    const float opacity=devSettings().region==1?1.0f:1-oceanState_.amount;
    check(SetUseLighting(TRUE), L"Ánh sáng bướm nhiều màu");
    for (int c = 0; c < clouds.count(); ++c)
    {
        const Cloud& cloud = clouds.at(c);
        if(cloud.id<devSettings().firstStair-1 || cloud.id>=devSettings().lastStair) continue;
        if (devSettings().region==0 && butterflyRegion(cloud.id)) continue;
        const Vec3 center = cloud.positionAt(sampleTime);
        if (std::hypot(center.x - playerPos.x, center.z - playerPos.z) > Config::BUTTERFLY_DRAW_DISTANCE)
        {
            continue;
        }
        for (int i = 0; i < Config::BUTTERFLIES_PER_CLOUD; ++i)
        {
            const size_t palette=static_cast<size_t>(cloud.id+i)%butterflyPaletteModels_.size();
            const int key=cloud.id*Config::BUTTERFLIES_PER_CLOUD+i;
            const float phase=key*Config::BUTTERFLY_PHASE;
            const float angle = static_cast<float>(time * Config::BUTTERFLY_ORBIT_SPEED) + phase;
            const float radius = Config::BUTTERFLY_ORBIT_RADIUS + i * Config::BUTTERFLY_ORBIT_VARIATION;
            const float x = center.x + radius * std::cos(angle);
            const float z = center.z + radius * Config::BUTTERFLY_ORBIT_DEPTH * std::sin(angle);
            const float y = center.y + Config::BUTTERFLY_HEIGHT + i * Config::BUTTERFLY_HEIGHT_VARIATION +
                            Config::BUTTERFLY_BOB * std::sin(angle * Config::BUTTERFLY_BOB_RATE);
            if(outsideView({x,y,z},Config::BUTTERFLY_CULL_RADIUS)) continue;
            const float yaw = std::atan2(std::sin(angle), -Config::BUTTERFLY_ORBIT_DEPTH * std::cos(angle));
            const int index=Config::STAIR_COUNT*Config::MOTH_COUNT+key;
            drawButterfly({{x,y,z},key,index,palette,yaw,Config::BUTTERFLY_BANK*std::sin(angle),Config::BUTTERFLY_SCALE,
                           false,false},time,opacity);
        }
    }
    check(SetUseLighting(TRUE), L"Khôi phục đèn sau bướm");
}

void Render::drawJumpGuide(const Player& player,const LandingMarker& marker)
{
    const int x=Config::Ui::SAFE,y=Config::WINDOW_H-112;
    uiPanel(x,y,620,88);
    uiText(x+20,y+12,player.grounded()?L"助走":L"空中",fontCaption_,Config::Ui::GOLD);
    wchar_t value[32];
    if(player.grounded()) swprintf_s(value,gameString(L"%d%%"),static_cast<int>(player.jumpCharge()*100));
    else swprintf_s(value,player.canDoubleJump()?L"1 / 2":L"2 / 2");
    uiText(x+188,y+10,value,fontHud_);
    const float fraction=player.grounded()?player.jumpCharge():player.canDoubleJump()?.5f:1.0f;
    check(uiBox(x+20,y+42,x+256,y+46,hexColor(Config::Ui::BORDER),TRUE),L"Rãnh đà nhảy");
    check(uiBox(x+20,y+42,x+20+static_cast<int>(236*fraction),y+46,hexColor(Config::Ui::GOLD),TRUE),L"Đà nhảy hiện tại");
    const bool next=marker.visible && marker.cloudId>=0 && player.supportingCloud()>=0 && marker.cloudId>player.supportingCloud();
    const wchar_t* hint=player.grounded()?(next?L"次の雲へ向いています":L"雲の端まで走ろう"):
        player.canDoubleJump()?L"ジャンプの頂点付近でもう一度":L"WASDで着地点を調整";
    uiText(x+20,y+57,hint,fontCaption_,Config::Ui::MUTED,270);
    uiKey(x+312,y+12,60,L"Space");
    uiText(x+384,y+16,!player.grounded()&&player.canDoubleJump()?L"二段ジャンプ":L"ジャンプ",fontMsgSmall_);
    uiKey(x+312,y+48,60,L"Shift");uiText(x+384,y+53,L"走る速度を上げる",fontCaption_,Config::Ui::MUTED);
}

void Render::drawLandingMarker(const LandingMarker& marker)
{
    if (!marker.visible)
    {
        return;
    }
    // Vẽ theo độ dốc của tam giác đích, giữ kiểm tra Z để mây gần và phù thủy che dấu đúng.
    constexpr int seg = Config::LANDING_MARKER_SEG;
    std::array<VERTEX3D, seg * 3> verts{};
    const float y = marker.pos.y + Config::LANDING_MARKER_Y_OFFSET;
    const float r = Config::LANDING_MARKER_RADIUS;
    const VECTOR center = VGet(marker.pos.x, y, marker.pos.z);
    const VECTOR up = VNorm(VGet(-marker.slopeX, 1.0f, -marker.slopeZ));
    const COLOR_U8 dif = hexColorU8(Config::LANDING_MARKER_COLOR);
    const COLOR_U8 spc = GetColorU8(0, 0, 0, 0);
    size_t n = 0;
    auto put = [&](VECTOR pos) {
        VERTEX3D& v = verts[n++];
        v.pos = pos;
        v.norm = up;
        v.dif = dif;
        v.spc = spc;
    };
    for (int i = 0; i < seg; ++i)
    {
        const float t0 = 2.0f * PI_F * static_cast<float>(i) / static_cast<float>(seg);
        const float t1 = 2.0f * PI_F * static_cast<float>(i + 1) / static_cast<float>(seg);
        auto point = [&](float angle) {
            const float dx = r * std::cos(angle);
            const float dz = r * std::sin(angle);
            return VGet(marker.pos.x + dx, y + marker.slopeX * dx + marker.slopeZ * dz, marker.pos.z + dz);
        };
        put(center);
        put(point(t1));
        put(point(t0));
    }

    check(SetWriteZBuffer3D(FALSE), L"SetWriteZBuffer3D(FALSE) (dấu đáp)");
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA, Config::LANDING_MARKER_ALPHA), L"SetDrawBlendMode (dấu đáp)");
    check(DrawPolygon3D(verts.data(), seg, DX_NONE_GRAPH, FALSE), L"DrawPolygon3D (dấu đáp)");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0), L"SetDrawBlendMode (noblend, dấu đáp)");
    check(SetWriteZBuffer3D(TRUE), L"SetWriteZBuffer3D(TRUE) (dấu đáp)");
}

bool Render::initSky()
{
    sky_=std::make_unique<SkyScene>();
    if (GetUseDirect3DVersion()!=DX_DIRECT3D_11)
    {
        check(-1,L"Bầu trời cần chế độ Direct3D 11 của DxLib");
        return false;
    }
    sky_->shader=LoadPixelShader(Config::SKY_SHADER_PATH);
    sky_->buffer=CreateShaderConstantBuffer(sizeof(SkyScene::Constants));
    if (sky_->shader==-1 || sky_->buffer==-1)
    {
        check(-1,L"Nạp shader và bộ đệm trời");
        return false;
    }
    const float uv[6][2]={{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};
    for(size_t i=0;i<sky_->quad.size();++i)
    {
        auto& v=sky_->quad[i];
        v.pos=VGet(uv[i][0]*renderWidth_,uv[i][1]*renderHeight_,0);
        v.rhw=1; v.dif=GetColorU8(255,255,255,255);
        v.u=uv[i][0]; v.v=uv[i][1];
    }
    BASEIMAGE image{};
    if (CreateARGB8ColorBaseImage(32,32,&image)==-1) return false;
    bool pixelsOk=true;
    for(int y=0;y<32;++y) for(int x=0;x<32;++x)
    {
        const float dx=(x+0.5f)/32-0.5f,dy=(y+0.5f)/32-0.5f;
        const float alpha=std::clamp(0.1f/std::max(std::hypot(dx,dy),0.001f)-0.2f,0.0f,1.0f);
        pixelsOk=(SetPixelBaseImage(&image,x,y,255,255,255,static_cast<int>(255*alpha))!=-1)&&pixelsOk;
    }
    if(pixelsOk) sky_->sprite=CreateGraphFromBaseImage(&image);
    check(ReleaseBaseImage(&image),L"Dọn ảnh hạt thiên hà tạm");
    if(sky_->sprite==-1) { check(-1,L"Tạo ảnh hạt thiên hà"); return false; }
    initDreamSprite();
    // Hai kênh chứa hai lát Z liền nhau. GPU nội suy XY bằng một lần đọc texture.
    // Viền lặp một pixel giữ nội suy liên tục mà không đổi chế độ địa chỉ toàn game.
    constexpr int noiseSize=Config::SKY_NOISE_SIZE;
    std::array<unsigned char,noiseSize*noiseSize> noise{};
    std::mt19937 noiseRng(Config::SKY_GALAXY_SEED);
    for(auto& value:noise) value=static_cast<unsigned char>(noiseRng()&255);
    BASEIMAGE noiseImage{};
    if(CreateARGB8ColorBaseImage(noiseSize+2,noiseSize+2,&noiseImage)==-1) return false;
    bool noiseOk=true;
    for(int y=0;y<noiseSize+2;++y) for(int x=0;x<noiseSize+2;++x)
    {
        const int nx=(x-1+noiseSize)%noiseSize,ny=(y-1+noiseSize)%noiseSize;
        const int nzx=(nx+Config::SKY_NOISE_Z_OFFSET_X)%noiseSize,nzy=(ny+Config::SKY_NOISE_Z_OFFSET_Y)%noiseSize;
        noiseOk=(SetPixelBaseImage(&noiseImage,x,y,noise[ny*noiseSize+nx],noise[nzy*noiseSize+nzx],0,255)!=-1)&&noiseOk;
    }
    if(noiseOk) sky_->noiseTexture=CreateGraphFromBaseImage(&noiseImage);
    check(ReleaseBaseImage(&noiseImage),L"Dọn bảng nhiễu tạm");
    if(sky_->noiseTexture==-1) {check(-1,L"Tạo bảng nhiễu GPU");return false;}
    int noiseTextureHeight=0;
    if(GetGraphTextureSize(sky_->noiseTexture,&sky_->noiseTextureSize,&noiseTextureHeight)==-1 ||
        sky_->noiseTextureSize<noiseSize+2 || noiseTextureHeight!=sky_->noiseTextureSize)
    {check(-1,L"Kích thước texture bảng nhiễu GPU");return false;}
    std::mt19937 rng(Config::SKY_GALAXY_SEED);
    auto random=[&]() { return static_cast<float>(rng()&0xffffff)/16777215.0f; };
    size_t particleIndex=0;
    for(auto& particle:sky_->particles)
    {
        particle.ratio=random();particle.longitude=random()*Config::FULL_TURN;
        particle.band=particleIndex++<static_cast<size_t>(Config::SKY_GALAXY_PARTICLES*Config::SKY_DOME_BAND_FRACTION);
        particle.size=random();
        const float scatter=random()*2-1;
        particle.latitude=particle.band?scatter*scatter*scatter:std::asin(scatter);
        const int layer=static_cast<int>(random()*3)%3;
        particle.distance=layer==0?Config::SKY_DOME_NEAR_RADIUS:layer==1?Config::SKY_DOME_MID_RADIUS:Config::SKY_DOME_FAR_RADIUS;
        const float mix=1-(1-particle.ratio)*(1-particle.ratio);
        auto channel=[&](int shift) { const float a=static_cast<float>((Config::SKY_GALAXY_COLOR_INSIDE>>shift)&255);
            return static_cast<int>(a+(((Config::SKY_GALAXY_COLOR_OUTSIDE>>shift)&255)-a)*mix); };
        particle.color=GetColorU8(channel(16),channel(8),channel(0),255);
    }
    sky_->vertices.resize(Config::SKY_GALAXY_PARTICLES*6);
    sky_->baseShader=LoadPixelShader(Config::Effects::SKY_BASE_SHADER);
    sky_->detailShader=LoadPixelShader(Config::Effects::SKY_DETAIL_SHADER);
    sky_->galaxyVertex=LoadVertexShader(Config::Effects::GALAXY_VERTEX);
    sky_->galaxyPixel=LoadPixelShader(Config::Effects::GALAXY_PIXEL);
    sky_->galaxyBuffer=CreateShaderConstantBuffer(sizeof(SkyScene::GalaxyConstants));
    if (sky_->galaxyVertex>=0 && sky_->galaxyPixel>=0 && sky_->galaxyBuffer>=0)
    {
        std::vector<VERTEX3DSHADER> vertices(sky_->particles.size()*6);
        for (size_t i=0;i<sky_->particles.size();++i)
        {
            const auto& particle=sky_->particles[i];
            for (size_t j=0;j<6;++j)
            {
                auto& v=vertices[i*6+j];
                v.pos=VGet(particle.longitude,particle.latitude,particle.distance);
                v.norm=VGet(particle.size,particle.band?1.0f:0.0f,0);
                v.dif=particle.color;v.u=uv[j][0];v.v=uv[j][1];
            }
        }
        sky_->galaxyVertices=CreateVertexBuffer(static_cast<int>(vertices.size()),DX_VERTEX_TYPE_SHADER_3D);
        if (sky_->galaxyVertices>=0 && SetVertexBufferData(0,vertices.data(),static_cast<int>(vertices.size()),sky_->galaxyVertices)==-1)
        {
            check(DeleteVertexBuffer(sky_->galaxyVertices),L"Dọn đỉnh hạt sao lỗi");sky_->galaxyVertices=-1;
        }
    }
    if (sky_->baseShader<0 || sky_->detailShader<0 || sky_->galaxyVertices<0)
        check(-1,L"Thiếu tối ưu trời; vẫn dùng đường vẽ gốc dự phòng");
    return true;
}

bool Render::drawGpuGalaxy(const Camera& camera, double time, float night, const Vec3* anchor)
{
    if (!gpuGalaxyActive()) return false;
    auto* data=static_cast<SkyScene::GalaxyConstants*>(GetBufferShaderConstantBuffer(sky_->galaxyBuffer));
    MATRIX view{},projection{};
    if (!data || GetTransformToViewMatrix(&view)==-1 || GetTransformToProjectionMatrix(&projection)==-1) return false;
    const auto& settings=devSettings();
    const auto& cp=camera.position();const auto& ct=camera.target();
    const VECTOR forward=VNorm(VGet(ct.x-cp.x,ct.y-cp.y,ct.z-cp.z));
    const VECTOR right=VNorm(VCross(VGet(0,1,0),forward)),up=VCross(forward,right);
    const Vec3 origin=anchor?*anchor:ct;
    data->viewProjection=MMult(view,projection);
    data->originTime={origin.x,origin.y,origin.z,static_cast<float>(std::fmod(time*settings.speed*Config::SKY_GALAXY_DUST_ROTATION_RATIO,Config::FULL_TURN))};
    data->rightNight={right.x,right.y,right.z,night};
    data->upAlpha={up.x,up.y,up.z,Config::SKY_GALAXY_PARTICLE_ALPHA*settings.intensity/Config::SKY_GALAXY_INTENSITY};
    data->shape={settings.elevation*PI_F/180,Config::SKY_DOME_BAND_LIFT,Config::SKY_GALAXY_TILT,Config::SKY_DOME_RIPPLE_RATIO};
    data->size={Config::SKY_GALAXY_AXIS_RATIO,settings.size,Config::SKY_GALAXY_PARTICLE_SIZE,0};
    bool ok=SetUseLighting(FALSE)!=-1 && SetFogEnable(FALSE)!=-1 &&
        SetUseZBuffer3D(FALSE)!=-1 && SetWriteZBuffer3D(FALSE)!=-1 && SetUseBackCulling(DX_CULLING_NONE)!=-1 &&
        SetDrawBlendMode(DX_BLENDMODE_ADD,255)!=-1 &&
        UpdateShaderConstantBuffer(sky_->galaxyBuffer)!=-1 &&
        SetShaderConstantBuffer(sky_->galaxyBuffer,DX_SHADERTYPE_VERTEX,Config::Effects::GALAXY_CONSTANT_SLOT)!=-1 &&
        SetUseVertexShader(sky_->galaxyVertex)!=-1 && SetUsePixelShader(sky_->galaxyPixel)!=-1 &&
        SetUseTextureToShader(0,sky_->sprite)!=-1;
    if (ok) ok=DrawPolygon3DToShader_UseVertexBuffer(sky_->galaxyVertices)!=-1;
    check(SetUseTextureToShader(0,-1),L"Gỡ texture hạt sao GPU");
    check(SetUseVertexShader(-1),L"Gỡ vertex shader hạt sao GPU");
    check(SetUsePixelShader(-1),L"Gỡ pixel shader hạt sao GPU");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục hòa trộn hạt sao GPU");
    check(SetUseLighting(TRUE),L"Khôi phục đèn sau hạt sao GPU");
    check(SetFogEnable(settings.fog?TRUE:FALSE),L"Khôi phục sương sau hạt sao GPU");
    if (!ok) check(-1,L"Hạt sao GPU lỗi; dùng đường CPU dự phòng");
    return ok;
}

void Render::drawGalaxyParticles(const Camera& camera, double time, float night, const Vec3* anchor)
{
    const auto& settings=devSettings();
    if(night<=0.001f || !settings.galaxy || settings.intensity<=0) return;
    if (drawGpuGalaxy(camera,time,night,anchor)) return;
    const float elevation=settings.elevation*PI_F/180;
    const auto& cp=camera.position();const auto& ct=camera.target();
    const VECTOR forward=VNorm(VGet(ct.x-cp.x,ct.y-cp.y,ct.z-cp.z));
    const VECTOR viewRight=VNorm(VCross(VGet(0,1,0),forward)),viewUp=VCross(forward,viewRight);
    // Vòm ôm quanh nhân vật, camera di chuyển bên trong nên sao gần có thị sai rõ hơn.
    const VECTOR origin=anchor?VGet(anchor->x,anchor->y,anchor->z):VGet(ct.x,ct.y,ct.z);
    const double rotation=time*settings.speed*Config::SKY_GALAXY_DUST_ROTATION_RATIO;
    constexpr float uv[6][2]={{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};
    size_t index=0;
    for(const auto& particle:sky_->particles)
    {
        const double angle=particle.longitude+rotation;
        const float latitude=particle.band?
            elevation+Config::SKY_DOME_BAND_LIFT+Config::SKY_GALAXY_TILT*std::sin(particle.longitude)+
            Config::SKY_GALAXY_TILT*Config::SKY_DOME_RIPPLE_RATIO*std::cos(2*particle.longitude)+
            particle.latitude*Config::SKY_GALAXY_AXIS_RATIO*settings.size:
            particle.latitude;
        const float horizontal=std::cos(latitude)*particle.distance;
        const VECTOR position=VAdd(origin,VGet(static_cast<float>(std::sin(angle))*horizontal,
            std::sin(latitude)*particle.distance,static_cast<float>(std::cos(angle))*horizontal));
        const float size=Config::SKY_GALAXY_PARTICLE_SIZE*(0.4f+particle.size);
        for(const auto& tex:uv)
        {
            auto& v=sky_->vertices[index++];
            v.pos=VAdd(position,VAdd(VScale(viewRight,(tex[0]-.5f)*size),VScale(viewUp,(.5f-tex[1])*size)));
            v.norm=VScale(forward,-1);v.dif=particle.color;
            v.dif.a=static_cast<unsigned char>(std::min(255.0f,255*night*Config::SKY_GALAXY_PARTICLE_ALPHA*settings.intensity/Config::SKY_GALAXY_INTENSITY));
            v.u=tex[0];v.v=tex[1];
        }
    }
    check(SetFogEnable(FALSE),L"Tắt sương hạt thiên hà");
    check(SetUseLighting(FALSE),L"Tắt đèn hạt thiên hà");
    check(SetDrawBlendMode(DX_BLENDMODE_ADD,255),L"Cộng sáng hạt thiên hà");
    check(DrawPolygon3D(sky_->vertices.data(),Config::SKY_GALAXY_PARTICLES*2,sky_->sprite,TRUE),L"Vẽ hạt thiên hà quay");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục hòa trộn sau thiên hà");
    check(SetUseLighting(TRUE),L"Khôi phục đèn sau thiên hà");
    check(SetFogEnable(settings.fog?TRUE:FALSE),L"Khôi phục sương sau thiên hà");
}

void Render::updateSkyAndLighting(const Vec3& pp, const Camera& camera, double time)
{
    const auto& settings=devSettings();
    auto* constants=static_cast<SkyScene::Constants*>(GetBufferShaderConstantBuffer(sky_->buffer));
    if (!constants) { check(-1,L"Truy cập bộ đệm trời"); return; }
    const auto& cp=camera.position(); const auto& ct=camera.target();
    const VECTOR forward=VNorm(VGet(ct.x-cp.x,ct.y-cp.y,ct.z-cp.z));
    const VECTOR right=VNorm(VCross(VGet(0,1,0),forward));
    const VECTOR up=VCross(forward,right);
    constants->forward={forward.x,forward.y,forward.z,std::tan(Config::CAMERA_FOV_DEG*PI_F/360)};
    constants->right={right.x,right.y,right.z,static_cast<float>(sceneWidth())/sceneHeight()};
    constants->up={up.x,up.y,up.z,0};
    const float climb=std::clamp(pp.y/Config::SKY_SUMMIT_HEIGHT,0.0f,1.0f);
    const float hour=settings.autoTime?static_cast<float>(std::fmod(Config::SKY_START_HOUR+time*Config::SKY_HOURS_PER_SECOND+
                                               climb*Config::SKY_CLIMB_HOURS,24.0)):settings.hour;
    currentHour_ = hour;
    size_t next=1;
    while(next+1<Config::SKY_KEYFRAMES.size() && hour>Config::SKY_KEYFRAMES[next].hour) ++next;
    const auto& a=Config::SKY_KEYFRAMES[next-1]; const auto& b=Config::SKY_KEYFRAMES[next];
    const float fraction=(hour-a.hour)/(b.hour-a.hour);
    const float blend=fraction*fraction*(3-2*fraction);
    auto channel=[](int value) {
        const float srgb=value/255.0f;
        return srgb<=0.04045f ? srgb/12.92f : std::pow((srgb+0.055f)/1.055f,2.4f);
    };
    auto mix=[&](int c,int d) {
        auto component=[&](int shift) { const float start=channel((c>>shift)&255);
            return start+(channel((d>>shift)&255)-start)*blend; };
        return FLOAT4{component(16),component(8),component(0),0};
    };
    constants->top=mix(a.top,b.top); constants->horizon=mix(a.horizon,b.horizon);
    constants->bottom=mix(a.bottom,b.bottom); constants->sunColor=mix(a.sun,b.sun);
    const float angle=(hour-6)*Config::FULL_TURN/24;
    const float sunY=std::sin(angle);
    const float nightRaw=std::clamp(-sunY/0.18f,0.0f,1.0f);
    const float night=nightRaw*nightRaw*(3-2*nightRaw);
    dreamAmount_=std::clamp(dreamRegionWeight_*night,0.0f,1.0f);
    auto dreamSky=[&](FLOAT4& value,int color)
    {
        const float amount=dreamAmount_*Config::Dream::SKY_BLEND;
        value.x+=(channel((color>>16)&255)-value.x)*amount;
        value.y+=(channel((color>>8)&255)-value.y)*amount;
        value.z+=(channel(color&255)-value.z)*amount;
    };
    dreamSky(constants->top,Config::Dream::SKY_TOP);dreamSky(constants->horizon,Config::Dream::SKY_HORIZON);dreamSky(constants->bottom,Config::Dream::SKY_BOTTOM);
    constants->sun={std::cos(angle)*std::sin(Config::SKY_SUN_AZIMUTH),sunY,
                    std::cos(angle)*std::cos(Config::SKY_SUN_AZIMUTH),night};
    constants->weather={static_cast<float>(std::fmod(time,3600)),std::max(0.0f,cp.y)*Config::SKY_ALTITUDE_SCALE,
                       settings.clouds,Config::SKY_RAINBOW_STRENGTH};
    constants->wind={static_cast<float>(std::fmod(time*Config::SKY_WIND_X,512)),
                    static_cast<float>(std::fmod(time*Config::SKY_WIND_Z,512)),static_cast<float>(sceneWidth()),static_cast<float>(sceneHeight())};
    constants->galaxy={settings.galaxy?settings.intensity:0,settings.nightClouds,settings.size,Config::SKY_GALAXY_AXIS_RATIO};
    constants->galaxyMotion={static_cast<float>(time*settings.speed),Config::SKY_GALAXY_DUST_ROTATION_RATIO,settings.fog?1.0f:0.0f,0};
    const float elevation=settings.elevation*PI_F/180;
    constants->galaxyPlacement={0,std::sin(elevation),std::cos(elevation),Config::SKY_GALAXY_TILT};
    constants->domeView={cp.x-pp.x,cp.y-pp.y,cp.z-pp.z,Config::SKY_DOME_FAR_RADIUS};
    constants->domeShape={Config::SKY_DOME_BAND_LIFT,Config::SKY_DOME_RIPPLE_RATIO,Config::SKY_DOME_BAND_WIDTH_RATIO,0};
    constants->noiseParams={Config::SKY_NOISE_SIZE,static_cast<float>(sky_->noiseTextureSize),
        Config::SKY_NOISE_Z_OFFSET_X,Config::SKY_NOISE_Z_OFFSET_Y};
    auto toSrgb=[](float value) {
        const float v=std::clamp(value,0.0f,1.0f);
        return v<=0.0031308f ? v*12.92f : 1.055f*std::pow(v,1/2.4f)-0.055f;
    };
    const float horR=toSrgb(constants->horizon.x),horG=toSrgb(constants->horizon.y),horB=toSrgb(constants->horizon.z);
    const float topR=toSrgb(constants->top.x),topG=toSrgb(constants->top.y),topB=toSrgb(constants->top.z);
    const float sunR=toSrgb(constants->sunColor.x),sunG=toSrgb(constants->sunColor.y),sunB=toSrgb(constants->sunColor.z);
    check(SetFogColor(static_cast<int>(std::clamp(horR*255,0.0f,255.0f)),
                      static_cast<int>(std::clamp(horG*255,0.0f,255.0f)),
                      static_cast<int>(std::clamp(horB*255,0.0f,255.0f))),L"Màu sương theo trời");
    check(UpdateShaderConstantBuffer(sky_->buffer),L"Cập nhật bầu trời");

    if (sceneLighting_)
    {
        auto& light = *sceneLighting_;
        light.night = night;
        light.horizonSrgb = {horR, horG, horB, 1.0f};
        // Giới hạn độ cao thấp nhất của tia nắng để bóng hoàng hôn trải dài mà không trượt vô cực.
        const VECTOR dayRay = VNorm(VGet(-constants->sun.x, -std::max(constants->sun.y, 0.30f), -constants->sun.z));
        const VECTOR moonRay = VNorm(VGet(Config::LIGHT_DIR_X, Config::LIGHT_DIR_Y, Config::LIGHT_DIR_Z));
        const VECTOR blended = VAdd(VScale(dayRay, 1.0f - night), VScale(moonRay, night));
        light.lightDir = VSquareSize(blended) > 1e-6f ? VNorm(blended) : moonRay;

        auto lerpF = [](float u, float v, float t) { return u + (v - u) * t; };
        light.sunTint = {
            lerpF(0.90f + 0.10f * sunR, 1.0f, night),
            lerpF(0.90f + 0.10f * sunG, 1.0f, night),
            lerpF(0.91f + 0.09f * sunB, 1.0f, night),
            0.0f
        };
        light.mainDiffuse = GetColorF(
            lerpF(0.54f + 0.28f * sunR, 0.40f, night),
            lerpF(0.54f + 0.28f * sunG, 0.47f, night),
            lerpF(0.56f + 0.26f * sunB, 0.68f, night),
            1.0f);
        light.ambient = GetColorF(
            lerpF(0.11f + 0.10f * topR + 0.07f * horR, Config::GLOBAL_AMBIENT.r, night),
            lerpF(0.12f + 0.10f * topG + 0.07f * horG, Config::GLOBAL_AMBIENT.g, night),
            lerpF(0.14f + 0.10f * topB + 0.07f * horB, Config::GLOBAL_AMBIENT.b, night),
            1.0f);
        const float fillEnergy = lerpF(0.28f, 0.20f, night);
        light.fillDiffuse = GetColorF(0.90f * fillEnergy, 0.93f * fillEnergy, 1.0f * fillEnergy, 1.0f);
        const auto& dayW = Config::WITCH_TOON_DAY_LIGHT;
        const auto& nightW = Config::WITCH_TOON_NIGHT_LIGHT;
        light.witchLight = GetColorF(
            lerpF(dayW[0] * (0.84f + 0.18f * sunR), nightW[0], night),
            lerpF(dayW[1] * (0.84f + 0.18f * sunG), nightW[1], night),
            lerpF(dayW[2] * (0.86f + 0.16f * sunB), nightW[2], night),
            1.0f);

        auto dreamLight=[&](COLOR_F& value,const auto& target)
        {
            value.r+=(target[0]-value.r)*dreamAmount_;value.g+=(target[1]-value.g)*dreamAmount_;value.b+=(target[2]-value.b)*dreamAmount_;
        };
        dreamLight(light.ambient,Config::Dream::AMBIENT);dreamLight(light.mainDiffuse,Config::Dream::DIFFUSE);
        dreamLight(light.fillDiffuse,Config::Dream::FILL);dreamLight(light.witchLight,Config::Dream::WITCH_LIGHT);
        check(SetLightDirection(light.lightDir), L"Cập nhật hướng đèn mặt trời/trăng");
        check(SetLightDifColor(light.mainDiffuse), L"Cập nhật màu đèn chính");
        check(SetGlobalAmbientLight(light.ambient), L"Cập nhật ánh sáng bầu trời");
        if (fillLight_ != -1)
        {
            // Đèn bù luôn chiếu từ phía camera xuống nhẹ để mặt nhân vật quay về người chơi luôn rõ màu.
            const VECTOR camFill = VNorm(VAdd(forward, VGet(0.18f * right.x, -0.35f, 0.18f * right.z)));
            check(SetLightDirectionHandle(fillLight_, camFill), L"Cập nhật hướng đèn bù theo camera");
            check(SetLightDifColorHandle(fillLight_, light.fillDiffuse), L"Cập nhật đèn bù mềm");
        }
    }
}

void Render::drawSky(const Vec3& pp, const Camera& camera, double time)
{
    auto* constants=static_cast<SkyScene::Constants*>(GetBufferShaderConstantBuffer(sky_->buffer));
    if (!constants) return;
    const int worldScreen=GetDrawScreen(), previousDrawMode=GetDrawMode();
    check(previousDrawMode,L"Sky draw mode");
    const int width=sceneWidth(),height=sceneHeight();
    const float uv[6][2]={{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};
    auto pass=[&](int target,int w,int h,int shader,int base) {
        for (size_t i=0;i<sky_->quad.size();++i)
            sky_->quad[i].pos=VGet(uv[i][0]*static_cast<float>(w),uv[i][1]*static_cast<float>(h),0);
        constants->wind.z=static_cast<float>(w);constants->wind.w=static_cast<float>(h);
        bool ok=SetDrawScreen(target)!=-1 && SetDrawAreaFull()!=-1 &&
            SetUseZBufferFlag(FALSE)!=-1 && SetWriteZBufferFlag(FALSE)!=-1 &&
            SetDrawMode(DX_DRAWMODE_BILINEAR)!=-1 && SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0)!=-1 &&
            UpdateShaderConstantBuffer(sky_->buffer)!=-1 &&
            SetShaderConstantBuffer(sky_->buffer,DX_SHADERTYPE_PIXEL,Config::SKY_CONSTANT_SLOT)!=-1 &&
            SetUseVertexShader(-1)!=-1 && SetUsePixelShader(shader)!=-1 &&
            SetUseTextureToShader(0,sky_->noiseTexture)!=-1 && SetUseTextureToShader(1,base)!=-1;
        if(ok) ok=DrawPrimitive2DToShader(sky_->quad.data(),6,DX_PRIMTYPE_TRIANGLELIST)!=-1;
        if(ok) ok=RenderVertex()!=-1;
        check(SetUseTextureToShader(0,-1),L"Release sky noise texture");
        check(SetUseTextureToShader(1,-1),L"Release half sky texture");
        check(SetUsePixelShader(-1),L"Restore sky pixel shader");
        return ok;
    };
    bool drawn=false;
    if(devSettings().optimizeSky && sky_->baseShader>=0 && sky_->detailShader>=0)
    {
        const int w=std::max(1,static_cast<int>(width*Config::Effects::SKY_SCALE));
        const int h=std::max(1,static_cast<int>(height*Config::Effects::SKY_SCALE));
        if(w!=sky_->halfWidth || h!=sky_->halfHeight)
        {
            if(sky_->halfTarget>=0) check(DeleteGraph(sky_->halfTarget),L"Resize half sky target");
            sky_->halfWidth=w;sky_->halfHeight=h;
            sky_->halfTarget=MakeScreen(w,h,FALSE);
            sky_->halfFailed=sky_->halfTarget<0;
        }
        if(!sky_->halfFailed)
        {
            drawn=pass(sky_->halfTarget,w,h,sky_->baseShader,-1) && pass(worldScreen,width,height,sky_->detailShader,sky_->halfTarget);
            if(!drawn) {sky_->halfFailed=true;check(-1,L"Half sky fallback");}
        }
    }
    if(!drawn) check(pass(worldScreen,width,height,sky_->shader,-1)?0:-1,L"Draw full sky");
    check(SetDrawScreen(worldScreen),L"Restore world after sky");
    check(SetDrawAreaFull(),L"Restore world draw area");
    applyCamera(camera);
    check(SetUseZBufferFlag(FALSE),L"Disable star depth test");
    check(SetWriteZBufferFlag(FALSE),L"Disable star depth write");
    drawGalaxyParticles(camera,time,constants->sun.w,&pp);
    if(previousDrawMode>=0) check(SetDrawMode(previousDrawMode),L"Restore sky texture filter");
    check(SetUseZBuffer3D(TRUE),L"Restore world depth test");
    check(SetWriteZBuffer3D(TRUE),L"Restore world depth write");
}

void Render::initSeaShader()
{
    seaShader_ = std::make_unique<SeaShader>();
    seaShader_->vertex = LoadVertexShader(Config::SEA_VERTEX_SHADER_PATH);
    seaShader_->pixel = LoadPixelShader(Config::SEA_PIXEL_SHADER_PATH);
    seaShader_->constants = CreateShaderConstantBuffer(sizeof(SeaShader::Frame));
    if (seaShader_->vertex == -1 || seaShader_->pixel == -1 || seaShader_->constants == -1)
    {
        check(-1, L"Nạp shader biển, dùng mặt biển đơn sắc cũ");
        return;
    }
    seaShaderReady_ = true;
}

bool Render::drawShaderSea(const Vec3& pp, double time)
{
    if (!seaShaderReady_ || !seaShader_ || !sceneLighting_) return false;
    MATRIX view{}, projection{};
    if (GetTransformToViewMatrix(&view) == -1 || GetTransformToProjectionMatrix(&projection) == -1)
    {
        check(-1, L"Đọc camera shader biển");
        return false;
    }
    auto* frame = static_cast<SeaShader::Frame*>(GetBufferShaderConstantBuffer(seaShader_->constants));
    if (!frame)
    {
        check(-1, L"Đọc bộ đệm shader biển");
        return false;
    }
    frame->wvp = MMult(view, projection);
    const auto& material=surfaceFor(SceneEditor::Type::Sea);
    frame->materialTintEmission={material.tint.x,material.tint.y,material.tint.z,material.emission};
    frame->materialOptions={static_cast<float>(material.shader),material.effect,material.speed,material.opacity};
    const int image=textureGraph(material);
    frame->textureUv={material.uv[0],material.uv[1],material.uv[2],material.uv[3]};frame->textureOptions={image>=0?1.f:0.f,1/Config::Editor::TEXTURE_WORLD_SIZE,static_cast<float>(material.alphaMode),alphaReference(material)/static_cast<float>(Config::Editor::ALPHA_CHANNEL_MAX)};
    const VECTOR eye = cloudShader_ ? cloudShader_->eye : VGet(pp.x, pp.y + 5.0f, pp.z - 12.0f);
    frame->eyeTime = {eye.x, eye.y, eye.z, static_cast<float>(std::fmod(time, 3600.0))};
    // Shader biển chỉ có một ảnh; dùng khe 0 để DxLib không để trống đầu dãy texture.
    check(SetTextureAddressMode(DX_TEXADDRESS_WRAP,0),L"UV lặp shader biển");check(SetUseTextureToShader(0,image),L"Texture shader biển");
    const float sunset = std::clamp(1.0f - std::abs(currentHour_ - 17.6f) / 1.8f, 0.0f, 1.0f) * (1.0f - sceneLighting_->night);
    auto seaChannel = [&](size_t idx) {
        const float dayVal = Config::SEA_DAY_COLOR[idx] + (Config::SEA_SUNSET_COLOR[idx] - Config::SEA_DAY_COLOR[idx]) * sunset;
        return dayVal + (Config::SEA_NIGHT_COLOR[idx] - dayVal) * sceneLighting_->night;
    };
    frame->seaColorHaze = {
        seaChannel(0),
        seaChannel(1),
        seaChannel(2),
        devSettings().fog ? Config::SEA_HAZE_DENSITY : 0.0006f
    };
    frame->horizonColor = {
        sceneLighting_->horizonSrgb.x,
        sceneLighting_->horizonSrgb.y,
        sceneLighting_->horizonSrgb.z,
        Config::SEA_WAVE_AMPLITUDE
    };

    const float h = Config::SEA_HALF_SIZE;
    const float y = editor_?editor_->seaLevel():Config::SEA_Y;
    const VECTOR corners[4] = {
        VGet(pp.x - h, y, pp.z - h), VGet(pp.x + h, y, pp.z - h),
        VGet(pp.x + h, y, pp.z + h), VGet(pp.x - h, y, pp.z + h)
    };
    const int idx[6] = { 0, 2, 1, 0, 3, 2 };
    VERTEX3DSHADER verts[6]{};
    for (int i = 0; i < 6; ++i)
    {
        verts[i].pos = corners[idx[i]];
        verts[i].norm = VGet(0.0f, 1.0f, 0.0f);
        verts[i].dif = GetColorU8(255, 255, 255, 255);
    }

    bool ok = UpdateShaderConstantBuffer(seaShader_->constants) != -1;
    ok = (SetShaderConstantBuffer(seaShader_->constants, DX_SHADERTYPE_VERTEX, Config::SEA_SHADER_CONSTANT_SLOT) != -1) && ok;
    ok = (SetShaderConstantBuffer(seaShader_->constants, DX_SHADERTYPE_PIXEL, Config::SEA_SHADER_CONSTANT_SLOT) != -1) && ok;
    ok = (SetUseVertexShader(seaShader_->vertex) != -1) && ok;
    ok = (SetUsePixelShader(seaShader_->pixel) != -1) && ok;
    const auto alphaState=beginSurfaceAlpha(material,image,true);
    if (ok) ok = DrawPolygon3DToShader(verts, 2) != -1;
    endSurfaceAlpha(alphaState);
    check(SetUseVertexShader(-1), L"Khôi phục vertex shader sau biển");
    check(SetUsePixelShader(-1), L"Khôi phục pixel shader sau biển");
    check(SetUseTextureToShader(0,-1),L"Gỡ texture sau shader biển");
    if (!ok) { check(-1, L"Vẽ shader biển thất bại, về mặt biển cũ"); seaShaderReady_ = false; }
    return ok;
}

void Render::drawSea(const Vec3& pp,double time)
{
    // Chỉ ẩn mặt biển; ngưỡng rơi chết vẫn do Player và cảnh quản lý.
    if(oceanState_.amount>=Config::Ocean::SEA_HIDE_AMOUNT)return;
    const auto& material=surfaceFor(SceneEditor::Type::Sea);
    if(!surfacePass(material))return;
    if (drawShaderSea(pp, time))
    {
        return;
    }
    // Biển dự phòng khi không nạp được shader biển.
    {
        const float h = Config::SEA_HALF_SIZE;
        const float y = editor_?editor_->seaLevel():Config::SEA_Y;
        const VECTOR corners[4] = {
            VGet(pp.x-h, y, pp.z-h), VGet(pp.x+h, y, pp.z-h),
            VGet(pp.x+h, y, pp.z+h), VGet(pp.x-h, y, pp.z+h)
        };
        const int idx[6] = { 0, 2, 1, 0, 3, 2 };
        VERTEX3D verts[6]{};
        for (int i = 0; i < 6; ++i)
        {
            verts[i].pos = corners[idx[i]];
            verts[i].norm = VGet(0.0f, 1.0f, 0.0f);
            verts[i].dif = hexColorU8(Config::SEA_COLOR);
            const Vec3 source=material.shader==1?Vec3{1,1,1}:Vec3{verts[i].dif.r/255.f,verts[i].dif.g/255.f,verts[i].dif.b/255.f};
            const auto color=surfaceColor(source,material);
            verts[i].dif=GetColorU8(static_cast<int>(std::lround(color.x*255)),static_cast<int>(std::lround(color.y*255)),static_cast<int>(std::lround(color.z*255)),255);
            const auto uv=surfaceUv({corners[idx[i]].x,y,corners[idx[i]].z},{0,1,0},material,true);verts[i].u=uv[0];verts[i].v=uv[1];
            verts[i].spc = GetColorU8(0, 0, 0, 0);
        }
        if(material.shader==1)check(SetUseLighting(FALSE),L"Biển dự phòng không nhận đèn");
        check(SetTextureAddressMode(DX_TEXADDRESS_WRAP),L"UV biển dự phòng");
        drawSurfacePolygons(verts,2,material,textureGraph(material),L"DrawPolygon3D (biển)");
    }
}

void Render::initCloudPuffs(CloudField& clouds)
{
    cloudPuffs_ = std::make_unique<CloudPuffMesh>();
    auto& mesh = *cloudPuffs_;
    constexpr int slices = Config::CLOUD_PUFF_SLICES;
    constexpr int rings = Config::CLOUD_PUFF_RINGS;
    size_t vertex = 0;
    size_t index = 0;
    for (const auto& puff : Config::CLOUD_PUFFS)
    {
        const size_t base = vertex;
        auto addVertex = [&](float x, float y, float z) {
            auto& v = mesh.local.front()[vertex++];
            v.pos = VGet(puff.x + x * puff.rx, puff.y + y * puff.ry, puff.z + z * puff.rz);
            v.norm = VNorm(VGet(x / puff.rx, y / puff.ry, z / puff.rz));
            // Giữ mặt trên sáng, cho bụng mây ngả tím lam để thấy rõ các múi.
            const float light = std::clamp(0.48f + 0.41f * v.norm.y - 0.18f * v.norm.x
                                          - 0.12f * v.norm.z, 0.0f, 1.0f);
            v.dif = GetColorU8(static_cast<int>(125.0f + 110.0f * light),
                               static_cast<int>(141.0f + 104.0f * light),
                               static_cast<int>(182.0f + 69.0f * light), 255);
        };
        auto triangle = [&](size_t a, size_t b, size_t c) {
            mesh.indices[index++] = static_cast<unsigned short>(base + a);
            mesh.indices[index++] = static_cast<unsigned short>(base + b);
            mesh.indices[index++] = static_cast<unsigned short>(base + c);
        };

        addVertex(0.0f, 1.0f, 0.0f);
        for (int r = 1; r < rings; ++r)
        {
            const float polar = PI_F * static_cast<float>(r) / rings;
            const float radius = std::sin(polar);
            const float y = std::cos(polar);
            for (int s = 0; s < slices; ++s)
            {
                const float azimuth = Config::FULL_TURN * static_cast<float>(s) / slices;
                addVertex(radius * std::cos(azimuth), y, radius * std::sin(azimuth));
            }
        }
        addVertex(0.0f, -1.0f, 0.0f);

        const size_t bottom = CloudPuffMesh::verticesPerPuff - 1;
        for (int s = 0; s < slices; ++s)
        {
            const int next = (s + 1) % slices;
            triangle(0, 1 + s, 1 + next);
            for (int r = 0; r < rings - 2; ++r)
            {
                const int first = 1 + r * slices;
                triangle(first + s, first + s + slices, first + next);
                triangle(first + next, first + s + slices, first + next + slices);
            }
            triangle(bottom, bottom - slices + next, bottom - slices + s);
        }
    }

    // Làm theo hình của từng model để múi tròn không nhô lên trên mặt chạy.
    mesh.world = mesh.local.front();
    for (size_t variant = 0; variant < mesh.local.size(); ++variant)
    {
        const float mirror = variant % 2 == 0 ? 1.0f : -1.0f;
        for (size_t i = 0; i < mesh.world.size(); ++i)
        {
            auto& v = mesh.local[variant][i];
            v = mesh.world[i];
            v.pos.x *= mirror;
            v.norm.x *= mirror;
            float roof = 0.0f;
            const float cap = clouds.surface(variant).roofHeight(v.pos.x, v.pos.z, roof)
                ? roof - Config::CLOUD_PUFF_SURFACE_CLEARANCE : Config::CLOUD_PUFF_OUTSIDE_CAP;
            v.pos.y = std::min(v.pos.y, cap);
        }
        for (size_t i=0;i<mesh.indices.size();i+=3)
        {
            auto point=[&](size_t index) {
                const auto p=mesh.local[variant][mesh.indices[index]].pos;
                return Vec3{p.x,p.y,p.z};
            };
            clouds.surface(variant).addTriangle(point(i),point(i+1),point(i+2));
        }
        clouds.surface(variant).buildFootprint();
        clouds.surface(variant).bakeHeightfield();
    }
}

void Render::initCloudSurfaceMesh(const CloudField& clouds)
{
    cloudSurfaceMesh_=std::make_unique<CloudSurfaceMesh>();
    for (size_t variant=0;variant<Config::CLOUD_PLATFORM_COUNT;++variant)
    {
        const auto& surface=clouds.surface(variant);
        const auto& outline=surface.outline();
        auto& vertices=cloudSurfaceMesh_->local[variant];
        vertices.reserve(static_cast<size_t>(Config::CLOUD_HEIGHT_COLS*Config::CLOUD_HEIGHT_ROWS)*12);
        const int color=Config::CLOUD_SURFACE_COLORS[variant];
        auto lower=[&](Vec3 p) {
            const float r2=p.x*p.x/(Config::CLOUD_HALF_W*Config::CLOUD_HALF_W)+
                           p.z*p.z/(Config::CLOUD_HALF_D*Config::CLOUD_HALF_D);
            p.x*=.78f;p.z*=.78f;
            p.y=-Config::CLOUD_SHELL_EDGE-Config::CLOUD_SHELL_DEPTH*std::exp(-.7f*r2);
            return p;
        };
        auto add=[&](Vec3 a,Vec3 b,Vec3 c,bool top) {
            const VECTOR cross=VCross(VGet(b.x-a.x,b.y-a.y,b.z-a.z),VGet(c.x-a.x,c.y-a.y,c.z-a.z));
            if (VSquareSize(cross)<1e-10f) return;
            const VECTOR normal=VNorm(cross);
            for (const Vec3& p : {a,b,c})
            {
                VERTEX3D v{};v.pos=VGet(p.x,p.y,p.z);v.norm=normal;
                if (top)
                {
                    constexpr float step=Config::CLOUD_HEIGHT_GRID_STEP;
                    const float dx=(surface.surfaceHeight(p.x+step,p.z)-surface.surfaceHeight(p.x-step,p.z))/(2*step);
                    const float dz=(surface.surfaceHeight(p.x,p.z+step)-surface.surfaceHeight(p.x,p.z-step))/(2*step);
                    v.norm=VNorm(VGet(-dx,1,-dz));
                }
                if (!top)
                    v.norm=VNorm(VGet(p.x/(Config::CLOUD_HALF_W*Config::CLOUD_HALF_W),
                                      p.y/9.0f,p.z/(Config::CLOUD_HALF_D*Config::CLOUD_HALF_D)));
                const float shade=top ? std::clamp(.70f+.10f*v.norm.y+.025f*v.norm.x-.06f*v.norm.z+.05f*p.y,.65f,1.0f) :
                    std::clamp(.86f+.07f*v.norm.y+.025f*v.norm.x-.05f*v.norm.z,.72f,.96f);
                v.dif=GetColorU8(static_cast<int>(((color>>16)&255)*shade),
                                   static_cast<int>(((color>>8)&255)*shade),
                                   static_cast<int>((color&255)*shade),255);
                vertices.push_back(v);
            }
        };
        std::vector<Vec3> polygon,scratch;
        polygon.reserve(outline.size()+4);scratch.reserve(outline.size()+4);
        auto clipped=[&](Vec3 a,Vec3 b,Vec3 c) {
            polygon.clear();polygon.push_back(a);polygon.push_back(b);polygon.push_back(c);
            for (size_t edge=0;edge<outline.size() && !polygon.empty();++edge)
            {
                const Vec3& p=outline[edge];const Vec3& q=outline[(edge+1)%outline.size()];
                auto gap=[&](const Vec3& v){return (q.x-p.x)*(v.z-p.z)-(q.z-p.z)*(v.x-p.x);};
                scratch.clear();Vec3 previous=polygon.back();float old=gap(previous);
                for (const Vec3& current : polygon)
                {
                    const float now=gap(current);
                    if ((old>=0)!=(now>=0))
                    {
                        const float t=old/(old-now);
                        scratch.push_back({previous.x+(current.x-previous.x)*t,
                                           previous.y+(current.y-previous.y)*t,
                                           previous.z+(current.z-previous.z)*t});
                    }
                    if (now>=0) scratch.push_back(current);
                    previous=current;old=now;
                }
                polygon.swap(scratch);
            }
            for (size_t i=1;i+1<polygon.size();++i)
            {
                add(polygon[0],polygon[i],polygon[i+1],true);
                add(lower(polygon[0]),lower(polygon[i+1]),lower(polygon[i]),false);
            }
        };
        for (int z=0;z<Config::CLOUD_HEIGHT_ROWS-1;++z) for(int x=0;x<Config::CLOUD_HEIGHT_COLS-1;++x)
        {
            auto point=[&](int dx,int dz) {
                const float px=-Config::CLOUD_HALF_W+(x+dx)*Config::CLOUD_HEIGHT_GRID_STEP;
                const float pz=-Config::CLOUD_HALF_D+(z+dz)*Config::CLOUD_HEIGHT_GRID_STEP;
                return Vec3{px,surface.surfaceHeight(px,pz),pz};
            };
            const Vec3 a=point(0,0),b=point(1,0),c=point(0,1),d=point(1,1);
            clipped(a,c,b);clipped(b,c,d);
        }
        for (size_t i=0;i<outline.size();++i)
        {
            Vec3 a=outline[i],b=outline[(i+1)%outline.size()];
            a.y=surface.surfaceHeight(a.x,a.z);b.y=surface.surfaceHeight(b.x,b.z);
            const Vec3 la=lower(a),lb=lower(b);
            Vec3 previousA=a,previousB=b;
            for (int ring=1;ring<=Config::CLOUD_SHELL_RINGS;++ring)
            {
                const float angle=PI_F*.5f*ring/Config::CLOUD_SHELL_RINGS;
                const float inset=.78f+.22f*std::cos(angle);
                const Vec3 nextA{a.x*inset,a.y+(la.y-a.y)*std::sin(angle),a.z*inset};
                const Vec3 nextB{b.x*inset,b.y+(lb.y-b.y)*std::sin(angle),b.z*inset};
                add(previousA,previousB,nextB,false);add(previousA,nextB,nextA,false);
                previousA=nextA;previousB=nextB;
            }
        }
        for (auto& v : cloudPuffs_->local[variant])
            v.pos.y=std::min(v.pos.y,surface.surfaceHeight(v.pos.x,v.pos.z)-Config::CLOUD_PUFF_SURFACE_CLEARANCE);
    }
}

bool Render::initRestIsland()
{
    auto& scene=*environmentScene_;auto& mesh=scene.rest;auto& props=scene.restProps;auto& glow=scene.restGlow;
    const float w=Config::CLOUD_HALF_W,d=Config::CLOUD_HALF_D,y=Config::REST_TOP;
    mesh.quad(VGet(-w,y,-d),VGet(-w,y,d),VGet(w,y,d),VGet(w,y,-d),Config::REST_GRASS_COLOR);
    const std::array<VECTOR,8> rim{VGet(-w,y,-d),VGet(0,y,-d),VGet(w,y,-d),VGet(w,y,0),
        VGet(w,y,d),VGet(0,y,d),VGet(-w,y,d),VGet(-w,y,0)};
    for(size_t n=0;n<rim.size();++n)
    {
        const auto a=rim[n],b=rim[(n+1)%rim.size()];
        const VECTOR lowA=VGet(a.x*.85f,y-2,a.z*.85f),lowB=VGet(b.x*.85f,y-2,b.z*.85f);
        mesh.quad(a,b,lowB,lowA,Config::REST_STONE_COLOR);
        mesh.triangle(lowA,lowB,VGet(0,y-Config::REST_DROP,0),Config::ENV_SOIL_COLOR);
    }
    for(int n=-3;n<=3;++n)
        mesh.quad(VGet(-2,y+.005f,n*2.7f-1),VGet(-2,y+.005f,n*2.7f+1),
            VGet(2,y+.005f,n*2.7f+1),VGet(2,y+.005f,n*2.7f-1),Config::REST_PATH_COLOR);
    const float bx=Config::REST_BENCH_X,bz=Config::REST_BENCH_Z,seat=Config::REST_BENCH_SEAT;
    auto addPropBlock=[&](float px,float py,float pz,float rx,float ry,float rz,int color){
        mesh.block(px,py,pz,rx,ry,rz,color);
        props.block(px,py,pz,rx,ry,rz,color);
    };
    addPropBlock(bx,seat-.12f,bz,Config::REST_BENCH_HALF_W,.12f,Config::REST_BENCH_HALF_D,Config::REST_WOOD_COLOR);
    for(float side:{-1.f,1.f}) addPropBlock(bx+side*Config::REST_BENCH_HALF_W*.8f,(y+seat)/2,bz,.16f,(seat-y)/2,.65f,Config::REST_WOOD_COLOR);
    addPropBlock(bx,(seat+Config::REST_BENCH_BACK)/2,bz-Config::REST_BENCH_HALF_D,
        Config::REST_BENCH_HALF_W,(Config::REST_BENCH_BACK-seat)/2,Config::REST_BENCH_BACK_HALF_D,Config::REST_WOOD_COLOR);
    glow.block(bx,seat+.012f,bz,.65f,.012f,.43f,Config::REST_PATH_COLOR);
    const float lx=Config::REST_LAMP_X,lz=Config::REST_LAMP_Z,ly=Config::REST_LAMP_HEIGHT;
    mesh.branch(VGet(w-1,y,lz),VGet(lx,ly,lz),.22f,.16f,Config::REST_WOOD_COLOR);
    props.branch(VGet(w-1,y,lz),VGet(lx,ly,lz),.22f,.16f,Config::REST_WOOD_COLOR);
    addPropBlock(lx,ly+.7f,lz,.72f,.08f,.72f,Config::REST_WOOD_COLOR);
    addPropBlock(lx,ly-.55f,lz,.6f,.1f,.6f,Config::REST_WOOD_COLOR);
    glow.block(lx,ly,lz,.46f,.48f,.46f,Config::REST_LAMP_COLOR);
    for(float side:{-1.f,1.f}) addPropBlock(lx+side*.55f,ly,lz,.07f,.7f,.55f,Config::REST_WOOD_COLOR);
    auto upload=[&](const EnvironmentScene::Mesh& source,int& handle) {
        handle=CreateVertexBuffer(static_cast<int>(source.local.size()),DX_VERTEX_TYPE_NORMAL_3D);
        return handle!=-1 && SetVertexBufferData(0,source.local.data(),static_cast<int>(source.local.size()),handle)!=-1;
    };
    mesh.world.resize(mesh.local.size());glow.world.resize(glow.local.size());
    const bool ok=upload(mesh,scene.restBuffer)&&upload(props,scene.restPropsBuffer)&&upload(glow,scene.restGlowBuffer);
    if(!ok)check(-1,L"Nạp đảo nghỉ GPU");return ok;
}

void Render::drawRestIsland(const Vec3& position,const SceneEditor::Surface& material,int texture)
{
    const MATRIX transform=MGetTranslate(VGet(position.x,position.y,position.z));
    check(SetTransformToWorld(&transform),L"Đặt đảo nghỉ");
    auto draw=[&](EnvironmentScene::Mesh& mesh,int buffer) {
        if(!material.custom()) {check(DrawPolygon3D_UseVertexBuffer(buffer,DX_NONE_GRAPH,FALSE),L"Mesh đảo nghỉ GPU");return;}
        for(size_t i=0;i<mesh.local.size();++i)
        {
            auto& v=mesh.world[i];v=mesh.local[i];
            const auto color=surfaceColor({v.dif.r/255.f,v.dif.g/255.f,v.dif.b/255.f},material,{v.norm.x,v.norm.y,v.norm.z},true,&mesh==&environmentScene_->restGlow);
            v.dif=GetColorU8(static_cast<int>(std::lround(color.x*255)),static_cast<int>(std::lround(color.y*255)),static_cast<int>(std::lround(color.z*255)),255);
            const auto uv=surfaceUv({v.pos.x,v.pos.y,v.pos.z},{v.norm.x,v.norm.y,v.norm.z},material);v.u=uv[0];v.v=uv[1];
        }
        check(SetTextureAddressMode(DX_TEXADDRESS_WRAP),L"UV đảo nghỉ");
        drawSurfacePolygons(mesh.world.data(),static_cast<int>(mesh.world.size()/3),material,texture,L"Vật liệu đảo nghỉ");
    };
    check(SetUseLighting(material.shader==0?TRUE:FALSE),L"Ánh sáng đảo nghỉ");
    if (characterStyleActive() && shadowMap_ != -1)
    {
        check(SetUseShadowMap(0, shadowMap_), L"Gắn shadow map cho đảo nghỉ");
    }
    draw(environmentScene_->rest,environmentScene_->restBuffer);
    if (characterStyleActive() && shadowMap_ != -1)
    {
        check(SetUseShadowMap(0, -1), L"Gỡ shadow map sau đảo nghỉ");
    }
    check(SetUseLighting(FALSE),L"Tắt đèn cho vật phát sáng đảo nghỉ");
    draw(environmentScene_->restGlow,environmentScene_->restGlowBuffer);
}

void Render::drawJourneyGuide(const Player& player,const CloudField& clouds,int checkpointId)
{
    const int x=Config::WINDOW_W-510,y=Config::WINDOW_H-134;
    if(player.supportingCloud()==Config::REST_ISLAND_ID && player.grounded())
    {
        const auto base=clouds.cloudPosition(Config::REST_ISLAND_ID),p=player.position();
        const bool nearNote=std::hypot(p.x-base.x-Config::REST_BENCH_X,p.z-base.z-Config::REST_BENCH_Z)<Config::REST_NOTE_RADIUS;
        uiPanel(x,y,486,110);uiText(x+20,y+12,nearNote?L"残された手記":L"憩いの島 · 10段目",fontHud_,Config::Ui::GOLD);
        uiText(x+20,y+44,nearNote?L"誰かが空飛ぶ薬を探していた。":checkpointId>=0?
            L"復帰地点を記録。落ちたらここに戻れます。":L"島にしっかり立つと復帰地点を記録します。",fontMsgSmall_,Config::Ui::TEXT,446);
        uiText(x+20,y+75,nearNote?L"次の手がかりは、庭園の上に。":L"WASD：散策 · 木のベンチに手記があります。",fontCaption_,Config::Ui::MUTED,446);
    }
    else
    {
        const int current=player.courseCloud();
        const int target=std::clamp(current+1,0,Config::STAIR_COUNT-1);
        const auto& profile=Config::stepProfile(target+1);
        uiPanel(x,y,486,110);uiText(x+20,y+12,profile.name,fontHud_,Config::Ui::GOLD,446);
        wchar_t line[100];
        if(current>=0 && player.grounded() && Config::stepProfile(current+1).collapseSeconds>0)
        {
            swprintf_s(line,gameString(L"雲が消えるまで %.1f秒 · 次の足場へ！"),clouds.at(current).timeRemaining(clouds.time()));
            uiText(x+20,y+44,line,fontMsgSmall_,Config::Ui::WARNING,446);
        }
        else if(profile.fades && !clouds.at(target).solidAt(clouds.time()))
            uiText(x+20,y+44,L"赤い縁の雲には、まだ着地できません。",fontMsgSmall_,Config::Ui::WARNING,446);
        else uiText(x+20,y+44,profile.hint,fontMsgSmall_,Config::Ui::TEXT,446);
        if(checkpointId>=0) swprintf_s(line,gameString(L"復帰地点：%d段目 · R：最初から"),checkpointId+1);
        else swprintf_s(line,gameString(L"5段ごとに着地して復帰地点を記録。"));
        uiText(x+20,y+75,line,fontCaption_,Config::Ui::MUTED,446);
    }
}

bool Render::initCloudBuffers()
{
    for(size_t i=0;i<Config::CLOUD_PLATFORM_COUNT;++i)
    {
        const auto& surface=cloudSurfaceMesh_->local[i];
        cloudSurfaceMesh_->materialWorld[i].resize(surface.size());
        int& top=cloudSurfaceMesh_->buffers[i];
        top=CreateVertexBuffer(static_cast<int>(surface.size()),DX_VERTEX_TYPE_NORMAL_3D);
        if(top==-1 || SetVertexBufferData(0,surface.data(),static_cast<int>(surface.size()),top)==-1)
        {check(-1,L"Nạp mặt mây lên GPU");return false;}
        const auto& puffs=cloudPuffs_->local[i];
        int& bottom=cloudPuffs_->buffers[i];
        bottom=CreateVertexBuffer(static_cast<int>(puffs.size()),DX_VERTEX_TYPE_NORMAL_3D);
        if(bottom==-1 || SetVertexBufferData(0,puffs.data(),static_cast<int>(puffs.size()),bottom)==-1)
        {check(-1,L"Nạp bụng mây lên GPU");return false;}
    }
    const auto& indices=cloudPuffs_->indices;
    cloudPuffs_->indexBuffer=CreateIndexBuffer(static_cast<int>(indices.size()),DX_INDEX_TYPE_16BIT);
    if(cloudPuffs_->indexBuffer==-1 || SetIndexBufferData(0,indices.data(),static_cast<int>(indices.size()),cloudPuffs_->indexBuffer)==-1)
    {check(-1,L"Nạp chỉ số mây lên GPU");return false;}
    return true;
}

void Render::initCloudShader()
{
    cloudShader_=std::make_unique<CloudShader>();
    auto& shader=*cloudShader_;
    shader.vertex=LoadVertexShader(Config::CLOUD_VERTEX_SHADER_PATH);
    shader.pixel=LoadPixelShader(Config::CLOUD_PIXEL_SHADER_PATH);
    shader.constants=CreateShaderConstantBuffer(sizeof(CloudShader::Frame));
    if(shader.vertex==-1 || shader.pixel==-1 || shader.constants==-1){check(-1,L"Nạp shader mây, dùng hình ảnh cũ");return;}
    auto upload=[&](const auto& source,int& handle){
        std::vector<VERTEX3DSHADER> vertices(source.size());
        for(size_t i=0;i<source.size();++i){vertices[i].pos=source[i].pos;vertices[i].norm=source[i].norm;vertices[i].dif=source[i].dif;}
        handle=CreateVertexBuffer(static_cast<int>(vertices.size()),DX_VERTEX_TYPE_SHADER_3D);
        return handle!=-1 && SetVertexBufferData(0,vertices.data(),static_cast<int>(vertices.size()),handle)!=-1;
    };
    for(size_t i=0;i<Config::CLOUD_PLATFORM_COUNT;++i)
        if(!upload(cloudSurfaceMesh_->local[i],shader.tops[i]) || !upload(cloudPuffs_->local[i],shader.bottoms[i]))
        {check(-1,L"Nạp mesh shader mây, dùng hình ảnh cũ");return;}
    cloudShaderReady_=true;
    wchar_t legacy[2]{};
    if(GetEnvironmentVariableW(L"CLOUD_DXLIB_LEGACY_CLOUDS",legacy,2)==1 && legacy[0]==L'1')cloudShaderEnabled_=false;
}

bool Render::drawShaderCloud(size_t variant,const Vec3& position,float scale,const SceneEditor::Surface& material,int texture)
{
    if(!cloudShaderActive())return false;
    const MATRIX world=MMult(MGetScale(VGet(scale,scale,scale)),MGetTranslate(VGet(position.x,position.y,position.z)));
    auto& shader=*cloudShader_;
    MATRIX view{},projection{};
    if(GetTransformToViewMatrix(&view)==-1 || GetTransformToProjectionMatrix(&projection)==-1)
    {check(-1,L"Đọc camera shader mây");return false;}
    auto* frame=static_cast<CloudShader::Frame*>(GetBufferShaderConstantBuffer(shader.constants));
    const auto* sky=static_cast<const SkyScene::Constants*>(GetBufferShaderConstantBuffer(sky_->buffer));
    if(!frame || !sky || !sceneLighting_){check(-1,L"Đọc bộ đệm shader mây");return false;}
    frame->wvp=MMult(MMult(world,view),projection);frame->world=world;
    frame->materialTintEmission={material.tint.x,material.tint.y,material.tint.z,material.emission};
    frame->materialOptions={static_cast<float>(material.shader),material.effect,material.speed,material.opacity};
    frame->textureUv={material.uv[0],material.uv[1],material.uv[2],material.uv[3]};frame->textureOptions={texture>=0?1.f:0.f,1/Config::Editor::TEXTURE_WORLD_SIZE,static_cast<float>(material.alphaMode),alphaReference(material)/static_cast<float>(Config::Editor::ALPHA_CHANNEL_MAX)};
    frame->shadowWvp=sceneLighting_->shadowWvp;
    frame->eyeFog={shader.eye.x,shader.eye.y,shader.eye.z,devSettings().fog?sceneFogStart_:Config::CAMERA_FAR};
    const VECTOR towardLight=VScale(sceneLighting_->lightDir,-1.0f);
    frame->lightNight={towardLight.x,towardLight.y,towardLight.z,sky->sun.w};
    frame->fogColor={sceneLighting_->horizonSrgb.x,sceneLighting_->horizonSrgb.y,sceneLighting_->horizonSrgb.z,sceneFogEnd_};
    auto vector=[](const auto& values){return FLOAT4{values[0],values[1],values[2],values[3]};};
    frame->ocean={oceanState_.amount,oceanVisualTime_,Config::Ocean::CAUSTIC_DAY,Config::Ocean::CAUSTIC_NIGHT};
    frame->crown=vector(Config::CLOUD_SHADER_CROWN);frame->underside=vector(Config::CLOUD_SHADER_UNDERSIDE);
    frame->shape=vector(Config::CLOUD_SHADER_SHAPE);frame->nightTint=vector(Config::CLOUD_SHADER_NIGHT_TINT);
    frame->nightTint.x+=(Config::Dream::CLOUD_TINT[0]-frame->nightTint.x)*dreamAmount_;
    frame->nightTint.y+=(Config::Dream::CLOUD_TINT[1]-frame->nightTint.y)*dreamAmount_;
    frame->nightTint.z+=(Config::Dream::CLOUD_TINT[2]-frame->nightTint.z)*dreamAmount_;
    const float maxShadow = Config::WITCH_SILHOUETTE_DAY_STRENGTH +
        (Config::WITCH_SILHOUETTE_NIGHT_STRENGTH - Config::WITCH_SILHOUETTE_DAY_STRENGTH) * sky->sun.w;
    frame->nightTint.w = (characterStyleActive() && sceneLighting_->silhouetteValid) ?
        (maxShadow * sceneLighting_->shadowFade) : 0.0f;
    frame->sunTintCaster={sceneLighting_->sunTint.x,sceneLighting_->sunTint.y,sceneLighting_->sunTint.z,sceneLighting_->casterY};
    for(size_t i=0;i<studioLights_.size();++i)
    {
        const auto& light=studioLights_[i];
        frame->pointPosition[i]={light.position.x,light.position.y,light.position.z,light.range};
        frame->pointColor[i]={light.color.x,light.color.y,light.color.z,light.power};
    }
    bool ok=UpdateShaderConstantBuffer(shader.constants)!=-1;
    ok=(SetShaderConstantBuffer(shader.constants,DX_SHADERTYPE_VERTEX,Config::CLOUD_SHADER_CONSTANT_SLOT)!=-1)&&ok;
    ok=(SetShaderConstantBuffer(shader.constants,DX_SHADERTYPE_PIXEL,Config::CLOUD_SHADER_CONSTANT_SLOT)!=-1)&&ok;
    ok=(SetUseVertexShader(shader.vertex)!=-1)&&ok;ok=(SetUsePixelShader(shader.pixel)!=-1)&&ok;
    check(SetUseTextureToShader(0,witchShadowScreen_>=0?witchShadowScreen_:texture),L"Gắn bóng hình dáng hoặc ảnh dự phòng vào mây");
    check(SetTextureAddressMode(DX_TEXADDRESS_WRAP,1),L"UV lặp shader mây");check(SetUseTextureToShader(1,texture),L"Texture shader mây");
    const auto alphaState=beginSurfaceAlpha(material,texture,true);
    if(ok){ok=DrawPolygon3DToShader_UseVertexBuffer(shader.tops[variant])!=-1;
        ok=(DrawPolygonIndexed3DToShader_UseVertexBuffer(shader.bottoms[variant],cloudPuffs_->indexBuffer)!=-1)&&ok;}
    endSurfaceAlpha(alphaState);
    check(SetUseTextureToShader(0,-1),L"Gỡ bóng hình dáng sau mây");
    check(SetUseTextureToShader(1,-1),L"Gỡ texture sau shader mây");
    check(SetUseVertexShader(-1),L"Khôi phục vertex shader sau mây");
    check(SetUsePixelShader(-1),L"Khôi phục pixel shader sau mây");
    if(!ok){check(-1,L"Vẽ shader mây, trở về cách vẽ cũ");cloudShaderEnabled_=false;}
    return ok;
}

bool Render::outsideView(const Vec3& position,float radius,unsigned* edgePlanes) const
{
    // Chỉ bỏ hộp nằm hoàn toàn ngoài một mặt phẳng; hộp bao camera vẫn được vẽ.
    // Dùng tọa độ thế giới cố định, không phụ thuộc ma trận của mây vừa vẽ trước đó.
    if(edgePlanes)*edgePlanes=0;
    for(size_t i=0;i<viewPlanes_.size();++i)
    {
        const auto& plane=viewPlanes_[i];
        const float distance=plane[0]*position.x+plane[1]*position.y+plane[2]*position.z+plane[3];
        const float extent=radius*(std::abs(plane[0])+std::abs(plane[1])+std::abs(plane[2]));
        if(distance < -extent) return true;
        if(edgePlanes && distance<=extent)*edgePlanes|=1u<<i;
    }
    return false;
}

void Render::drawCloudPuffs(size_t variant)
{
    check(DrawPolygonIndexed3D_UseVertexBuffer(cloudPuffs_->buffers[variant],cloudPuffs_->indexBuffer,DX_NONE_GRAPH,FALSE),
        L"Vẽ bụng mây GPU");
}

void Render::drawClouds(const CloudField& clouds, const Vec3& playerPos)
{
    MATRIX previous{};
    if(GetTransformToWorldMatrix(&previous)==-1) {check(-1,L"Đọc biến đổi thế giới");return;}
    const double sampleTime = clouds.renderTime();
    for(int i=0;i<clouds.platformCount();++i)
    {
        const Cloud& c=clouds.platform(i);
        const Vec3 p=c.positionAt(sampleTime);
        if(std::hypot(p.x-playerPos.x,p.z-playerPos.z)>Config::CLOUD_DRAW_DISTANCE || outsideView(p,Config::CLOUD_CULL_RADIUS)) continue;
        if(!c.solidAt(sampleTime)) continue;
        const auto& original=surfaceFor(SceneEditor::Type::CourseCloud,c.id);
        if(!surfacePass(original))continue;
        // Texture nằm trong bộ đệm của vật liệu gốc, còn bản sao dùng để đổi màu và độ mờ.
        const int texture=textureGraph(original);
        auto material=original;
        const auto& kindTint=Config::Course::isShortcut(c.id)?Config::Course::SHORTCUT_TINT:
            Config::CLOUD_KIND_TINT[static_cast<size_t>(Config::cloudKind(c.id))];
        material.tint={material.tint.x*kindTint[0],material.tint.y*kindTint[1],material.tint.z*kindTint[2]};
        const float duration=Config::stepProfile(c.id+1).collapseSeconds;
        if(duration>0 && c.collapseStarted>=0)
        {
            material.alphaMode=2;
            material.opacity*=std::clamp(c.timeRemaining(sampleTime)/duration,0.f,1.f);
        }
        check(SetDrawBlendMode(material.alphaMode==2?DX_BLENDMODE_ALPHA:DX_BLENDMODE_NOBLEND,static_cast<int>(255*material.opacity)),L"Độ mờ của mây");
        if(c.id==Config::REST_ISLAND_ID) {drawRestIsland(p,material,texture);continue;}
        // Mây chỉ tịnh tiến: giữ lưới trên GPU, không chép lại tất cả đỉnh mỗi khung.
        const float scale=c.scale();
        const MATRIX world=MMult(MGetScale(VGet(scale,scale,scale)),MGetTranslate(VGet(p.x,p.y,p.z)));
        check(SetTransformToWorld(&world),L"Vị trí mây GPU");
        if(drawShaderCloud(c.model,p,scale,material,texture)) continue;
        if(material.custom())
        {
            auto tint=[&](VERTEX3D& vertex,const VERTEX3D& local) {
                vertex=local;const auto color=surfaceColor({local.dif.r/255.f,local.dif.g/255.f,local.dif.b/255.f},material);
                vertex.dif=GetColorU8(static_cast<int>(std::lround(color.x*255)),static_cast<int>(std::lround(color.y*255)),static_cast<int>(std::lround(color.z*255)),255);
                const auto uv=surfaceUv({local.pos.x,local.pos.y,local.pos.z},{0,1,0},material,true);vertex.u=uv[0];vertex.v=uv[1];
            };
            auto& top=cloudSurfaceMesh_->materialWorld[c.model];
            for(size_t vertex=0;vertex<top.size();++vertex)tint(top[vertex],cloudSurfaceMesh_->local[c.model][vertex]);
            for(size_t vertex=0;vertex<cloudPuffs_->world.size();++vertex)tint(cloudPuffs_->world[vertex],cloudPuffs_->local[c.model][vertex]);
            check(SetUseLighting(FALSE),L"Vật liệu mây dự phòng");
            check(SetTextureAddressMode(DX_TEXADDRESS_WRAP),L"UV mây dự phòng");
            drawSurfacePolygons(top.data(),static_cast<int>(top.size()/3),material,texture,L"Mặt mây có vật liệu");
            drawSurfaceIndexed(cloudPuffs_->world.data(),static_cast<int>(cloudPuffs_->world.size()),cloudPuffs_->indices.data(),static_cast<int>(cloudPuffs_->indices.size()/3),material,texture,L"Bụng mây có vật liệu");
            continue;
        }
        check(SetUseLighting(studioLightCount_>0?TRUE:FALSE),L"Ánh sáng điểm trên mây đường dự phòng");
        check(DrawPolygon3D_UseVertexBuffer(cloudSurfaceMesh_->buffers[c.model],DX_NONE_GRAPH,FALSE),L"Mặt mây GPU");
        drawCloudPuffs(c.model);
        check(SetUseLighting(FALSE),L"Khôi phục màu mây sau đèn điểm");
    }
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục độ đục sau mây");
    check(SetTransformToWorld(&previous),L"Khôi phục biến đổi thế giới");
}

void Render::drawSceneryClouds(const CloudField& clouds, const Camera& camera, bool transparent)
{
    struct Scenery
    {
        Vec3 pos;
        size_t model;
        float depth;
    };
    std::array<Scenery, Config::CLOUD_POOL_SIZE * Config::CLOUD_DECOR_PER_PLATFORM> batch;
    size_t count = 0;

    const double sampleTime = clouds.renderTime();
    const Vec3& eye = camera.position();
    const Vec3& look = camera.target();
    const Vec3 forward{look.x - eye.x, look.y - eye.y, look.z - eye.z};
    constexpr size_t variants = Config::CLOUD_MODELS.size() - Config::CLOUD_PLATFORM_COUNT;
    for (int i = 0; i < clouds.count(); ++i)
    {
        const Cloud& cloud = clouds.at(i);
        const Vec3 drifted = cloud.positionAt(sampleTime);
        if (std::hypot(drifted.x-eye.x,drifted.z-eye.z) > Config::CLOUD_DRAW_DISTANCE) continue;
        for (int j = 0; j < Config::CLOUD_DECOR_PER_PLATFORM; ++j)
        {
            const size_t key = static_cast<size_t>(cloud.id) * Config::CLOUD_DECOR_PER_PLATFORM + j;
            const size_t model = Config::CLOUD_PLATFORM_COUNT + key % variants;
            if ((Config::CLOUD_MODELS[model].alphaMaterial != nullptr) != transparent)
            {
                continue;
            }

            const float side = (cloud.id + j) % 2 == 0 ? -1.0f : 1.0f;
            const float margin = model == Config::CLOUD_LANDMARK_MODEL ? Config::CLOUD_DECOR_LANDMARK_MARGIN : 0.0f;
            const float distance = Config::CLOUD_DECOR_SIDE + margin +
                static_cast<float>(key % 3) * Config::CLOUD_DECOR_SIDE_VARIATION;
            const float tier = j == 0 ? Config::CLOUD_DECOR_DOWN : Config::CLOUD_DECOR_UP;
            const Vec3 pos{drifted.x + side * distance,
                           drifted.y + tier, drifted.z + Config::CLOUD_DECOR_DEPTH * (j + 1)};
            bool blocksRoute = false;
            for (int k=0;k<clouds.count();++k)
            {
                const Vec3 step = clouds.at(k).positionAt(sampleTime);
                if (std::hypot(pos.x-step.x,pos.z-step.z) < Config::CLOUD_SCENERY_CLEARANCE)
                {
                    blocksRoute = true;
                    break;
                }
            }
            if (blocksRoute) continue;
            bool blocksIsland=false;
            for (size_t k=0;k<environmentVisible_.size();++k)
            {
                if (!environmentVisible_[k]) continue;
                const Vec3& island=environmentCenters_[k];
                const float radius=Config::ENV_ISLAND_RADIUS*1.2f*Config::ENVIRONMENT_SITES[k].scale+
                                   Config::ENV_SCENERY_MARGIN;
                if (std::hypot(pos.x-island.x,pos.z-island.z)<radius) {blocksIsland=true;break;}
            }
            if (blocksIsland) continue;
            const float depth = (pos.x - eye.x) * forward.x + (pos.y - eye.y) * forward.y +
                (pos.z - eye.z) * forward.z;
            batch[count++] = {pos, model, depth};
        }
    }

    if (transparent)
    {
        // Mây alpha ở xa vẽ trước, sau cảnh đặc để dải mưa không che sai chiều sâu.
        std::sort(batch.begin(), batch.begin() + count, [](const Scenery& a, const Scenery& b) {
            return a.depth > b.depth;
        });
    }
        COLOR_F tintScale = GetColorF(1.0f, 1.0f, 1.0f, 1.0f);
    if (sceneLighting_ && cloudShaderActive())
    {
        const float n = sceneLighting_->night;
        const auto& nt = Config::CLOUD_SHADER_NIGHT_TINT;
        // Giữ mây nền sáng trắng ban ngày, chỉ nhuộm dịu khi về đêm.
        tintScale = GetColorF(
            1.0f + (nt[0] - 1.0f) * n,
            1.0f + (nt[1] - 1.0f) * n,
            1.0f + (nt[2] - 1.0f) * n,
            1.0f);
    }
    for (size_t i = Config::CLOUD_PLATFORM_COUNT; i < cloudModels_.size(); ++i)
    {
        if (cloudModels_[i] != -1)
        {
            check(MV1SetDifColorScale(cloudModels_[i], tintScale), L"Đồng bộ sắc độ mây nền");
        }
    }
    for (size_t i = 0; i < count; ++i)
    {
        const auto& cloud = batch[i];
        const int model = cloudModels_[cloud.model];
        check(MV1SetPosition(model, VGet(cloud.pos.x, cloud.pos.y, cloud.pos.z)), L"Đặt mây nền");
        check(MV1DrawModel(model), L"Vẽ mây nền");
    }
}

void Render::updateRunPose(float runTime)
{
    WitchRun& run = *witchRun_;
    if (runTime == 0.0f)
    {
        if (run.applied)
        {
            for (const int bone : run.bones)
            {
                check(MV1ResetFrameUserLocalMatrix(witchModel_, bone), L"Khôi phục khung chân");
            }
            run.applied = false;
        }
        return;
    }

    // Hai chân luân phiên sải khi chạy rồi trả lại chuyển động của clip nhảy.
    const float phase = runTime * Config::FULL_TURN * Config::WITCH_RUN_CYCLES_PER_SECOND;
    const float stride = std::sin(phase);
    const std::array angles{
        Config::WITCH_RUN_HIP_SWING * stride, -Config::WITCH_RUN_KNEE_BEND * std::max(0.0f, -stride),
        -Config::WITCH_RUN_HIP_SWING * stride, -Config::WITCH_RUN_KNEE_BEND * std::max(0.0f, stride)
    };
    for (size_t i = 0; i < run.bones.size(); ++i)
    {
        const MATRIX pose = MMult(MGetRotX(angles[i]), run.rest[i]);
        check(MV1SetFrameUserLocalMatrix(witchModel_, run.bones[i], pose), L"Đặt khung chân chạy");
    }
    run.applied = true;
}

void Render::initCharacterStyle()
{
    characterVisual_=std::make_unique<CharacterVisual>();
    const int count=MV1GetMaterialNum(witchModel_);
    if(count<=0){check(-1,L"Đọc vật liệu toon phù thủy");return;}
    auto& originals=characterVisual_->originals;originals.reserve(static_cast<size_t>(count));
    for(int i=0;i<count;++i){
        const int type=MV1GetMaterialType(witchModel_,i);
        if(type==-1){check(-1,L"Đọc loại vật liệu gốc phù thủy");return;}
        originals.push_back({type,MV1GetMaterialDifGradTexture(witchModel_,i),MV1GetMaterialDifGradBlendType(witchModel_,i),
            MV1GetMaterialAmbColor(witchModel_,i),MV1GetMaterialEmiColor(witchModel_,i),MV1GetMaterialSpcColor(witchModel_,i),
            MV1GetMaterialOutLineColor(witchModel_,i),MV1GetMaterialOutLineWidth(witchModel_,i),MV1GetMaterialOutLineDotWidth(witchModel_,i)});
    }
    BASEIMAGE ramp{};
    if(CreateARGB8ColorBaseImage(Config::WITCH_TOON_RAMP_SIZE,Config::WITCH_TOON_RAMP_SIZE,&ramp)==-1){check(-1,L"Tạo dải sáng toon");return;}
    bool pixels=true;
    for(int y=0;y<Config::WITCH_TOON_RAMP_SIZE;++y)for(int x=0;x<Config::WITCH_TOON_RAMP_SIZE;++x){
        const float t=static_cast<float>(std::max(x,y))/(Config::WITCH_TOON_RAMP_SIZE-1);
        const float shade=Config::WITCH_TOON_RAMP_SHADES[t<Config::WITCH_TOON_RAMP_BANDS[0]?0:t<Config::WITCH_TOON_RAMP_BANDS[1]?1:2];
        const int v=static_cast<int>(255*shade);pixels=(SetPixelBaseImage(&ramp,x,y,v,v,v,255)!=-1)&&pixels;
    }
    if(pixels)characterVisual_->ramp=CreateGraphFromBaseImage(&ramp);
    check(ReleaseBaseImage(&ramp),L"Giải phóng ảnh dải toon CPU");
    if(characterVisual_->ramp==-1){check(-1,L"Tải dải toon lên GPU");return;}
    if(MV1AddTextureGraphHandle(witchModel_,L"CrowToonRamp",characterVisual_->ramp,FALSE,DX_TEXADDRESS_CLAMP,DX_TEXADDRESS_CLAMP,DX_DRAWMODE_BILINEAR)==-1){check(-1,L"Thêm dải toon vào model");return;}
    characterVisual_->rampIndex=MV1GetTextureNum(witchModel_)-1;
    if(characterVisual_->rampIndex<0){check(-1,L"Đọc chỉ số dải toon");return;}
    shadowMap_ = MakeShadowMap(Config::SHADOW_MAP_SIZE, Config::SHADOW_MAP_SIZE);
    if (shadowMap_ == -1)
    {
        shadowMap_ = MakeShadowMap(Config::SHADOW_MAP_FALLBACK_SIZE, Config::SHADOW_MAP_FALLBACK_SIZE);
    }
    if (shadowMap_ != -1)
    {
        check(SetShadowMapAdjustDepth(shadowMap_, Config::SHADOW_MAP_ADJUST_DEPTH), L"Độ lệch chiều sâu shadow map");
    }
    witchShadowScreen_ = MakeScreen(Config::WITCH_SILHOUETTE_SHADOW_SIZE, Config::WITCH_SILHOUETTE_SHADOW_SIZE, TRUE);
    characterStyleReady_=true;
    wchar_t legacy[2]{};
    if(GetEnvironmentVariableW(L"CLOUD_DXLIB_LEGACY_CHARACTER",legacy,2)==1 && legacy[0]==L'1')characterStyleEnabled_=false;
}

void Render::applyCharacterStyle()
{
    if(!characterVisual_ || !characterStyleReady_)return;
    const bool enabled=characterStyleActive() && surfaceFor(SceneEditor::Type::PlayerStart).shader==0;
    if(characterVisual_->applied==enabled)return;
    auto color=[](const auto& c){return GetColorF(c[0],c[1],c[2],c[3]);};
    for(size_t index=0;index<characterVisual_->originals.size();++index){
        const auto& old=characterVisual_->originals[index];const int i=static_cast<int>(index);
        check(MV1SetMaterialType(witchModel_,i,enabled?DX_MATERIAL_TYPE_TOON_2:old.type),L"Kiểu vật liệu toon phù thủy");
        check(MV1SetMaterialDifGradTexture(witchModel_,i,enabled?characterVisual_->rampIndex:old.gradient),L"Dải sáng toon riêng");
        check(MV1SetMaterialDifGradBlendType(witchModel_,i,enabled?DX_MATERIAL_BLENDTYPE_MODULATE:old.blend),L"Phối dải toon với texture gốc");
        check(MV1SetMaterialAmbColor(witchModel_,i,enabled?color(Config::WITCH_TOON_AMBIENT):old.ambient),L"Ánh sáng nền phù thủy");
        check(MV1SetMaterialEmiColor(witchModel_,i,enabled?color(Config::WITCH_TOON_EMISSION):old.emission),L"Bù sáng texture phù thủy");
        check(MV1SetMaterialSpcColor(witchModel_,i,enabled?GetColorF(0,0,0,1):old.specular),L"Giảm bóng nhựa phù thủy");
        check(MV1SetMaterialOutLineWidth(witchModel_,i,enabled?0.0f:old.outlineWidth),L"Viền toon theo màn hình");
        check(MV1SetMaterialOutLineDotWidth(witchModel_,i,enabled?Config::WITCH_TOON_OUTLINE_PIXELS:old.outlinePixels),L"Độ dày viền toon");
        check(MV1SetMaterialOutLineColor(witchModel_,i,enabled?color(Config::WITCH_TOON_OUTLINE_COLOR):old.outline),L"Màu viền toon");
    }
    characterVisual_->applied=enabled;
}

void Render::drawCharacterShadow(const Player& player,const CloudField& clouds)
{
    lastShadowTriangles_=0;
    if(!characterStyleActive() || !characterVisual_ || surfaceFor(SceneEditor::Type::PlayerStart).alphaMode==2)return;
    const double sampleTime = clouds.renderTime();
    const auto& p=player.position();int receiver=-1;float roof=-1e20f;
    for(int i=0;i<clouds.platformCount();++i){
        float h=0;const int id=clouds.platform(i).id;
        if(clouds.supportAtTime(id,p.x,p.z,h,sampleTime) && h<=p.y+Config::WITCH_SHADOW_SURFACE_OFFSET && h>roof){receiver=id;roof=h;}
    }
    if(receiver<0)return;
    const float height=std::max(0.0f,p.y-roof);
    if(height>=Config::WITCH_SHADOW_MAX_HEIGHT)return;
    const auto* sky=static_cast<const SkyScene::Constants*>(GetBufferShaderConstantBuffer(sky_->buffer));
    if(!sky){check(-1,L"Đọc giờ cho bóng phù thủy");return;}
    const float night=sky->sun.w;
    const float strength=(Config::WITCH_SHADOW_DAY_ALPHA+(Config::WITCH_SHADOW_NIGHT_ALPHA-Config::WITCH_SHADOW_DAY_ALPHA)*night)*
        (1-height/Config::WITCH_SHADOW_MAX_HEIGHT);
    const float scale=1+height*Config::WITCH_SHADOW_HEIGHT_GROWTH;
    const VECTOR ray = sceneLighting_ ? sceneLighting_->lightDir : VNorm(VGet(Config::LIGHT_DIR_X, Config::LIGHT_DIR_Y, Config::LIGHT_DIR_Z));
    const float denom = std::max(0.28f, -ray.y);
    const float x=p.x+ray.x/denom*height*0.35f;
    const float z=p.z+ray.z/denom*height*0.35f;
    auto& vertices=characterVisual_->shadow;size_t count=0;
    auto point=[&](float r,float angle,VERTEX3D& v){
        const float px=x+Config::WITCH_SHADOW_RADIUS_X*scale*r*std::cos(angle);
        const float pz=z+Config::WITCH_SHADOW_RADIUS_Z*scale*r*std::sin(angle);float h=0;
        if(!clouds.supportAtTime(receiver,px,pz,h,sampleTime))return false;
        v={};v.pos=VGet(px,h+Config::WITCH_SHADOW_SURFACE_OFFSET,pz);v.norm=VGet(0,1,0);
        const int alpha=static_cast<int>(255*strength*std::pow(std::max(0.0f,1-r*r),Config::WITCH_SHADOW_SOFTNESS));
        v.dif=GetColorU8((Config::WITCH_SHADOW_COLOR>>16)&255,(Config::WITCH_SHADOW_COLOR>>8)&255,Config::WITCH_SHADOW_COLOR&255,alpha);
        return true;
    };
    for(int ring=0;ring<Config::WITCH_SHADOW_RINGS;++ring)for(int segment=0;segment<Config::WITCH_SHADOW_SEGMENTS;++segment){
        const float inner=static_cast<float>(ring)/Config::WITCH_SHADOW_RINGS,outer=static_cast<float>(ring+1)/Config::WITCH_SHADOW_RINGS;
        const float a=Config::FULL_TURN*segment/Config::WITCH_SHADOW_SEGMENTS,b=Config::FULL_TURN*(segment+1)/Config::WITCH_SHADOW_SEGMENTS;
        VERTEX3D v0{},v1{},v2{},v3{};
        const bool p0=point(inner,a,v0),p1=point(outer,a,v1),p2=point(outer,b,v2),p3=point(inner,b,v3);
        // Bỏ tam giác vượt mép thật; không trải bóng lên phần không khí cạnh mây.
        if(p0&&p1&&p2){vertices[count++]=v0;vertices[count++]=v2;vertices[count++]=v1;}
        if(ring>0&&p0&&p2&&p3){vertices[count++]=v0;vertices[count++]=v3;vertices[count++]=v2;}
    }
    if(count==0)return;
    MATRIX previous{};if(GetTransformToWorldMatrix(&previous)==-1){check(-1,L"Đọc biến đổi trước bóng");return;}
    const MATRIX identity=MGetIdent();check(SetTransformToWorld(&identity),L"Bóng ở tọa độ thế giới");
    check(SetWriteZBuffer3D(FALSE),L"Bóng không ghi đè độ sâu");
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,255),L"Bóng mềm theo alpha đỉnh");
    check(DrawPolygon3D(vertices.data(),static_cast<int>(count/3),DX_NONE_GRAPH,TRUE),L"Bóng tiếp xúc phù thủy");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục hòa trộn sau bóng");
    check(SetWriteZBuffer3D(TRUE),L"Khôi phục độ sâu sau bóng");
    check(SetTransformToWorld(&previous),L"Khôi phục biến đổi sau bóng");
    lastShadowTriangles_=static_cast<int>(count/3);
}

void Render::poseWitch(const Player& player)
{
    using Motion = Player::Motion;
    const Motion motion = player.motion();
    const WitchClip& clip = witchClips_[static_cast<size_t>(motion)];
    if (motion != activeWitchClip_)
    {
        const WitchClip& previous = witchClips_[static_cast<size_t>(activeWitchClip_)];
        check(MV1SetAttachAnimBlendRate(witchModel_, previous.handle, 0.0f), L"Tắt clip phù thủy");
        check(MV1SetAttachAnimBlendRate(witchModel_, clip.handle, 1.0f), L"Bật clip phù thủy");
        activeWitchClip_ = motion;
    }

    float frame = player.motionTime() * Config::WITCH_ANIMATION_FPS;
    switch (motion)
    {
    case Motion::Jump:
    {
        constexpr float takeoffFrame = Config::WITCH_JUMP_TAKEOFF_FRAME;
        const float time = player.motionTime();
        if (time < Config::JUMP_WINDUP)
        {
            frame = takeoffFrame * time / Config::JUMP_WINDUP;
        }
        else
        {
            const float airborneTime = time - Config::JUMP_WINDUP;
            frame = takeoffFrame + (clip.frames - takeoffFrame) * airborneTime /
                (Config::WITCH_JUMP_TIME - Config::JUMP_WINDUP);
        }
        break;
    }
    case Motion::Land:
    {
        constexpr float contactFrame = Config::WITCH_LAND_CONTACT_FRAME;
        frame = contactFrame + (clip.frames - contactFrame) * player.motionTime() / Config::WITCH_LAND_TIME;
        break;
    }
    case Motion::Bounce:
        frame = clip.frames * player.motionTime() / Config::WITCH_BOUNCE_TIME;
        break;
    default:
        frame = std::fmod(frame, clip.frames);
        break;
    }
    check(MV1SetAttachAnimTime(witchModel_, clip.handle, std::clamp(frame, 0.0f, clip.frames)),
          L"MV1SetAttachAnimTime");

    const Vec3& pos = player.position();
    check(MV1SetPosition(witchModel_, VGet(pos.x, pos.y, pos.z)), L"MV1SetPosition (phù thủy)");
    const MATRIX tilt = MMult(MGetRotZ(player.rotZ()), MGetRotX(-player.rotX()));
    const MATRIX rotation = MMult(tilt, MGetRotY(player.yaw()));
    check(MV1SetRotationMatrix(witchModel_, rotation), L"MV1SetRotationMatrix");
    updateRunPose(player.runTime());
}

void Render::renderShadowPasses(const Player& player, const CloudField& clouds, const Camera& camera)
{
    poseWitch(player);
    const auto& surface=surfaceFor(SceneEditor::Type::PlayerStart);
    bindModelTexture(witchModel_,witchTexture_,textureGraph(surface),surface);
    check(MV1SetWriteZBuffer(witchModel_,surface.alphaMode==2?FALSE:TRUE),L"Ghi độ sâu nhân vật trước lượt bóng");
    if (!sceneLighting_) return;
    sceneLighting_->silhouetteValid = false;
    sceneLighting_->shadowFade = 0.0f;
    sceneLighting_->casterY = player.position().y + 0.25f;
    if (!characterStyleActive()) return;

    const double sampleTime = clouds.renderTime();
    const Vec3& p = player.position();
    const int worldScreen = GetDrawScreen();
    bool switchedScreen = false;

    if(surface.alphaMode==2 && witchShadowScreen_!=-1)
    {
        if(SetDrawScreen(witchShadowScreen_)!=-1) {check(ClearDrawScreen(),L"Xóa bóng của nhân vật trong suốt");switchedScreen=true;}else check(-1,L"Mở bộ đệm bóng nhân vật");
    }
    if (surface.alphaMode!=2 && witchShadowScreen_ != -1 && cloudShaderActive())
    {
        float nearestRoof = -1e20f;
        bool foundCloud = false;
        for (int i = 0; i < clouds.count(); ++i)
        {
            const Cloud& c = clouds.at(i);
            if (c.id == Config::REST_ISLAND_ID || !c.solidAt(sampleTime)) continue;
            const Vec3 cp = c.positionAt(sampleTime);
            if (std::hypot(cp.x - p.x, cp.z - p.z) > Config::CLOUD_HALF_D + 10.0f) continue;
            float roofH = cp.y + 1.5f;
            static_cast<void>(clouds.supportAtTime(c.id, p.x, p.z, roofH, sampleTime));
            if (roofH <= p.y + 0.5f && p.y - roofH < Config::WITCH_SHADOW_MAX_HEIGHT)
            {
                nearestRoof = std::max(nearestRoof, roofH);
                foundCloud = true;
            }
        }
        if (foundCloud)
        {
            const float approxHeight = std::max(0.0f, p.y - nearestRoof);
            if (approxHeight < Config::WITCH_SHADOW_MAX_HEIGHT)
            {
                if (SetDrawScreen(witchShadowScreen_) != -1)
                {
                    switchedScreen = true;
                    check(ClearDrawScreen(), L"Xóa bộ đệm bóng hình dáng");
                    const VECTOR center = VGet(p.x, p.y + 1.1f, p.z);
                    const VECTOR eye = VSub(center, VScale(sceneLighting_->lightDir, 24.0f));
                    const VECTOR up = std::abs(sceneLighting_->lightDir.y) > 0.94f ? VGet(0.0f, 0.0f, 1.0f) : VGet(0.0f, 1.0f, 0.0f);
                    check(SetCameraNearFar(1.0f, 60.0f), L"Cận/viễn bóng hình dáng");
                    check(SetupCamera_Ortho(Config::WITCH_SILHOUETTE_ORTHO_SIZE), L"Chiếu trực giao bóng hình dáng");
                    check(SetCameraPositionAndTargetAndUpVec(eye, center, up), L"Camera bóng hình dáng");
                    check(SetFogEnable(FALSE), L"Tắt sương khi vẽ bóng");
                    check(SetUseLighting(FALSE), L"Tắt đèn khi vẽ bóng hình dáng");
                    MATRIX sv{}, sp{};
                    if (GetTransformToViewMatrix(&sv) != -1 && GetTransformToProjectionMatrix(&sp) != -1)
                    {
                        sceneLighting_->shadowWvp = MMult(sv, sp);
                        check(MV1DrawModel(witchModel_), L"Vẽ phù thủy vào bóng hình dáng");
                        sceneLighting_->silhouetteValid = true;
                        sceneLighting_->shadowFade = std::clamp(1.0f - approxHeight / Config::WITCH_SHADOW_MAX_HEIGHT, 0.0f, 1.0f);
                    }
                }
            }
        }
    }

    if (shadowMap_ != -1)
    {
        check(SetShadowMapLightDirection(shadowMap_, sceneLighting_->lightDir), L"Hướng đèn shadow map");
        check(SetShadowMapDrawArea(shadowMap_,
            VGet(p.x - Config::SHADOW_MAP_RANGE_XZ, p.y + Config::SHADOW_MAP_MIN_Y, p.z - Config::SHADOW_MAP_RANGE_XZ),
            VGet(p.x + Config::SHADOW_MAP_RANGE_XZ, p.y + Config::SHADOW_MAP_MAX_Y, p.z + Config::SHADOW_MAP_RANGE_XZ)),
            L"Vùng phủ shadow map");
        if (ShadowMap_DrawSetup(shadowMap_) != -1)
        {
            switchedScreen = true;
            if(surface.alphaMode!=2)check(MV1DrawModel(witchModel_), L"Đổ bóng hình dáng phù thủy");
            if (environmentScene_ && environmentScene_->restPropsBuffer != -1)
            {
                for (int i = 0; i < clouds.count(); ++i)
                {
                    const Cloud& c = clouds.at(i);
                    if (c.id != Config::REST_ISLAND_ID || surfaceFor(SceneEditor::Type::CourseCloud,c.id).alphaMode==2) continue;
                    const Vec3 ip = c.positionAt(sampleTime);
                    if (std::hypot(ip.x - p.x, ip.z - p.z) <= Config::CLOUD_DRAW_DISTANCE)
                    {
                        const MATRIX transform = MGetTranslate(VGet(ip.x, ip.y, ip.z));
                        check(SetTransformToWorld(&transform), L"Đặt vật thể đảo nghỉ vào shadow map");
                        check(DrawPolygon3D_UseVertexBuffer(environmentScene_->restPropsBuffer, DX_NONE_GRAPH, FALSE), L"Đổ bóng ghế và cột đèn");
                        const MATRIX ident = MGetIdent();
                        check(SetTransformToWorld(&ident), L"Khôi phục ma trận sau shadow map");
                    }
                    break;
                }
            }
            check(ShadowMap_DrawEnd(), L"Kết thúc vẽ shadow map");
        }
    }

    if (switchedScreen)
    {
        check(SetDrawScreen(worldScreen), L"Trở lại màn hình vẽ chính");
        check(ClearDrawScreen(), L"Làm sạch màn hình chính sau shadow pass");
        applyCamera(camera);
    }
}

void Render::drawWitch(const Player& player)
{
    if(!surfacePass(surfaceFor(SceneEditor::Type::PlayerStart)))return;
    poseWitch(player);
    applyCharacterStyle();
    const auto& surface=surfaceFor(SceneEditor::Type::PlayerStart);
    bindModelTexture(witchModel_,witchTexture_,textureGraph(surface),surface);
    check(MV1SetWriteZBuffer(witchModel_,surface.alphaMode==2?FALSE:TRUE),L"Ghi độ sâu nhân vật theo vật liệu");
    const bool toon=characterVisual_ && characterVisual_->applied;
    const float brightness=surface.shader==1?1+surface.emission:1;
    check(MV1SetDifColorScale(witchModel_,GetColorF(surface.tint.x*brightness,surface.tint.y*brightness,surface.tint.z*brightness,1)),L"Màu vật liệu phù thủy");
    if(characterVisual_)for(size_t i=0;i<characterVisual_->originals.size();++i)
    {
        const auto& old=characterVisual_->originals[i];
        const auto& base=Config::WITCH_TOON_EMISSION;
        const auto emission=toon?GetColorF(base[0],base[1],base[2],base[3]):old.emission;
        check(MV1SetMaterialEmiColor(witchModel_,static_cast<int>(i),GetColorF(emission.r+surface.tint.x*surface.emission,emission.g+surface.tint.y*surface.emission,emission.b+surface.tint.z*surface.emission,emission.a)),L"Phát sáng vật liệu phù thủy");
        check(MV1SetMaterialOutLineDotWidth(witchModel_,static_cast<int>(i),toon?Config::WITCH_TOON_OUTLINE_PIXELS*surface.effect:old.outlinePixels),L"Độ rộng viền Toon theo đối tượng");
    }
    if(toon){
        const COLOR_F lightCol = sceneLighting_ ? sceneLighting_->witchLight :
            GetColorF(Config::WITCH_TOON_DAY_LIGHT[0], Config::WITCH_TOON_DAY_LIGHT[1], Config::WITCH_TOON_DAY_LIGHT[2], 1.0f);
        check(SetLightDifColor(lightCol),L"Ánh sáng toon ngày đêm");
        check(SetUseLighting(TRUE),L"Bật ánh sáng toon phù thủy");
    }
    if(surface.shader==1)check(SetUseLighting(FALSE),L"Phù thủy không nhận ánh sáng");
    check(MV1DrawModel(witchModel_), L"MV1DrawModel (phù thủy)");
    if(toon){
        check(SetUseLighting(FALSE),L"Khôi phục vật liệu sau phù thủy");
        if (sceneLighting_) check(SetLightDifColor(sceneLighting_->mainDiffuse),L"Khôi phục đèn sau phù thủy");
        else check(SetLightDifColor(colorF(Config::LIGHT_DIFFUSE)),L"Khôi phục đèn sau phù thủy");
    }
}
void Render::drawDeveloperGeometry(const Player& player,const CloudField& clouds)
{
    const auto cyan=GetColor(70,240,255);
    const double sampleTime = clouds.renderTime();
    for(int i=0;i<clouds.count();++i)
    {
        const auto& cloud=clouds.at(i);const auto p=cloud.positionAt(sampleTime);
        if(std::hypot(p.x-player.position().x,p.z-player.position().z)>Config::BUTTERFLY_DRAW_DISTANCE) continue;
        const auto& surface=clouds.surface(cloud.model);const auto& outline=surface.outline();
        for(size_t j=0;j<outline.size();++j)
        {
            auto a=outline[j],b=outline[(j+1)%outline.size()];
            check(DrawLine3D(VGet(p.x+a.x,p.y+surface.surfaceHeight(a.x,a.z)+.05f,p.z+a.z),
                            VGet(p.x+b.x,p.y+surface.surfaceHeight(b.x,b.z)+.05f,p.z+b.z),cyan),L"Biên va chạm mây");
        }
    }
    const auto p=player.position();
    check(DrawSphere3D(VGet(p.x,p.y,p.z),.18f,8,GetColor(255,110,70),GetColor(0,0,0),TRUE),L"Điểm chân nhân vật");
}

int Render::uiX(int x) const { return static_cast<int>(std::lround(uiOffsetX_+x*uiScale_)); }
int Render::uiY(int y) const { return static_cast<int>(std::lround(uiOffsetY_+y*uiScale_)); }
int Render::uiBox(int x,int y,int x2,int y2,unsigned int color,int fill)
{ return DrawBox(uiX(x),uiY(y),uiX(x2),uiY(y2),color,fill); }
int Render::uiLine(int x,int y,int x2,int y2,unsigned int color)
{ return DrawLine(uiX(x),uiY(y),uiX(x2),uiY(y2),color,std::max(1,static_cast<int>(std::lround(uiScale_)))); }
int Render::uiCircle(int x,int y,int radius,unsigned int color,int fill)
{ return DrawCircle(uiX(x),uiY(y),static_cast<int>(std::lround(radius*uiScale_)),color,fill); }
int Render::uiRoundRect(int x,int y,int x2,int y2,int rx,int ry,unsigned int color,int fill)
{ return DrawRoundRect(uiX(x),uiY(y),uiX(x2),uiY(y2),static_cast<int>(std::lround(rx*uiScale_)),static_cast<int>(std::lround(ry*uiScale_)),color,fill); }

void Render::uiPanel(int x,int y,int width,int height,int color)
{
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Nền đặc dễ đọc của thẻ");
    check(uiRoundRect(x,y,x+width,y+height,Config::Ui::RADIUS,Config::Ui::RADIUS,hexColor(color),TRUE),L"Thẻ giao diện");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục hòa trộn giao diện");
}

void Render::uiText(int x,int y,const wchar_t* value,int font,int color,int maxWidth)
{
    value=gameString(value);
    if(gameUi_ && !gameJapanese_)
    {
        if(font==fontJapaneseHud_)font=fontHud_;
        else if(font==fontJapaneseCaption_)font=fontCaption_;
        else if(font==fontJapaneseMsg_)font=fontMsg_;
        else if(font==fontJapaneseTitle_)font=fontMetric_;
    }
    wchar_t clipped[192];const wchar_t* shown=value;
    if(maxWidth>0)
    {
        const int width=GetDrawStringWidthToHandle(value,static_cast<int>(std::wcslen(value)),font);
        check(width,L"Đo chữ giao diện");
        if(width>maxWidth*uiScale_)
        {
            wcsncpy_s(clipped,value,_TRUNCATE);size_t length=std::wcslen(clipped);
            while(length>1)
            {
                clipped[--length]=L'…';clipped[length+1]=0;
                const int measured=GetDrawStringWidthToHandle(clipped,static_cast<int>(length+1),font);
                check(measured,L"Đo chữ rút gọn");if(measured<=maxWidth*uiScale_)break;
            }
            shown=clipped;
        }
    }
    check(DrawStringToHandle(uiX(x),uiY(y),shown,hexColor(color),font),L"Chữ giao diện");
}

void Render::uiKey(int x,int y,int width,const wchar_t* value)
{
    check(uiRoundRect(x,y,x+width,y+25,5,5,hexColor(Config::Ui::HOVER),TRUE),L"Nền phím gợi ý");
    check(uiRoundRect(x,y,x+width,y+25,5,5,hexColor(Config::Ui::BORDER),FALSE),L"Viền phím gợi ý");
    const int size=GetDrawStringWidthToHandle(value,static_cast<int>(std::wcslen(value)),fontCaption_);
    check(size,L"Đo nhãn phím");uiText(x+std::max(0,(width-static_cast<int>(size/uiScale_))/2),y+4,value,fontCaption_);
}

void Render::setGameJapanese(bool enabled)
{
    const bool changed=gameJapanese_!=enabled;
    gameJapanese_=enabled;gameUi_=true;gameText_.setJapanese(enabled);
    if(changed && fontHud_>=0)
    {
        fontFace_=enabled?Config::FONT_FACE:Config::STUDIO_FONT_FACE;
        rebuildFonts();
    }
}

void Render::drawLanguageSelector(bool cursorFree)
{
    using namespace Config::Ui;
    if(!cursorFree)
    {
        uiText(LANGUAGE_X-38,LANGUAGE_Y+9,L"Ctrl",fontCaption_,MUTED,36);
    }
    constexpr std::array labels{L"日本語",L"Tiếng Việt"};
    for(size_t i=0;i<labels.size();++i)
    {
        const int left=LANGUAGE_X+static_cast<int>(i)*(LANGUAGE_W+8);
        const bool selected=gameJapanese_?(i==0):(i==1);
        check(uiRoundRect(left,LANGUAGE_Y,left+LANGUAGE_W,LANGUAGE_Y+LANGUAGE_H,7,7,hexColor(SURFACE),TRUE),L"Nút ngôn ngữ");
        if(selected)check(uiRoundRect(left,LANGUAGE_Y,left+LANGUAGE_W,LANGUAGE_Y+LANGUAGE_H,7,7,hexColor(GOLD),FALSE),L"Ngôn ngữ đang chọn");
        const int font=i==0?fontJapaneseHud_:fontVietnamese_;
        // Tên ngôn ngữ luôn giữ dạng bản địa.
        check(DrawStringToHandle(uiX(left+16),uiY(LANGUAGE_Y+8),labels[i],hexColor(selected?GOLD:TEXT),font),L"Tên ngôn ngữ");
    }
}

void Render::drawDeveloperPanel(const DeveloperMode& mode,const Player& player,const CloudField& clouds,int state)
{
    const int x=Config::DEV_PANEL_X,y=Config::DEV_PANEL_Y,w=Config::DEV_PANEL_W;
    uiPanel(x,y,w,628);
    uiText(x+24,y+14,L"デバッグメニュー",fontMsg_,Config::Ui::TEXT,w-100);
    uiText(x+24,y+48,L"パネル表示中は停止 · Esc / F1で戻る",fontCaption_,Config::Ui::MUTED,w-100);
    const int closeX=x+w-56;
    check(uiRoundRect(closeX,y+12,closeX+40,y+48,8,8,hexColor(Config::Ui::SURFACE),TRUE),L"Đóng bảng thử");
    check(uiLine(closeX+12,y+22,closeX+28,y+38,hexColor(Config::Ui::TEXT)),L"Nét đóng bảng");
    check(uiLine(closeX+28,y+22,closeX+12,y+38,hexColor(Config::Ui::TEXT)),L"Nét đóng bảng");
    constexpr std::array tabs{L"環境",L"イベント",L"テスト",L"表示"};
    for(int i=0;i<Config::DEV_TAB_COUNT;++i)
    {
        const int left=x+i*(w/Config::DEV_TAB_COUNT),top=Config::DEV_TAB_Y;
        check(uiRoundRect(left+8,top,left+w/Config::DEV_TAB_COUNT-8,top+Config::DEV_TAB_H,7,7,hexColor(i==mode.tab()?Config::Ui::HOVER:Config::Ui::SURFACE),TRUE),L"Thẻ bảng thử");
        uiText(left+20,top+9,tabs[i],fontMsgSmall_,i==mode.tab()?Config::Ui::GOLD:Config::Ui::TEXT,w/Config::DEV_TAB_COUNT-32);
    }
    auto control=[&](int left,int top,int width,const wchar_t* label,bool highlight)
    {
        check(uiRoundRect(left,top+2,left+width,top+Config::DEV_ROW_H-2,5,5,hexColor(Config::Ui::HOVER),TRUE),L"Điều khiển bảng thử");
        if(highlight)check(uiRoundRect(left,top+2,left+width,top+Config::DEV_ROW_H-2,5,5,hexColor(Config::Ui::GOLD),FALSE),L"Focus điều khiển");
        uiText(left+10,top+7,label,fontMsgSmall_,highlight?Config::Ui::GOLD:Config::Ui::TEXT,width-12);
    };
    for(int i=0;i<mode.rowCount();++i)
    {
        const auto row=mode.row(i);const int top=Config::DEV_ROW_Y+i*Config::DEV_ROW_H;
        const bool focus=i==mode.focusedRow(),hover=i==mode.hoveredRow();
        const bool button=row.kind==DeveloperMode::Kind::Button;
        const bool primary=row.item==DeveloperMode::Item::Teleport || row.item==DeveloperMode::Item::ButterflyPreset;
        const int fill=primary?Config::Ui::GOLD_DARK:hover?Config::Ui::HOVER:Config::Ui::SURFACE;
        check(uiRoundRect(x+16,top+1,x+w-16,top+Config::DEV_ROW_H-2,5,5,hexColor(fill),TRUE),L"Hàng tương tác");
        if(focus)check(uiBox(x+16,top+8,x+19,top+Config::DEV_ROW_H-9,hexColor(Config::Ui::GOLD),TRUE),L"Hàng được chọn");
        uiText(x+30,top+7,row.label,fontMsgSmall_,primary?Config::Ui::GOLD:Config::Ui::TEXT,button?w-100:Config::DEV_TRACK_X-x-48);
        const float value=mode.value(row.item);
        if(row.kind==DeveloperMode::Kind::Toggle)
            control(Config::DEV_TRACK_X+160,top,140,value>0?L"オン":L"オフ",value>0);
        else if(row.kind==DeveloperMode::Kind::Choice)
        {
            wchar_t label[64];
            swprintf_s(label,gameString(L"%d〜%d段で表示"),mode.settings().firstStair,mode.settings().lastStair);
            control(Config::DEV_TRACK_X,top,Config::DEV_TRACK_W,mode.settings().region==0?label:mode.regionLabel(),focus);
        }
        else if(row.kind==DeveloperMode::Kind::Slider)
        {
            control(Config::DEV_TRACK_X,top,34,L"−",false);
            control(Config::DEV_PLUS_X,top,34,L"+",false);
            wchar_t label[48];
            if(row.item==DeveloperMode::Item::Hour)swprintf_s(label,L"%.2f",static_cast<double>(value));
            else swprintf_s(label,L"%.5g",static_cast<double>(value));
            control(Config::DEV_VALUE_X,top,Config::DEV_VALUE_W,mode.editingRow()==i?L"":label,mode.editingRow()==i || focus);
            if(mode.editingRow()==i && mode.entryHandle()>=0)
            {
                check(SetKeyInputStringFont(fontMsgSmall_),L"Font ô nhập debug");
                check(SetKeyInputDrawArea(uiX(Config::DEV_VALUE_X+5),uiY(top+3),uiX(Config::DEV_VALUE_X+Config::DEV_VALUE_W-3),uiY(top+Config::DEV_ROW_H-3),mode.entryHandle()),L"Vùng nhập số");
                check(DrawKeyInputString(uiX(Config::DEV_VALUE_X+6),uiY(top+7),mode.entryHandle(),TRUE),L"Số đang nhập");
                check(SetKeyInputStringFont(-1),L"Khôi phục font nhập");
            }
            const int trackY=top+17;
            check(uiBox(Config::DEV_SLIDER_X,trackY,Config::DEV_SLIDER_X+Config::DEV_SLIDER_W,trackY+3,hexColor(Config::Ui::BORDER),TRUE),L"Thanh kéo debug");
            const int knob=Config::DEV_SLIDER_X+static_cast<int>((value-row.min)/(row.max-row.min)*Config::DEV_SLIDER_W);
            check(uiBox(Config::DEV_SLIDER_X,trackY,knob,trackY+3,hexColor(Config::Ui::GOLD),TRUE),L"Giá trị thanh kéo");
            check(uiCircle(knob,trackY+1,6,hexColor(Config::Ui::GOLD),TRUE),L"Núm kéo debug");
        }
        else uiText(x+w-48,top+5,L"›",fontHud_,Config::Ui::GOLD);
    }
    if(mode.tab()==3)
    {
        wchar_t stats[96];swprintf_s(stats,gameString(L"%.0f FPS · 3D %d×%d"),GetFPS(),sceneWidth(),sceneHeight());
        uiText(x+30,326,stats,fontHud_,Config::Ui::GOLD,w-60);
        uiText(x+30,360,gpuLabel_,fontMsgSmall_,Config::Ui::TEXT,w-60);
        const wchar_t* states[]={L"待機",L"プレイ中",L"ゲームオーバー",L"クリア"};
        swprintf_s(stats,gameString(L"%s · %d段目 · %.1f秒"),gameString(states[std::clamp(state,0,3)]),player.courseCloud()+1,clouds.time());
        uiText(x+30,398,stats,fontMsgSmall_,Config::Ui::MUTED,w-60);
    }
    check(uiLine(x+24,578,x+w-24,578,hexColor(Config::Ui::BORDER)),L"Phân cách trợ giúp");
    uiText(x+24,588,mode.feedback(),fontMsgSmall_,Config::Ui::GOLD,w-48);
    uiText(x+24,616,mode.editingRow()>=0?L"Enterで確定 · Escで取消":L"− / +で調整 · 数値をクリックして入力 · Tabでタブ切替",fontCaption_,Config::Ui::TEXT,w-48);
}

void Render::formatGpuName(const wchar_t* description, wchar_t* out, size_t outSize)
{
    if (out == nullptr || outSize == 0)
    {
        return;
    }
    wcsncpy_s(out, outSize, L"GPU", _TRUNCATE);
    if (description == nullptr || description[0] == L'\0')
    {
        return;
    }

    // Gỡ ký hiệu nhãn hiệu và gộp khoảng trắng để tên GPU mọi hãng đều gọn trên HUD.
    wchar_t clean[128]{};
    size_t w = 0;
    for (size_t i = 0; description[i] != L'\0' && w + 1 < std::size(clean);)
    {
        if (std::wcsncmp(&description[i], L"(R)", 3) == 0) { i += 3; continue; }
        if (std::wcsncmp(&description[i], L"(TM)", 4) == 0 || std::wcsncmp(&description[i], L"(tm)", 4) == 0) { i += 4; continue; }
        const wchar_t ch = description[i++];
        if (ch == L' ' && (w == 0 || clean[w - 1] == L' ')) continue;
        clean[w++] = ch;
    }
    while (w > 0 && clean[w - 1] == L' ') --w;
    clean[w] = L'\0';

    const wchar_t* rtxOrGtx = std::wcsstr(clean, L"RTX ");
    if (rtxOrGtx == nullptr) rtxOrGtx = std::wcsstr(clean, L"GTX ");
    if (rtxOrGtx != nullptr)
    {
        wchar_t shortNv[32]{};
        size_t pos = 0;
        int tokens = 0;
        for (size_t i = 0; rtxOrGtx[i] != L'\0' && pos + 1 < std::size(shortNv); ++i)
        {
            if (rtxOrGtx[i] == L' ')
            {
                ++tokens;
                if (tokens == 2)
                {
                    const wchar_t* suffix = &rtxOrGtx[i + 1];
                    if (std::wcsncmp(suffix, L"Ti", 2) == 0 && (suffix[2] == L'\0' || suffix[2] == L' '))
                    {
                        shortNv[pos] = L'\0';
                        wcscat_s(shortNv, L" Ti");
                        pos = std::wcslen(shortNv);
                    }
                    else if ((std::wcsncmp(suffix, L"SUPER", 5) == 0 || std::wcsncmp(suffix, L"Super", 5) == 0) &&
                             (suffix[5] == L'\0' || suffix[5] == L' '))
                    {
                        shortNv[pos] = L'\0';
                        wcscat_s(shortNv, L" Super");
                        pos = std::wcslen(shortNv);
                    }
                    break;
                }
            }
            shortNv[pos++] = rtxOrGtx[i];
        }
        shortNv[pos] = L'\0';
        wcsncpy_s(out, outSize, shortNv, _TRUNCATE);
        return;
    }

    const wchar_t* start = clean;
    if (std::wcsncmp(start, L"NVIDIA ", 7) == 0) start += 7;
    else if (std::wcsncmp(start, L"AMD Radeon", 10) == 0 && std::wcscmp(start, L"AMD Radeon Graphics") != 0) start += 4;
    else if (std::wcsncmp(start, L"ATI Radeon", 10) == 0) start += 4;

    wchar_t trimmed[128]{};
    wcsncpy_s(trimmed, start, _TRUNCATE);
    auto replaceOnce = [](wchar_t* buf, size_t cap, const wchar_t* from, const wchar_t* to) {
        wchar_t* hit = std::wcsstr(buf, from);
        if (hit == nullptr) return;
        wchar_t tail[128]{};
        wcsncpy_s(tail, hit + std::wcslen(from), _TRUNCATE);
        *hit = L'\0';
        wcscat_s(buf, cap, to);
        wcscat_s(buf, cap, tail);
    };
    replaceOnce(trimmed, std::size(trimmed), L"UHD Graphics", L"UHD");
    replaceOnce(trimmed, std::size(trimmed), L"HD Graphics", L"HD");

    for (const wchar_t* suffix : { L" Laptop GPU", L" Graphics", L" Series" })
    {
        const size_t len = std::wcslen(trimmed);
        const size_t slen = std::wcslen(suffix);
        if (len > slen && std::wcscmp(trimmed + len - slen, suffix) == 0)
        {
            trimmed[len - slen] = L'\0';
        }
    }
    if (trimmed[0] != L'\0')
    {
        wcsncpy_s(out, outSize, trimmed, std::min<size_t>(20, outSize - 1));
    }
}

void Render::detectGpuLabel()
{
    wcscpy_s(gpuLabel_, L"GPU");
    IDXGIFactory1* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))))
    {
        return;
    }
    const LUID active = GetUseDirect3D11AdapterLUID();
    for (UINT index = 0;; ++index)
    {
        IDXGIAdapter1* adapter = nullptr;
        if (factory->EnumAdapters1(index, &adapter) != S_OK) break;
        DXGI_ADAPTER_DESC1 desc{};
        const HRESULT hr = adapter->GetDesc1(&desc);
        adapter->Release();
        if (SUCCEEDED(hr) && desc.AdapterLuid.LowPart == active.LowPart && desc.AdapterLuid.HighPart == active.HighPart)
        {
            formatGpuName(desc.Description, gpuLabel_, std::size(gpuLabel_));
            sceneMsaa_=desc.DedicatedVideoMemory<Config::DISCRETE_VRAM_THRESHOLD_BYTES?Config::MSAA_SAMPLES_LOW_VRAM:Config::MSAA_SAMPLES;
            break;
        }
    }
    factory->Release();
}

void Render::initOpeningScene()
{
    openingScene_=std::make_unique<OpeningScene>();
    openingScene_->logoGraph=LoadGraph(Config::Opening::LOGO_IMAGE_PATH);
    check(openingScene_->logoGraph,L"Nạp ảnh studio");
    openingScene_->gameTitleGraph=LoadGraph(Config::Opening::GAME_TITLE_IMAGE_PATH);
    check(openingScene_->gameTitleGraph,L"Nạp ảnh tên game");
    for(size_t i=0;i<openingScene_->panels.size();++i)
    {
        auto& panel=openingScene_->panels[i];
        panel.graph=LoadGraph(Config::Opening::STORY_PANELS[i].path);
        check(panel.graph,L"Nạp khung truyện mở đầu");
        if(panel.graph>=0)check(GetGraphSize(panel.graph,&panel.width,&panel.height),L"Kích thước khung truyện");
    }
}

void Render::drawGameTitleArt(int x,int y,int width,int height,int alpha)
{
    if(!openingScene_ || openingScene_->gameTitleGraph<0 || alpha<=0)return;
    const int previous=GetDrawMode();
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,std::clamp(alpha,0,255)),L"Độ mờ ảnh tên game");
    check(SetDrawMode(DX_DRAWMODE_NEAREST),L"Giữ nét pixel của ảnh tên game");
    check(DrawExtendGraph(uiX(x),uiY(y),uiX(x+width),uiY(y+height),openingScene_->gameTitleGraph,TRUE),L"Vẽ ảnh tên game");
    if(previous>=0)check(SetDrawMode(previous),L"Khôi phục lọc sau ảnh tên game");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục hòa trộn sau ảnh tên game");
}

void Render::drawOpeningVeil(float alpha)
{
    const int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    if (a <= 0) return;
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA, a), L"Hòa trộn màn chuyển cảnh");
    check(DrawBox(0, 0, renderWidth_, renderHeight_, GetColor(0, 0, 0), TRUE), L"Màn chuyển cảnh mở đầu");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0), L"Khôi phục hòa trộn sau màn chuyển");
}

void Render::drawStory(float elapsed,bool reducedMotion)
{
    using namespace Config::Opening;
    check(DrawBox(0,0,renderWidth_,renderHeight_,hexColor(STORY_PAPER),TRUE),L"Giấy nền truyện mở đầu");
    const int current=storyIndex(elapsed);
    auto smooth=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);};
    const float local=elapsed-storyStart(current),mix=smooth(local/STORY_TRANSITION);
    auto panel=[&](int index,float time,float opacity)
    {
        const auto& art=openingScene_->panels[index];const auto& shot=STORY_PANELS[index];
        if(art.graph<0 || art.width<=0 || art.height<=0 || opacity<=0)return;
        const float progress=reducedMotion?0.f:smooth(time/shot.duration);
        const float fit=std::min(static_cast<float>(STORY_W)/art.width,static_cast<float>(STORY_H)/art.height);
        const int width=static_cast<int>(art.width*fit*(1+progress*STORY_ZOOM));
        const int height=static_cast<int>(art.height*fit*(1+progress*STORY_ZOOM));
        const int x=(Config::WINDOW_W-width)/2+static_cast<int>(shot.panX*(progress-.5f)*STORY_PAN);
        const int y=STORY_Y+(STORY_H-height)/2+static_cast<int>(shot.panY*(progress-.5f)*STORY_PAN);
        check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,static_cast<int>(opacity*255)),L"Độ mờ khung truyện");
        check(DrawExtendGraph(uiX(x),uiY(y),uiX(x+width),uiY(y+height),art.graph,TRUE),L"Khung truyện trôi và phóng nhẹ");
    };
    const int previousMode=GetDrawMode();check(SetDrawMode(DX_DRAWMODE_BILINEAR),L"Lọc khung truyện");
    if(current>0 && mix<1)panel(current-1,STORY_PANELS[current-1].duration,1-mix);
    panel(current,local,mix);
    if(previousMode>=0)check(SetDrawMode(previousMode),L"Khôi phục lọc sau truyện");
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,static_cast<int>(mix*255)),L"Độ mờ lời kể");
    const auto text=gameString(STORY_PANELS[current].caption);
    const int width=GetDrawStringWidthToHandle(text,static_cast<int>(std::wcslen(text)),fontMsg_);
    check(width,L"Căn giữa lời kể");
    uiText((Config::WINDOW_W-static_cast<int>(std::max(0,width)/uiScale_))/2,STORY_CAPTION_Y,text,fontMsg_,STORY_INK,STORY_W);
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục sau lời kể");
    uiText(STORY_X,24,L"プロローグ",fontHud_,STORY_MUTED);
    uiText(STORY_X,676,L"Space / 左クリック：次へ · Esc：スキップ",fontCaption_,STORY_MUTED);
    wchar_t number[24];swprintf_s(number,L"%02d / %02d",current+1,static_cast<int>(STORY_PANELS.size()));
    uiText(Config::WINDOW_W-STORY_X-88,676,number,fontCaption_,STORY_MUTED,88);
    if(elapsed<STORY_TRANSITION)drawOpeningVeil(1-smooth(elapsed/STORY_TRANSITION));
    if(elapsed>STORY_SECONDS-STORY_TRANSITION)drawOpeningVeil(smooth((elapsed-STORY_SECONDS+STORY_TRANSITION)/STORY_TRANSITION));
}

void Render::drawOpening(const OpeningView& view,bool reducedMotion)
{
    if(!openingScene_)return;
    auto smoothstep=[](float e0,float e1,float x) {
        const float t=std::clamp((x-e0)/std::max(0.0001f,e1-e0),0.0f,1.0f);
        return t*t*(3.0f-2.0f*t);
    };
    auto envelope=[&](float t,float duration) {
        return std::min(smoothstep(0.0f,0.45f,t),1.0f-smoothstep(duration-0.45f,duration,t));
    };
    check(SetUseZBufferFlag(FALSE),L"Tắt Z-buffer màn mở đầu");
    check(SetWriteZBufferFlag(FALSE),L"Tắt ghi Z-buffer màn mở đầu");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Tắt hòa trộn trước nền mở đầu");
    check(DrawBox(0,0,renderWidth_,renderHeight_,GetColor(0,0,0),TRUE),L"Nền đen mở đầu");
    if(view.stage==OpeningStage::Title)
    {
        const wchar_t* title=gameString(Config::GAME_TITLE);
        const int titleFont=gameJapanese_?fontJapaneseTitle_:fontMetric_;
        const int width=GetDrawStringWidthToHandle(title,static_cast<int>(std::wcslen(title)),titleFont);
        check(width,L"Đo tên game trên menu");
        uiText((Config::WINDOW_W-static_cast<int>(std::max(0,width)/uiScale_))/2,
            Config::Opening::TITLE_NAME_Y,title,titleFont,0xe8def4);
        const int bx = Config::Opening::BTN_X, bw = Config::Opening::BTN_W;
        // Nút chính: Bắt đầu hành trình.
        {
            const int by = Config::Opening::START_BTN_Y, bh = Config::Opening::START_BTN_H;
            const bool hovered = view.hover == 0, focused = view.focus == 0;
            check(uiRoundRect(bx, by, bx + bw, by + bh, 6, 6, hexColor(hovered ? 0x51405a : 0x383044), TRUE), L"Nền nút bắt đầu");
            check(uiRoundRect(bx, by, bx + bw, by + bh, 6, 6, hexColor(hovered ? 0xe7c98b : 0xaa8a59), FALSE), L"Viền nút bắt đầu");
            if (focused) check(uiRoundRect(bx - 3, by - 3, bx + bw + 3, by + bh + 3, 8, 8, hexColor(0xfff0bd), FALSE), L"Focus nút bắt đầu");
            const wchar_t* label = gameString(L"旅をはじめる");
            const int lw = GetDrawStringWidthToHandle(label, static_cast<int>(std::wcslen(label)), fontHud_);
            uiText(bx + std::max(0, (bw - static_cast<int>(lw / uiScale_)) / 2), by + 16, label, fontHud_, 0xf7ead3);
        }
        // Một hành trình duy nhất; bảng thử chỉ mở bằng F1 sau khi bắt đầu.
        {
            const int by = Config::Opening::QUIT_BTN_Y, bh = Config::Opening::QUIT_BTN_H;
            const bool hovered = view.hover == 1, focused = view.focus == 1;
            if (hovered || focused)
            {
                check(uiRoundRect(bx, by, bx + bw, by + bh, 6, 6, hexColor(hovered ? 0x2e263c : 0x211b2d), TRUE), L"Nền nút thoát");
            }
            check(uiRoundRect(bx, by, bx + bw, by + bh, 6, 6, hexColor(hovered ? 0x8d96b0 : 0x4b536b), FALSE), L"Viền nút thoát");
            if (focused) check(uiRoundRect(bx - 3, by - 3, bx + bw + 3, by + bh + 3, 8, 8, hexColor(0xfff0bd), FALSE), L"Focus nút thoát");
            const wchar_t* label = gameString(L"ゲームを終了");
            const int lw = GetDrawStringWidthToHandle(label, static_cast<int>(std::wcslen(label)), fontMsgSmall_);
            uiText(bx + std::max(0, (bw - static_cast<int>(lw / uiScale_)) / 2), by + 10, label, fontMsgSmall_, hovered ? 0xe7ecf7 : 0xb6bfd5);
        }
    }
    else if(view.stage==OpeningStage::Logo)
    {
        const int alpha=static_cast<int>(envelope(view.elapsed,Config::Opening::LOGO_SECONDS)*255.0f);
        if(openingScene_->logoGraph>=0 && alpha>0)
        {
            const int previous=GetDrawMode();
            check(SetDrawMode(DX_DRAWMODE_BILINEAR),L"Lọc ảnh studio");
            check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,alpha),L"Độ mờ ảnh studio");
            check(DrawExtendGraph(uiX(Config::Opening::STUDIO_ART_X),uiY(Config::Opening::STUDIO_ART_Y),
                uiX(Config::Opening::STUDIO_ART_X+Config::Opening::STUDIO_ART_W),
                uiY(Config::Opening::STUDIO_ART_Y+Config::Opening::STUDIO_ART_H),
                openingScene_->logoGraph,TRUE),L"Ảnh studio giữa màn hình");
            if(previous>=0)check(SetDrawMode(previous),L"Khôi phục lọc sau ảnh studio");
            check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục hòa trộn sau ảnh studio");
        }
    }
    else if(view.stage==OpeningStage::GameTitle)
    {
        const int alpha=static_cast<int>(envelope(view.elapsed,Config::Opening::GAME_TITLE_SECONDS)*255.0f);
        drawGameTitleArt(Config::Opening::INTRO_ART_X,Config::Opening::INTRO_ART_Y,
            Config::Opening::INTRO_ART_W,Config::Opening::INTRO_ART_H,alpha);
    }
    else if(view.stage==OpeningStage::Story)drawStory(view.elapsed,reducedMotion);
    else if(view.stage==OpeningStage::VeilOut)
    {
        drawOpeningVeil(std::clamp(view.elapsed/Config::Opening::VEIL_OUT_SECONDS,0.0f,1.0f));
    }
    if(!ready() && (view.stage==OpeningStage::Title || view.stage==OpeningStage::VeilOut))
    {
        const int x=440,y=640;
        uiText(x,y,loadingLabel(),fontCaption_,Config::Ui::MUTED,400);
        check(uiBox(x,y+28,x+400,y+32,hexColor(Config::Ui::BORDER),TRUE),L"Rãnh tiến độ tải");
        check(uiBox(x,y+28,x+static_cast<int>(400*loadingProgress()),y+32,hexColor(Config::Ui::GOLD),TRUE),L"Tiến độ tải tài nguyên");
    }
    check(SetUseZBuffer3D(TRUE),L"Khôi phục Z-buffer sau màn mở đầu");
    check(SetWriteZBuffer3D(TRUE),L"Khôi phục ghi Z-buffer sau màn mở đầu");
}

void Render::drawTutorial(float elapsed,bool reducedMotion,Config::Tutorial::Lesson lesson,float lessonElapsed)
{
    using namespace Config::Tutorial;
    const bool intro=elapsed<INTRO_SECONDS;
    if(lesson==Lesson::None && !intro)return;
    float blend=std::clamp((elapsed-TITLE_HOLD)/TITLE_FLIGHT,0.f,1.f);
    blend=blend*blend*(3-2*blend);
    if(reducedMotion)blend=elapsed>=TITLE_HOLD?1.f:0.f;
    const int x=PANEL_X,y=PANEL_Y,w=PANEL_W;
    const float visibility=intro?blend:std::clamp((holdSeconds(lesson)+FADE_SECONDS-lessonElapsed)/FADE_SECONDS,0.f,1.f);
    const int alpha=static_cast<int>(255*visibility);
    const bool controls=intro || lesson==Lesson::Controls;
    if(alpha>0)
    {
        check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,alpha),L"Độ mờ hướng dẫn theo chặng");
        check(uiRoundRect(x,y,x+w,y+(controls?PANEL_H:LESSON_H),Config::Ui::RADIUS,Config::Ui::RADIUS,hexColor(Config::Ui::PANEL),TRUE),L"Thẻ hướng dẫn theo chặng");
    }
    if(alpha>0 && controls)
    {
        auto key=[&](int left,int top,int width,const wchar_t* label)
        {
            check(uiRoundRect(left,top,left+width,top+KEY_SIZE,7,7,hexColor(Config::Ui::HOVER),TRUE),L"Phím hướng dẫn lớn");
            check(uiRoundRect(left,top,left+width,top+KEY_SIZE,7,7,hexColor(Config::Ui::BORDER),FALSE),L"Viền phím hướng dẫn");
            const int pixels=GetDrawStringWidthToHandle(label,static_cast<int>(std::wcslen(label)),fontMsg_);
            check(pixels,L"Căn chữ trên phím");
            uiText(left+(width-static_cast<int>(pixels/uiScale_))/2,top+5,label,fontMsg_,Config::Ui::TEXT,width);
        };
        key(x+64,y+58,KEY_SIZE,L"W");
        key(x+16,y+106,KEY_SIZE,L"A");key(x+64,y+106,KEY_SIZE,L"S");key(x+112,y+106,KEY_SIZE,L"D");
        uiText(x+194,y+93,L"移動",fontMsg_,Config::Ui::TEXT,w-210);
        key(x+16,y+170,140,L"Space");
        uiText(x+194,y+175,L"ジャンプ",fontMsg_,Config::Ui::TEXT,w-210);
        uiText(x+16,y+228,L"マウスで見回して、次の雲へ。",fontHud_,Config::Ui::GOLD,w-32);
        uiText(x+16,y+258,L"Spaceを離してもう一度押すと二段ジャンプ。",fontMsgSmall_,Config::Ui::MUTED,w-32);
    }
    else if(alpha>0)
    {
        const int kind=static_cast<int>(lesson)-static_cast<int>(Lesson::Normal);
        const wchar_t* titles[]={L"白い雲",L"水色の雲",L"灰黒い雲",L"ピンクの雲"};
        const wchar_t* first[]={L"白い雲は動かず、消えません。",L"水色の雲は行ったり来たりします。",L"灰黒い雲は着地すると消え始めます。",L"ピンクの雲は着地すると前へ弾みます。"};
        const wchar_t* second[]={L"ここで休んで、次の雲へ跳ぼう。",L"近づいたら乗り、次の足場へ。",L"消える前に、次の雲へ跳ぼう。",L"WASDで空中の着地点を調整しよう。"};
        const auto& tint=Config::CLOUD_KIND_TINT[kind];
        const auto color=GetColor(static_cast<int>(tint[0]*255),static_cast<int>(tint[1]*255),static_cast<int>(tint[2]*255));
        check(uiCircle(x+34,y+36,16,color,TRUE),L"Màu loại mây đang học");
        check(uiCircle(x+34,y+36,17,hexColor(Config::Ui::TEXT),FALSE),L"Viền mẫu màu mây");
        uiText(x+68,y+16,titles[kind],fontMsg_,Config::Ui::TEXT,w-84);
        uiText(x+16,y+78,first[kind],fontHud_,Config::Ui::TEXT,w-32);
        uiText(x+16,y+112,second[kind],fontHud_,Config::Ui::GOLD,w-32);
    }
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục sau thẻ hướng dẫn");
    if(!controls)return;
    const wchar_t* title=gameString(L"チュートリアル");
    const int font=gameJapanese_?fontJapaneseTitle_:fontMetric_;
    const int width=GetDrawStringWidthToHandle(title,static_cast<int>(std::wcslen(title)),font);
    check(width,L"Độ rộng tiêu đề hướng dẫn");
    const float scale=1.25f+(.5f-1.25f)*blend;
    const float left=(Config::WINDOW_W-width/uiScale_*1.25f)*.5f;
    const float tx=left+(x+16-left)*blend,ty=Config::WINDOW_H*.4f+(y+8-Config::WINDOW_H*.4f)*blend;
    if(blend<1)drawOpeningVeil((1-blend)*.2f);
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,intro?255:alpha),L"Độ mờ tiêu đề hướng dẫn");
    check(DrawExtendStringToHandle(uiX(static_cast<int>(tx)),uiY(static_cast<int>(ty)),scale,scale,title,hexColor(Config::Ui::GOLD),font),L"Tiêu đề bay vào hướng dẫn");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục sau tiêu đề hướng dẫn");
}

void Render::drawDreamWelcome(float elapsed)
{
    using namespace Config::Tutorial;
    if(elapsed<0 || elapsed>=WELCOME_SECONDS)return;
    float opacity=std::min(std::clamp(elapsed/WELCOME_FADE_IN,0.f,1.f),
        std::clamp((WELCOME_SECONDS-elapsed)/WELCOME_FADE_OUT,0.f,1.f));
    opacity=opacity*opacity*(3-2*opacity);
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,static_cast<int>(opacity*210)),L"Nền lời dẫn miền mơ");
    check(uiRoundRect(WELCOME_X,WELCOME_Y,WELCOME_X+WELCOME_W,WELCOME_Y+WELCOME_H,18,18,hexColor(Config::Ui::PANEL),TRUE),L"Lời dẫn không chặn gameplay");
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,static_cast<int>(opacity*255)),L"Chữ miền mơ hiện rồi mờ dần");
    auto centered=[&](const wchar_t* text,int y,int font,int color)
    {
        text=gameString(text);
        const int width=GetDrawStringWidthToHandle(text,static_cast<int>(std::wcslen(text)),font);
        check(width,L"Căn giữa lời dẫn miền mơ");
        uiText((Config::WINDOW_W-static_cast<int>(std::max(0,width)/uiScale_))/2,y,text,font,color,WELCOME_W-48);
    };
    centered(L"魔法は、あなたの想像力からしか",WELCOME_Y+34,fontMsg_,Config::Ui::TEXT);
    centered(L"生まれない。",WELCOME_Y+78,fontMsg_,Config::Ui::TEXT);
    centered(L"ドリームコアの地",WELCOME_Y+151,fontMsg_,Config::Ui::GOLD);
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục sau lời dẫn miền mơ");
}

void Render::drawGameplayCard(const Player& player,const CloudField& clouds,const LandingMarker&,int)
{
    const int support=player.supportingCloud();
    if(!player.grounded() || support<0)return;
    wchar_t text[160]{};
    int color=Config::Ui::TEXT;
    if(support<Config::STAIR_COUNT && Config::stepProfile(support+1).collapseSeconds>0)
    {
        swprintf_s(text,gameString(L"雲が消えるまで %.1f秒"),clouds.at(support).timeRemaining(clouds.renderTime()));
        color=Config::Ui::WARNING;
    }
    else if(support==Config::REST_ISLAND_ID)
    {
        const auto base=clouds.cloudPosition(support),p=player.position();
        if(std::hypot(p.x-base.x-Config::REST_BENCH_X,p.z-base.z-Config::REST_BENCH_Z)>=Config::REST_NOTE_RADIUS)return;
        wcscpy_s(text,gameString(L"手記 · 誰かが空飛ぶ薬を探していた。"));
    }
    else return;
    uiPanel(Config::Ui::SAFE,Config::WINDOW_H-88,560,54);
    uiText(Config::Ui::SAFE+16,Config::WINDOW_H-72,text,fontHud_,color,528);
}

void Render::drawHud(int score,float,int checkpointId,int supportCloud,int direction)
{
    const int stair=std::clamp(supportCloud>=0?supportCloud:score,0,Config::STAIR_COUNT-1)+1;
    const int x=Config::Ui::SAFE,y=Config::Ui::SAFE;
    uiPanel(x,y,224,116);
    uiText(x+16,y+8,L"段数",fontMsgSmall_,Config::Ui::MUTED,92);
    wchar_t value[32];swprintf_s(value,gameString(L"%02d"),stair);
    uiText(x+13,y+23,value,fontMetric_,Config::Ui::TEXT,110);
    swprintf_s(value,gameString(L"/ %d"),Config::STAIR_COUNT);
    uiText(x+121,y+65,value,fontHud_,Config::Ui::MUTED,86);
    if(checkpointId>=0)
    {
        swprintf_s(value,gameString(L"復帰 %d段"),checkpointId+1);
        uiText(x+16,y+94,value,fontCaption_,Config::Ui::GOLD,192);
    }
    uiText(x+6,y+126,direction>0?L"前進 →":L"← 後退",fontHud_,Config::Ui::TEXT,210);
    if(stair==Config::Course::SHORTCUT_BANK)
    {
        uiPanel(x,y+162,336,46);
        uiText(x+12,y+173,L"水色の渡し雲 · 金色の近道",fontCaption_,Config::Ui::TEXT,312);
    }
}

void Render::drawCenterLines(const wchar_t* const* lines, const int* fonts, int lineCount, int centerY)
{
    constexpr int gap = 8;
    // Lỗi lấy cỡ chữ trả -1; coi như 0 để bố cục không bị lệch âm.
    auto fontSize = [this](int font) {
        const int size = GetFontSizeToHandle(font);
        check(size, L"GetFontSizeToHandle");
        return static_cast<int>(std::max(0, size)/uiScale_);
    };
    int total = 0;
    for (int i = 0; i < lineCount; ++i)
    {
        total += fontSize(fonts[i]) + (i > 0 ? gap : 0);
    }
    int y = centerY - total / 2;
    check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,118),L"Làm dịu nền thông báo");
    check(DrawBox(0,0,renderWidth_,renderHeight_,GetColor(0,0,0),TRUE),L"Nền thông báo");
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục nền thông báo");
    constexpr int width=704;const int left=(Config::WINDOW_W-width)/2;
    uiPanel(left,y-32,width,total+64,Config::Ui::PANEL);
    for (int i = 0; i < lineCount; ++i)
    {
        const int w = GetDrawStringWidthToHandle(gameString(lines[i]), static_cast<int>(std::wcslen(gameString(lines[i]))), fonts[i]);
        check(w, L"GetDrawStringWidthToHandle");
        uiText((Config::WINDOW_W-std::min(width-48,std::max(0,static_cast<int>(w/uiScale_))))/2,y,lines[i],fonts[i],i==0?Config::Ui::GOLD:Config::Ui::TEXT,width-48);
        y += fontSize(fonts[i]) + gap;
    }
}

void Render::drawStepSignals(const Player& player,const CloudField& clouds)
{
    check(SetUseLighting(FALSE),L"Tín hiệu các bậc");
    check(SetUseZBuffer3D(TRUE),L"Độ sâu viền mây");
    check(SetWriteZBuffer3D(FALSE),L"Viền không ghi đè độ sâu cảnh");
    const double sampleTime = clouds.renderTime();
    const auto eye=GetCameraPosition();
    const float fadeEnd=devSettings().fog?std::min(Config::STEP_SIGNAL_FADE_END,sceneFogEnd_):Config::STEP_SIGNAL_FADE_END;
    const float fadeStart=devSettings().fog?std::min(Config::STEP_SIGNAL_FADE_START,sceneFogStart_):Config::STEP_SIGNAL_FADE_START;
    for(int i=0;i<clouds.count();++i)
    {
        const auto& cloud=clouds.at(i);const auto p=cloud.positionAt(sampleTime);
        if(std::hypot(p.x-player.position().x,p.z-player.position().z)>Config::CLOUD_DRAW_DISTANCE || outsideView(p,Config::CLOUD_CULL_RADIUS))continue;
        const float distance=VSize(VSub(VGet(p.x,p.y,p.z),eye));
        const float visibility=std::clamp((fadeEnd-distance)/std::max(1.0f,fadeEnd-fadeStart),0.0f,1.0f);
        const int alpha=static_cast<int>(visibility*255);
        if(alpha==0)continue;
        check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,alpha),L"Làm mờ viền theo cự ly sương");
        const auto& profile=Config::stepProfile(cloud.id+1);const bool active=cloud.solidAt(sampleTime);
        const bool next=cloud.id==player.supportingCloud()+1;
        if(!active || Config::Course::spring(cloud.id+1) || (cloud.collapseStarted>=0 && profile.collapseSeconds>0) || profile.colorCycle || (next && profile.fades))
        {
            const int color=!active?Config::Ui::WARNING:
                profile.collapseSeconds>0?Config::Ui::WARNING:Config::Ui::LAVENDER;
            const auto& surface=clouds.surface(cloud.model);const auto& outline=surface.outline();
            for(size_t edge=0;edge<outline.size();++edge)
            {
                const auto a=outline[edge],b=outline[(edge+1)%outline.size()];
                const float height=cloud.id==Config::REST_ISLAND_ID?Config::REST_TOP:surface.surfaceHeight(a.x,a.z);
                const float other=cloud.id==Config::REST_ISLAND_ID?Config::REST_TOP:surface.surfaceHeight(b.x,b.z);
                check(DrawLine3D(VGet(p.x+a.x,p.y+height+Config::STEP_SIGNAL_OFFSET,p.z+a.z),VGet(p.x+b.x,p.y+other+Config::STEP_SIGNAL_OFFSET,p.z+b.z),hexColor(color)),L"Viền mây an toàn/cảnh báo");
            }
        }
    }
    check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Khôi phục độ trong sau viền");
    check(SetWriteZBuffer3D(TRUE),L"Khôi phục ghi độ sâu sau viền");
    const Vec3 goal=clouds.cloudPositionAt(Config::STAIR_COUNT-1, sampleTime);
    const auto gold=hexColor(Config::Ui::GOLD);
    check(DrawSphere3D(VGet(goal.x,goal.y+Config::GOAL_HEIGHT,goal.z),Config::GOAL_RADIUS,Config::GOAL_DIVISIONS,gold,gold,TRUE),L"Quả cầu đích trong cảnh 3D");
    check(SetUseLighting(TRUE),L"Khôi phục ánh sáng tín hiệu");
}

void Render::drawEncounter(const EnvironmentRegion& environment,const CloudField& clouds)
{
    if(!Config::Course::CORE_ATTACKS_ENABLED)return;
    const auto& attack=environment.encounter();
    if(attack.target<0 || attack.phase==EnvironmentRegion::Attack::Waiting)return;
    const double time=clouds.renderTime();
    Vec3 point=clouds.cloudPositionAt(attack.target,time);
    clouds.supportAtTime(attack.target,point.x,point.z,point.y,time);
    check(SetUseLighting(FALSE),L"Cảnh báo hiểm họa");
    check(SetWriteZBuffer3D(FALSE),L"Độ sâu dấu ngắm");
    const auto red=GetColor(255,88,96);
    const float radius=Config::Course::RING_RADIUS;
    for(int i=0;i<Config::ENV_RUNE_SEGMENTS;++i)
    {
        const float a=i*Config::FULL_TURN/Config::ENV_RUNE_SEGMENTS,b=(i+1)*Config::FULL_TURN/Config::ENV_RUNE_SEGMENTS;
        float ax=point.x+radius*std::cos(a),az=point.z+radius*std::sin(a),ay=point.y;
        float bx=point.x+radius*std::cos(b),bz=point.z+radius*std::sin(b),by=point.y;
        clouds.supportAtTime(attack.target,ax,az,ay,time);clouds.supportAtTime(attack.target,bx,bz,by,time);
        check(DrawLine3D(VGet(ax,ay+.15f,az),VGet(bx,by+.15f,bz),red),L"Vòng đỏ khóa mây");
    }
    check(DrawLine3D(VGet(point.x-radius,point.y+.25f,point.z),VGet(point.x+radius,point.y+.25f,point.z),red),L"Tâm dấu ngắm ngang");
    check(DrawLine3D(VGet(point.x,point.y+.25f,point.z-radius),VGet(point.x,point.y+.25f,point.z+radius),red),L"Tâm dấu ngắm dọc");
    if(!attack.ocean && attack.phase==EnvironmentRegion::Attack::Strike)
    {
        const auto anchor=clouds.cloudPositionAt(Config::MOTH_LAST_CLOUD_ID,0);
        const VECTOR eye=VGet(anchor.x+Config::Dream::WATCHER_SIDE,
            anchor.y+Config::Dream::WATCHER_HEIGHT+Config::Dream::WATCHER_BOB*static_cast<float>(std::sin(time*Config::Dream::WATCHER_RATE)),
            anchor.z+Config::Dream::WATCHER_DEPTH);
        check(SetCameraNearFar(Config::CAMERA_NEAR,Config::Dream::WATCHER_FAR),L"Tầm nhìn tia mắt");
        check(SetFogEnable(FALSE),L"Tia xuyên cảnh");
        check(DrawCylinder3D(eye,VGet(point.x,point.y+Config::Course::TARGET_LIFT,point.z),Config::Course::LASER_RADIUS,8,red,red,TRUE),L"Laser vào mây đã khóa");
        check(DrawSphere3D(VGet(point.x,point.y+Config::Course::TARGET_LIFT,point.z),Config::Course::IMPACT_RADIUS,8,red,red,TRUE),L"Điểm chạm laser");
        check(SetCameraNearFar(Config::CAMERA_NEAR,Config::CAMERA_FAR),L"Khôi phục camera sau laser");
        check(SetFogEnable(devSettings().fog?TRUE:FALSE),L"Khôi phục sương sau laser");
    }
    check(SetWriteZBuffer3D(TRUE),L"Khôi phục độ sâu sau đòn");
    check(SetUseLighting(TRUE),L"Khôi phục ánh sáng sau đòn");
}

void Render::drawNavigation(const Player& player, const CloudField& clouds)
{
    const double sampleTime = clouds.renderTime();
    const int id=player.courseCloud()+1;
    if(id>0 && id<clouds.count())
    {
        const Vec3 p=clouds.cloudPositionAt(id, sampleTime);
        const VECTOR screen=ConvWorldPosToScreenPos(VGet(p.x,p.y+Config::GOAL_HEIGHT,p.z));
        const int sx=static_cast<int>((screen.x-uiOffsetX_)/uiScale_),sy=static_cast<int>((screen.y-uiOffsetY_)/uiScale_);
        if(screen.z>0 && screen.z<1 && sx>=0 && sx<Config::WINDOW_W && sy>=0 && sy<Config::WINDOW_H)
        {
            const int left=std::clamp(sx+36,Config::Ui::SAFE,Config::WINDOW_W-108);
            const int top=std::clamp(sy-10,144,Config::WINDOW_H-160);
            const Vec3 actor=player.position();
            const VECTOR actorScreen=ConvWorldPosToScreenPos(VGet(actor.x,actor.y,actor.z));
            const float actorX=(actorScreen.x-uiOffsetX_)/uiScale_,actorY=(actorScreen.y-uiOffsetY_)/uiScale_;
            if(std::abs(left+42-actorX)>=90 || std::abs(top+17-actorY)>=150)
            {
                const bool solid = clouds.at(id).solidAt(sampleTime);
                wchar_t label[32];swprintf_s(label,gameString(solid?L"%d段目":L"非実体 · %d"),id+1);uiPanel(left,top,84,34);
                uiText(left+12,top+6,label,fontMsgSmall_,solid?Config::Ui::TEXT:Config::Ui::WARNING);
            }
        }
    }
}

void Render::drawWonMessage(bool canRestart)
{
    const wchar_t* lines[] = {L"雲の階段を渡りきった！", L"Spaceでもう一度"};
    const int fonts[] = {fontMsg_, fontMsgSmall_};
    drawCenterLines(lines, fonts, canRestart ? 2 : 1);
}

void Render::drawReadyMessage()
{
    const int x=(Config::WINDOW_W-704)/2,y=Config::WINDOW_H-192;
    uiPanel(x,y,704,168,Config::Ui::PANEL);
    uiText(x+28,y+20,Config::GAME_TITLE,fontJapaneseMsg_,Config::Ui::GOLD);
    uiText(x+28,y+58,L"50段の雲を渡る旅。5段ごとに復帰地点を記録。",fontMsgSmall_,Config::Ui::MUTED);
    uiKey(x+28,y+98,60,L"Space");uiText(x+102,y+102,L"旅をはじめる",fontHud_);
    uiText(x+400,y+102,L"WASD：移動 · マウス：視点",fontCaption_,Config::Ui::MUTED,276);
    uiText(x+28,y+139,L"Shift：加速 · Spaceをもう一度：二段ジャンプ",fontCaption_,Config::Ui::MUTED,648);
}

void Render::drawOverMessage(int score, bool canRestart,int checkpointId,const wchar_t* cause)
{
    wchar_t scoreLine[64];
    swprintf_s(scoreLine, gameString(L"%d / %d段まで到達"), score+1,Config::STAIR_COUNT);
    wchar_t retry[100];
    if(checkpointId>=0)swprintf_s(retry,gameString(L"Space / 左クリック · %d段目から再開"),checkpointId+1);
    else swprintf_s(retry,gameString(L"Space / 左クリック · 再挑戦"));
    const wchar_t* lines[] = {cause?cause:L"海に落ちてしまった",scoreLine,retry};
    const int fonts[] = { fontMsg_, fontMsgSmall_, fontMsgSmall_ };
    drawCenterLines(lines, fonts, canRestart ? 3 : 2);
}

void Render::drawPausedMessage()
{
    const wchar_t* lines[] = { L"一時停止", L"ウィンドウをクリックして再開" };
    const int fonts[] = { fontMsg_, fontMsgSmall_ };
    drawCenterLines(lines, fonts, 2);
}

void Render::drawPauseMenu(int focus,int hover)
{
    using namespace Config::PauseMenu;
    using namespace Config::Ui;
    drawOpeningVeil(static_cast<float>(SCRIM_ALPHA)/255.0f);
    uiPanel(X,Y,WIDTH,HEIGHT);

    const auto centered=[&](int y,const wchar_t* label,int font,int color)
    {
        label=gameString(label);
        const int width=GetDrawStringWidthToHandle(label,static_cast<int>(std::wcslen(label)),font);
        check(width,L"Đo chữ menu tạm dừng");
        uiText(X+(WIDTH-static_cast<int>(std::max(0,width)/uiScale_))/2,y,label,font,color,WIDTH-2*BUTTON_INSET);
    };
    centered(Y+23,L"一時停止",fontMsg_,TEXT);
    constexpr std::array<const wchar_t*,ITEM_COUNT> labels{L"旅を続ける",L"タイトルに戻る",L"ゲームを終了"};
    for(int item=0;item<ITEM_COUNT;++item)
    {
        const int top=buttonTop(item);
        const bool active=item==focus || item==hover;
        check(uiRoundRect(X+BUTTON_INSET,top,X+WIDTH-BUTTON_INSET,top+BUTTON_HEIGHT,RADIUS,RADIUS,
            hexColor(active?HOVER:SURFACE),TRUE),L"Nút menu tạm dừng");
        if(item==focus)check(uiRoundRect(X+BUTTON_INSET,top,X+WIDTH-BUTTON_INSET,top+BUTTON_HEIGHT,RADIUS,RADIUS,
            hexColor(LAVENDER),FALSE),L"Nút được chọn trong menu tạm dừng");
        centered(top+13,labels[item],fontHud_,TEXT);
    }
    centered(Y+278,L"Escで閉じる · Enterで決定",fontCaption_,MUTED);
}

void Render::applyOceanLighting()
{
    sceneFogStart_=Config::FOG_START+(Config::Dream::FOG_START-Config::FOG_START)*dreamAmount_;
    sceneFogEnd_=Config::FOG_END+(Config::Dream::FOG_END-Config::FOG_END)*dreamAmount_;
    if(!sceneLighting_)return;const float amount=oceanState_.amount;const float night=sceneLighting_->night;
    if(amount>0)
    {
        const auto& day=Config::Ocean::DAY_FOG;const auto& dark=Config::Ocean::NIGHT_FOG;
        auto mix=[amount](float a,float b){return a+(b-a)*amount;};
        auto& light=*sceneLighting_;const float depth=1-oceanState_.darkness;
        light.horizonSrgb={mix(light.horizonSrgb.x,(day[0]+(dark[0]-day[0])*night)*depth),mix(light.horizonSrgb.y,(day[1]+(dark[1]-day[1])*night)*depth),mix(light.horizonSrgb.z,(day[2]+(dark[2]-day[2])*night)*depth),1};
        const float ambient=(Config::Ocean::DAY_AMBIENT+(Config::Ocean::NIGHT_AMBIENT-Config::Ocean::DAY_AMBIENT)*night)*depth;
        light.ambient=GetColorF(mix(light.ambient.r,ambient*.65f),mix(light.ambient.g,ambient*.9f),mix(light.ambient.b,ambient),1);
        const float diffuse=depth*(1-night*(1-Config::Ocean::NIGHT_DIFFUSE));
        light.mainDiffuse=GetColorF(mix(light.mainDiffuse.r,.45f*diffuse),mix(light.mainDiffuse.g,.73f*diffuse),mix(light.mainDiffuse.b,.84f*diffuse),1);
        const auto moon=EnvironmentRegion::moonDirection(currentHour_);const float moonWeight=amount*night;
        light.lightDir=VNorm(VAdd(VScale(light.lightDir,1-moonWeight),VScale(VGet(-moon.x,-moon.y,-moon.z),moonWeight)));
        light.witchLight=GetColorF(mix(light.witchLight.r,.73f*depth),mix(light.witchLight.g,.90f*depth),mix(light.witchLight.b,.98f*depth),1);
        check(SetLightDirection(light.lightDir),L"Hướng trăng chiếu xuống miền nước");
        check(SetGlobalAmbientLight(light.ambient),L"Ánh sáng môi trường nước");check(SetLightDifColor(light.mainDiffuse),L"Ánh sáng chính dưới nước");
        sceneFogStart_=mix(sceneFogStart_,Config::Ocean::FOG_START);sceneFogEnd_=mix(sceneFogEnd_,Config::Ocean::FOG_END);
        check(SetFogColor(static_cast<int>(light.horizonSrgb.x*255),static_cast<int>(light.horizonSrgb.y*255),static_cast<int>(light.horizonSrgb.z*255)),L"Màu sương nước");
    }
    check(SetFogStartEnd(sceneFogStart_,sceneFogEnd_),L"Khoảng sương theo miền");
}
