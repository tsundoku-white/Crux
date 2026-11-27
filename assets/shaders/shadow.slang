#include "common.slang"

[shader("vertex")]
float4 shadowMain(float3 position : POSITION,
                  uint instanceID : SV_InstanceID,
                  uint baseInstance : SV_StartInstanceLocation) : SV_Position
{
    float4x4 model = ssbo[baseInstance + instanceID].model;
    return mul(ubo.lightViewProj, mul(model, float4(position, 1.0)));
}
