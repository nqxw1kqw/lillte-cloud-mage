// Hiệu ứng hiện từ trên xuống và quét ánh bạc tím trên logo 4CrownStudio.
cbuffer OpeningConstants : register(b7)
{
    float4 Params; // x = clock, y = reveal, z = sweep, w = unused
};
Texture2D LogoTexture : register(t0);
SamplerState LogoSampler : register(s0);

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
    float4 base = LogoTexture.Sample(LogoSampler, input.uv);
    float mask = 1.0 - smoothstep(Params.y - 0.06, Params.y + 0.06, input.uv.y);
    float d = (input.uv.x * 0.7 + input.uv.y * 0.3 - Params.z) * 15.0;
    float shine = exp(-d * d);
    float3 rgb = (base.rgb + float3(0.14, 0.17, 0.25) * shine) * input.diffuse.rgb;
    return float4(saturate(rgb), base.a * mask * input.diffuse.a);
}
