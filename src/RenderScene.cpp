#include "Render.h"
#include "Camera.h"
#include "Cloud.h"
#include "EngineProject.h"
#include "DxLib.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <cfloat>
#include <stdexcept>
#include <string_view>
#include <vector>
#include "ScenePhysics.h"
#include "FrameEffects.h"
#include "PrefabOverrides.h"

void Render::drawSceneWorld(const CloudField& clouds,const Camera& camera,bool editorView)
{
    oceanState_={};oceanFishDraws_=0;sceneFogStart_=Config::FOG_START;sceneFogEnd_=Config::FOG_END;
    const bool wasDream=dreamAmount_>0;
    dreamRegionWeight_=0;
    if(wasDream && sky_)updateSkyAndLighting(camera.target(),camera,effectTime(clouds.renderTime()));
    dreamAmount_=0;dreamGlowDraws_=0;dreamMoteDraws_=0;dreamWispDraws_=0;dreamLandmarkDraws_=0;
    transparentPass_=false;transparentSurface_=nullptr;syncSceneTextures();
    auto color=[](int value) {return GetColor((value>>16)&255,(value>>8)&255,value&255);};
    check(SetUseVertexShader(-1),L"Shader mặc định của cảnh 3D");check(SetUsePixelShader(-1),L"Màu mặc định của cảnh 3D");
    check(SetFogEnable(FALSE),L"Tắt sương game trong cảnh độc lập");
    check(SetUseLighting(FALSE),L"Màu lưới thế giới");
    check(DrawBox(0,0,sceneWidth(),sceneHeight(),color(Config::Studio::WORLD_BACKGROUND),TRUE),L"Nền cảnh 3D độc lập");
    if(editorView)
    {
        check(SetWriteZBuffer3D(FALSE),L"Lưới editor không ghi độ sâu lên model");
        const int extent=Config::Studio::GRID_EXTENT,major=Config::Studio::GRID_MAJOR;
        const float cx=std::floor(camera.target().x/major)*major,cz=std::floor(camera.target().z/major)*major;
        for(int i=-extent;i<=extent;i+=Config::Studio::GRID_STEP)
        {
            const int lineColor=i%major==0?Config::Studio::GRID_MAJOR_COLOR:Config::Studio::GRID_MINOR_COLOR;
            check(DrawLine3D(VGet(cx+i,0,cz-extent),VGet(cx+i,0,cz+extent),color(lineColor)),L"Lưới trục Z");
            check(DrawLine3D(VGet(cx-extent,0,cz+i),VGet(cx+extent,0,cz+i),color(lineColor)),L"Lưới trục X");
        }
        check(DrawLine3D(VGet(-extent,0,0),VGet(extent,0,0),color(0xc97474)),L"Trục X thế giới");
        check(DrawLine3D(VGet(0,0,-extent),VGet(0,0,extent),color(0x749bc9)),L"Trục Z thế giới");
        check(SetWriteZBuffer3D(TRUE),L"Khôi phục ghi độ sâu sau lưới");
    }
    check(SetLightDifColor(GetColorF(1,1,1,1)),L"Ánh sáng nền cảnh độc lập");
    check(SetGlobalAmbientLight(GetColorF(.35f,.35f,.35f,1)),L"Ánh sáng môi trường cảnh độc lập");
    updateStudioLights(clouds,camera);drawEditorObjects(clouds);drawTransparentWorld(nullptr,clouds,camera,false);
    if(editorView && editor_)
    {
        for(int i=0;i<editor_->count();++i)
        {
            const auto& object=editor_->at(i);
            if(object.type!=SceneEditor::Type::Camera && !SceneEditor::sceneMarker(object.type))continue;
            if(!editor_->visible(object))continue;
            Vec3 p;if(!editor_->position(editor_->at(i),clouds,0,p))continue;
            if(SceneEditor::sceneMarker(object.type))
            {
                auto point=[&](Vec3 local) {
                    const auto d=editor_->transformVector(object,local);return VGet(p.x+d.x,p.y+d.y,p.z+d.z);
                };
                if(object.type==SceneEditor::Type::Portal)
                {
                    const auto& half=Config::Editor::PORTAL_HALF;
                    const auto tint=color(object.portalScene>=0?Config::Studio::ACCENT:Config::Studio::TEXT);
                    std::array<VECTOR,8> corners{};
                    for(int j=0;j<8;++j)corners[j]=point({j&1?half[0]:-half[0],j&2?half[1]:-half[1],j&4?half[2]:-half[2]});
                    for(int j=0;j<8;++j)for(int bit:{1,2,4})if(!(j&bit))
                        check(DrawLine3D(corners[j],corners[j|bit],tint),L"Vùng kích hoạt cửa");
                }
                else
                {
                    const auto tint=color(Config::Studio::ACCENT);
                    check(DrawLine3D(point({-.45f,0,0}),point({.45f,0,0}),tint),L"Điểm đến");
                    check(DrawLine3D(point({0,0,-.45f}),point({0,0,.45f}),tint),L"Điểm đến");
                    check(DrawLine3D(point({0,0,0}),point({0,.65f,0}),tint),L"Điểm đến");
                }
                continue;
            }
            std::array<VECTOR,4> corners{};
            for(int corner=0;corner<4;++corner)
            {
                const auto d=editor_->transformVector(editor_->at(i),{corner&1?.7f:-.7f,corner&2?.45f:-.45f,1});
                corners[corner]=VGet(p.x+d.x,p.y+d.y,p.z+d.z);
                check(DrawLine3D(VGet(p.x,p.y,p.z),corners[corner],color(Config::Studio::ACCENT)),L"Biểu tượng camera");
            }
            for(int a=0;a<4;++a)for(int bit:{1,2})if(!(a&bit))check(DrawLine3D(corners[a],corners[a|bit],color(Config::Studio::ACCENT)),L"Khung camera");
        }
        drawEditorSelection(clouds);drawStudioHelpers(clouds);
    }
    if(frameEffects_)check(frameEffects_->finish()?0:-1,L"Ghép cảnh độc lập");
    if(editorView && editor_ && editor_->externalUi())updateEditorGizmo(*editor_,clouds,camera);
}

void Render::drawWorldStatus(const wchar_t* message)
{
    uiText(16,16,message,fontCaption_,GetColor(225,230,240),Config::WINDOW_W-32);
}

void Render::updateStudioLights(const CloudField& clouds,const Camera& camera)
{
    studioLights_.fill(StudioLight{});studioLightCount_=0;
    std::array<float,Config::Editor::POINT_LIGHTS> distances;distances.fill(FLT_MAX);
    if(editor_)for(int i=0;i<editor_->count();++i)
    {
        const auto& object=editor_->at(i);Vec3 position;
        if(!object.light.enabled || object.light.power<=0 || !editor_->visible(object) || !editor_->position(object,clouds,clouds.renderTime(),position))continue;
        const auto shift=editor_->transformVector(object,object.light.center);
        position={position.x+shift.x,position.y+shift.y,position.z+shift.z};
        const auto eye=camera.position();const float distance=(position.x-eye.x)*(position.x-eye.x)+(position.y-eye.y)*(position.y-eye.y)+(position.z-eye.z)*(position.z-eye.z);
        for(size_t slot=0;slot<distances.size();++slot)if(distance<distances[slot])
        {
            for(size_t next=distances.size()-1;next>slot;--next) {distances[next]=distances[next-1];studioLights_[next]=studioLights_[next-1];}
            distances[slot]=distance;studioLights_[slot]={position,object.light.color,object.light.range*editor_->worldScale(object),object.light.power};break;
        }
    }
    for(size_t slot=0;slot<studioLights_.size();++slot)
    {
        const auto& light=studioLights_[slot];auto& handle=studioLightHandles_[slot];
        if(light.range>0)
        {
            ++studioLightCount_;
            if(handle<0 && !studioLightAttempted_[slot])
            {
                studioLightAttempted_[slot]=true;
                handle=CreatePointLightHandle(VGet(light.position.x,light.position.y,light.position.z),light.range,1,0,Config::Editor::LIGHT_FALLOFF/(light.range*light.range));
                check(handle,L"Tạo đèn điểm của cảnh");
                if(handle>=0)
                {
                    check(SetLightAmbColorHandle(handle,GetColorF(0,0,0,1)),L"Đèn điểm không thêm sáng nền");
                    check(SetLightSpcColorHandle(handle,GetColorF(0,0,0,1)),L"Màu phản sáng đèn điểm");
                    check(SetLightUseShadowMapHandle(handle,0,FALSE),L"Tách đèn điểm khỏi shadow map hướng nắng");
                }
            }
            if(handle>=0)
            {
                check(SetLightPositionHandle(handle,VGet(light.position.x,light.position.y,light.position.z)),L"Vị trí đèn điểm");
                check(SetLightRangeAttenHandle(handle,light.range,1,0,Config::Editor::LIGHT_FALLOFF/(light.range*light.range)),L"Phạm vi đèn điểm");
                check(SetLightDifColorHandle(handle,GetColorF(light.color.x*light.power,light.color.y*light.power,light.color.z*light.power,1)),L"Màu và cường độ đèn điểm");
                check(SetLightEnableHandle(handle,TRUE),L"Bật đèn điểm");
            }
        }
        else if(handle>=0)check(SetLightEnableHandle(handle,FALSE),L"Tắt đèn điểm không dùng");
    }
}

Vec3 Render::studioLightAt(Vec3 position,Vec3 normal) const
{
    Vec3 color;
    for(const auto& light:studioLights_)if(light.range>0)
    {
        const Vec3 d{light.position.x-position.x,light.position.y-position.y,light.position.z-position.z};
        const float distanceSquared=d.x*d.x+d.y*d.y+d.z*d.z;
        const float facing=normal.x*d.x+normal.y*d.y+normal.z*d.z;
        if(distanceSquared>=light.range*light.range || facing<=0)continue;
        const float distance=std::max(.0001f,std::sqrt(distanceSquared)),ratio=distance/light.range;
        const float fade=std::max(0.0f,1-ratio),diffuse=facing/distance;
        const float power=light.power*diffuse*fade*fade/(1+Config::Editor::LIGHT_FALLOFF*ratio*ratio);
        color.x+=light.color.x*power;color.y+=light.color.y*power;color.z+=light.color.z*power;
    }
    return color;
}

void Render::drawStudioHelpers(const CloudField& clouds)
{
    if(editor_ && !editor_->worldScene())
    {
        const int index=editor_->typeIndex(SceneEditor::Type::FollowCamera);Vec3 position;
        if(index>=0 && editor_->position(editor_->at(index),clouds,clouds.renderTime(),position))
        {
            check(SetUseLighting(FALSE),L"Biểu tượng camera gameplay");
            const auto color=GetColor(116,186,255);const auto p=VGet(position.x,position.y,position.z);
            std::array<VECTOR,4> corners{};
            for(int i=0;i<4;++i)
            {
                corners[i]=VGet(position.x+(i&1?.7f:-.7f),position.y+(i&2?.45f:-.45f),position.z+1);
                check(DrawLine3D(p,corners[i],color),L"Khung nhìn camera gameplay");
            }
            for(int i=0;i<4;++i)for(int bit:{1,2})if(!(i&bit))check(DrawLine3D(corners[i],corners[i|bit],color),L"Viền camera gameplay");
            check(SetUseLighting(TRUE),L"Khôi phục đèn sau camera gameplay");
        }
    }
    drawArrayPreview(clouds);
    if(!editor_ || editor_->selected()<0)return;
    const int selected=editor_->selected();const auto& object=editor_->at(selected);
    check(SetUseLighting(FALSE),L"Màu khung va chạm/đèn editor");
    check(SetUseZBuffer3D(FALSE),L"Khung va chạm nhìn qua vật thể");
    ScenePhysics physics;physics.bind(*editor_,clouds);ScenePhysics::Box box;
    const bool trigger=physics.triggerBox(selected,clouds.renderTime(),box);
    if(trigger || physics.box(selected,clouds.renderTime(),box))
    {
        std::array<VECTOR,8> points{};
        for(int i=0;i<8;++i)
        {
            const float x=(i&1)?box.half.x:-box.half.x,y=(i&2)?box.half.y:-box.half.y,z=(i&4)?box.half.z:-box.half.z;
            points[static_cast<size_t>(i)]=VGet(box.center.x+box.axes[0].x*x+box.axes[1].x*y+box.axes[2].x*z,
                box.center.y+box.axes[0].y*x+box.axes[1].y*y+box.axes[2].y*z,box.center.z+box.axes[0].z*x+box.axes[1].z*y+box.axes[2].z*z);
        }
        const auto color=trigger?GetColor(240,184,88):GetColor(100,235,210);
        for(int i=0;i<8;++i)for(int bit:{1,2,4})if(!(i&bit))
            check(DrawLine3D(points[static_cast<size_t>(i)],points[static_cast<size_t>(i|bit)],color),L"Viền hộp va chạm");
    }
    ScenePhysics::Capsule capsule;
    Vec3 feet;
    if(physics.capsule(selected,capsule) && editor_->visible(object) && editor_->position(object,clouds,clouds.renderTime(),feet))
    {
        const auto color=GetColor(100,235,210);
        const auto bottom=VGet(feet.x,feet.y+capsule.radius,feet.z);
        const auto top=VGet(feet.x,feet.y+capsule.height-capsule.radius,feet.z);
        if(capsule.height==2*capsule.radius)
            check(DrawSphere3D(bottom,capsule.radius,12,color,color,FALSE),L"Viền capsule hình cầu");
        else check(DrawCapsule3D(bottom,top,capsule.radius,12,color,color,FALSE),L"Viền capsule");
    }
    Vec3 position;
    if(object.light.enabled && editor_->position(object,clouds,clouds.renderTime(),position))
    {
        const auto shift=editor_->transformVector(object,object.light.center);
        const auto center=VGet(position.x+shift.x,position.y+shift.y,position.z+shift.z);
        check(DrawSphere3D(center,.2f,8,GetColor(255,220,150),GetColor(255,220,150),TRUE),L"Tâm nguồn sáng");
        if(editor_->inspectorPage()==2)check(DrawSphere3D(center,object.light.range*editor_->worldScale(object),12,GetColor(225,195,110),GetColor(225,195,110),FALSE),L"Vùng chiếu sáng");
    }
    check(SetUseZBuffer3D(TRUE),L"Khôi phục độ sâu sau khung va chạm");
    check(SetUseLighting(TRUE),L"Khôi phục đèn sau khung va chạm");
}

bool Render::surfacePass(const SceneEditor::Surface& surface) const
{
    if((surface.alphaMode==2)!=transparentPass_)return false;
    return !transparentPass_ || (&surface==transparentSurface_ && surface.opacity>0);
}

void Render::drawTransparentWorld(const Player* player,const CloudField& clouds,const Camera& camera,bool showEnvironmentIslands)
{
    if(!editor_)return;
    struct Entry { int index;Vec3 position;float depth; };
    std::array<Entry,Config::Editor::MAX_OBJECTS> queue{};int count=0;
    const auto eye=camera.position(),target=camera.target();Vec3 forward{target.x-eye.x,target.y-eye.y,target.z-eye.z};
    const float length=std::sqrt(forward.x*forward.x+forward.y*forward.y+forward.z*forward.z);
    if(length>0) {forward.x/=length;forward.y/=length;forward.z/=length;}else forward={0,0,1};
    syncStudioModels();
    for(int i=0;i<editor_->count();++i)
    {
        const auto& object=editor_->at(i);
        if(!SceneEditor::surfaceAllowed(object.type) || object.surface.alphaMode!=2 || object.surface.opacity<=0 || !editor_->visible(object))continue;
        if(!player && (object.type==SceneEditor::Type::Island || SceneEditor::gameplay(object.type)))continue;
        if(object.type==SceneEditor::Type::Island && !showEnvironmentIslands)continue;
        if(object.type==SceneEditor::Type::CourseCloud && (object.anchor<0 || object.anchor>=clouds.count() || !clouds.at(object.anchor).solidAt(clouds.renderTime())))continue;
        Vec3 position;
        if(object.type==SceneEditor::Type::PlayerStart && player)position=player->position();
        else if(!editor_->position(object,clouds,clouds.renderTime(),position))continue;
        Vec3 center{0,Config::Editor::PICK_CENTER_Y[static_cast<size_t>(object.type)],0};
        if(object.type==SceneEditor::Type::Model)
        {
            const auto* source=studioModels_[static_cast<size_t>(i)].source;
            center=source?source->center:Vec3{};
        }
        const auto offset=editor_->transformVector(object,center);
        const Vec3 sortCenter=object.type==SceneEditor::Type::Sea?Vec3{target.x,editor_->seaLevel(),target.z}:
            Vec3{position.x+offset.x,position.y+offset.y,position.z+offset.z};
        const float depth=(sortCenter.x-eye.x)*forward.x+(sortCenter.y-eye.y)*forward.y+(sortCenter.z-eye.z)*forward.z;
        queue[count++]={i,position,depth};
    }
    std::sort(queue.begin(),queue.begin()+count,[](const Entry& a,const Entry& b){return a.depth==b.depth?a.index<b.index:a.depth>b.depth;});
    transparentPass_=true;
    for(int i=0;i<count;++i)
    {
        const auto& entry=queue[i];
        const auto& object=editor_->at(entry.index);transparentSurface_=&object.surface;
        switch(object.type)
        {
        case SceneEditor::Type::Island:drawEnvironmentScene(clouds,*player,camera);break;
        case SceneEditor::Type::CourseCloud:drawClouds(clouds,editor_->open()?camera.target():player->position());break;
        case SceneEditor::Type::PlayerStart:drawWitch(*player);break;
        case SceneEditor::Type::Sea:drawSea(editor_->open()?camera.target():player->position(),effectTime(clouds.renderTime()));break;
        default:
            // Vật đã qua lọc và sắp xếp; dùng lại vị trí đã tính khi đưa vào hàng vẽ.
            check(SetUseLighting(FALSE),L"Màu đã tính sẵn cho đồ trang trí editor");
            drawEditorObject(entry.index,entry.position);
            break;
        }
    }
    transparentPass_=false;transparentSurface_=nullptr;
    check(SetWriteZBuffer3D(TRUE),L"Khôi phục ghi độ sâu sau lượt trong suốt");
}

int Render::loadSurfaceTexture(const std::filesystem::path& path,bool withAlpha)
{
    const int alpha=GetUseAlphaChannelGraphCreateFlag(),async=GetUseASyncLoadFlag(),test=GetUseAlphaTestGraphCreateFlag();
    check(SetUseAlphaChannelGraphCreateFlag(withAlpha?TRUE:FALSE),L"Kênh alpha của texture");
    check(SetUseAlphaTestGraphCreateFlag(withAlpha?TRUE:FALSE),L"Cờ cắt alpha của texture");check(SetUseASyncLoadFlag(FALSE),L"Nạp texture đồng bộ");
    const int soft=LoadARGB8ColorSoftImage(path.c_str());check(soft,L"Đọc ảnh RGBA");int graph=-1;
    if(soft>=0)
    {
        int w=0,h=0;const int size=GetSoftImageSize(soft,&w,&h);check(size,L"Kích thước ảnh vật liệu");
        bool valid=size!=-1 && w>0 && h>0 && w<=Config::Editor::MAX_TEXTURE_SIZE && h<=Config::Editor::MAX_TEXTURE_SIZE;
        if(valid && !withAlpha)
        {
            // Cờ tạo graph không bảo đảm bỏ alpha có sẵn trong PNG. Ép bản trong bộ nhớ thành đặc, giữ nguyên tệp nguồn.
            auto* pixels=static_cast<unsigned char*>(GetImageAddressSoftImage(soft));const int pitch=GetPitchSoftImage(soft);
            check(pixels?0:-1,L"Đọc vùng nhớ ảnh RGBA");check(pitch,L"Bước dòng ảnh RGBA");valid=pixels && pitch>=w*4;
            if(valid)for(int y=0;y<h;++y)for(int x=0;x<w;++x)pixels[static_cast<size_t>(y)*pitch+x*4+3]=Config::Editor::ALPHA_CHANNEL_MAX;
        }
        if(valid) {graph=CreateGraphFromSoftImage(soft);check(graph,L"Tạo texture vật liệu");}
        check(DeleteSoftImage(soft),L"Dọn ảnh vật liệu trong bộ nhớ");
    }
    check(SetUseAlphaChannelGraphCreateFlag(alpha),L"Khôi phục alpha khi nạp ảnh");check(SetUseAlphaTestGraphCreateFlag(test),L"Khôi phục cờ tạo ảnh alpha");check(SetUseASyncLoadFlag(async),L"Khôi phục nạp bất đồng bộ");
    return graph;
}

bool Render::validateTextureFile(const std::filesystem::path& path)
{
    textureError_=L"Texture không nạp được hoặc lớn hơn 4096 px";
    if(!AssetLibrary::imageExtension(path) || !std::filesystem::is_regular_file(path))return false;
    const int graph=loadSurfaceTexture(path);if(graph<0)return false;
    check(DeleteGraph(graph),L"Dọn texture kiểm tra");textureError_=L"";return true;
}

bool Render::importStudioTexture(const std::filesystem::path& source,const std::filesystem::path& projectRoot,std::filesystem::path& relative)
{
    if(!validateTextureFile(source))return false;
    try
    {
        const auto root=std::filesystem::weakly_canonical(projectRoot),file=std::filesystem::weakly_canonical(source);
        auto inside=[](const auto& root,const auto& file) {auto r=root.begin(),p=file.begin();for(;r!=root.end();++r,++p)if(p==file.end() || *r!=*p)return false;return true;};
        if(inside(root,file))
        {
            const auto existing=std::filesystem::relative(file,root);if(existing.begin()!=existing.end() && *existing.begin()==L"assets") {relative=existing;return true;}
        }
        const auto folder=root/L"assets/images/imported";
        if(!inside(root,std::filesystem::weakly_canonical(folder))) {textureError_=L"Thư mục texture nằm ngoài dự án";return false;}
        std::filesystem::create_directories(folder);
        for(unsigned i=1;;++i)
        {
            const auto destination=folder/(source.stem().wstring()+L"-"+std::to_wstring(i)+source.extension().wstring());
            if(std::filesystem::exists(destination))continue;
            std::filesystem::copy_file(file,destination);relative=std::filesystem::relative(destination,root);return true;
        }
    }
    catch(const std::exception&) {textureError_=L"Không chép được texture vào dự án";return false;}
}

int Render::sourceWhiteTexture()
{
    if(sourceWhiteGraph_>=0)return sourceWhiteGraph_;
    const int soft=MakeARGB8ColorSoftImage(1,1);check(soft,L"Tạo màu trắng cho model không có ảnh nguồn");
    if(soft<0)return -1;
    const int pixel=DrawPixelSoftImage(soft,0,0,255,255,255,255);check(pixel,L"Màu trắng đặc của model nguồn");
    if(pixel!=-1) {sourceWhiteGraph_=CreateGraphFromSoftImage(soft);check(sourceWhiteGraph_,L"Texture trung tính của model nguồn");}
    check(DeleteSoftImage(soft),L"Dọn ảnh trắng tạm");return sourceWhiteGraph_;
}

void Render::restoreModelAlpha(int model,TextureBinding& binding)
{
    for(size_t i=0;i<binding.alpha.size();++i)
    {
        const auto& old=binding.alpha[i];
        check(MV1SetMaterialDrawAlphaTest(model,static_cast<int>(i),old.enabled,old.mode,old.reference),L"Khôi phục alpha model nguồn");
        check(MV1SetMaterialDrawBlendMode(model,static_cast<int>(i),old.blend),L"Khôi phục hòa trộn model nguồn");
        check(MV1SetMaterialDrawBlendParam(model,static_cast<int>(i),old.blendParam),L"Khôi phục tham số hòa trộn model");
    }
    check(MV1SetOpacityRate(model,binding.originalOpacity),L"Khôi phục độ đục model nguồn");
    binding.cutReference=-1;binding.managedMode=0;binding.opacity=-1;
}

void Render::bindModelTexture(int model,TextureBinding& binding,int graph,const SceneEditor::Surface& surface,int* sharedSlot)
{
    if(model<0)return;
    const int desired=surface.alphaMode==2?2:graph>=0 && surface.alphaMode==1?1:0;
    if((graph>=0 || desired==2) && !binding.captured)
    {
        const int count=MV1GetMaterialNum(model);check(count,L"Đọc khe texture model");if(count<0)return;
        binding.originals.reserve(static_cast<size_t>(count));binding.alpha.reserve(static_cast<size_t>(count));
        for(int i=0;i<count;++i)
        {
            binding.originals.push_back(MV1GetMaterialDifMapTexture(model,i));
            ModelAlpha old{MV1GetMaterialDrawAlphaTestEnable(model,i),MV1GetMaterialDrawAlphaTestMode(model,i),MV1GetMaterialDrawAlphaTestParam(model,i),MV1GetMaterialDrawBlendMode(model,i),MV1GetMaterialDrawBlendParam(model,i)};
            check(old.enabled,L"Đọc trạng thái alpha model");check(old.mode,L"Đọc phép so alpha model");check(old.reference,L"Đọc ngưỡng alpha model");check(old.blend,L"Đọc hòa trộn model");check(old.blendParam,L"Đọc tham số hòa trộn model");binding.alpha.push_back(old);
        }
        binding.originalOpacity=MV1GetOpacityRate(model);check(binding.originalOpacity>=0?0:-1,L"Đọc độ đục model nguồn");
        binding.frames=MV1GetFrameNum(model);check(binding.frames,L"Đọc frame UV model");binding.captured=true;
    }
    if(binding.managedMode!=desired && binding.managedMode!=0)restoreModelAlpha(model,binding);
    if(graph>=0)
    {
        if(binding.slot<0)
        {
            // DxLib dùng chung chỉ số khe, còn graph gán vào khe thuộc từng bản sao.
            if(sharedSlot && *sharedSlot>=0)binding.slot=*sharedSlot;
            else
            {
                const int added=MV1AddTextureGraphHandle(model,L"Crow Albedo",graph,desired==2?TRUE:FALSE,
                    DX_TEXADDRESS_WRAP,DX_TEXADDRESS_WRAP,DX_DRAWMODE_BILINEAR);
                check(added,L"Thêm khe texture riêng");
                if(added!=-1)
                {
                    const int count=MV1GetTextureNum(model);
                    check(count>0?0:-1,L"Đọc khe texture vừa thêm");
                    if(count>0)
                    {
                        binding.slot=count-1;
                        if(sharedSlot)*sharedSlot=binding.slot;
                    }
                }
            }
        }
        if(binding.slot<0)return;
        if(binding.graph!=graph)
        {
            check(MV1SetTextureGraphHandle(model,binding.slot,graph,desired==2?TRUE:FALSE),L"Gắn ảnh vào model");
            for(size_t i=0;i<binding.originals.size();++i)check(MV1SetMaterialDifMapTexture(model,static_cast<int>(i),binding.slot),L"Đổi texture màu của model");binding.graph=graph;
        }
        if(!binding.uvApplied || binding.uv!=surface.uv)
        {
            for(int frame=0;frame<binding.frames;++frame)check(MV1SetFrameTextureAddressTransform(model,frame,surface.uv[2],surface.uv[3],surface.uv[0],surface.uv[1],0,0,0),L"UV của texture model");
            binding.uv=surface.uv;binding.uvApplied=true;
        }
    }
    else if(binding.graph>=0)
    {
        // DxLib 3.24f trả -1 cho vật liệu vốn không có ảnh nhưng không nhận -1 khi gán lại.
        // Giữ khe riêng với màu trắng trung tính để màu/alpha nguồn không đổi và không giữ graph đã xóa.
        const bool untextured=std::find(binding.originals.begin(),binding.originals.end(),-1)!=binding.originals.end();
        const int neutral=untextured?sourceWhiteTexture():-1;
        if(untextured && neutral<0)return;
        if(binding.slot>=0)check(MV1SetTextureGraphHandle(model,binding.slot,neutral,FALSE),L"Gỡ ảnh khỏi khe model");
        for(size_t i=0;i<binding.originals.size();++i)
            check(MV1SetMaterialDifMapTexture(model,static_cast<int>(i),binding.originals[i]>=0?binding.originals[i]:binding.slot),L"Khôi phục texture nguồn của model");
        if(binding.uvApplied)for(int frame=0;frame<binding.frames;++frame)check(MV1ResetFrameTextureAddressTransform(model,frame),L"Khôi phục UV nguồn");
        binding.graph=-1;binding.uvApplied=false;
    }
    if(desired==1 && binding.cutReference!=alphaReference(surface))
    {
        const int reference=alphaReference(surface);
        for(size_t i=0;i<binding.alpha.size();++i)
        {
            check(MV1SetMaterialDrawAlphaTest(model,static_cast<int>(i),TRUE,DX_CMP_GREATER,reference),L"Cắt alpha model");
            check(MV1SetMaterialDrawBlendMode(model,static_cast<int>(i),DX_BLENDMODE_NOBLEND),L"Phần giữ lại của model vẽ đặc");
        }
        binding.cutReference=reference;binding.managedMode=1;
    }
    if(desired==2)
    {
        if(binding.managedMode!=2)for(size_t i=0;i<binding.alpha.size();++i)
        {
            check(MV1SetMaterialDrawAlphaTest(model,static_cast<int>(i),FALSE,DX_CMP_GREATER,0),L"Hòa trộn alpha model");
            check(MV1SetMaterialDrawBlendMode(model,static_cast<int>(i),DX_BLENDMODE_ALPHA),L"Model trong suốt");
            check(MV1SetMaterialDrawBlendParam(model,static_cast<int>(i),Config::Editor::ALPHA_CHANNEL_MAX),L"Hòa trộn model theo độ đục");
        }
        if(binding.opacity!=surface.opacity) {check(MV1SetOpacityRate(model,binding.originalOpacity*surface.opacity),L"Độ đục vật liệu model");binding.opacity=surface.opacity;}
        binding.managedMode=2;
    }
}

void Render::releaseTextureGraph(int graph)
{
    if(graph<0)return;
    if(witchTexture_.graph==graph)bindModelTexture(witchModel_,witchTexture_,-1,defaultSurface_);
    for(auto& model:studioModels_)if(model.texture.graph==graph)bindModelTexture(model.handle,model.texture,-1,defaultSurface_);
    check(DeleteGraph(graph),L"Dọn texture của cảnh");
}

void Render::clearSceneTextures()
{
    for(auto& texture:sceneTextures_) {releaseTextureGraph(texture.graph);texture={};}
    textureScene_=nullptr;textureRevision_=0;textureRefresh_=false;texturesValid_=true;
}

void Render::syncSceneTextures(bool force)
{
    if(!editor_) {if(textureScene_)clearSceneTextures();return;}
    force=force || textureRefresh_;
    if(!force && textureScene_==editor_ && textureRevision_==editor_->revision())return;
    textureRefresh_=false;textureScene_=editor_;textureRevision_=editor_->revision();texturesValid_=true;
    for(size_t i=0;i<sceneTextures_.size();++i)
    {
        auto& cached=sceneTextures_[i];std::filesystem::path file;
        const bool assigned=i<static_cast<size_t>(editor_->count()) && SceneEditor::surfaceAllowed(editor_->at(static_cast<int>(i)).type) && editor_->at(static_cast<int>(i)).surface.texture[0];
        const int alphaMode=assigned?editor_->at(static_cast<int>(i)).surface.alphaMode:0;
        if(assigned)file=editor_->textureFile(editor_->at(static_cast<int>(i)).surface);
        if(force || cached.file!=file || cached.alphaMode!=alphaMode || (!assigned && cached.graph>=0))
        {
            releaseTextureGraph(cached.graph);cached={};cached.file=file;cached.alphaMode=alphaMode;
            if(assigned && !file.empty())cached.graph=loadSurfaceTexture(file,alphaMode!=0);
        }
        if(assigned && cached.graph<0)texturesValid_=false;
    }
    textureError_=texturesValid_?L"":L"Có texture không nạp được · Kiểm tra ảnh hoặc gỡ texture trước khi chạy";
}

bool Render::validateSceneTextures() {syncSceneTextures(true);return texturesValid_;}

int Render::textureGraph(const SceneEditor::Surface& surface) const
{
    if(editor_ && surface.texture[0])for(int i=0;i<editor_->count();++i)if(&editor_->at(i).surface==&surface)return sceneTextures_[static_cast<size_t>(i)].graph;
    return -1;
}

int Render::polygonTexture(int texture)
{
    // Hàm vẽ polygon của DxLib cần DX_NONE_GRAPH khi không có texture.
    return texture>=0?texture:static_cast<int>(DX_NONE_GRAPH);
}

int Render::alphaReference(const SceneEditor::Surface& surface)
{
    return static_cast<int>(std::clamp(surface.alphaCutoff,0.f,1.f)*Config::Editor::ALPHA_CHANNEL_MAX);
}

Render::SurfaceAlpha Render::beginSurfaceAlpha(const SceneEditor::Surface& surface,int texture,bool shader)
{
    SurfaceAlpha state;state.transparent=surface.alphaMode==2;
    if(!state.transparent && (surface.alphaMode!=1 || texture<0))return state;
    check(GetDrawAlphaTest(&state.mode,&state.reference),L"Giữ trạng thái cắt alpha");
    check(GetDrawBlendMode(&state.blend,&state.blendParam),L"Giữ trạng thái hòa trộn");state.active=true;
    if(state.transparent)
    {
        check(SetDrawBlendMode(DX_BLENDMODE_ALPHA,shader?Config::Editor::ALPHA_CHANNEL_MAX:static_cast<int>(std::lround(surface.opacity*Config::Editor::ALPHA_CHANNEL_MAX))),L"Hòa trộn bề mặt trong suốt");
        check(SetDrawAlphaTest(DX_CMP_GREATER,0),L"Bỏ pixel alpha không có màu");
        check(SetUseZBuffer3D(TRUE),L"Trong suốt giữ kiểm tra độ sâu");check(SetWriteZBuffer3D(FALSE),L"Trong suốt không ghi độ sâu");
    }
    else
    {
        check(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0),L"Phần giữ lại vẽ đặc");
        check(SetDrawAlphaTest(DX_CMP_GREATER,alphaReference(surface)),L"Ngưỡng cắt alpha bề mặt");
    }
    return state;
}

void Render::endSurfaceAlpha(const SurfaceAlpha& state)
{
    if(!state.active)return;
    check(SetDrawAlphaTest(state.mode,state.reference),L"Khôi phục phép thử alpha");
    check(SetDrawBlendMode(state.blend,state.blendParam),L"Khôi phục hòa trộn bề mặt");
    if(state.transparent)check(SetWriteZBuffer3D(transparentPass_?FALSE:TRUE),L"Khôi phục ghi độ sâu bề mặt");
}

void Render::drawSurfacePolygons(const void* vertices,int count,const SceneEditor::Surface& surface,int texture,const wchar_t* label)
{
    const auto state=beginSurfaceAlpha(surface,texture);
    check(DrawPolygon3D(static_cast<const VERTEX3D*>(vertices),count,polygonTexture(texture),state.transparent?TRUE:FALSE),label);
    endSurfaceAlpha(state);
}

void Render::drawSurfaceIndexed(const void* vertices,int vertexCount,const unsigned short* indices,int count,const SceneEditor::Surface& surface,int texture,const wchar_t* label)
{
    const auto state=beginSurfaceAlpha(surface,texture);
    check(DrawPolygonIndexed3D(static_cast<const VERTEX3D*>(vertices),vertexCount,indices,count,polygonTexture(texture),state.transparent?TRUE:FALSE),label);
    endSurfaceAlpha(state);
}

int Render::selectedTextureGraph() const {return editor_ && editor_->selected()>=0?sceneTextures_[static_cast<size_t>(editor_->selected())].graph:-1;}

std::array<float,2> Render::surfaceUv(Vec3 p,Vec3 n,const SceneEditor::Surface& s,bool top)
{
    float u=p.x,v=p.z;
    if(!top && std::abs(n.y)<std::max(std::abs(n.x),std::abs(n.z))) {u=std::abs(n.x)>std::abs(n.z)?p.z:p.x;v=-p.y;}
    return {(u/Config::Editor::TEXTURE_WORLD_SIZE+.5f)*s.uv[0]+s.uv[2],(v/Config::Editor::TEXTURE_WORLD_SIZE+.5f)*s.uv[1]+s.uv[3]};
}

void Render::clearStudioModels()
{
    for(auto& model:studioModels_)
    {
        if(model.handle>=0)check(MV1DeleteModel(model.handle),L"Dọn model của cảnh editor");
        model=StudioModel{};
    }
    for(const auto& entry:studioModelSources_)
        if(entry.second.handle>=0)check(MV1DeleteModel(entry.second.handle),L"Dọn model nguồn của cảnh");
    studioModelSources_.clear();
    clearSceneTextures();
    studioRevision_=0;
    studioAnimationTime_=0;
}

void Render::advanceStudioAnimations(float dt)
{
    studioAnimationTime_+=std::clamp(dt,0.0f,Config::MAX_DT);
}

void Render::restartStudioAnimations()
{
    studioAnimationTime_=0;
    for(auto& model:studioModels_)if(model.handle>=0)resetStudioModelPose(model);
}

int Render::studioModelClipCount(int index)
{
    if(!editor_ || index<0 || index>=editor_->count())return 0;
    syncStudioModels();
    const auto* model=studioModels_[static_cast<size_t>(index)].source;
    return model?static_cast<int>(model->clips.size()):0;
}

const wchar_t* Render::studioModelClipName(int index,int clip) const
{
    if(index<0 || index>=static_cast<int>(studioModels_.size()) || clip<0)return nullptr;
    const auto* source=studioModels_[static_cast<size_t>(index)].source;
    if(!source || static_cast<size_t>(clip)>=source->clips.size())return nullptr;
    return source->clips[static_cast<size_t>(clip)].name.c_str();
}

void Render::syncStudioModels()
{
    if(!editor_ || studioRevision_==editor_->revision())return;
    for(auto& entry:studioModelSources_)entry.second.used=false;

    // Một đường dẫn trong cảnh chỉ cần chuẩn hóa một lần mỗi khi scene đổi.
    std::map<std::wstring_view,StudioModelSource*> resolved;
    for(size_t i=0;i<studioModels_.size();++i)
    {
        auto& cached=studioModels_[i];
        StudioModelSource* source=nullptr;
        if(i<static_cast<size_t>(editor_->count()) && editor_->at(static_cast<int>(i)).type==SceneEditor::Type::Model)
        {
            const auto& object=editor_->at(static_cast<int>(i));
            auto [path,first]=resolved.try_emplace(object.model.data(),nullptr);
            if(first)
            {
                const auto file=editor_->modelFile(object);
                if(!file.empty())
                {
                    auto [entry,newSource]=studioModelSources_.try_emplace(file);
                    path->second=&entry->second;
                    if(newSource)loadStudioModelSource(entry->second,file);
                }
            }
            source=path->second;
            if(source)source->used=true;
        }
        if(cached.source==source && (cached.handle>=0 || !source || source->handle<0))continue;
        if(cached.handle>=0)check(MV1DeleteModel(cached.handle),L"Thay model của cảnh");
        cached=StudioModel{};
        cached.source=source;
        if(source && source->handle>=0)
        {
            cached.handle=MV1DuplicateModel(source->handle);
            check(cached.handle,L"Tạo bản sao dùng chung dữ liệu model");
        }
    }
    for(auto entry=studioModelSources_.begin();entry!=studioModelSources_.end();)
    {
        if(entry->second.used){++entry;continue;}
        if(entry->second.handle>=0)check(MV1DeleteModel(entry->second.handle),L"Dọn model nguồn không còn được dùng");
        entry=studioModelSources_.erase(entry);
    }
    studioRevision_=editor_->revision();
}

void Render::loadStudioModelSource(StudioModelSource& source,const std::filesystem::path& file)
{
    source.handle=MV1LoadModel(file.c_str());
    check(source.handle,L"Nạp model dự án");
    if(source.handle<0)return;
    if(MV1SearchFrame(source.handle,Config::Studio::GLB_ANIMATION_ROOT)>=0)
    {
        const int count=MV1GetAnimNum(source.handle);
        check(count,L"Đọc số clip model GLB");
        if(count>0 && count<=Config::Editor::MAX_MODEL_ANIMATIONS)
        {
            source.clips.reserve(count);
            for(int i=0;i<count;++i)
            {
                const wchar_t* name=MV1GetAnimName(source.handle,i);
                const float ticks=MV1GetAnimTotalTime(source.handle,i);
                if(!name || !std::isfinite(ticks) || ticks<=0)
                {
                    check(-1,L"Đọc tên và thời lượng clip model GLB");source.clips.clear();break;
                }
                source.clips.push_back({name,ticks});
            }
        }
    }
    const int materials=MV1GetMaterialNum(source.handle);
    check(materials,L"Số vật liệu model dự án");
    if(materials>0)source.emissions.reserve(static_cast<size_t>(materials));
    for(int material=0;material<materials;++material)
    {
        const auto color=MV1GetMaterialEmiColor(source.handle,material);
        source.emissions.push_back({color.r,color.g,color.b,color.a});
    }
    const int setup=MV1SetupReferenceMesh(source.handle,-1,TRUE);
    check(setup,L"Đọc khung bao model");
    if(setup==-1)return;
    const auto mesh=MV1GetReferenceMesh(source.handle,-1,TRUE);
    if(mesh.Vertexs && mesh.VertexNum>0)
    {
        Vec3 minimum{FLT_MAX,FLT_MAX,FLT_MAX},maximum{-FLT_MAX,-FLT_MAX,-FLT_MAX};
        bool finite=true;
        for(int vertex=0;vertex<mesh.VertexNum;++vertex)
        {
            const auto p=mesh.Vertexs[vertex].Position;
            if(!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
            {
                finite=false;
                break;
            }
            minimum={std::min(minimum.x,p.x),std::min(minimum.y,p.y),std::min(minimum.z,p.z)};
            maximum={std::max(maximum.x,p.x),std::max(maximum.y,p.y),std::max(maximum.z,p.z)};
        }
        if(finite)
        {
            const Vec3 size{maximum.x-minimum.x,maximum.y-minimum.y,maximum.z-minimum.z};
            const float extent=std::max({size.x,size.y,size.z});
            source.scale=extent>0?Config::Editor::MODEL_HEIGHT/extent:1;
            source.origin={(minimum.x+maximum.x)*.5f,minimum.y,(minimum.z+maximum.z)*.5f};
            source.half={size.x*source.scale*.5f,size.y*source.scale*.5f,size.z*source.scale*.5f};
            source.center={0,source.half.y,0};
            source.meshHalf={size.x*.5f,size.y*.5f,size.z*.5f};
            const float radius=std::hypot(source.half.x,source.half.y*2,source.half.z);
            const float originMagnitude=std::max({std::abs(source.origin.x),std::abs(source.origin.y),std::abs(source.origin.z)});
            // Điểm neo nằm ở đáy model. Tính cả sai số nếu hình gốc có gốc tọa độ xa.
            source.clipRoundoff=originMagnitude*(source.scale*(16*FLT_EPSILON));
            if(std::isfinite(radius) && std::isfinite(source.clipRoundoff))source.clipRadius=radius;
        }
    }
    check(MV1TerminateReferenceMesh(source.handle,-1,TRUE),L"Dọn khung bao model");
}

bool Render::validateSceneModels()
{
    syncStudioModels();if(!editor_)return true;
    for(int i=0;i<editor_->count();++i)
        if(editor_->at(i).type==SceneEditor::Type::Model && studioModels_[static_cast<size_t>(i)].handle<0)return false;
    return true;
}

bool Render::fitSelectedCollider(SceneEditor& scene)
{
    if(scene.selected()<0)return false;
    const auto type=scene.at(scene.selected()).type;
    if(type==SceneEditor::Type::Cube)return scene.fitCollider({1,1,1},{});
    if(type!=SceneEditor::Type::Model)return false;
    syncStudioModels();const auto& model=studioModels_[static_cast<size_t>(scene.selected())];
    return model.handle>=0 && scene.fitCollider(model.source->half,model.source->center);
}

bool Render::outsideModelView(unsigned planes,const Vec3& pivot,const Vec3& half,
                              const std::array<Vec3,3>& axes,float padding) const
{
    // Kiểm tra hộp xoay chỉ trên các mặt phẳng chạm khung bao thô.
    for(size_t i=0;i<viewPlanes_.size();++i)
    {
        if(!(planes&(1u<<i)))continue;
        const auto& plane=viewPlanes_[i];
        const auto project=[&](const Vec3& v){return plane[0]*v.x+plane[1]*v.y+plane[2]*v.z;};
        const float halfHeight=project(axes[1])*half.y;
        const float distance=project(pivot)+plane[3]+halfHeight;
        const float extent=std::abs(project(axes[0]))*half.x+std::abs(halfHeight)+std::abs(project(axes[2]))*half.z;
        const float margin=padding*(std::abs(plane[0])+std::abs(plane[1])+std::abs(plane[2]));
        if(distance < -(extent+margin))return true;
    }
    return false;
}

void Render::resetStudioModelPose(StudioModel& model)
{
    if(model.attachment>=0)check(MV1DetachAnim(model.handle,model.attachment),L"Dừng clip GLB");
    for(auto& fade:model.fading)if(fade.attachment>=0)
    {
        check(MV1DetachAnim(model.handle,fade.attachment),L"Dừng clip đã hòa trộn");
        fade={};
    }
    model.animation=model.attachment=-1;
    model.animationLoop=true;
    model.animationStart=model.motionStart=studioAnimationTime_;
    model.blendDuration=0;
    model.motion=model.playbackState=SceneEditor::AnimationState::None;
    model.landings=0;
    model.landUntil=0;
}

int Render::resolveAnimatorClip(StudioModel& model,const SceneEditor::Object& object,
    const SceneEditor::AnimationMotion& motion,SceneEditor::AnimationState& state,bool& loop) const
{
    using State=SceneEditor::AnimationState;
    const auto& clips=model.source->clips;
    const auto valid=[&](int clip){return clip>=0 && static_cast<size_t>(clip)<clips.size();};
    const int preview=valid(object.modelAnimation)?object.modelAnimation:-1;
    if(!object.animator.enabled || motion.state==State::None)
    {
        model.motion=State::None;
        model.landings=motion.landings;
        model.landUntil=0;
        return preview;
    }
    const auto bound=[&](State state)
    {
        const int clip=object.animator.clips[static_cast<size_t>(state)];
        return valid(clip)?clip:-1;
    };
    const auto length=[&](int clip){return static_cast<double>(clips[static_cast<size_t>(clip)].ticks)/Config::Editor::MODEL_ANIMATION_HZ;};
    if(model.motion!=motion.state)
    {
        model.motion=motion.state;
        model.motionStart=studioAnimationTime_;
    }
    const bool grounded=SceneEditor::groundedAnimation(motion.state);
    const int landing=bound(State::Land);
    if(!grounded)model.landUntil=0;
    if(model.landings!=motion.landings)
    {
        if(motion.landings<model.landings)model.landUntil=0;
        else if(grounded && landing>=0)model.landUntil=studioAnimationTime_+length(landing);
        model.landings=motion.landings;
    }
    state=motion.state;
    if(grounded && landing>=0 && studioAnimationTime_<model.landUntil)state=State::Land;
    if(state==State::Jump && bound(State::Fly)>=0)
    {
        const int jump=bound(State::Jump);
        if(jump<0 || studioAnimationTime_-model.motionStart>=length(jump))state=State::Fly;
    }
    const int mapped=bound(state);
    if(mapped>=0)
    {
        loop=state!=State::Jump && state!=State::Land;
        return mapped;
    }
    state=State::None;
    const int idle=bound(State::Idle);
    return idle>=0?idle:preview;
}

void Render::switchStudioModelClip(StudioModel& model,int clip,bool loop,float blend)
{
    const float progress=model.blendDuration>0
        ? static_cast<float>(std::clamp((studioAnimationTime_-model.animationStart)/model.blendDuration,0.0,1.0))
        : 1.f;
    const int next=clip>=0?MV1AttachAnim(model.handle,clip):-1;
    if(clip>=0)check(next,L"Gắn clip GLB");
    if(next<0)blend=0;
    for(auto& fade:model.fading)if(fade.attachment>=0)
    {
        fade.weight*=1-progress;
        if(!blend || fade.weight<=0)
        {
            check(MV1DetachAnim(model.handle,fade.attachment),L"Dọn clip hòa trộn");
            fade={};
        }
    }
    bool blending=false;
    if(model.attachment>=0)
    {
        if(blend>0 && progress>0)
        {
            auto slot=std::find_if(model.fading.begin(),model.fading.end(),[](const auto& fade){return fade.attachment<0;});
            if(slot==model.fading.end())
            {
                slot=std::min_element(model.fading.begin(),model.fading.end(),[](const auto& a,const auto& b){return a.weight<b.weight;});
                check(MV1DetachAnim(model.handle,slot->attachment),L"Dọn clip hòa trộn có trọng số thấp nhất");
            }
            *slot={model.animation,model.attachment,model.animationStart,progress,model.animationLoop};
        }
        else check(MV1DetachAnim(model.handle,model.attachment),L"Dừng clip GLB trước");
        blending=std::any_of(model.fading.begin(),model.fading.end(),[](const auto& fade){return fade.attachment>=0;});
    }
    model.blendDuration=blending?blend:0;
    model.animation=clip;
    model.attachment=next;
    model.animationLoop=loop;
    model.animationStart=studioAnimationTime_;
}

void Render::updateStudioModelPose(StudioModel& model,const SceneEditor::Object& object,const SceneEditor::AnimationMotion& motion)
{
    if(model.source->clips.empty())return;
    if(model.animationOwner!=object.editorId)
    {
        resetStudioModelPose(model);
        model.animationOwner=object.editorId;
    }
    bool loop=true;
    auto state=SceneEditor::AnimationState::None;
    const int clip=resolveAnimatorClip(model,object,motion,state,loop);
    if(model.animation!=clip || model.animationLoop!=loop || (!loop && model.playbackState!=state))
        switchStudioModelClip(model,clip,loop,object.animator.enabled && motion.state!=SceneEditor::AnimationState::None?object.animator.blend:0.f);
    model.playbackState=state;
    if(model.attachment<0)return;

    const auto applyTime=[&](int attachment,int index,double start,bool cycle)
    {
        const double duration=model.source->clips[static_cast<size_t>(index)].ticks;
        const double ticks=(studioAnimationTime_-start)*Config::Editor::MODEL_ANIMATION_HZ;
        const double frame=cycle?std::fmod(ticks,duration):std::min(ticks,duration);
        check(MV1SetAttachAnimTime(model.handle,attachment,static_cast<float>(frame)),L"Cập nhật pose model GLB");
    };
    applyTime(model.attachment,clip,model.animationStart,loop);
    if(model.blendDuration<=0)return;
    const float progress=static_cast<float>(std::clamp((studioAnimationTime_-model.animationStart)/model.blendDuration,0.0,1.0));
    float total=progress;
    for(const auto& fade:model.fading)if(fade.attachment>=0)total+=fade.weight*(1-progress);
    check(MV1SetAttachAnimBlendRate(model.handle,model.attachment,total>0?progress/total:1),L"Hòa clip GLB mới");
    for(auto& fade:model.fading)if(fade.attachment>=0)
    {
        if(progress>=1)
        {
            check(MV1DetachAnim(model.handle,fade.attachment),L"Dọn clip đã chuyển xong");
            fade={};
        }
        else
        {
            applyTime(fade.attachment,fade.clip,fade.start,fade.loop);
            check(MV1SetAttachAnimBlendRate(model.handle,fade.attachment,total>0?fade.weight*(1-progress)/total:0),L"Hòa clip GLB trước");
        }
    }
    if(progress>=1)model.blendDuration=0;
}

void Render::drawStudioModel(int index,const Vec3& position)
{
    auto& model=studioModels_[static_cast<size_t>(index)];if(model.handle<0)return;
    auto& source=*model.source;
    const auto& object=editor_->at(index);
    updateStudioModelPose(model,object,editor_->animationMotion(index));
    unsigned edgePlanes=0;
    float padding=0;
    // Pose có thể vượt khung bao tĩnh, đặc biệt khi clip dịch chuyển xương gốc.
    if(model.attachment<0 && source.clipRadius>0)
    {
        const float scale=editor_->worldScale(object);
        const float distanceFromOrigin=std::max({std::abs(position.x),std::abs(position.y),std::abs(position.z)});
        padding=Config::Editor::MODEL_CLIP_PADDING+source.clipRoundoff*scale+distanceFromOrigin*(16*FLT_EPSILON);
        if(outsideView(position,source.clipRadius*scale+padding,&edgePlanes))return;
    }
    const std::array axes{
        editor_->transformVector(object,{source.scale,0,0}),
        editor_->transformVector(object,{0,source.scale,0}),
        editor_->transformVector(object,{0,0,source.scale})};
    if(edgePlanes && outsideModelView(edgePlanes,position,source.meshHalf,axes,padding))return;
    const auto& [x,y,z]=axes;
    const auto base=editor_->transformVector(object,{-source.origin.x*source.scale,-source.origin.y*source.scale,-source.origin.z*source.scale});
    MATRIX matrix=MGetIdent();
    matrix.m[0][0]=x.x;matrix.m[0][1]=x.y;matrix.m[0][2]=x.z;
    matrix.m[1][0]=y.x;matrix.m[1][1]=y.y;matrix.m[1][2]=y.z;
    matrix.m[2][0]=z.x;matrix.m[2][1]=z.y;matrix.m[2][2]=z.z;
    matrix.m[3][0]=position.x+base.x;matrix.m[3][1]=position.y+base.y;matrix.m[3][2]=position.z+base.z;
    check(MV1SetMatrix(model.handle,matrix),L"Biến đổi model dự án");
    check(MV1SetUseZBuffer(model.handle,TRUE),L"Độ sâu model dự án");
    check(MV1SetWriteZBuffer(model.handle,object.surface.alphaMode==2?FALSE:TRUE),L"Ghi độ sâu model dự án");
    const auto& surface=object.surface;
    bindModelTexture(model.handle,model.texture,textureGraph(surface),surface,&source.overrideSlot);
    const float brightness=surface.shader==1?1+surface.emission:1;
    check(MV1SetDifColorScale(model.handle,GetColorF(surface.tint.x*brightness,surface.tint.y*brightness,surface.tint.z*brightness,1)),L"Màu vật liệu model dự án");
    for(size_t i=0;i<source.emissions.size();++i)
    {
        const auto& old=source.emissions[i];
        check(MV1SetMaterialEmiColor(model.handle,static_cast<int>(i),GetColorF(old[0]+surface.tint.x*surface.emission,old[1]+surface.tint.y*surface.emission,old[2]+surface.tint.z*surface.emission,old[3])),L"Phát sáng model dự án");
    }
    check(SetUseLighting(surface.shader==0?TRUE:FALSE),L"Chế độ ánh sáng model dự án");
    check(MV1DrawModel(model.handle),L"Vẽ model dự án");
    check(SetUseLighting(FALSE),L"Khôi phục màu đồ trang trí");
}

void Render::updateEditorGizmo(SceneEditor& scene,const CloudField& clouds,const Camera& camera) const
{
    SceneEditor::Gizmo gizmo;
    scene.setColliderGizmo({});
    if(!scene.externalUi() || !scene.open() || scene.tool()==SceneEditor::Tool::Select || scene.selected()<0 ||
        !scene.visible(scene.at(scene.selected())) || renderHeight_<=0 || uiScale_<=0)
        {scene.setGizmo(gizmo);return;}
    const bool hasPivot=scene.usesGroupPivot()?scene.groupPivot(clouds,gizmo.origin):
        scene.position(scene.at(scene.selected()),clouds,clouds.renderTime(),gizmo.origin);
    if(!hasPivot){scene.setGizmo(gizmo);return;}
    gizmo.tool=scene.tool();gizmo.pivot=gizmo.origin;
    const auto& object=scene.at(scene.selected());
    if(object.type==SceneEditor::Type::FollowCamera || (SceneEditor::gameplay(object.type) && scene.tool()!=SceneEditor::Tool::Move)) {scene.setGizmo(gizmo);return;}
    const auto center=scene.transformVector(object,{0,scene.tool()==SceneEditor::Tool::Move?Config::Editor::PICK_CENTER_Y[static_cast<size_t>(object.type)]:0,0});
    gizmo.origin.x+=center.x;gizmo.origin.y+=center.y;gizmo.origin.z+=center.z;
    const auto p=camera.position(),target=camera.target();
    const VECTOR forward=VNorm(VGet(target.x-p.x,target.y-p.y,target.z-p.z));
    const VECTOR right=VNorm(VCross(VGet(0,1,0),forward)),up=VCross(forward,right);
    const float tangent=std::tan(Config::CAMERA_FOV_DEG*Config::FULL_TURN/720.0f);
    auto project=[&](Vec3 point,SceneEditor::ScreenPoint& screen) {
        const VECTOR delta=VGet(point.x-p.x,point.y-p.y,point.z-p.z);
        const float depth=VDot(delta,forward);if(depth<=Config::CAMERA_NEAR)return false;
        const float nx=VDot(delta,right)/(depth*tangent*static_cast<float>(renderWidth_)/renderHeight_);
        const float ny=VDot(delta,up)/(depth*tangent);
        screen={(0.5f*(nx+1)*renderWidth_-uiOffsetX_)/uiScale_,(0.5f*(1-ny)*renderHeight_-uiOffsetY_)/uiScale_};
        return std::isfinite(screen.x) && std::isfinite(screen.y);
    };
    if(scene.tool()==SceneEditor::Tool::Collider)
    {
        scene.setGizmo({});SceneEditor::ColliderGizmo collider;
        if(!scene.componentAllowed() || !object.collider.enabled || object.collider.kind==SceneEditor::ColliderKind::Capsule)return;
        const auto localCenter=scene.transformVector(object,object.collider.center);
        collider.center={gizmo.pivot.x+localCenter.x,gizmo.pivot.y+localCenter.y,gizmo.pivot.z+localCenter.z};
        if(!project(collider.center,collider.screenCenter) || !Config::Studio::VIEWPORT.contains(static_cast<int>(collider.screenCenter.x),static_cast<int>(collider.screenCenter.y)))return;
        collider.selected=scene.selected();
        const float halves[]={object.collider.half.x,object.collider.half.y,object.collider.half.z};
        for(int face=0;face<6;++face)
        {
            const int axis=face/2;const float amount=halves[axis]*(face%2?1.0f:-1.0f);
            const auto delta=scene.transformVector(object,{axis==0?amount:0,axis==1?amount:0,axis==2?amount:0});
            collider.faces[face]={collider.center.x+delta.x,collider.center.y+delta.y,collider.center.z+delta.z};
            if(!project(collider.faces[face],collider.points[face]))continue;
            const auto point=collider.points[face];const float dx=point.x-collider.screenCenter.x,dy=point.y-collider.screenCenter.y;
            collider.depths[face]=VDot(VGet(collider.faces[face].x-p.x,collider.faces[face].y-p.y,collider.faces[face].z-p.z),forward);
            collider.visible[face]=dx*dx+dy*dy>=Config::Studio::GIZMO_MIN_PIXELS*Config::Studio::GIZMO_MIN_PIXELS && Config::Studio::VIEWPORT.contains(static_cast<int>(point.x),static_cast<int>(point.y));
            collider.valid=collider.valid || collider.visible[face];
        }
        scene.setColliderGizmo(collider);return;
    }
    if(!project(gizmo.origin,gizmo.center) || !Config::Studio::VIEWPORT.contains(static_cast<int>(gizmo.center.x),static_cast<int>(gizmo.center.y)))
        {scene.setGizmo(gizmo);return;}
    const float depth=VDot(VGet(gizmo.origin.x-p.x,gizmo.origin.y-p.y,gizmo.origin.z-p.z),forward);
    gizmo.length=2*depth*tangent*Config::Studio::GIZMO_PIXELS*uiScale_/renderHeight_;
    gizmo.selected=scene.selected();
    for(int axis=0;axis<3;++axis)
    {
        if(scene.tool()==SceneEditor::Tool::Move && !scene.propertyEditable(0,axis))continue;
        gizmo.directions[static_cast<size_t>(axis)]=scene.tool()==SceneEditor::Tool::Rotate?scene.rotationAxis(axis):Vec3{axis==0?1.0f:0.0f,axis==1?1.0f:0.0f,axis==2?1.0f:0.0f};
        if(scene.tool()==SceneEditor::Tool::Rotate)
        {
            if(object.type==SceneEditor::Type::Island && axis!=1)continue;
            const auto direction=gizmo.directions[static_cast<size_t>(axis)];const VECTOR normal=VGet(direction.x,direction.y,direction.z);
            const VECTOR reference=std::abs(direction.y)<0.9f?VGet(0,1,0):VGet(0,0,1);
            const VECTOR u=VNorm(VCross(normal,reference)),v=VCross(normal,u);
            for(int sample=0;sample<=Config::Studio::ROTATION_SEGMENTS;++sample)
            {
                const float angle=Config::FULL_TURN*sample/Config::Studio::ROTATION_SEGMENTS;
                const VECTOR offset=VScale(VAdd(VScale(u,std::cos(angle)),VScale(v,std::sin(angle))),gizmo.length);
                gizmo.ringPoints[axis][sample]=project({gizmo.origin.x+offset.x,gizmo.origin.y+offset.y,gizmo.origin.z+offset.z},gizmo.rings[axis][sample]);
                if(sample>0 && gizmo.ringPoints[axis][sample] && gizmo.ringPoints[axis][sample-1])
                {
                    const auto a=gizmo.rings[axis][sample-1],b=gizmo.rings[axis][sample];
                    if((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)>Config::Studio::GIZMO_EPSILON)gizmo.axes[axis]=true;
                }
            }
            gizmo.valid=gizmo.valid || gizmo.axes[axis];continue;
        }
        const Vec3 end{gizmo.origin.x+(axis==0?gizmo.length:0),gizmo.origin.y+(axis==1?gizmo.length:0),gizmo.origin.z+(axis==2?gizmo.length:0)};
        if(!project(end,gizmo.ends[static_cast<size_t>(axis)]))continue;
        const float dx=gizmo.ends[static_cast<size_t>(axis)].x-gizmo.center.x,dy=gizmo.ends[static_cast<size_t>(axis)].y-gizmo.center.y;
        gizmo.axes[static_cast<size_t>(axis)]=dx*dx+dy*dy>=Config::Studio::GIZMO_MIN_PIXELS*Config::Studio::GIZMO_MIN_PIXELS;
        gizmo.valid=gizmo.valid || gizmo.axes[static_cast<size_t>(axis)];
    }
    scene.setGizmo(gizmo);
}

