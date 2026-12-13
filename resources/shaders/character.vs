precision highp float;
// A skinned model (loaded from a glTF by the engine), lit like everything else by arena.fs.
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;
layout(location = 3) in ivec4 aBoneIds;
layout(location = 4) in vec4 aWeights;

#include "engine://shaders/camera_data.glsl"

const int MAX_BONES = 32;

uniform mat4 uModel;
uniform mat4 uFinalBonesMatrices[MAX_BONES];

out vec3 vWorldPosition;
out vec3 vNormal;
out vec4 vColor;
out vec4 vBake;
out vec2 vUV;

void main()
{
    vec4 position = vec4(0.0);
    vec3 normal = vec3(0.0);
    for (int i = 0; i < 4; ++i)
    {
        int bone = aBoneIds[i];
        float weight = aWeights[i];
        if (bone < 0 || bone >= MAX_BONES || weight <= 0.0)
        {
            continue;
        }
        position += uFinalBonesMatrices[bone] * vec4(aPosition, 1.0) * weight;
        normal += mat3(uFinalBonesMatrices[bone]) * aNormal * weight;
    }
    vec4 world = uModel * vec4(position.xyz, 1.0);
    vWorldPosition = world.xyz;
    vNormal = mat3(uModel) * normal;
    // White, no ambient occlusion; bake.z = 2 tells arena.fs to take the colour from uAlbedo at bake.xy.
    vColor = vec4(1.0, 1.0, 1.0, 0.98);
    vBake = vec4(aTexCoord, 2.0, 1.0);
    vUV = vec2(0.0);
    gl_Position = uProjection * uView * world;
}
