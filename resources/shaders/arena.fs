precision highp float;
in vec3 vWorldPosition;
in vec3 vNormal;
in vec4 vColor;
in vec4 vBake;

#include "engine://shaders/camera_data.glsl"

// rgb tint, a = how much the surface glows (0..1)
uniform vec4 uTint;
// x = gloss, y = mode (0 object, 1 sky, 2 glow, 3 shade, 4 level), z = sun visibility, w = alpha
uniform vec4 uMaterial;
// [0]: sky zenith, sky horizon, sky ambient, ground ambient + embers
// [1]: sun direction + time, sun color + fog density, fog color
uniform mat4 uTheme[2];
// Two lights per matrix: (position, radius), (color, is_static)
uniform mat4 uLights[6];
// Skinned characters (character.vs) and models (model.vs) take their colour from this texture.
uniform sampler2D uAlbedo;
// The level's floor and wall textures (tiled in world space), and its sky: the six faces of a
// skybox in a 3 x 2 atlas, +x -x +y over -y +z -z.
uniform sampler2D uFloorTexture;
uniform sampler2D uWallTexture;
uniform sampler2D uSkyTexture;

out vec4 FragColor;

vec3 Tonemap(vec3 color)
{
    // ACES fit, with a little exposure so mid tones stay bright.
    color *= 0.95;
    vec3 mapped = (color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14);
    return clamp(mapped, 0.0, 1.0);
}

vec3 SkyColor(vec3 direction)
{
    vec3 a = abs(direction);
    vec2 face;
    vec2 uv;
    if (a.x >= a.y && a.x >= a.z)
    {
        face = direction.x > 0.0 ? vec2(0.0, 0.0) : vec2(1.0, 0.0);
        uv = vec2(direction.x > 0.0 ? -direction.z : direction.z, -direction.y) / a.x;
    }
    else if (a.y >= a.z)
    {
        face = direction.y > 0.0 ? vec2(2.0, 0.0) : vec2(0.0, 1.0);
        uv = vec2(direction.x, direction.y > 0.0 ? direction.z : -direction.z) / a.y;
    }
    else
    {
        face = direction.z > 0.0 ? vec2(1.0, 1.0) : vec2(2.0, 1.0);
        uv = vec2(direction.z > 0.0 ? direction.x : -direction.x, -direction.y) / a.z;
    }
    // Keep half a texel inside the face so neighbouring faces don't bleed in.
    uv = clamp(uv * 0.5 + 0.5, vec2(0.002), vec2(0.998));
    vec3 color = texture(uSkyTexture, (face + uv) / vec2(3.0, 2.0)).rgb;
    return color * color;
}

// Level surfaces: the arena's floor or wall texture, tiled in world space, in the hue and
// brightness the level gives the box.
vec3 LevelSurface(vec3 base, vec3 normal, vec3 position, out float surface_gloss)
{
    vec3 absolute_normal = abs(normal);
    vec3 albedo;
    if (absolute_normal.y > 0.5)
    {
        albedo = texture(uFloorTexture, position.xz / 4.0).rgb;
    }
    else
    {
        vec2 plane = absolute_normal.x > 0.5 ? position.zy : position.xy;
        albedo = texture(uWallTexture, vec2(plane.x, -plane.y) / 3.0).rgb;
    }
    albedo *= albedo;
    float luma = dot(base, vec3(0.3, 0.59, 0.11));
    vec3 hue = base / max(luma, 0.02);
    surface_gloss = 0.15 + 0.35 * dot(albedo, vec3(0.33));
    return albedo * mix(vec3(1.0), hue, 0.35) * luma * 3.2;
}

vec3 PointLight(vec4 position_radius, vec3 color, vec3 world, vec3 normal, vec3 view_direction,
                float gloss, inout vec3 specular)
{
    if (position_radius.w < 0.01)
    {
        return vec3(0.0);
    }
    vec3 to_light = position_radius.xyz - world;
    float distance_squared = dot(to_light, to_light);
    float radius_squared = position_radius.w * position_radius.w;
    if (distance_squared >= radius_squared)
    {
        return vec3(0.0);
    }
    vec3 direction = to_light * inversesqrt(max(distance_squared, 0.0001));
    float falloff = 1.0 - distance_squared / radius_squared;
    falloff *= falloff;
    float facing = max(dot(normal, direction), 0.0);
    vec3 half_vector = normalize(direction - view_direction);
    specular += color * pow(max(dot(normal, half_vector), 0.0), mix(12.0, 90.0, gloss)) * gloss * falloff * 1.5;
    return color * facing * falloff * 1.4;
}

void main()
{
    float mode = uMaterial.y;
    vec3 view_vector = vWorldPosition - uViewPosition;
    float view_distance = length(view_vector);
    vec3 view_direction = view_vector / max(view_distance, 0.0001);

    if (mode > 0.5 && mode < 1.5)
    {
        FragColor = vec4(sqrt(SkyColor(view_direction)), 1.0);
        return;
    }

    vec3 normal = normalize(vNormal);

    vec3 fog_color = uTheme[1][2].rgb;
    float fog_density = uTheme[1][1].a;
    vec3 sun_direction = uTheme[1][0].xyz;
    vec3 sun_color = uTheme[1][1].rgb;
    float fog = 1.0 - exp(-view_distance * fog_density);
    // Thinner fog higher up.
    fog *= clamp(1.15 - max(vWorldPosition.y, 0.0) * 0.025, 0.55, 1.0);
    vec3 fog_tint = fog_color + sun_color * pow(max(dot(view_direction, sun_direction), 0.0), 6.0) * 0.2;

    if (mode > 1.5 && mode < 2.5)
    {
        // Soft glowing ball: bright in the middle, fading at the rim.
        float facing = abs(dot(normal, view_direction));
        float alpha = uMaterial.w * pow(facing, 1.6);
        vec3 glow = uTint.rgb * (1.2 + facing);
        FragColor = vec4(Tonemap(mix(glow, fog_tint, fog * 0.4)), clamp(alpha, 0.0, 1.0));
        return;
    }
    if (mode > 2.5 && mode < 3.5)
    {
        // Soft contact shadow; the red channel is 1 in the middle and 0 at the rim.
        float alpha = uMaterial.w * smoothstep(0.0, 1.0, vColor.r) * (1.0 - fog);
        FragColor = vec4(uTint.rgb, alpha);
        return;
    }

    float code = vColor.a;
    float kind = mode > 3.5 ? floor(code + 0.001) : 0.0;
    float ambient_occlusion = clamp((code - kind) / 0.98, 0.0, 1.0);
    vec3 base = vColor.rgb * uTint.rgb;
    if (mode < 3.5 && vBake.z > 1.5)
    {
        base *= texture(uAlbedo, vBake.xy).rgb;
    }
    float emissive = max(clamp(uTint.a, 0.0, 1.0), kind > 1.5 ? 1.0 : 0.0);
    float gloss = uMaterial.x;
    if (kind > 0.5 && kind < 1.5)
    {
        float surface_gloss = 0.3;
        base = LevelSurface(base, normal, vWorldPosition, surface_gloss);
        gloss = surface_gloss;
    }

    bool level = mode > 3.5;
    float sun_visibility = (level ? vBake.a : 1.0) * uMaterial.z;
    vec3 sky_ambient = uTheme[0][2].rgb;
    vec3 ground_ambient = uTheme[0][3].rgb;
    vec3 ambient = mix(ground_ambient, sky_ambient, 0.5 + 0.5 * normal.y) * ambient_occlusion;
    float sun_facing = max(dot(normal, sun_direction), 0.0);
    vec3 diffuse = sun_color * sun_facing * sun_visibility;
    vec3 half_vector = normalize(sun_direction - view_direction);
    vec3 specular = sun_color * pow(max(dot(normal, half_vector), 0.0), mix(10.0, 110.0, gloss)) *
                    gloss * sun_visibility * 0.9;
    vec3 baked = level ? vBake.rgb : vec3(0.0);

    vec3 lights = vec3(0.0);
    for (int i = 0; i < 6; ++i)
    {
        mat4 pair = uLights[i];
        if (!(level && pair[1].w > 0.5))
        {
            lights += PointLight(pair[0], pair[1].rgb, vWorldPosition, normal, view_direction, gloss, specular);
        }
        if (!(level && pair[3].w > 0.5))
        {
            lights += PointLight(pair[2], pair[3].rgb, vWorldPosition, normal, view_direction, gloss, specular);
        }
    }

    vec3 lit = base * (ambient + diffuse + baked + lights) + specular;
    if (!level)
    {
        // A cool rim light keeps characters readable against dark backgrounds.
        float rim = pow(1.0 - max(dot(normal, -view_direction), 0.0), 3.0);
        lit += sky_ambient * rim * 0.45;
    }
    vec3 color = mix(lit, base * 1.3, emissive);
    color = mix(color, fog_tint, fog * (emissive > 0.5 ? 0.55 : 0.92));
    FragColor = vec4(Tonemap(color), 1.0);
}
