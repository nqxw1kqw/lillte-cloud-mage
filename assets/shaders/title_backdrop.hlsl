// Nền tím than và dải sáng cho màn Title / Intro 4CrownStudio.
cbuffer OpeningConstants : register(b7)
{
    float4 Params; // x = clock, y = reveal, z = sweep, w = unused
};

struct PSInput
{
    float4 position : SV_POSITION;
    float4 diffuse : COLOR0;
    float4 specular : COLOR1;
    float2 uv : TEXCOORD0;
    float2 extra : TEXCOORD1;
};

float4 main(PSInput input) : SV_TARGET
{
    float2 p = input.uv;
    float3 color = lerp(float3(0.025, 0.04, 0.09), float3(0.12, 0.075, 0.18), p.y);
    float glow = exp(-length((p - float2(0.76, 0.42)) * float2(1.0, 1.45)) * 6.0);
    color += float3(0.11, 0.13, 0.24) * glow;
    float bandArg = (p.y - 0.53 + 0.12 * sin(p.x * 3.5 + Params.x * 0.025)) / 0.16;
    float ribbon = exp(-bandArg * bandArg);
    color += float3(0.035, 0.02, 0.06) * ribbon;
    // Khử bậc màu nhẹ trên vùng tối 8-bit.
    float grain = frac(sin(dot(input.position.xy, float2(12.9898, 78.233))) * 43758.5453);
    color += (grain - 0.5) / 255.0;
    return float4(saturate(color), 1.0);
}
