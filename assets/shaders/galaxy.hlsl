cbuffer GalaxyFrame : register(b9)
{
    row_major float4x4 ViewProjection;
    float4 OriginTime;
    float4 RightNight;
    float4 UpAlpha;
    float4 Shape; // độ cao, độ nâng, độ nghiêng, độ gợn
    float4 Size; // tỉ lệ trục, độ rộng, cỡ hạt, hằng số
};
Texture2D Sprite:register(t0);
SamplerState SpriteSampler:register(s0);
// Giữ đủ thứ tự thuộc tính: DxLib tái dùng input layout của VERTEX3DSHADER.
struct VertexIn { float3 position:POSITION0; float4 secondary:POSITION1; float3 normal:NORMAL0; float3 tangent:TANGENT0; float3 binormal:BINORMAL0; float4 color:COLOR0; float4 specular:COLOR1; float2 uv:TEXCOORD0; float2 extra:TEXCOORD1; };
struct VertexOut { float4 position:SV_POSITION; float4 color:COLOR0; float2 uv:TEXCOORD0; };
VertexOut vertex_main(VertexIn input)
{
    float longitude=input.position.x;
    float latitude=input.normal.y>0.5 ? Shape.x+Shape.y+Shape.z*sin(longitude)+Shape.z*Shape.w*cos(2*longitude)+input.position.y*Size.x*Size.y:input.position.y;
    float angle=longitude+OriginTime.w;
    float horizontal=cos(latitude)*input.position.z;
    float3 world=OriginTime.xyz+float3(sin(angle)*horizontal,sin(latitude)*input.position.z,cos(angle)*horizontal);
    float size=Size.z*(0.4+input.normal.x);
    world+=RightNight.xyz*((input.uv.x-0.5)*size)+UpAlpha.xyz*((0.5-input.uv.y)*size);
    VertexOut output;
    output.position=mul(float4(world,1),ViewProjection);
    output.color=float4(input.color.rgb,saturate(RightNight.w*UpAlpha.w));
    output.uv=input.uv;
    return output;
}
float4 pixel_main(VertexOut input):SV_TARGET { return Sprite.Sample(SpriteSampler,input.uv)*input.color; }
