cbuffer OceanFrame : register(b7)
{
    float4 Forward, Right, Up, EyeTime, Lower, Upper, Options, Moon;
};
struct Input { float4 position:SV_POSITION; float4 diffuse:COLOR0; float4 specular:COLOR1; float2 uv:TEXCOORD0; float2 extra:TEXCOORD1; };

float4 background_main(Input input):SV_TARGET
{
    float2 uv=input.uv*2-1;
    float3 ray=normalize(Forward.xyz+Right.xyz*(uv.x*Forward.w*Right.w)-Up.xyz*(uv.y*Forward.w));
    float night=Upper.w,deep=(1-smoothstep(-.8,.35,ray.y)),top=smoothstep(-.15,1,ray.y);
    float3 shallow=lerp(float3(.045,.30,.37),float3(.009,.045,.095),night);
    float3 water=lerp(shallow,float3(.002,.008,.018),deep);
    water+=top*lerp(float3(.055,.14,.13),float3(.004,.012,.026),night);
    float3 waterSample=EyeTime.xyz+ray*(90/max(.3,ray.y+.8));
    float lane=waterSample.x*.095+waterSample.z*.052+EyeTime.w*.07;
    float shafts=pow(saturate(.5+.5*sin(lane+.7*sin(waterSample.z*.035))),12)*top;
    water+=shafts*lerp(float3(.045,.12,.12),float3(.002,.008,.012),night);
    if(Moon.w>.001)
    {
        // Khúc xạ làm tia trăng thẳng hơn khi đi vào nước; lấy mẫu trong world.
        float3 towardMoon=normalize(float3(Moon.x*.58,Moon.y,Moon.z*.58));
        float scattering=0;
        [unroll] for(int i=0;i<8;++i)
        {
            float distance=(i+.5)*14;
            float3 waterPoint=EyeTime.xyz+ray*distance;
            float depth=max(0,Upper.y-waterPoint.y);
            float3 surface=waterPoint+towardMoon*(depth/towardMoon.y);
            float bands=saturate(.5+.5*sin(surface.x*.075+surface.z*.025+.7*sin(surface.z*.018)+EyeTime.w*.05));
            float broken=saturate(.5+.5*sin(surface.z*.058-surface.x*.023));
            float inside=smoothstep(Lower.y,Lower.y+8,waterPoint.y)*(1-smoothstep(Upper.y-20,Upper.y+12,waterPoint.y));
            scattering+=pow(bands,16)*(.35+.65*pow(broken,4))*exp2(-depth*.012-distance*.012)*inside;
        }
        float glow=pow(saturate(dot(ray,towardMoon)),28)*.14;
        water+=(scattering/8+glow)*Moon.w*float3(.13,.23,.39);
    }
    water*=1-Options.x*.98;
    return float4(saturate(water),Lower.w);
}

float4 veil_main(Input input):SV_TARGET
{
    float2 p=input.uv*2-1;
    float edge=saturate(dot(p,p)*.4);
    float amount=lerp(Options.y,Options.z,Upper.w)*(1+edge)+Options.x*.65;
    return float4(lerp(float3(.015,.13,.19),float3(.001,.004,.01),Options.x),saturate(amount)*Lower.w);
}
