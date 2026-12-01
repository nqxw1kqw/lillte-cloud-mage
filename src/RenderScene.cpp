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
    dreamAmount_=0;dreamGlowDraws_=0;dreamMoteDraws_=0;dreamWispDraws_=0;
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
    updateStudioLights(clouds,camera);drawEditorObjects(clouds);drawTransparentWorld(nullptr,clouds,camera);
    if(editorView && editor_)
    {
        for(int i=0;i<editor_->count();++i)if(editor_->at(i).type==SceneEditor::Type::Camera && editor_->visible(editor_->at(i)))
        {
            Vec3 p;if(!editor_->position(editor_->at(i),clouds,0,p))continue;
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
        const float distance=std::max(.0001f,std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z)),ratio=distance/light.range;
        const float fade=std::max(0.0f,1-ratio),diffuse=std::max(0.0f,(normal.x*d.x+normal.y*d.y+normal.z*d.z)/distance);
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
    if(!editor_ || editor_->selected()<0)return;
    const int selected=editor_->selected();const auto& object=editor_->at(selected);
    check(SetUseLighting(FALSE),L"Màu khung va chạm/đèn editor");
    check(SetUseZBuffer3D(FALSE),L"Khung va chạm nhìn qua vật thể");
    ScenePhysics physics;physics.bind(*editor_,clouds);ScenePhysics::Box box;
    if(physics.box(selected,clouds.renderTime(),box))
    {
        std::array<VECTOR,8> points{};
        for(int i=0;i<8;++i)
        {
            const float x=(i&1)?box.half.x:-box.half.x,y=(i&2)?box.half.y:-box.half.y,z=(i&4)?box.half.z:-box.half.z;
            points[static_cast<size_t>(i)]=VGet(box.center.x+box.axes[0].x*x+box.axes[1].x*y+box.axes[2].x*z,
                box.center.y+box.axes[0].y*x+box.axes[1].y*y+box.axes[2].y*z,box.center.z+box.axes[0].z*x+box.axes[1].z*y+box.axes[2].z*z);
        }
        for(int i=0;i<8;++i)for(int bit:{1,2,4})if(!(i&bit))check(DrawLine3D(points[static_cast<size_t>(i)],points[static_cast<size_t>(i|bit)],GetColor(100,235,210)),L"Viền hộp va chạm");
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

void Render::drawTransparentWorld(const Player* player,const CloudField& clouds,const Camera& camera)
{
    if(!editor_)return;
    struct Entry { int index;float depth; };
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
        if(object.type==SceneEditor::Type::Island && !devSettings().islands)continue;
        if(object.type==SceneEditor::Type::CourseCloud && (object.anchor<0 || object.anchor>=clouds.count() || !clouds.at(object.anchor).solidAt(clouds.renderTime())))continue;
        Vec3 position;
        if(object.type==SceneEditor::Type::PlayerStart && player)position=player->position();
        else if(!editor_->position(object,clouds,clouds.renderTime(),position))continue;
        Vec3 center{0,Config::Editor::PICK_CENTER_Y[static_cast<size_t>(object.type)],0};
        if(object.type==SceneEditor::Type::Model)center=studioModels_[static_cast<size_t>(i)].center;
        const auto offset=editor_->transformVector(object,center);position={position.x+offset.x,position.y+offset.y,position.z+offset.z};
        if(object.type==SceneEditor::Type::Sea)position={target.x,editor_->seaLevel(),target.z};
        queue[count++]={i,(position.x-eye.x)*forward.x+(position.y-eye.y)*forward.y+(position.z-eye.z)*forward.z};
    }
    std::sort(queue.begin(),queue.begin()+count,[](const Entry& a,const Entry& b){return a.depth==b.depth?a.index<b.index:a.depth>b.depth;});
    transparentPass_=true;
    for(int i=0;i<count;++i)
    {
        const auto& object=editor_->at(queue[i].index);transparentSurface_=&object.surface;
        switch(object.type)
        {
        case SceneEditor::Type::Island:drawEnvironmentScene(clouds,*player,camera);break;
        case SceneEditor::Type::CourseCloud:drawClouds(clouds,editor_->open()?camera.target():player->position());break;
        case SceneEditor::Type::PlayerStart:drawWitch(*player);break;
        case SceneEditor::Type::Sea:drawSea(editor_->open()?camera.target():player->position(),effectTime(clouds.renderTime()));break;
        default:drawEditorObjects(clouds);break;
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

void Render::bindModelTexture(int model,TextureBinding& binding,int graph,const SceneEditor::Surface& surface)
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
            const int added=MV1AddTextureGraphHandle(model,L"Crow Albedo",graph,desired==2?TRUE:FALSE,DX_TEXADDRESS_WRAP,DX_TEXADDRESS_WRAP,DX_DRAWMODE_BILINEAR);check(added,L"Thêm khe texture riêng");
            if(added!=-1) {const int count=MV1GetTextureNum(model);check(count>0?0:-1,L"Đọc khe texture vừa thêm");if(count>0)binding.slot=count-1;}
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

int Render::polygonTexture(const SceneEditor::Surface& surface) const
{
    // Hàm vẽ polygon của DxLib cần DX_NONE_GRAPH; -1 chỉ là handle không hợp lệ.
    const int graph=textureGraph(surface);return graph>=0?graph:static_cast<int>(DX_NONE_GRAPH);
}

int Render::alphaReference(const SceneEditor::Surface& surface)
{
    return static_cast<int>(std::clamp(surface.alphaCutoff,0.f,1.f)*Config::Editor::ALPHA_CHANNEL_MAX);
}

Render::SurfaceAlpha Render::beginSurfaceAlpha(const SceneEditor::Surface& surface,bool shader)
{
    SurfaceAlpha state;state.transparent=surface.alphaMode==2;
    if(!state.transparent && (surface.alphaMode!=1 || textureGraph(surface)<0))return state;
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

void Render::drawSurfacePolygons(const void* vertices,int count,const SceneEditor::Surface& surface,const wchar_t* label)
{
    const auto state=beginSurfaceAlpha(surface);
    check(DrawPolygon3D(static_cast<const VERTEX3D*>(vertices),count,polygonTexture(surface),state.transparent?TRUE:FALSE),label);
    endSurfaceAlpha(state);
}

void Render::drawSurfaceIndexed(const void* vertices,int vertexCount,const unsigned short* indices,int count,const SceneEditor::Surface& surface,const wchar_t* label)
{
    const auto state=beginSurfaceAlpha(surface);
    check(DrawPolygonIndexed3D(static_cast<const VERTEX3D*>(vertices),vertexCount,indices,count,polygonTexture(surface),state.transparent?TRUE:FALSE),label);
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
    clearSceneTextures();
    studioRevision_=0;
}

void Render::syncStudioModels()
{
    if(!editor_ || studioRevision_==editor_->revision())return;
    studioRevision_=editor_->revision();
    for(size_t i=0;i<studioModels_.size();++i)
    {
        auto& cached=studioModels_[i];std::filesystem::path file;
        if(i<static_cast<size_t>(editor_->count()) && editor_->at(static_cast<int>(i)).type==SceneEditor::Type::Model)
            file=editor_->modelFile(editor_->at(static_cast<int>(i)));
        if(cached.file==file)continue;
        if(cached.handle>=0)check(MV1DeleteModel(cached.handle),L"Thay model của cảnh");
        cached=StudioModel{};cached.file=file;if(file.empty())continue;
        cached.handle=MV1LoadModel(file.c_str());check(cached.handle,L"Nạp model dự án");
        if(cached.handle<0)continue;
        const int materials=MV1GetMaterialNum(cached.handle);check(materials,L"Số vật liệu model dự án");
        if(materials>=0)for(int material=0;material<materials;++material)
        {
            const auto color=MV1GetMaterialEmiColor(cached.handle,material);
            cached.emissions.push_back({color.r,color.g,color.b,color.a});
        }
        if(MV1SetupReferenceMesh(cached.handle,-1,TRUE)==-1) {check(-1,L"Đọc khung bao model");continue;}
        const auto mesh=MV1GetReferenceMesh(cached.handle,-1,TRUE);
        if(mesh.Vertexs && mesh.VertexNum>0)
        {
            Vec3 minimum{FLT_MAX,FLT_MAX,FLT_MAX},maximum{-FLT_MAX,-FLT_MAX,-FLT_MAX};
            for(int vertex=0;vertex<mesh.VertexNum;++vertex)
            {
                const auto p=mesh.Vertexs[vertex].Position;
                minimum={std::min(minimum.x,p.x),std::min(minimum.y,p.y),std::min(minimum.z,p.z)};
                maximum={std::max(maximum.x,p.x),std::max(maximum.y,p.y),std::max(maximum.z,p.z)};
            }
            const float extent=std::max({maximum.x-minimum.x,maximum.y-minimum.y,maximum.z-minimum.z});
            cached.scale=extent>0?Config::Editor::MODEL_HEIGHT/extent:1;
            cached.origin={(minimum.x+maximum.x)*.5f,minimum.y,(minimum.z+maximum.z)*.5f};
            cached.half={(maximum.x-minimum.x)*cached.scale*.5f,(maximum.y-minimum.y)*cached.scale*.5f,(maximum.z-minimum.z)*cached.scale*.5f};
            cached.center={0,cached.half.y,0};
        }
        check(MV1TerminateReferenceMesh(cached.handle,-1,TRUE),L"Dọn khung bao model");
    }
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
    return model.handle>=0 && scene.fitCollider(model.half,model.center);
}

void Render::drawStudioModel(int index,const CloudField& clouds)
{
    const auto& model=studioModels_[static_cast<size_t>(index)];if(model.handle<0)return;
    const auto& object=editor_->at(index);Vec3 position;
    if(!editor_->position(object,clouds,clouds.renderTime(),position) || outsideView(position,editor_->radius(object)*2))return;
    const auto x=editor_->transformVector(object,{model.scale,0,0});
    const auto y=editor_->transformVector(object,{0,model.scale,0});
    const auto z=editor_->transformVector(object,{0,0,model.scale});
    const auto base=editor_->transformVector(object,{-model.origin.x*model.scale,-model.origin.y*model.scale,-model.origin.z*model.scale});
    MATRIX matrix=MGetIdent();
    matrix.m[0][0]=x.x;matrix.m[0][1]=x.y;matrix.m[0][2]=x.z;
    matrix.m[1][0]=y.x;matrix.m[1][1]=y.y;matrix.m[1][2]=y.z;
    matrix.m[2][0]=z.x;matrix.m[2][1]=z.y;matrix.m[2][2]=z.z;
    matrix.m[3][0]=position.x+base.x;matrix.m[3][1]=position.y+base.y;matrix.m[3][2]=position.z+base.z;
    check(MV1SetMatrix(model.handle,matrix),L"Biến đổi model dự án");
    check(MV1SetUseZBuffer(model.handle,TRUE),L"Độ sâu model dự án");
    check(MV1SetWriteZBuffer(model.handle,object.surface.alphaMode==2?FALSE:TRUE),L"Ghi độ sâu model dự án");
    const auto& surface=object.surface;
    bindModelTexture(model.handle,studioModels_[static_cast<size_t>(index)].texture,textureGraph(surface),surface);
    const float brightness=surface.shader==1?1+surface.emission:1;
    check(MV1SetDifColorScale(model.handle,GetColorF(surface.tint.x*brightness,surface.tint.y*brightness,surface.tint.z*brightness,1)),L"Màu vật liệu model dự án");
    for(size_t i=0;i<model.emissions.size();++i)
    {
        const auto& old=model.emissions[i];
        check(MV1SetMaterialEmiColor(model.handle,static_cast<int>(i),GetColorF(old[0]+surface.tint.x*surface.emission,old[1]+surface.tint.y*surface.emission,old[2]+surface.tint.z*surface.emission,old[3])),L"Phát sáng model dự án");
    }
    check(SetUseLighting(surface.shader==0?TRUE:FALSE),L"Chế độ ánh sáng model dự án");
    check(MV1DrawModel(model.handle),L"Vẽ model dự án");
    check(SetUseLighting(FALSE),L"Khôi phục màu đồ trang trí");
}

bool Render::importStudioModel(const std::filesystem::path& source,const std::filesystem::path& projectRoot,std::filesystem::path& relative)
{
    int handle=-1;
    try
    {
        studioImportError_=L"Không đọc được định dạng model";
        const auto absolute=std::filesystem::absolute(source);
        handle=MV1LoadModel(absolute.c_str());if(handle<0) {check(handle,L"Đọc model nhập");return false;}
        const int textures=MV1GetTextureNum(handle);if(textures<0)throw std::runtime_error("textures");
        studioImportError_=L"Không tạo được thư mục nhập tài nguyên";
        const auto imported=projectRoot/L"assets/models/imported";std::filesystem::create_directories(imported);
        std::filesystem::path folder;
        for(unsigned suffix=1;;++suffix)
        {
            folder=imported/(absolute.stem().wstring()+L"-"+std::to_wstring(suffix));
            if(std::filesystem::create_directory(folder))break;
        }
        for(int i=0;i<textures;++i)for(bool alpha:{false,true})
        {
            const wchar_t* raw=alpha?MV1GetTextureAlphaFilePath(handle,i):MV1GetTextureColorFilePath(handle,i);
            if(!raw || !raw[0])continue;
            studioImportError_=L"Thiếu texture mà model tham chiếu";
            auto original=std::filesystem::path(raw);if(original.is_relative())original=absolute.parent_path()/original;
            if(!std::filesystem::is_regular_file(original))throw std::runtime_error("texture missing");
            const auto target=std::filesystem::relative(original,absolute.parent_path());
            studioImportError_=L"Texture phải nằm trong thư mục model hoặc thư mục con";
            if(!EngineProject::relativePath(target))throw std::runtime_error("texture outside package");
            studioImportError_=L"Không sao chép được texture";
            std::filesystem::create_directories((folder/target).parent_path());
            if(!std::filesystem::exists(folder/target))std::filesystem::copy_file(original,folder/target);
        }
        // DxLib ghi đường dẫn texture tương đối theo nơi đã nạp model.
        // Nạp bản sao ở đích trước khi xuất để gói không trỏ về máy nguồn.
        const auto copied=folder/(L"source-"+absolute.filename().wstring());std::filesystem::copy_file(absolute,copied);
        check(MV1DeleteModel(handle),L"Dọn model nguồn sau sao chép");handle=-1;
        handle=MV1LoadModel(copied.c_str());if(handle<0)throw std::runtime_error("copied model failed");
        const auto destination=folder/(absolute.stem().wstring()+L".mv1");
        studioImportError_=L"Không ghi được model MV1";
        const int saved=MV1SaveModelToMV1File(handle,destination.c_str());check(saved,L"Đóng gói model MV1");
        check(MV1DeleteModel(handle),L"Dọn model sau nhập");handle=-1;
        if(saved!=0)return false;
        studioImportError_=L"Texture của model vẫn trỏ ra ngoài gói tài nguyên";
        handle=MV1LoadModel(destination.c_str());if(handle<0)throw std::runtime_error("package reload failed");
        const int savedTextures=MV1GetTextureNum(handle);if(savedTextures<0)throw std::runtime_error("package textures");
        for(int i=0;i<savedTextures;++i)for(bool alpha:{false,true})
        {
            const wchar_t* raw=alpha?MV1GetTextureAlphaFilePath(handle,i):MV1GetTextureColorFilePath(handle,i);
            if(!raw || !raw[0])continue;
            const auto path=std::filesystem::path(raw);
            if(!EngineProject::relativePath(path) || !std::filesystem::is_regular_file(folder/path))
                throw std::runtime_error("package texture outside folder");
        }
        check(MV1DeleteModel(handle),L"Dọn model kiểm tra gói");handle=-1;
        relative=std::filesystem::relative(destination,projectRoot);return true;
    }
    catch(const std::exception&)
    {
        if(handle>=0)check(MV1DeleteModel(handle),L"Dọn model nhập lỗi");return false;
    }
}

void Render::updateEditorGizmo(SceneEditor& scene,const CloudField& clouds,const Camera& camera) const
{
    SceneEditor::Gizmo gizmo;
    scene.setColliderGizmo({});
    if(!scene.externalUi() || !scene.open() || scene.tool()==SceneEditor::Tool::Select || scene.selected()<0 ||
        !scene.visible(scene.at(scene.selected())) || renderHeight_<=0 || uiScale_<=0)
        {scene.setGizmo(gizmo);return;}
    if(!scene.position(scene.at(scene.selected()),clouds,clouds.renderTime(),gizmo.origin)) {scene.setGizmo(gizmo);return;}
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
        if(!scene.componentAllowed() || !object.collider.enabled)return;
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

