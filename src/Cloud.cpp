#include "Cloud.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>

void CloudSurface::addTriangle(const Vec3& a, const Vec3& b, const Vec3& c)
{
    footprint_.push_back(a);
    footprint_.push_back(b);
    footprint_.push_back(c);
    baked_=false;
    const float bx=b.x-a.x,bz=b.z-a.z,cx=c.x-a.x,cz=c.z-a.z;
    const float determinant=bx*cz-cx*bz;
    if (determinant<=Config::CLOUD_CONTACT_EPSILON) return;
    const float by=b.y-a.y,cy=c.y-a.y;
    roof_.push_back({a,b,c,determinant,(by*cz-cy*bz)/determinant,(bx*cy-cx*by)/determinant,
                    std::min({a.x,b.x,c.x}),std::max({a.x,b.x,c.x}),
                    std::min({a.z,b.z,c.z}),std::max({a.z,b.z,c.z})});
}

void CloudSurface::buildFootprint()
{
    auto turn = [](const Vec3& a, const Vec3& b, const Vec3& c) {
        return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);
    };
    std::sort(footprint_.begin(), footprint_.end(), [](const Vec3& a, const Vec3& b) {
        return a.x < b.x || (a.x == b.x && a.z < b.z);
    });
    footprint_.erase(std::unique(footprint_.begin(), footprint_.end(), [](const Vec3& a, const Vec3& b) {
        return a.x == b.x && a.z == b.z;
    }), footprint_.end());
    if (footprint_.size() < 3) return;
    std::vector<Vec3> hull;
    hull.reserve(footprint_.size()*2);
    for (const Vec3& p : footprint_) {
        while (hull.size() >= 2 && turn(hull[hull.size()-2], hull.back(), p) <= 0) hull.pop_back();
        hull.push_back(p);
    }
    const size_t lower = hull.size();
    for (size_t i = footprint_.size()-1; i-- > 0;) {
        const Vec3& p = footprint_[i];
        while (hull.size() > lower && turn(hull[hull.size()-2], hull.back(), p) <= 0) hull.pop_back();
        hull.push_back(p);
    }
    hull.pop_back();
    footprint_ = std::move(hull);
}

bool CloudSurface::contains(float x, float z) const
{
    if (footprint_.size() < 3) return false;
    for (size_t i=0; i<footprint_.size(); ++i) {
        const Vec3& a=footprint_[i]; const Vec3& b=footprint_[(i+1)%footprint_.size()];
        if ((b.x-a.x)*(z-a.z)-(b.z-a.z)*(x-a.x) < -Config::CLOUD_CONTACT_EPSILON) return false;
    }
    return true;
}

bool CloudSurface::roofHeight(float x, float z, float& height) const
{
    if (!contains(x,z)) return false;
    height = sampledHeight(x,z);
    return true;
}

bool CloudSurface::meshHeight(float x, float z, float& height) const
{
    bool found=false;
    for (const auto& t : roof_)
    {
        constexpr float eps=Config::CLOUD_CONTACT_EPSILON;
        if (x<t.minX-eps || x>t.maxX+eps || z<t.minZ-eps || z>t.maxZ+eps) continue;
        const float dx=x-t.a.x,dz=z-t.a.z;
        const float u=(dx*(t.c.z-t.a.z)-dz*(t.c.x-t.a.x))/t.determinant;
        const float v=((t.b.x-t.a.x)*dz-(t.b.z-t.a.z)*dx)/t.determinant;
        if (u>=-Config::CLOUD_CONTACT_EPSILON && v>=-Config::CLOUD_CONTACT_EPSILON &&
            u+v<=1+Config::CLOUD_CONTACT_EPSILON)
        {
            const float y=t.a.y+t.slopeX*dx+t.slopeZ*dz;
            if (!found || y>height) height=y;
            found=true;
        }
    }
    return found;
}

float CloudSurface::sourceHeight(float x, float z) const
{
    float height=0;
    if (meshHeight(x,z,height)) return height;
    float nearest=1e30f,nearestHeight=0;
    // Khe giữa các múi dùng độ cao mép gần nhất, không dựng lại sàn ngang ở Y=0.
    for (const auto& t : roof_)
    {
        const std::array<Vec3,3> corners{t.a,t.b,t.c};
        for (size_t i=0;i<3;++i)
        {
            const Vec3& a=corners[i];const Vec3& b=corners[(i+1)%3];
            const float dx=b.x-a.x,dz=b.z-a.z,length=dx*dx+dz*dz;
            const float f=length>0 ? std::clamp(((x-a.x)*dx+(z-a.z)*dz)/length,0.0f,1.0f) : 0;
            const float px=a.x+f*dx-x,pz=a.z+f*dz-z,distance=px*px+pz*pz;
            const float y=a.y+f*(b.y-a.y);
            if (distance<nearest || (distance==nearest && y>nearestHeight))
            {
                nearest=distance;nearestHeight=y;
            }
        }
    }
    return nearestHeight;
}

void CloudSurface::bakeHeightfield()
{
    for (int z=0;z<Config::CLOUD_HEIGHT_ROWS;++z) for(int x=0;x<Config::CLOUD_HEIGHT_COLS;++x)
    {
        const float px=-Config::CLOUD_HALF_W+x*Config::CLOUD_HEIGHT_GRID_STEP;
        const float pz=-Config::CLOUD_HALF_D+z*Config::CLOUD_HEIGHT_GRID_STEP;
        const float crown=Config::CLOUD_CROWN_HEIGHT*std::exp(-.018f*px*px-.012f*pz*pz);
        const float ripple=Config::CLOUD_RIPPLE_HEIGHT*std::sin(px*.6f)*std::sin(pz*.45f);
        float lobes=0;
        for (const auto& puff : Config::CLOUD_PUFFS)
        {
            const float dx=(px-puff.x)/puff.rx,dz=(pz-puff.z)/puff.rz;
            const float peak=Config::CLOUD_LOBE_HEIGHT*(.75f+.25f*puff.ry/2.5f);
            lobes=std::max(lobes,peak*std::exp(-Config::CLOUD_LOBE_SHARPNESS*(dx*dx+dz*dz)));
        }
        heights_[static_cast<size_t>(z*Config::CLOUD_HEIGHT_COLS+x)]=
            sourceHeight(px,pz)*Config::CLOUD_SOURCE_RELIEF+crown+ripple+lobes;
    }
    for (int pass=0;pass<Config::CLOUD_SURFACE_SMOOTH_PASSES;++pass)
    {
        const auto previous=heights_;
        for (int z=0;z<Config::CLOUD_HEIGHT_ROWS;++z) for(int x=0;x<Config::CLOUD_HEIGHT_COLS;++x)
        {
            float sum=0;
            for (int dz=-1;dz<=1;++dz) for(int dx=-1;dx<=1;++dx)
            {
                const int col=std::clamp(x+dx,0,Config::CLOUD_HEIGHT_COLS-1);
                const int row=std::clamp(z+dz,0,Config::CLOUD_HEIGHT_ROWS-1);
                sum+=previous[static_cast<size_t>(row*Config::CLOUD_HEIGHT_COLS+col)];
            }
            heights_[static_cast<size_t>(z*Config::CLOUD_HEIGHT_COLS+x)]=sum/9;
        }
    }
    baked_=true;
}

float CloudSurface::sampledHeight(float x, float z) const
{
    if (!baked_) return sourceHeight(x,z);
    const float u=std::clamp((x+Config::CLOUD_HALF_W)/Config::CLOUD_HEIGHT_GRID_STEP,
                             0.0f,static_cast<float>(Config::CLOUD_HEIGHT_COLS-1));
    const float v=std::clamp((z+Config::CLOUD_HALF_D)/Config::CLOUD_HEIGHT_GRID_STEP,
                             0.0f,static_cast<float>(Config::CLOUD_HEIGHT_ROWS-1));
    const int col=std::min(static_cast<int>(u),Config::CLOUD_HEIGHT_COLS-2);
    const int row=std::min(static_cast<int>(v),Config::CLOUD_HEIGHT_ROWS-2);
    const float fx=u-col,fz=v-row;
    auto at=[&](int dx,int dz){return heights_[static_cast<size_t>((row+dz)*Config::CLOUD_HEIGHT_COLS+col+dx)];};
    // Cùng đường chéo với mesh vẽ: mặt nhìn thấy và mặt đáp trùng nhau.
    if (fx+fz<=1) return at(0,0)+(at(1,0)-at(0,0))*fx+(at(0,1)-at(0,0))*fz;
    return at(1,1)+(at(0,1)-at(1,1))*(1-fx)+(at(1,0)-at(1,1))*(1-fz);
}

bool CloudSurface::cross(const Vec3& from, const Vec3& to, CloudContact& contact) const
{
    if (from.y<=to.y || to.y>Config::CLOUD_TOP_OFFSET) return false;
    auto point=[&](float t){return Vec3{from.x+(to.x-from.x)*t,from.y+(to.y-from.y)*t,from.z+(to.z-from.z)*t};};
    auto gap=[&](float t){const auto p=point(t);return p.y-sampledHeight(p.x,p.z);};
    float previous=gap(0),left=0;
    for (int i=1;i<=Config::CLOUD_CONTACT_SUBSTEPS;++i)
    {
        const float right=static_cast<float>(i)/Config::CLOUD_CONTACT_SUBSTEPS;
        const float current=gap(right);
        if (previous>=-Config::CLOUD_CONTACT_EPSILON && current<=Config::CLOUD_CONTACT_EPSILON && previous>current)
        {
            float low=left,high=right;
            for (int j=0;j<Config::CLOUD_CONTACT_BISECTIONS;++j)
            {
                const float mid=(low+high)*.5f;
                if (gap(mid)>0) low=mid; else high=mid;
            }
            const Vec3 p=point(high);
            if (high<=contact.fraction && contains(p.x,p.z))
            {
                constexpr float step=Config::CLOUD_HEIGHT_GRID_STEP;
                contact={{p.x,sampledHeight(p.x,p.z),p.z},high,
                    (sampledHeight(p.x+step,p.z)-sampledHeight(p.x-step,p.z))/(2*step),
                    (sampledHeight(p.x,p.z+step)-sampledHeight(p.x,p.z-step))/(2*step)};
                return true;
            }
        }
        previous=current;left=right;
    }
    return false;
}

Vec3 Cloud::positionAt(double time) const
{
    if(Config::Course::isFerry(id))
    {
        const float phase=static_cast<float>(-std::cos(time*Config::FULL_TURN/Config::Course::FERRY_PERIOD));
        return {x+phase*ferryTravel.x,y+phase*ferryTravel.y,z+phase*ferryTravel.z};
    }
    if(id>=Config::STAIR_COUNT)return {x,y,z};
    const auto& profile=Config::stepProfile(id+1);
    if(profile.motion==Config::CloudMotion::Static || profile.period<=0) return {x,y,z};
    const double cycle=time*Config::Course::MOVEMENT_SPEED/profile.period+profile.phase;
    const double angle=cycle*Config::FULL_TURN;
    float offset=0,depth=0;
    switch(profile.motion)
    {
    case Config::CloudMotion::Depth: depth=static_cast<float>(std::sin(angle));break;
    case Config::CloudMotion::Sine: offset=static_cast<float>(std::sin(angle));break;
    case Config::CloudMotion::Triangle:
        offset=static_cast<float>(2.0/3.141592653589793*std::asin(std::sin(angle)));
        depth=static_cast<float>(.25*std::sin(angle*2));break;
    case Config::CloudMotion::DoublePulse:
    {
        const double phase=cycle-std::floor(cycle);
        offset=phase<2.0/3.0?static_cast<float>(std::sin(phase*3.0*Config::FULL_TURN)):0.0f;break;
    }
    case Config::CloudMotion::Irregular:
        offset=static_cast<float>((std::sin(angle)+.3*std::sin(angle*3)+.15*std::sin(angle*5))/1.45);break;
    default:break;
    }
    return {x+profile.amplitude*offset,y,z+profile.amplitude*depth};
}

float Cloud::timeRemaining(double time) const
{
    if(id>=Config::STAIR_COUNT)return -1.f;
    const float duration=Config::stepProfile(id+1).collapseSeconds;
    return duration<=0?-1.0f:collapseStarted<0?duration:
        static_cast<float>(std::max(0.0,duration-(time-collapseStarted)));
}

bool Cloud::solidAt(double time) const
{
    if(id>=Config::STAIR_COUNT)return true;
    const auto& profile=Config::stepProfile(id+1);
    if(profile.collapseSeconds>0 && collapseStarted>=0 && time>=collapseStarted+profile.collapseSeconds) return false;
    if(profile.fades && time>heldUntil)
    {
        const double phase=std::fmod(std::max(0.0,time),Config::FADE_CYCLE)/Config::FADE_CYCLE;
        return phase<Config::FADE_SOLID_FRACTION;
    }
    return true;
}

CloudField::CloudField()
{
    auto roof=[this](float x,float z,float w,float d,float y) {
        const Vec3 a{x-w,y,z-d},b{x+w,y,z-d},c{x-w,y,z+d},e{x+w,y,z+d};
        restSurface_.addTriangle(a,b,c);restSurface_.addTriangle(b,e,c);
    };
    roof(0,0,Config::CLOUD_HALF_W,Config::CLOUD_HALF_D,Config::REST_TOP);
    roof(Config::REST_BENCH_X,Config::REST_BENCH_Z,Config::REST_BENCH_HALF_W,Config::REST_BENCH_HALF_D,Config::REST_BENCH_SEAT);
    roof(Config::REST_BENCH_X,Config::REST_BENCH_Z-Config::REST_BENCH_HALF_D,Config::REST_BENCH_HALF_W,Config::REST_BENCH_BACK_HALF_D,Config::REST_BENCH_BACK);
    restSurface_.buildFootprint();
}

const CloudSurface& CloudField::platformSurface(const Cloud& cloud) const
{
    return cloud.id==Config::REST_ISLAND_ID?restSurface_:surfaces_[cloud.model];
}

void CloudField::reset(unsigned int seed)
{
    head_ = 0;
    count_ = 0;
    nextId_ = 0;
    time_ = 0.0;
    previousTime_ = 0.0;
    renderAlpha_ = 1.0;
    std::mt19937 rng(seed == 0 ? std::random_device{}() : seed);
    std::uniform_real_distribution<float> bend(Config::STAIR_HEADING_MIN, Config::STAIR_HEADING_LIMIT);
    std::uniform_int_distribution<int> bendLength(Config::STAIR_BEND_MIN_STEPS,Config::STAIR_BEND_MAX_STEPS);
    std::uniform_int_distribution<int> side(0,1);
    std::uniform_int_distribution<int> model(0, static_cast<int>(Config::CLOUD_PLATFORM_COUNT)-1);
    int bendSteps=0, bendSide=side(rng)==0?-1:1;
    float x=0, y=0, z=0, heading=0;
    for (int i=0; i<Config::STAIR_COUNT; ++i) {
        if (i>0) {
            const auto& stage = Config::stairDifficulty(i+1);
            std::uniform_real_distribution<float> distance(stage.distanceMin,stage.distanceMax);
            std::uniform_real_distribution<float> rise(stage.riseMin,stage.riseMax);
            if(bendSteps==0) {bendSide=-bendSide;bendSteps=bendLength(rng);}
            --bendSteps;
            // Rẽ theo cụm ngắn để thấy đường vòng; giới hạn góc giữ các bệ không chồng đường.
            const float target=bendSide*bend(rng);
            heading=std::clamp(target,heading-Config::STAIR_TURN_MAX,heading+Config::STAIR_TURN_MAX);
            if(i==2) heading=Config::STAIR_TUTORIAL_HEADING;
            if(i==3) heading=-Config::STAIR_TUTORIAL_HEADING;
            float step=distance(rng), lift=rise(rng);
            if(i<Config::MOTH_CLOUD_ID)
            {
                step=Config::Course::TUTORIAL_GAP;lift=Config::Course::TUTORIAL_RISE;
                heading=(i>=2 && i<=4)?0.f:heading*.35f;
            }
            if(Config::Course::ferryAfter(i)>=0) step=Config::Course::FERRY_GAP;
            if(Config::Course::spring(i)) step=Config::Course::SPRING_GAP;
            if(i==8)step=Config::Course::TUTORIAL_SPRING_GAP;
            if(i>=Config::MOTH_CLOUD_ID && Config::Course::patternAt(i+1)==Config::Course::Pattern::Stairs)
            {step=Config::Course::STAIR_GAP;lift=Config::Course::STAIR_RISE;}
            x+=std::sin(heading)*step; z+=std::cos(heading)*step; y+=lift;
        }
        addCloud(x,y,z);
        Cloud& cloud=pool_[static_cast<size_t>(i)];
        cloud.model=i==0 ? 0 : static_cast<size_t>(model(rng));
        if(i==5) cloud.model=0;
        if(i==1 || i==8 || i==10 || i==14) cloud.model=0;
    }
    updateAuxiliaryPlatforms();
}

void CloudField::updateAuxiliaryPlatforms()
{
    using namespace Config::Course;
    for(size_t i=0;i<FERRY_BANKS.size();++i)
    {
        const int bank=Config::Course::FERRY_BANKS[i]-1;
        const Cloud& a=at(bank); const Cloud& b=at(bank+1);
        const float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
        const float travel=std::max(0.f,.5f-Config::Course::FERRY_DOCK/std::max(1.f,std::hypot(dx,dz)));
        auto& ferry=auxiliary_[i];
        ferry.id=Config::STAIR_COUNT+static_cast<int>(i);ferry.model=0;
        ferry.x=(a.x+b.x)*.5f;ferry.y=(a.y+b.y)*.5f;ferry.z=(a.z+b.z)*.5f;
        ferry.ferryTravel={dx*travel,dy*travel,dz*travel};
    }

    const auto& start=at(SHORTCUT_BANK-1);
    const auto& end=at(SHORTCUT_BANK);
    const float dx=end.x-start.x, dz=end.z-start.z;
    const float length=std::hypot(dx,dz);
    // Lệch về phía trong hướng nhìn mặc định để thấy hai nhánh từ bờ xuất phát.
    const float side=dx>0.f?-1.f:1.f;
    const float sideX=length>0.f?side*dz/length:1.f;
    const float sideZ=length>0.f?-side*dx/length:0.f;
    for(size_t i=0;i<SHORTCUT_FRACTIONS.size();++i)
    {
        const float fraction=SHORTCUT_FRACTIONS[i];
        auto& cloud=auxiliary_[FERRY_BANKS.size()+i];
        cloud.id=SHORTCUT_FIRST_ID+static_cast<int>(i);
        cloud.x=start.x+dx*fraction+sideX*SHORTCUT_OFFSET;
        cloud.y=start.y+(end.y-start.y)*fraction;
        cloud.z=start.z+dz*fraction+sideZ*SHORTCUT_OFFSET;
    }
}

void CloudField::setEditorOffset(int cloudId,const Vec3& offset)
{
    for(int i=0;i<count_;++i)
    {
        const auto slot=static_cast<size_t>((head_+i)%Config::CLOUD_POOL_SIZE);
        auto& cloud=pool_[slot];if(cloud.id!=cloudId)continue;
        const auto& base=generatedPositions_[slot];
        cloud.x=base.x+offset.x;cloud.y=base.y+offset.y;cloud.z=base.z+offset.z;
        if(Config::Course::ferryAfter(cloudId)>=0 || Config::Course::ferryAfter(cloudId+1)>=0)updateAuxiliaryPlatforms();
        return;
    }
}

void CloudField::setRenderAlpha(float alpha)
{
    renderAlpha_ = std::clamp(static_cast<double>(alpha), 0.0, 1.0);
}

Vec3 CloudField::cloudPosition(int id) const
{
    return cloudPositionAt(id, time_);
}

Vec3 CloudField::cloudPositionAt(int id, double sampleTime) const
{
    const Cloud* cloud = find(id);
    return cloud != nullptr ? cloud->positionAt(sampleTime) : Vec3{};
}

void CloudField::advance(float dt,int standingId,int occupiedId)
{
    previousTime_ = time_;
    time_ += dt;
    for(int i=0;i<count_;++i)
    {
        auto& cloud=pool_[static_cast<size_t>((head_+i)%Config::CLOUD_POOL_SIZE)];
        if(cloud.id==standingId && cloud.collapseStarted<0 && Config::stepProfile(cloud.id+1).collapseSeconds>0)
            cloud.collapseStarted=previousTime_;
        if(cloud.id==occupiedId) cloud.heldUntil=time_+Config::FADE_OCCUPANT_GRACE;
    }
}

void CloudField::restoreHazards()
{
    for(auto& cloud:pool_) {cloud.collapseStarted=-1;cloud.heldUntil=-1;}
}

void CloudField::prepareSpawn(int cloudId)
{
    const int index=cloudId-first().id;
    if(index<0 || index>=count_)return;
    auto& cloud=pool_[static_cast<size_t>((head_+index)%Config::CLOUD_POOL_SIZE)];
    cloud.collapseStarted=-1;cloud.heldUntil=time_+Config::FADE_OCCUPANT_GRACE;
}

bool CloudField::solidAt(int id,double time) const
{
    const auto* cloud=find(id);return cloud && cloud->solidAt(time);
}

const Cloud* CloudField::find(int id) const
{
    if(id>=Config::STAIR_COUNT && id<platformCount())return &auxiliary_[id-Config::STAIR_COUNT];
    const int index = id - first().id;
    return index >= 0 && index < count_ ? &at(index) : nullptr;
}

Vec3 CloudField::displacement(int cloudId, double from, double to) const
{
    const Cloud* cloud = find(cloudId);
    if (cloud == nullptr)
    {
        return {};
    }
    const Vec3 before = cloud->positionAt(from);
    const Vec3 after = cloud->positionAt(to);
    return {after.x - before.x, after.y - before.y, after.z - before.z};
}

float CloudField::startHeight() const
{
    float height = Config::CLOUD_TOP_OFFSET;
    supportAt(first().id, 0.0f, 0.0f, height);
    return height;
}

bool CloudField::supportAt(int cloudId, float x, float z, float& height) const
{
    return supportAtTime(cloudId, x, z, height, time_);
}

bool CloudField::supportAtTime(int cloudId, float x, float z, float& height, double sampleTime) const
{
    const Cloud* cloud = find(cloudId);
    if (cloud == nullptr || !cloud->solidAt(sampleTime))
    {
        return false;
    }

    const Vec3 p = cloud->positionAt(sampleTime);
    const float scale = cloud->scale();
    const float localX = (x - p.x)/scale;
    const float localZ = (z - p.z)/scale;
    if (std::abs(localX) > Config::CLOUD_HALF_W || std::abs(localZ) > Config::CLOUD_HALF_D)
    {
        return false;
    }

    float roof=0;
    if (!platformSurface(*cloud).roofHeight(localX,localZ,roof))
    {
        return false;
    }

    height = p.y + roof*scale;
    return true;
}

const Cloud* CloudField::findLanding(const Vec3& from, const Vec3& to, double fromTime, double toTime,
                                    CloudContact& contact) const
{
    const Cloud* hit = nullptr;
    float closest = 1.0f;
    for (int i = 0; i < platformCount(); ++i)
    {
        const Cloud& c = platform(i);
        if(!c.solidAt(toTime)) continue;
        // Loại bệ ở xa bằng bao ngoài của cả quỹ đạo trước khi tính vị trí hai đầu bước.
        const float scale = c.scale();
        const float amplitude = c.id<Config::STAIR_COUNT?Config::stepProfile(c.id+1).amplitude:0.f;
        const float halfW = Config::CLOUD_HALF_W*scale + amplitude + std::abs(c.ferryTravel.x);
        const float halfD = Config::CLOUD_HALF_D*scale + amplitude + std::abs(c.ferryTravel.z);
        if (std::min(from.x, to.x) > c.x + halfW || std::max(from.x, to.x) < c.x - halfW ||
            std::min(from.z, to.z) > c.z + halfD || std::max(from.z, to.z) < c.z - halfD ||
            std::min(from.y, to.y) > c.y + Config::CLOUD_TOP_OFFSET + Config::CLOUD_DRIFT_Y + std::abs(c.ferryTravel.y) ||
            std::max(from.y, to.y) < c.y + Config::CLOUD_BOTTOM_OFFSET - Config::CLOUD_DRIFT_Y - std::abs(c.ferryTravel.y))
        {
            continue;
        }

        const Vec3 start = c.positionAt(fromTime);
        const Vec3 end = c.positionAt(toTime);
        const Vec3 localFrom{(from.x-start.x)/scale,(from.y-start.y)/scale,(from.z-start.z)/scale};
        const Vec3 localTo{(to.x-end.x)/scale,(to.y-end.y)/scale,(to.z-end.z)/scale};
        if (localFrom.y <= localTo.y)
        {
            continue;
        }
        CloudContact localContact;
        localContact.fraction = closest;
        if (platformSurface(c).cross(localFrom, localTo, localContact))
        {
            closest = localContact.fraction;
            contact = localContact;
            contact.pos = {contact.pos.x*scale + end.x, contact.pos.y*scale + end.y, contact.pos.z*scale + end.z};
            contact.platformShift = {end.x - start.x, end.y - start.y, end.z - start.z};
            hit = &c;
        }
    }
    return hit;
}

void CloudField::addCloud(float x, float y, float z)
{
    if (count_ == Config::CLOUD_POOL_SIZE)
    {
        head_ = (head_ + 1) % Config::CLOUD_POOL_SIZE;
        --count_;
    }

    Cloud& c = pool_[static_cast<size_t>((head_ + count_) % Config::CLOUD_POOL_SIZE)];
    ++count_;

    c = Cloud{};
    c.id = nextId_++;
    c.x = x;
    c.y = y;
    c.z = z;
    generatedPositions_[static_cast<size_t>((head_+count_-1)%Config::CLOUD_POOL_SIZE)]={x,y,z};

}

void CloudField::extend(float /*playerZ*/)
{
}
