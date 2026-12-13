precision highp float;
// A static textured model (loaded from a glTF by the engine), lit like everything else by arena.fs.
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;

#include "engine://shaders/camera_data.glsl"

uniform mat4 uModel;

out vec3 vWorldPosition;
out vec3 vNormal;
out vec4 vColor;
out vec4 vBake;
out vec2 vUV;

void main()
{
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorldPosition = world.xyz;
    vNormal = mat3(uModel) * aNormal;
    // White, no ambient occlusion; bake.z = 2 tells arena.fs to take the colour from uAlbedo at bake.xy.
    vColor = vec4(1.0, 1.0, 1.0, 0.98);
    vBake = vec4(aTexCoord, 2.0, 1.0);
    vUV = vec2(0.0);
    gl_Position = uProjection * uView * world;
}
