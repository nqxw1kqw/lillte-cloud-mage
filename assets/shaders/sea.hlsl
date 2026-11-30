// Mặt biển hòa vào đường chân trời bằng hàm mũ, đồng bộ với sea_atmosphere của Crow Engine.
cbuffer SeaFrame : register(b5)
{
    row_major float4x4 WorldViewProjection;
    float4 EyeTime;       // xyz vị trí camera, w thời gian mô phỏng
    float4 SeaColorHaze;  // rgb màu biển theo giờ, w hệ số sương mũ
    float4 HorizonColor;  // rgb màu đường chân trời hiện tại, w độ gợn sóng
    float4 MaterialTintEmission;
    float4 MaterialOptions; // x: unlit, y: wave amplitude, z: wave speed
    float4 TextureUv;
    float4 TextureOptions;
};
Texture2D AlbedoTexture : register(t0);
SamplerState AlbedoSampler : register(s0);

struct VertexIn
{
    float3 position : POSITION0;
    float4 secondary : POSITION1;
    float3 normal : NORMAL0;
    float3 tangent : TANGENT0;
    float3 binormal : BINORMAL0;
    float4 color : COLOR0;
    float4 specular : COLOR1;
    float2 uv : TEXCOORD0;
    float2 extra : TEXCOORD1;
};

struct VertexOut
{
    float4 position : SV_POSITION;
    float3 worldPos : TEXCOORD0;
};

VertexOut vertex_main(VertexIn input)
{
    VertexOut output;
    output.position = mul(float4(input.position, 1.0), WorldViewProjection);
    output.worldPos = input.position;
    return output;
}

float4 pixel_main(VertexOut input) : SV_TARGET
{
    float dist = distance(input.worldPos, EyeTime.xyz);
    float haze = 1.0 - exp(-dist * SeaColorHaze.w);
    float time=EyeTime.w*MaterialOptions.z;
    float wave = sin(input.worldPos.x * 0.13 + time * 0.4) *
                 sin(input.worldPos.z * 0.17 - time * 0.23);
    float ripple = sin(input.worldPos.x * 0.045 - time * 0.18 + input.worldPos.z * 0.035);
    float3 water = SeaColorHaze.rgb * (0.97 + (wave * HorizonColor.w + ripple * 0.015)*MaterialOptions.y);
    if(MaterialOptions.x>0.5)water=float3(1.0,1.0,1.0);
    water=(water+MaterialTintEmission.w)*MaterialTintEmission.rgb;
    float opacity=TextureOptions.z>1.5?MaterialOptions.w:1.0;
    if(TextureOptions.x>0.5)
    {
        float4 albedo=AlbedoTexture.Sample(AlbedoSampler,(input.worldPos.xz*TextureOptions.y+0.5)*TextureUv.xy+TextureUv.zw);
        if(TextureOptions.z>0.5 && TextureOptions.z<1.5 && albedo.a<=TextureOptions.w)discard;
        if(TextureOptions.z>1.5)opacity*=albedo.a;
        water*=albedo.rgb;
    }
    float3 color = lerp(water, HorizonColor.rgb, saturate(haze));
    return float4(color, opacity);
}
