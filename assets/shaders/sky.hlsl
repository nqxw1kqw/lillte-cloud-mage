// Bầu trời thủ tục, chuyển ý tưởng từ demo Skydome của Shin sang DxLib.
// Bốn thành phần mỗi hàng khớp Render::SkyScene::Constants; b4 tránh bộ đệm nội bộ.
cbuffer SkyConstants : register(b4)
{
    float4 Forward; // xyz hướng nhìn, w tan(FOV/2)
    float4 Right;   // xyz hướng phải, w tỉ lệ màn hình
    float4 Up;
    float4 Top;
    float4 Horizon;
    float4 Bottom;
    float4 Sun;     // xyz hướng mặt trời, w mức đêm
    float4 SunColor;
    float4 Weather; // thời gian, độ cao, độ phủ mây, cầu vồng
    float4 Wind;
    float4 Galaxy; // cường độ, mây đêm, độ rộng dải, hệ số bề dày
    float4 GalaxyMotion; // góc quay từ thời gian mô phỏng, không lấy đồng hồ thực
    float4 GalaxyPlacement; // hướng tham chiếu độ cao, biên độ cong của dải
    float4 DomeView; // camera tương đối với tâm vòm là vị trí nhân vật, bán kính lớp xa
    float4 DomeShape; // độ nâng dải, độ gợn, hệ số bề rộng
    float4 NoiseParams; // chu kỳ, kích thước có viền, bước Z trong bảng nhiễu
};
Texture2D BaseTexture : register(t1);
Texture2D NoiseTexture : register(t0);
SamplerState NoiseSampler : register(s0);
struct PSInput
{
    float4 position : SV_POSITION;
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;
    float2 uv : TEXCOORD0;
    float2 extra : TEXCOORD1;
};
float hash(float3 p)
{
    p = frac(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}
float noise(float3 p)
{
    float3 cell = floor(p), f = frac(p);
    f = f*f*(3-2*f);
    float2 lattice=cell.xy+NoiseParams.zw*cell.z;
    float2 uv=(frac(lattice/NoiseParams.x)*NoiseParams.x+f.xy+1.5)/NoiseParams.y;
    float2 slices=NoiseTexture.SampleLevel(NoiseSampler,uv,0).rg;
    return lerp(slices.x,slices.y,f.z);
}
float fbm(float3 p)
{
    float sum=0, weight=0.5;
    [unroll] for(int i=0;i<4;++i) { sum+=noise(p)*weight; p=p*2.03+float3(7.1,1.7,3.9); weight*=0.5; }
    return sum;
}
float stars(float3 d, float scale)
{
    // Lưới trên vector đơn vị không có đường nối ở kinh tuyến như UV cầu.
    float3 p=d*scale, cell=floor(p), f=frac(p)-0.5;
    float seed=hash(cell);
    float radius=lerp(0.09,0.23,pow(hash(cell+19),2));
    float sparkle=1-smoothstep(radius*0.25,radius,length(f));
    return sparkle*step(0.985,seed)*(0.7+0.3*sin(Weather.x*1.4+seed*91));
}
float domeNoise(float3 p)
{
    // Bù giá trị trung bình của hai lớp nhỏ đã bỏ, giữ độ sáng dải ổn định.
    float sum=0.046875,weight=0.5;
    [unroll] for(int i=0;i<3;++i)
    {
        float footprint=max(fwidth(p.x),max(fwidth(p.y),fwidth(p.z)));
        float sampleValue=0.5;
        [branch] if(footprint<1.2) sampleValue=noise(p);
        sum+=lerp(sampleValue,0.5,smoothstep(0.4,1.2,footprint))*weight;
        p=p.yzx*2.07+float3(13.7,9.1,3.3);weight*=0.5;
    }
    return sum;
}
float3 galaxyDome(float3 view)
{
    if(Galaxy.x<=0) return 0;
    float along=dot(DomeView.xyz,view);
    float distance=-along+sqrt(max(0,along*along+DomeView.w*DomeView.w-dot(DomeView.xyz,DomeView.xyz)));
    float3 sky=normalize(DomeView.xyz+view*distance);
    float rotation=GalaxyMotion.x*GalaxyMotion.y;
    float c=cos(rotation),s=sin(rotation);
    float3 field=float3(sky.x*c-sky.z*s,sky.y,sky.x*s+sky.z*c);
    float longitude=atan2(field.x,field.z);
    float latitude=asin(clamp(field.y,-1,1));
    float elevation=atan2(GalaxyPlacement.y,GalaxyPlacement.z);
    float bandHeight=elevation+DomeShape.x+GalaxyPlacement.w*sin(longitude)+
                     GalaxyPlacement.w*DomeShape.y*cos(2*longitude);
    float delta=(latitude-bandHeight)/max(0.015,Galaxy.w*Galaxy.z*DomeShape.z);
    if(abs(delta)>6) return 0;
    float coarse=domeNoise(field*12),detail=domeNoise(field*55);
    float spine=exp(-pow(delta+(coarse-0.5)*0.7,2)*1.35);
    float outer=exp(-delta*delta*0.16);
    float lanes=exp(-pow(delta+(detail-0.5)*2.0,2)*14)*smoothstep(0.4,0.68,detail);
    float fragments=saturate(0.25+detail*0.65);
    float3 light=lerp(float3(0.04,0.10,0.24),float3(0.28,0.45,0.70),fragments)*
                 spine*(0.025+fragments*0.10)*(1-lanes*0.35);
    light+=float3(0.035,0.065,0.13)*outer*0.018;
    float3 core=normalize(float3(0,sin(elevation+DomeShape.x),cos(elevation+DomeShape.x)));
    float coreCloud=pow(max(dot(field,core),0),24)*spine;
    light+=float3(0.25,0.20,0.13)*coreCloud*(0.035+fragments*0.15);
    return light*Galaxy.x;
}
float3 toSrgb(float3 c)
{
    return lerp(12.92*c,1.055*pow(max(c,0),1.0/2.4)-0.055,step(0.0031308,c));
}
float4 evaluateSky(PSInput input, bool baseOnly)
{
    float2 screen=input.position.xy/Wind.zw*2-1;
    float3 d=normalize(Forward.xyz + screen.x*Forward.w*Right.w*Right.xyz - screen.y*Forward.w*Up.xyz);
    float h=d.y, daylight=1-Sun.w;
    float3 top=Top.rgb*lerp(1,0.65,smoothstep(650,1800,Weather.y));
    float3 color=lerp(Bottom.rgb,Horizon.rgb,smoothstep(-0.45,0,h));
    color=lerp(color,top,smoothstep(0,0.68,h));
    float sunDot=dot(d,Sun.xyz), positive=max(sunDot,0);
    float sunAbove=smoothstep(-0.08,0.05,Sun.y);
    color+=SunColor.rgb*(pow(positive,3)*0.10+pow(positive,12)*0.16)*sunAbove;
    color+=SunColor.rgb*((baseOnly?0:smoothstep(0.9983,0.9993,sunDot)*2.0)+pow(positive,28)*0.36)*sunAbove;
    float horizonBand=exp(-abs(h)*10);
    color+=float3(0.16,0.035,0.008)*horizonBand*(1-smoothstep(0.08,0.4,abs(Sun.y)))*sunAbove;

    if(Sun.w>0.001 && h>0)
    {
        float nightMask=Sun.w*smoothstep(0,0.12,h);
        color+=galaxyDome(d)*nightMask;
        if (!baseOnly)
        {
        float rotation=GalaxyMotion.x*GalaxyMotion.y;
        float c=cos(rotation),s=sin(rotation);
        float3 starDirection=float3(d.x*c-d.z*s,d.y,d.x*s+d.z*c);
        color+=float3(0.8,0.85,1)*(stars(starDirection,145)+stars(starDirection,270)*0.65)*nightMask;
        // Trăng nhỏ đối diện mặt trời, nằm ngoài hệ tọa độ dịch chuyển của màn chơi.
        float3 moon=normalize(float3(-Sun.x,max(-Sun.y,0.22),-Sun.z));
        float md=max(dot(d,moon),0);
        color+=Sun.w*float3(0.7,0.78,0.95)*(smoothstep(0.9995,0.99975,md)*0.8+pow(md,90)*0.04);
        }
    }
    float coverage=lerp(Weather.z,Galaxy.y,Sun.w);
    if(h>0.005 && coverage>0.001)
    {
        float2 cloudUV=d.xz/(h+0.16)*0.65+Wind.xy;
        float n=fbm(float3(cloudUV*2,0.6));
        float threshold=lerp(0.86,0.18,coverage);
        float density=smoothstep(threshold,threshold+0.28,n);
        float alpha=density*smoothstep(0.01,0.22,h)*lerp(0.55,0.92,coverage);
        float silver=pow(positive,12)*(1-density)*sunAbove;
        float3 cloud=lerp(float3(0.022,0.03,0.065),float3(0.65,0.72,0.85),daylight);
        cloud=lerp(cloud,SunColor.rgb,0.35*sunAbove)+SunColor.rgb*silver*0.5;
        color=lerp(color,cloud,alpha);
        float ring=1-smoothstep(0.035,0.055,abs(dot(d,-Sun.xyz)-0.715));
        float spectrum=(dot(d,-Sun.xyz)-0.66)/0.11;
        float3 rainbow=0.5+0.5*cos(6.28318*(spectrum+float3(0,0.33,0.67)));
        color+=rainbow*ring*Weather.w*sunAbove*smoothstep(0.02,0.2,h)*(1-alpha*0.6);
    }
    // Cùng màu chân trời với sương của các vật thể, không phủ màn nhảy gần.
    float fogBand=exp(-abs(h)*18)*0.20*(1-smoothstep(500,1600,Weather.y))*GalaxyMotion.z;
    color=lerp(color,Horizon.rgb,fogBand);
    return float4(toSrgb(max(color,0)),1);
}

float4 main(PSInput input):SV_TARGET { return evaluateSky(input,false); }
float4 base_main(PSInput input):SV_TARGET { return evaluateSky(input,true); }
float4 detail_main(PSInput input):SV_TARGET
{
    float3 sampled=BaseTexture.Sample(NoiseSampler,saturate(input.uv)).rgb;
    float3 color=lerp(sampled/12.92,pow(max((sampled+0.055)/1.055,0),2.4),step(0.04045,sampled));
    float2 screen=input.position.xy/Wind.zw*2-1;
    float3 d=normalize(Forward.xyz+screen.x*Forward.w*Right.w*Right.xyz-screen.y*Forward.w*Up.xyz);
    float3 detail=0;
    if(Sun.w>0.001 && d.y>0)
    {
        float rotation=GalaxyMotion.x*GalaxyMotion.y;
        float c=cos(rotation),s=sin(rotation);
        float3 direction=float3(d.x*c-d.z*s,d.y,d.x*s+d.z*c);
        detail+=float3(0.8,0.85,1)*(stars(direction,145)+stars(direction,270)*0.65)*Sun.w*smoothstep(0,0.12,d.y);
        float3 moon=normalize(float3(-Sun.x,max(-Sun.y,0.22),-Sun.z));
        float md=max(dot(d,moon),0);
        detail+=Sun.w*float3(0.7,0.78,0.95)*(smoothstep(0.9995,0.99975,md)*0.8+pow(md,90)*0.04);
    }
    detail+=SunColor.rgb*smoothstep(0.9983,0.9993,dot(d,Sun.xyz))*2.0*smoothstep(-0.08,0.05,Sun.y);
    return float4(toSrgb(max(color+detail,0)),1);
}
