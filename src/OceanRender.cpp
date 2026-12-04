#include "OceanRender.h"
#include "Camera.h"
#include "DxLib.h"
#include <algorithm>
#include <cmath>

namespace
{
    struct Constants {FLOAT4 forward,right,up,eyeTime,lower,upper,options,light;};
    static_assert(sizeof(Constants)==128,"Bo dem nuoc phai khop 8 float4");
    bool oceanResult(int value,const wchar_t* operation){if(value==-1){static_cast<void>(ErrorLogAdd(L"Lỗi miền đại dương: "));static_cast<void>(ErrorLogAdd(operation));static_cast<void>(ErrorLogAdd(L"\n"));}return value!=-1;}
}

#define ok(operation) oceanResult((operation),L"" #operation)

OceanRender::OceanRender()=default;
OceanRender::~OceanRender(){shutdown();}

void OceanRender::shutdown()
{
    bool success=true;
    for(auto& species:species_)
    {
        for(auto& pose:species.poses){if(pose.model>=0)success=ok(MV1DeleteModel(pose.model)) && success;pose=Pose{};}
        if(species.source>=0)success=ok(MV1DeleteModel(species.source)) && success;species=Species{};
    }
    for(int* shader:{&shader_,&veilShader_}){if(*shader>=0)success=ok(DeleteShader(*shader)) && success;*shader=-1;}
    if(bubbleTexture_>=0)success=ok(DeleteGraph(bubbleTexture_)) && success; bubbleTexture_=-1;bubbleDraws_=0;sharkDraws_=0;
    if(constants_>=0)success=ok(DeleteShaderConstantBuffer(constants_)) && success;constants_=-1;ready_=false;
    if(!success)static_cast<void>(ErrorLogAdd(L"Lỗi dọn tài nguyên miền đại dương\n"));
}

bool OceanRender::load()
{
    shutdown();shader_=LoadPixelShader(Config::Ocean::SHADER);veilShader_=LoadPixelShader(Config::Ocean::VEIL_SHADER);constants_=CreateShaderConstantBuffer(sizeof(Constants));
    if(shader_<0 || veilShader_<0 || constants_<0 || !createBubbleTexture())return false;
    for(size_t i=0;i<species_.size();++i)
    {
        auto& species=species_[i];species.source=MV1LoadModel(Config::Ocean::MODELS[i]);if(species.source<0)return false;
        if(!ok(MV1SetUseVertDifColor(species.source,FALSE)) || !ok(MV1SetUseZBuffer(species.source,TRUE)) || !ok(MV1SetWriteZBuffer(species.source,TRUE)))return false;
        const int materials=MV1GetMaterialNum(species.source);if(materials<0)return false;
        // Màu phản xạ nền giúp đọc hình cá khi mặt bên không nhận đèn hướng.
        for(int material=0;material<materials;++material){const auto color=MV1GetMaterialDifColor(species.source,material);if(color.r<0 || !ok(MV1SetMaterialAmbColor(species.source,material,color)))return false;}
        const int clip=MV1GetAnimIndex(species.source,L"Swim");if(clip<0)return false;species.duration=MV1GetAnimTotalTime(species.source,clip);if(!(species.duration>0))return false;
        if(!ok(MV1SetupReferenceMesh(species.source,-1,TRUE)))return false;const auto mesh=MV1GetReferenceMesh(species.source,-1,TRUE);
        if(!mesh.Vertexs || mesh.VertexNum<=0){static_cast<void>(MV1TerminateReferenceMesh(species.source,-1,TRUE));return false;}
        auto minimum=mesh.Vertexs[0].Position,maximum=minimum;
        for(int j=1;j<mesh.VertexNum;++j){const auto p=mesh.Vertexs[j].Position;minimum=VGet(std::min(minimum.x,p.x),std::min(minimum.y,p.y),std::min(minimum.z,p.z));maximum=VGet(std::max(maximum.x,p.x),std::max(maximum.y,p.y),std::max(maximum.z,p.z));}
        if(!ok(MV1TerminateReferenceMesh(species.source,-1,TRUE)))return false;const float extent=std::max({maximum.x-minimum.x,maximum.y-minimum.y,maximum.z-minimum.z});if(!(extent>0))return false;
        species.scale=Config::Ocean::MODEL_LENGTH[i]/extent;
        if(i==Config::Ocean::SHARK_SPECIES)species.center={(minimum.x+maximum.x)*.5f*species.scale,(minimum.y+maximum.y)*.5f*species.scale,(minimum.z+maximum.z)*.5f*species.scale};
        for(auto& pose:species.poses){pose.model=MV1DuplicateModel(species.source);if(pose.model<0)return false;pose.clip=MV1AttachAnim(pose.model,clip,-1,FALSE);if(pose.clip<0)return false;}
    }
    ready_=true;return true;
}

bool OceanRender::createBubbleTexture()
{
    const int size=Config::Ocean::BUBBLE_TEXTURE_SIZE,soft=MakeARGB8ColorSoftImage(size*2,size);if(soft<0)return false;
    bool success=true;
    for(int y=0;y<size && success;++y)for(int x=0;x<size*2 && success;++x)
    {
        const float u=(2*(x%size+.5f)/size-1),v=(2*(y+.5f)/size-1),radius=std::hypot(u,v);
        const float ring=std::exp(-(radius-.82f)*(radius-.82f)*230);
        const float highlight=std::exp(-((u+.48f)*(u+.48f)+(v+.58f)*(v+.58f))*100);
        const float inner=std::max(0.f,1-radius*radius)*.018f;
        // Nửa phải là bụi mềm, tránh các ô vuông khi hạt trôi gần camera.
        const float alpha=x<size?(radius<1?std::clamp(ring*.54f+highlight*.75f+inner,0.f,.9f):0):std::pow(std::max(0.f,1-radius),2.f);
        success=ok(DrawPixelSoftImage(soft,x,y,static_cast<int>(155+100*highlight),static_cast<int>(214+41*highlight),255,static_cast<int>(255*alpha)));
    }
    const int alpha=GetUseAlphaChannelGraphCreateFlag(),alphaTest=GetUseAlphaTestGraphCreateFlag();if(alpha<0 || alphaTest<0)success=false;
    if(success)success=ok(SetUseAlphaChannelGraphCreateFlag(TRUE)) && ok(SetUseAlphaTestGraphCreateFlag(FALSE));
    if(success){bubbleTexture_=CreateGraphFromSoftImage(soft);success=bubbleTexture_>=0;}
    if(alpha>=0)success=ok(SetUseAlphaChannelGraphCreateFlag(alpha)) && success;
    if(alphaTest>=0)success=ok(SetUseAlphaTestGraphCreateFlag(alphaTest)) && success;
    return ok(DeleteSoftImage(soft)) && success;
}

bool OceanRender::screen(int shader,const EnvironmentRegion::State& state,const Camera& camera,double time,float night,float hour,int width,int height)
{
    if(state.amount<=Config::Ocean::FISH_ALPHA_START)return true;if(!ready_)return false;
    auto* data=static_cast<Constants*>(GetBufferShaderConstantBuffer(constants_));if(!data)return false;
    const auto eye=camera.position(),target=camera.target();const auto forward=VNorm(VGet(target.x-eye.x,target.y-eye.y,target.z-eye.z)),right=VNorm(VCross(VGet(0,1,0),forward)),up=VCross(forward,right);
    data->forward={forward.x,forward.y,forward.z,std::tan(Config::CAMERA_FOV_DEG*Config::FULL_TURN/720)};data->right={right.x,right.y,right.z,static_cast<float>(width)/height};data->up={up.x,up.y,up.z,0};
    data->eyeTime={eye.x,eye.y,eye.z,static_cast<float>(std::fmod(time,3600))};data->lower={state.minimum.x,state.minimum.y,state.minimum.z,state.amount};data->upper={state.maximum.x,state.maximum.y,state.maximum.z,night};data->options={state.darkness,Config::Ocean::VEIL_DAY,Config::Ocean::VEIL_NIGHT,0};
    const auto moon = EnvironmentRegion::moonDirection(hour), sun = EnvironmentRegion::moonDirection(hour + 12);
    const float day = 1 - night;
    data->light = {day * sun.x + night * moon.x, day * sun.y + night * moon.y, day * sun.z + night * moon.z,
                   day * Config::Ocean::SUN_SHAFT_STRENGTH + night * Config::Ocean::MOON_SHAFT_STRENGTH};
    const float uv[6][2]={{0,0},{1,0},{0,1},{0,1},{1,0},{1,1}};std::array<VERTEX2DSHADER,6> quad{};
    for(size_t i=0;i<quad.size();++i){quad[i].pos=VGet(uv[i][0]*width,uv[i][1]*height,0);quad[i].rhw=1;quad[i].dif=GetColorU8(255,255,255,255);quad[i].u=uv[i][0];quad[i].v=uv[i][1];}
    bool success=ok(SetUseZBufferFlag(FALSE)) && ok(SetWriteZBufferFlag(FALSE)) && ok(SetDrawBlendMode(DX_BLENDMODE_ALPHA,255)) && ok(SetUseVertexShader(-1)) && ok(SetUsePixelShader(shader)) && ok(UpdateShaderConstantBuffer(constants_)) && ok(SetShaderConstantBuffer(constants_,DX_SHADERTYPE_PIXEL,Config::Ocean::CONSTANT_SLOT));
    if(success)success=ok(DrawPrimitive2DToShader(quad.data(),6,DX_PRIMTYPE_TRIANGLELIST));
    const bool restored=ok(SetUsePixelShader(-1)) & ok(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0)) & ok(SetUseZBuffer3D(TRUE)) & ok(SetWriteZBuffer3D(TRUE));return success && restored;
}

bool OceanRender::background(const EnvironmentRegion::State& state,const Camera& camera,double time,float night,float hour,int width,int height)
{
    return screen(shader_,state,camera,time,night,hour,width,height);
}

bool OceanRender::veil(const EnvironmentRegion::State& state,const Camera& camera,double time,float night,float hour,int width,int height)
{
    return screen(veilShader_,state,camera,time,night,hour,width,height);
}

bool OceanRender::life(const EnvironmentRegion::State& state,const Camera& camera,double time,float night)
{
    fishDraws_=0;poseUpdates_=0;bubbleDraws_=0;sharkDraws_=0;if(state.amount<=Config::Ocean::FISH_ALPHA_START)return true;if(!ready_)return false;
    const float amount=state.amount*(1-state.darkness);
    if(amount<=Config::Ocean::FISH_ALPHA_START)return true;
    bool success=ok(SetUseVertexShader(-1)) && ok(SetUsePixelShader(-1)) && ok(SetUseLighting(TRUE));const auto eye=camera.position();
    for(int i=0;i<Config::Ocean::FISH_COUNT && success;++i)
    {
        const auto fish=EnvironmentRegion::fish(state,i,time);const bool shark=fish.species==Config::Ocean::SHARK_SPECIES;const float distance=std::sqrt((fish.position.x-eye.x)*(fish.position.x-eye.x)+(fish.position.y-eye.y)*(fish.position.y-eye.y)+(fish.position.z-eye.z)*(fish.position.z-eye.z));if(distance>(shark?Config::Ocean::SHARK_DISTANCE:Config::Ocean::FISH_DISTANCE))continue;
        auto& species=species_[fish.species];auto& pose=species.poses[fish.phase];const auto tick=static_cast<long long>(std::floor(time*Config::Ocean::POSE_HZ));
        if(pose.tick!=tick){const double seconds=static_cast<double>(tick)/Config::Ocean::POSE_HZ*Config::Ocean::ANIMATION_SPEED[fish.species]+fish.phase*species.duration/(Config::Ocean::POSE_PHASES*Config::Ocean::ANIMATION_FPS);success=ok(MV1SetAttachAnimTime(pose.model,pose.clip,static_cast<float>(std::fmod(seconds*Config::Ocean::ANIMATION_FPS,species.duration)))) && success;pose.tick=tick;++poseUpdates_;}
        const float scale=species.scale;
        // Gốc GLB nằm ở đáy; bù tâm thân để quỹ đạo vẫn đúng khi phóng đại.
        const auto rotation=MMult(MMult(MGetRotX(fish.pitch),MGetRotY(fish.yaw)),MGetRotZ(fish.roll));
        const auto offset=VTransform(VGet(species.center.x,species.center.y,species.center.z),rotation);
        success=ok(MV1SetScale(pose.model,VGet(scale,scale,scale))) && ok(MV1SetRotationXYZ(pose.model,VGet(fish.pitch,fish.yaw,fish.roll))) && ok(MV1SetPosition(pose.model,VGet(fish.position.x-offset.x,fish.position.y-offset.y,fish.position.z-offset.z))) && ok(MV1SetOpacityRate(pose.model,amount)) && ok(MV1SetWriteZBuffer(pose.model,amount>=Config::Ocean::SEA_HIDE_AMOUNT?TRUE:FALSE)) && success;
        if(success)
        {
            float fogStart=0,fogEnd=0;bool fogSaved=false;
            if(shark){fogSaved=ok(GetFogStartEnd(&fogStart,&fogEnd));success=fogSaved && ok(SetFogStartEnd(fogStart+(Config::Ocean::SHARK_FOG_START-fogStart)*state.amount,fogEnd+(Config::Ocean::SHARK_FOG_END-fogEnd)*state.amount));}
            if(success){success=ok(MV1DrawModel(pose.model));++fishDraws_;if(shark)++sharkDraws_;}
            // Chỉ bóng khổng lồ xuyên sương xa hơn; các vật còn lại giữ sương gốc.
            if(fogSaved)success=ok(SetFogStartEnd(fogStart,fogEnd)) && success;
        }
    }
    std::array<VERTEX3D,Config::Ocean::DUST_COUNT*6> vertices{};int count=0;
    const auto target=camera.target();const auto forward=VNorm(VGet(target.x-eye.x,target.y-eye.y,target.z-eye.z)),right=VNorm(VCross(VGet(0,1,0),forward)),up=VCross(forward,right);
    const int corners[6]={0,1,2,0,2,3};
    for(int i=0;i<Config::Ocean::DUST_COUNT;++i)
    {
        const auto p=EnvironmentRegion::dust(state,i,time);const float distance=std::sqrt((p.x-eye.x)*(p.x-eye.x)+(p.y-eye.y)*(p.y-eye.y)+(p.z-eye.z)*(p.z-eye.z));if(distance>Config::Ocean::DUST_DISTANCE)continue;
        const float size=Config::Ocean::DUST_SIZE+Config::Ocean::DUST_SIZE_VARIATION*(i%7)/6.f;const float alpha=amount*(1-distance/Config::Ocean::DUST_DISTANCE)*(.20f+.10f*night);
        for(int j=0;j<6;++j){const int c=corners[j];const float x=c==0 || c==3?-size:size,y=c<2?-size:size;auto& vertex=vertices[count++];vertex.pos=VGet(p.x+right.x*x+up.x*y,p.y+right.y*x+up.y*y,p.z+right.z*x+up.z*y);vertex.norm=VScale(forward,-1);vertex.dif=GetColorU8(120,215,225,static_cast<int>(255*alpha));vertex.u=c==0 || c==3?.5f:1.f;vertex.v=c<2?1.f:0.f;}
    }
    success=ok(SetUseLighting(FALSE)) && ok(SetWriteZBuffer3D(FALSE)) && ok(SetDrawBlendMode(DX_BLENDMODE_ADD,255)) && success;
    if(count && success)success=ok(DrawPolygon3D(vertices.data(),count/3,bubbleTexture_,TRUE));
    struct Sprite {EnvironmentRegion::Bubble bubble;float depth,distance;};
    std::array<Sprite,Config::Ocean::BUBBLE_COUNT> sprites{};int spriteCount=0;
    for(int i=0;i<Config::Ocean::BUBBLE_COUNT;++i)
    {
        const auto bubble=EnvironmentRegion::bubble(state,i,time);const auto p=bubble.position;
        const auto delta=VGet(p.x-eye.x,p.y-eye.y,p.z-eye.z);const float distance=VSize(delta),depth=VDot(delta,forward);
        if(distance>Config::Ocean::BUBBLE_DISTANCE || depth<=Config::CAMERA_NEAR || bubble.alpha<=0)continue;
        sprites[spriteCount++]={bubble,depth,distance};
    }
    std::sort(sprites.begin(),sprites.begin()+spriteCount,[](const Sprite& a,const Sprite& b){return a.depth>b.depth;});
    std::array<VERTEX3D,Config::Ocean::BUBBLE_COUNT*6> bubbles{};int bubbleVertices=0;
    for(int i=0;i<spriteCount;++i)
    {
        const auto& sprite=sprites[i];const auto& bubble=sprite.bubble;const auto p=bubble.position;
        const float fade=std::clamp((Config::Ocean::BUBBLE_DISTANCE-sprite.distance)/(Config::Ocean::BUBBLE_DISTANCE*.35f),0.f,1.f);
        const float alpha=amount*bubble.alpha*fade*(Config::Ocean::BUBBLE_ALPHA_DAY+(Config::Ocean::BUBBLE_ALPHA_NIGHT-Config::Ocean::BUBBLE_ALPHA_DAY)*night);
        for(int j=0;j<6;++j){const int c=corners[j];const float u=c==0 || c==3?0.f:1.f,v=c<2?1.f:0.f;auto& vertex=bubbles[bubbleVertices++];vertex.pos=VGet(p.x+right.x*(u*2-1)*bubble.radius+up.x*(1-v*2)*bubble.radius,p.y+right.y*(u*2-1)*bubble.radius+up.y*(1-v*2)*bubble.radius,p.z+right.z*(u*2-1)*bubble.radius+up.z*(1-v*2)*bubble.radius);vertex.norm=VScale(forward,-1);vertex.dif=GetColorU8(255,255,255,static_cast<int>(255*alpha));vertex.u=u*.5f;vertex.v=v;}
    }
    success=ok(SetDrawBlendMode(DX_BLENDMODE_ALPHA,255)) && success;
    if(bubbleVertices && success){success=ok(DrawPolygon3D(bubbles.data(),bubbleVertices/3,bubbleTexture_,TRUE));if(success)bubbleDraws_=spriteCount;}
    const bool restored=ok(SetWriteZBuffer3D(TRUE)) & ok(SetDrawBlendMode(DX_BLENDMODE_NOBLEND,0)) & ok(SetUseLighting(TRUE));return success && restored;
}

#undef ok
