// shared by shader.slang and shadow.slang. Keep UBO identical to src/vulkan/UBO.hh.

// camera + light, once per frame
struct UBO
{
    float4x4 projection;
    float4x4 view;
    float4x4 lightViewProj;
    float4   cameraPos;
    float4   lightDir;   // xyz: direction the light travels (from the light toward the scene)
    float4   lightColor; // rgb: color * intensity
    uint     debugView;  // 0 lit, 1 normal map, 2 roughness map, 3 albedo, 4 shadow
};

// one element per object
struct SSBO
{
    float4x4 model;
    float4   baseColor;
    uint     textureIndex; // base color
    uint     normalIndex;
    uint     roughnessIndex;
    uint     pad;
};

[[vk::binding(0, 0)]] ConstantBuffer<UBO>     ubo;
[[vk::binding(1, 0)]] StructuredBuffer<SSBO>  ssbo;
