#include "ButterflyLod.h"

#include <algorithm>
#include <cmath>

namespace
{
    using namespace ButterflyLodData;
    constexpr int PATTERN_WIDTH=TILE_SIZE*COLUMNS, PATTERN_HEIGHT=TILE_SIZE*ROWS;
    constexpr int PALETTES=static_cast<int>(Config::BUTTERFLY_PALETTES.size());
    constexpr int ATLAS_WIDTH=PATTERN_WIDTH*PALETTES, ATLAS_HEIGHT=PATTERN_HEIGHT*2;
    static_assert(Config::Dream::PALETTES.size()==Config::BUTTERFLY_PALETTES.size());

    int tintChannel(int paletteChannel,int brightness)
    {
        return (paletteChannel*brightness+127)/255;
    }
}

int ButterflyAnimation::phase(int key,float clipTicks)
{
    constexpr int phases=Config::Effects::BUTTERFLY_POSE_PHASES;
    const double seconds=std::fmod(static_cast<double>(key)*Config::BUTTERFLY_PHASE,
                                   static_cast<double>(clipTicks)/Config::BUTTERFLY_ANIMATION_FPS);
    return std::clamp(static_cast<int>(seconds*Config::BUTTERFLY_ANIMATION_FPS/clipTicks*phases),0,phases-1);
}

float ButterflyAnimation::frame(long long tick,int rate,int phase,float clipTicks)
{
    return static_cast<float>(std::fmod(static_cast<double>(tick)/rate*Config::BUTTERFLY_ANIMATION_FPS+
        static_cast<double>(phase)*clipTicks/Config::Effects::BUTTERFLY_POSE_PHASES,static_cast<double>(clipTicks)));
}

ButterflyLod::~ButterflyLod()
{
    if(atlas_>=0 && DeleteGraph(atlas_)==-1) ErrorLogAdd(L"Không dọn được atlas bướm xa.\n");
}

bool ButterflyLod::loadAtlas()
{
    BASEIMAGE pattern{},atlas{};
    if(CreateBaseImageToFile(Config::Effects::BUTTERFLY_LOD_TEXTURE,&pattern)==-1)return false;
    const bool valid=pattern.Width==PATTERN_WIDTH && pattern.Height==PATTERN_HEIGHT;
    const bool created=valid && CreateARGB8ColorBaseImage(ATLAS_WIDTH,ATLAS_HEIGHT,&atlas)!=-1;
    bool ok=created;
    for(int y=0;ok && y<PATTERN_HEIGHT;++y)for(int x=0;ok && x<PATTERN_WIDTH;++x)
    {
        int red=0,green=0,blue=0,alpha=0;
        if(GetPixelBaseImage(&pattern,x,y,&red,&green,&blue,&alpha)==-1){ok=false;break;}
        const int light=std::max({red,green,blue}),dark=std::min({red,green,blue});
        const bool tinted=light>127 && (light-dark)*100>light*35;
        for(int row=0;row<2;++row)for(int i=0;i<PALETTES;++i)
        {
            const int color=row==0?Config::BUTTERFLY_PALETTES[i]:Config::Dream::PALETTES[i];
            ok=(SetPixelBaseImage(&atlas,x+i*PATTERN_WIDTH,y+row*PATTERN_HEIGHT,
                tinted?tintChannel((color>>16)&255,light):red,
                tinted?tintChannel((color>>8)&255,light):green,
                tinted?tintChannel(color&255,light):blue,alpha)!=-1) && ok;
        }
    }
    ok=(ReleaseBaseImage(&pattern)!=-1) && ok;
    if(ok)
    {
        const int oldAlpha=GetUseAlphaChannelGraphCreateFlag();
        if(oldAlpha>=0)
        {
            if(SetUseAlphaChannelGraphCreateFlag(TRUE)!=-1)atlas_=CreateGraphFromBaseImage(&atlas);
            ok=SetUseAlphaChannelGraphCreateFlag(oldAlpha)!=-1 && atlas_>=0;
        }
        else ok=false;
    }
    if(created)ok=(ReleaseBaseImage(&atlas)!=-1) && ok;
    return ok;
}

bool ButterflyLod::samplePoses(int model,float clipTicks)
{
    std::array<int,panels.size()> bones{};
    std::array<MATRIX,panels.size()> toBone{};
    for(size_t i=0;i<panels.size();++i)
    {
        bones[i]=MV1SearchFrame(model,panels[i].frame);
        if(bones[i]<0)return false;
        toBone[i]=MInverse(MV1GetFrameLocalWorldMatrix(model,bones[i]));
    }
    const int clip=MV1AttachAnim(model,Config::BUTTERFLY_FLY_CLIP);
    if(clip<0 || std::abs(MV1GetAttachAnimTotalTime(model,clip)-clipTicks)>.01f)return false;
    float radiusSquared=0;
    for(size_t i=0;i<poses_.size();++i)
    {
        if(MV1SetAttachAnimTime(model,clip,clipTicks*static_cast<float>(i)/poses_.size())==-1)return false;
        for(size_t part=0;part<panels.size();++part)
        {
            // Bốn cánh chỉ thuộc một xương mỗi cánh. Bỏ qua toàn bộ skinning trong vòng vẽ.
            const MATRIX pose=MMult(toBone[part],MV1GetFrameLocalWorldMatrix(model,bones[part]));
            for(size_t corner=0;corner<4;++corner)
            {
                const auto point=VTransform(panels[part].corners[corner],pose);
                const float lengthSquared=VSquareSize(point);
                if(!std::isfinite(lengthSquared))return false;
                poses_[i][part*4+corner]=point;
                radiusSquared=std::max(radiusSquared,lengthSquared);
            }
        }
    }
    radius_=std::sqrt(radiusSquared);
    return radius_>0;
}

bool ButterflyLod::load(int source,float clipTicks)
{
    const int model=MV1DuplicateModel(source);
    if(model<0)return false;
    const bool ready=MV1SetScale(model,VGet(1,1,1))!=-1 && samplePoses(model,clipTicks);
    const bool released=MV1DeleteModel(model)!=-1;
    if(!ready || !released || !loadAtlas())return false;
    constexpr std::array<unsigned short,6> QUAD{0,1,2,0,2,3};
    for(size_t i=0;i<Vertices*Capacity/4;++i)
        for(size_t j=0;j<QUAD.size();++j)indices_[i*6+j]=static_cast<unsigned short>(i*4+QUAD[j]);
    return true;
}

void ButterflyLod::begin(double sceneTime,const std::array<float,4>& nearPlane,
                        float focalPixels,float dreamAmount,bool opaque)
{
    if(sceneTime<lastSceneTime_)distant_.fill(false);
    lastSceneTime_=sceneTime;
    count_=0;
    nearPlane_=nearPlane;
    focalPixels_=focalPixels;
    const int tint=static_cast<int>(std::lround(dreamAmount*Config::Dream::TINT_STEPS));
    tintRow_=tint==Config::Dream::TINT_STEPS?1:0;
    // Trong lúc chuyển vùng, vật liệu gốc giữ màu trung gian và độ trong suốt.
    eligible_=opaque && (tint==0 || tint==Config::Dream::TINT_STEPS);
}

bool ButterflyLod::queue(const ButterflyInstance& instance)
{
    if(!eligible_ || instance.rare || count_==Capacity || instance.index<0 || instance.index>=Capacity)return false;
    const auto& p=instance.position;
    const float depth=nearPlane_[0]*p.x+nearPlane_[1]*p.y+nearPlane_[2]*p.z+nearPlane_[3]+Config::CAMERA_NEAR;
    const float radius=radius_*instance.scale;
    auto& distant=distant_[instance.index];
    // Dùng hai ngưỡng để bướm không nhấp nháy mức chi tiết ở rìa khoảng cách.
    const float pixelLimit=distant?Config::Effects::BUTTERFLY_LOD_EXIT_PX:Config::Effects::BUTTERFLY_LOD_ENTER_PX;
    distant=depth>radius && radius*(2*focalPixels_)<=pixelLimit*(depth-radius);
    if(!distant)return false;
    instances_[count_++]=instance;
    return true;
}

bool ButterflyLod::draw(double time,float clipTicks)
{
    if(count_==0)return true;
    constexpr int rate=Config::Effects::BUTTERFLY_FAR_HZ;
    const long long tick=static_cast<long long>(std::floor(time*rate));
    constexpr std::array<float,4> U{0,1,1,0},V{0,0,1,1};
    const COLOR_U8 white=GetColorU8(255,255,255,255);
    for(int i=0;i<count_;++i)
    {
        const auto& instance=instances_[i];
        const float frame=ButterflyAnimation::frame(tick,rate,ButterflyAnimation::phase(instance.key,clipTicks),clipTicks);
        const size_t sample=static_cast<size_t>(std::lround(frame/clipTicks*poses_.size()))%poses_.size();
        const auto& vertices=poses_[sample];
        MATRIX world=MMult(MGetRotY(instance.yaw),MGetRotZ(instance.roll));
        for(int row=0;row<3;++row)for(int column=0;column<3;++column)world.m[row][column]*=instance.scale;
        world.m[3][0]=instance.position.x;
        world.m[3][1]=instance.position.y;
        world.m[3][2]=instance.position.z;
        for(size_t j=0;j<Vertices;++j)
        {
            auto& vertex=vertices_[i*Vertices+j];
            vertex.pos=VTransform(vertices[j],world);
            vertex.dif=white;
            const size_t part=j/4, corner=j%4;
            vertex.u=(instance.palette*PATTERN_WIDTH+(part%COLUMNS+U[corner])*TILE_SIZE)/ATLAS_WIDTH;
            vertex.v=(tintRow_*PATTERN_HEIGHT+(part/COLUMNS+V[corner])*TILE_SIZE)/ATLAS_HEIGHT;
        }
    }

    int blend=0,blendAmount=0,alpha=0,reference=0;
    const int mode=GetDrawMode(),culling=GetUseBackCulling();
    if(mode<0 || culling<0 || GetDrawBlendMode(&blend,&blendAmount)==-1 || GetDrawAlphaTest(&alpha,&reference)==-1)
        return false;
    bool ok=SetUseBackCulling(DX_CULLING_NONE)!=-1 && SetUseLighting(FALSE)!=-1 &&
        SetDrawMode(DX_DRAWMODE_BILINEAR)!=-1 && SetDrawBlendMode(DX_BLENDMODE_NOBLEND,255)!=-1 &&
        SetDrawAlphaTest(DX_CMP_GREATER,Config::Effects::BUTTERFLY_LOD_ALPHA)!=-1;
    if(ok)ok=DrawPolygonIndexed3D(vertices_.data(),static_cast<int>(count_*Vertices),indices_.data(),
                                  static_cast<int>(count_*Triangles),atlas_,TRUE)!=-1;
    return (SetDrawAlphaTest(alpha,reference)!=-1) & (SetDrawBlendMode(blend,blendAmount)!=-1) &
        (SetDrawMode(mode)!=-1) & (SetUseLighting(TRUE)!=-1) & (SetUseBackCulling(culling)!=-1) & ok;
}
