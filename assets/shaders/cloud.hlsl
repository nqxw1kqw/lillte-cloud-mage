cbuffer CloudFrame : register(b6)
{
    row_major float4x4 WorldViewProjection;
    row_major float4x4 World;
    row_major float4x4 ShadowViewProjection;
    float4 EyeFogStart;
    float4 LightNight;
    float4 FogColorEnd;
    float4 Crown;
    float4 Underside;
    float4 Shape; // minY, maxY, wrap, rim
    float4 NightTint; // rgb tint dem, w cuong do bong hinh dang
    float4 SunTintCaster; // rgb mau nang/trang, w gioi han Y vat do bong
    float4 PointPosition[4];
    float4 PointColor[4];
    float4 MaterialTintEmission;
    float4 MaterialOptions; // x: unlit, y: rim multiplier, z: wrap multiplier
    float4 TextureUv;
    float4 TextureOptions; // x: enabled, y: inverse world size
    float4 Ocean; // amount, seconds, day caustic, night caustic
};
Texture2D ShadowTexture : register(t0);
SamplerState ShadowSampler : register(s0);
Texture2D AlbedoTexture : register(t1);
SamplerState AlbedoSampler : register(s1);

// Vị trí NORMAL phải khớp layout cố định của DxLib, kể cả thuộc tính không dùng.
struct VertexIn { float3 position:POSITION0; float4 secondary:POSITION1; float3 normal:NORMAL0; float3 tangent:TANGENT0; float3 binormal:BINORMAL0; float4 color:COLOR0; float4 specular:COLOR1; float2 uv:TEXCOORD0; float2 extra:TEXCOORD1; };
struct VertexOut { float4 position:SV_POSITION; float3 normal:TEXCOORD0; float3 worldPosition:TEXCOORD1; float height:TEXCOORD2; float2 uv:TEXCOORD3; };

VertexOut vertex_main(VertexIn input)
{
    VertexOut output;
    output.position = mul(float4(input.position, 1.0), WorldViewProjection);
    output.worldPosition = mul(float4(input.position, 1.0), World).xyz;
    output.normal = input.normal;
    output.height = input.position.y;
    output.uv=input.position.xz*TextureOptions.y+0.5;
    return output;
}

float sampleSilhouetteShadow(float3 worldPos, float3 normal)
{
    if (NightTint.w <= 0.001) return 0.0;
    float4 clipPos = mul(float4(worldPos, 1.0), ShadowViewProjection);
    if (abs(clipPos.w) < 0.0001) return 0.0;
    float2 ndc = clipPos.xy / clipPos.w;
    float2 uv = float2(ndc.x * 0.5 + 0.5, -ndc.y * 0.5 + 0.5);
    float inside = step(0.005, uv.x) * step(uv.x, 0.995) * step(0.005, uv.y) * step(uv.y, 0.995);
    float belowCaster = 1.0 - smoothstep(SunTintCaster.w - 0.05, SunTintCaster.w + 0.45, worldPos.y);
    float upward = saturate(normal.y * 1.6);
    float weight = inside * belowCaster * upward * NightTint.w;
    if (weight <= 0.001) return 0.0;

    const float texel = 1.1 / 1024.0;
    float sum = ShadowTexture.SampleLevel(ShadowSampler, uv, 0).a * 2.0;
    sum += ShadowTexture.SampleLevel(ShadowSampler, uv + float2( texel, 0.0), 0).a;
    sum += ShadowTexture.SampleLevel(ShadowSampler, uv + float2(-texel, 0.0), 0).a;
    sum += ShadowTexture.SampleLevel(ShadowSampler, uv + float2(0.0,  texel), 0).a;
    sum += ShadowTexture.SampleLevel(ShadowSampler, uv + float2(0.0, -texel), 0).a;
    return saturate((sum / 6.0) * weight);
}

float4 pixel_main(VertexOut input) : SV_TARGET
{
    float3 normal = normalize(input.normal);
    float3 viewDir = normalize(EyeFogStart.xyz - input.worldPosition);
    float3 lightDir = normalize(LightNight.xyz);

    // Mặt trên nắng chiếu giữ trắng tinh khiết, phần khuất sáng chuyển sang xanh lam trời thay vì xám đục.
    float wrap=Shape.z*MaterialOptions.z;
    float wrapped = saturate((dot(normal, lightDir) + wrap) / (1.0 + wrap));
    float lightFactor = smoothstep(0.06, 0.78, wrapped);
    float heightFactor = smoothstep(Shape.x, Shape.y, input.height);
    float litMix = saturate(0.38 * heightFactor + 0.68 * lightFactor);
    float3 cloudColor = lerp(Underside.rgb, Crown.rgb, litMix);

    float shadow = sampleSilhouetteShadow(input.worldPosition, normal);
    float3 shadowColor = float3(0.46, 0.56, 0.78);
    cloudColor = lerp(cloudColor, shadowColor, shadow);

    float rim = pow(1.0 - saturate(dot(normal, viewDir)), 2.6) * Shape.w * MaterialOptions.y * (1.0 - 0.75 * shadow);
    float3 lit = saturate((cloudColor + rim) * SunTintCaster.rgb) *
                 lerp(float3(1.0, 1.0, 1.0), NightTint.rgb, LightNight.w);
    [unroll] for(int i=0;i<4;++i)
    {
        float3 delta=PointPosition[i].xyz-input.worldPosition;
        float range=PointPosition[i].w;
        float distanceToLight=max(length(delta),0.0001);
        float ratio=distanceToLight/max(range,0.0001);
        float fade=saturate(1.0-ratio);
        float diffuse=saturate(dot(normal,delta/distanceToLight));
        lit+=PointColor[i].rgb*PointColor[i].w*diffuse*fade*fade/(1.0+8.0*ratio*ratio);
    }
    if(MaterialOptions.x>0.5)lit=Crown.rgb;
    lit=(lit+MaterialTintEmission.w)*MaterialTintEmission.rgb;
    float opacity=TextureOptions.z>1.5?MaterialOptions.w:1.0;
    if(TextureOptions.x>0.5)
    {
        float4 albedo=AlbedoTexture.Sample(AlbedoSampler,input.uv*TextureUv.xy+TextureUv.zw);
        if(TextureOptions.z>0.5 && TextureOptions.z<1.5 && albedo.a<=TextureOptions.w)discard;
        if(TextureOptions.z>1.5)opacity*=albedo.a;
        lit*=albedo.rgb;
    }
    float caustic=pow(saturate(.5+.5*sin(input.worldPosition.x*.7+Ocean.y*.55+sin(input.worldPosition.z*.6-Ocean.y*.4))),14);
    lit=lerp(lit,lit*float3(.72,.94,1.04)+caustic*lerp(Ocean.z,Ocean.w,LightNight.w)*saturate(normal.y),Ocean.x);
    float fog = saturate((distance(input.worldPosition, EyeFogStart.xyz) - EyeFogStart.w) /
                         max(1.0, FogColorEnd.w - EyeFogStart.w));
    return float4(lerp(lit, FogColorEnd.rgb, fog), opacity);
}
