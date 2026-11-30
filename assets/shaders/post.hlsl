// Hậu kỳ chỉ nhận cảnh 3D; chữ được vẽ sau khi ghép ở độ phân giải gốc.
cbuffer PostConstants : register(b8) { float4 Source; float4 Options; float4 Bloom; };
Texture2D Scene : register(t0);
Texture2D Glow : register(t1);
SamplerState LinearSampler : register(s0);
struct Input { float4 position:SV_POSITION; float4 diffuse:COLOR0; float4 specular:COLOR1; float2 uv:TEXCOORD0; float2 extra:TEXCOORD1; };
float3 linearColor(float3 c) { return lerp(c/12.92,pow(max((c+0.055)/1.055,0),2.4),step(0.04045,c)); }
float3 srgb(float3 c) { return lerp(c*12.92,1.055*pow(max(c,0),1.0/2.4)-0.055,step(0.0031308,c)); }
float3 sampleScene(float2 uv) { return Scene.Sample(LinearSampler,saturate(uv)).rgb; }
float luma(float3 c) { return dot(c,float3(0.299,0.587,0.114)); }
float4 extract_main(Input input):SV_TARGET
{
    float3 color=0;
    [unroll] for(int y=-1;y<=1;y+=2) [unroll] for(int x=-1;x<=1;x+=2)
        color+=linearColor(sampleScene(input.uv+float2(x,y)*Source.xy))*0.25;
    float brightness=max(color.r,max(color.g,color.b));
    float soft=clamp(brightness-Bloom.x+Bloom.y,0,2*Bloom.y);
    soft=soft*soft/(4*Bloom.y+0.0001);
    float weight=max(brightness-Bloom.x,soft)/max(brightness,0.0001);
    return float4(color*weight,1);
}
float4 blur_main(Input input):SV_TARGET
{
    float2 offset=Options.xy*Source.xy;
    float3 color=sampleScene(input.uv)*0.227027;
    color+=(sampleScene(input.uv+offset*1.384615)+sampleScene(input.uv-offset*1.384615))*0.316216;
    color+=(sampleScene(input.uv+offset*3.230769)+sampleScene(input.uv-offset*3.230769))*0.070270;
    return float4(color,1);
}
float3 antialias(float2 uv)
{
    float3 center=sampleScene(uv);
    float3 nw=sampleScene(uv+float2(-1,-1)*Source.xy),ne=sampleScene(uv+float2(1,-1)*Source.xy);
    float3 sw=sampleScene(uv+float2(-1,1)*Source.xy),se=sampleScene(uv+float2(1,1)*Source.xy);
    float lc=luma(center),lnw=luma(nw),lne=luma(ne),lsw=luma(sw),lse=luma(se);
    float lo=min(lc,min(min(lnw,lne),min(lsw,lse))),hi=max(lc,max(max(lnw,lne),max(lsw,lse)));
    if(hi-lo<max(0.0312,hi*0.125))return center;
    float2 direction=float2(-((lnw+lne)-(lsw+lse)),(lnw+lsw)-(lne+lse));
    float reduce=max((lnw+lne+lsw+lse)*0.03125,0.0078125);
    direction=clamp(direction/(min(abs(direction.x),abs(direction.y))+reduce),-8,8)*Source.xy;
    float3 a=0.5*(sampleScene(uv+direction*(-1.0/6))+sampleScene(uv+direction*(1.0/6)));
    float3 b=a*0.5+0.25*(sampleScene(uv-direction*0.5)+sampleScene(uv+direction*0.5));
    float lb=luma(b);
    return lb<lo || lb>hi ? a:b;
}
float4 composite_main(Input input):SV_TARGET
{
    float3 color=Options.w>0.5?antialias(input.uv):sampleScene(input.uv);
    if(Options.w>0.5)
    {
        float3 n=sampleScene(input.uv+float2(0,-1)*Source.xy),s=sampleScene(input.uv+float2(0,1)*Source.xy);
        float3 w=sampleScene(input.uv+float2(-1,0)*Source.xy),e=sampleScene(input.uv+float2(1,0)*Source.xy);
        color=clamp(color+(color-(n+s+w+e)*0.25)*Bloom.w,min(min(n,s),min(w,e)),max(max(n,s),max(w,e)));
    }
    if(Options.z>0.5)
    {
        float3 hdr=linearColor(color)*Source.z+Glow.Sample(LinearSampler,saturate(input.uv)).rgb*Source.w;
        float3 mapped=saturate((hdr*(2.51*hdr+0.03))/(hdr*(2.43*hdr+0.59)+0.14));
        color=srgb(lerp(hdr,mapped,Bloom.z));
    }
    return float4(saturate(color),1);
}
