#include "game/game_scene.h"
#include "game/player_pose.h"

namespace evo
{
namespace
{
// Draws boxes and balls in a posed player's own frame.
struct Painter
{
    SceneRenderer &renderer;
    const PlayerPose &pose;
    FVec3 base;
    Float yaw = 0.0f;
    Float twist = 0.0f;
    Float k = 1.0f;

    [[nodiscard]]
    FVec3 W(const FVec3 &p) const
    {
        return PoseToWorld(pose, base, yaw, p);
    }
    // A box (or ball) centred on `center`, standing along `up`: `size` is width, length along
    // `up` and depth. `turn` spins it about `up`.
    void Box(const FVec3 &center, const FVec3 &up, const FVec3 &size, const FVec3 &tint, const Float emissive,
             const SurfaceStyle &style, const Float turn = 0.0f, const MeshShape shape = MeshShape::CUBE) const
    {
        const FVec3 half = math::GetNormalized(up) * (size.y * 0.5f);
        renderer.DrawLimb(shape, W(center - half), W(center + half), FVec2{size.x * k, size.z * k}, twist + turn,
                          tint, emissive, style);
    }
    void Ball(const FVec3 &center, const FVec3 &up, const FVec3 &size, const FVec3 &tint, const Float emissive,
              const SurfaceStyle &style, const Float turn = 0.0f) const
    {
        Box(center, up, size, tint, emissive, style, turn, MeshShape::SPHERE);
    }
    // A limb from `from` to `to`, `thickness` wide and deep.
    void Limb(const FVec3 &from, const FVec3 &to, const FVec2 &thickness, const FVec3 &tint, const Float emissive,
              const SurfaceStyle &style, const MeshShape shape = MeshShape::CUBE) const
    {
        renderer.DrawLimb(shape, W(from), W(to), thickness * k, twist, tint, emissive, style);
    }
};

// The frames the body parts hang off, in pose space.
struct Frames
{
    FVec3 torsoUp;
    FVec3 torsoRight;
    FVec3 torsoForward;
    FVec3 chest;
    FVec3 headUp;
    FVec3 headForward;
    FVec3 headRight;
    FVec3 headCenter;
};

Frames ComputeFrames(const PlayerPose &pose)
{
    Frames f;
    f.torsoUp = math::GetNormalized(pose.neck - pose.pelvis);
    f.torsoRight = math::GetNormalized(pose.shoulder[0] - pose.shoulder[1]);
    f.torsoForward = math::GetCrossProduct(f.torsoRight, f.torsoUp);
    f.chest = pose.pelvis + f.torsoUp * 0.27f;
    f.headUp = math::GetNormalized(f.torsoUp * std::cos(pose.headNod) - f.torsoForward * std::sin(pose.headNod) +
                                   f.torsoRight * std::sin(pose.headTilt));
    f.headCenter = pose.neck + f.headUp * 0.17f;
    const FVec3 flat = f.torsoForward * std::cos(pose.headTurn) + f.torsoRight * std::sin(pose.headTurn);
    f.headForward = math::GetNormalized(flat - f.headUp * math::GetDotProduct(flat, f.headUp));
    f.headRight = math::GetNormalized(math::GetCrossProduct(f.headUp, f.headForward));
    return f;
}

// An infected head: sallow, red eyes and a slack jaw, gaping wide mid-jumpscare. Every box
// character turns into this when bitten.
void DrawZombieHead(const Painter &p, const Frames &f, const BodyDraw &body, const Float real_time)
{
    const Float turn = p.pose.headTurn;
    p.Box(f.headCenter, f.headUp, {0.34f, 0.32f, 0.34f}, FVec3{0.47f, 0.6f, 0.36f}, 0.0f, body.armor, turn);
    const Float gape = body.scare >= 0.0f ? math::Clamp(body.scare / 0.12f, 0.0f, 1.0f) *
                                                (0.85f + 0.15f * std::sin(real_time * 70.0f))
                                          : 0.0f;
    for (const Float side : {-1.0f, 1.0f})
    {
        const FVec3 eye = f.headCenter + f.headForward * 0.165f + f.headUp * (0.04f + 0.02f * gape) +
                          f.headRight * (0.08f * side);
        p.Box(eye, f.headUp, FVec3{0.07f, 0.05f, 0.03f} * (1.0f + 0.4f * gape), {1.0f, 0.1f, 0.05f}, 1.0f, body.armor,
              turn);
        if (gape > 0.0f)
        {
            p.renderer.DrawGlow(p.W(eye + f.headForward * 0.03f), 0.12f * p.k, {1.0f, 0.1f, 0.05f}, 0.8f * gape);
        }
    }
    const FVec3 mouth = f.headCenter + f.headForward * 0.165f - f.headUp * (0.1f + 0.06f * gape);
    p.Box(mouth, f.headUp, {0.14f + 0.1f * gape, 0.06f + 0.2f * gape, 0.03f}, {0.1f, 0.02f, 0.02f}, 0.0f, body.armor,
          turn);
    if (gape > 0.0f)
    {
        for (int n = 0; n < 5; ++n)
        {
            const Float across = (static_cast<Float>(n) - 2.0f) * 0.05f;
            for (const Float row : {1.0f, -1.0f})
            {
                p.Box(mouth + f.headForward * 0.02f + f.headRight * across + f.headUp * (row * 0.09f * gape), f.headUp,
                      {0.022f, 0.045f * gape, 0.02f}, {0.85f, 0.82f, 0.6f}, 0.15f, body.armor, turn);
            }
        }
    }
}

// The arena trooper: armor plates, a backpack and a glowing visor.
void DrawTrooper(const Painter &p, const Frames &f, const BodyDraw &body)
{
    const PlayerPose &pose = p.pose;
    const FVec3 &suit = body.suit;
    const Float glow = body.suitGlow;
    const FVec3 leg_color{0.16f, 0.16f, 0.19f};
    for (int s = 0; s < 2; ++s)
    {
        p.Limb(pose.hip[s], pose.knee[s], {0.22f, 0.26f}, leg_color, 0.0f, body.cloth);
        p.Limb(pose.knee[s], pose.foot[s], {0.2f, 0.24f}, leg_color, 0.0f, body.cloth);
        const FVec3 shin = math::GetNormalized(pose.knee[s] - pose.foot[s]);
        p.Box(pose.knee[s] + FVec3{0.0f, 0.0f, 0.13f}, shin, {0.18f, 0.16f, 0.06f}, suit * 0.5f, glow * 0.5f,
              body.armor);
        p.Box(pose.foot[s] + FVec3{0.0f, 0.02f, 0.05f}, {0.0f, 1.0f, 0.0f}, {0.25f, 0.12f, 0.34f},
              {0.08f, 0.08f, 0.1f}, 0.0f, body.armor);
    }
    // Belt, chest plate, backpack and the glowing chest stripe.
    p.Box(pose.pelvis, f.torsoUp, {0.5f, 0.16f, 0.32f}, {0.12f, 0.12f, 0.14f}, 0.0f, body.armor);
    p.Box(f.chest, f.torsoUp, {0.62f, 0.64f, 0.36f}, suit * 0.75f, glow * 0.6f, body.armor);
    p.Box(f.chest + f.torsoUp * 0.05f - f.torsoForward * 0.2f, f.torsoUp, {0.4f, 0.44f, 0.12f},
          {0.14f, 0.14f, 0.17f}, 0.0f, body.armor);
    p.Box(f.chest + f.torsoUp * 0.13f + f.torsoForward * 0.17f, f.torsoUp, {0.42f, 0.09f, 0.04f}, suit, 1.0f,
          body.armor);
    // Arms: shoulder pads, upper arm, forearm and a glove.
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        p.Box(pose.shoulder[s], f.torsoUp + f.torsoRight * (0.25f * side), {0.24f, 0.14f, 0.4f}, suit * 0.9f,
              glow * 0.6f, body.armor);
        p.Limb(pose.shoulder[s], pose.elbow[s], {0.15f, 0.17f}, suit * 0.6f, glow * 0.4f, body.cloth);
        p.Limb(pose.elbow[s], pose.hand[s], {0.14f, 0.16f}, suit * 0.55f, glow * 0.4f, body.cloth);
        const FVec3 wrist = math::GetNormalized(pose.hand[s] - pose.elbow[s]);
        p.Box(pose.hand[s] + wrist * 0.04f, wrist, {0.12f, 0.12f, 0.12f}, {0.1f, 0.1f, 0.12f}, 0.0f, body.armor);
    }
    if (body.zombie)
    {
        return;
    }
    p.Box(f.headCenter, f.headUp, {0.34f, 0.32f, 0.34f}, {0.82f, 0.83f, 0.86f}, 0.0f, body.armor, pose.headTurn);
    FVec3 visor = suit;
    if (body.player->emote == Emote::PLAY_DEAD && pose.lie > 0.5f)
    {
        visor = {0.25f, 0.25f, 0.28f};
    }
    p.Box(f.headCenter + f.headForward * 0.16f + f.headUp * 0.02f, f.headUp, {0.27f, 0.08f, 0.04f}, visor, 1.0f,
          body.armor, pose.headTurn);
}

// BOLT: a boxy robot with one big eye and a blinking antenna.
void DrawRobot(const Painter &p, const Frames &f, const BodyDraw &body, const Float real_time)
{
    const PlayerPose &pose = p.pose;
    const FVec3 &suit = body.suit;
    const Float glow = body.suitGlow;
    const FVec3 metal = body.zombie ? FVec3{0.42f, 0.48f, 0.36f} : FVec3{0.56f, 0.59f, 0.64f};
    const FVec3 dark{0.13f, 0.14f, 0.16f};
    const SurfaceStyle shiny{0.75f, body.armor.sun};
    for (int s = 0; s < 2; ++s)
    {
        p.Limb(pose.hip[s], pose.knee[s], {0.2f, 0.2f}, dark, 0.0f, shiny);
        p.Limb(pose.knee[s], pose.foot[s], {0.24f, 0.24f}, metal, 0.0f, shiny);
        p.Ball(pose.knee[s], {0.0f, 1.0f, 0.0f}, {0.2f, 0.2f, 0.2f}, suit * 0.7f, glow * 0.5f, shiny);
        p.Box(pose.foot[s] + FVec3{0.0f, 0.04f, 0.06f}, {0.0f, 1.0f, 0.0f}, {0.3f, 0.14f, 0.4f}, metal * 0.8f, 0.0f,
              shiny);
    }
    // A wide, square chest with a speaker grille and a glowing panel in the team colour.
    p.Box(pose.pelvis, f.torsoUp, {0.46f, 0.18f, 0.34f}, dark, 0.0f, shiny);
    p.Box(f.chest + f.torsoUp * 0.03f, f.torsoUp, {0.72f, 0.62f, 0.46f}, metal, 0.0f, shiny);
    p.Box(f.chest + f.torsoUp * 0.08f + f.torsoForward * 0.235f, f.torsoUp, {0.34f, 0.22f, 0.03f}, suit, 0.6f + glow,
          body.armor);
    for (int n = 0; n < 3; ++n)
    {
        p.Box(f.chest - f.torsoUp * (0.1f + 0.06f * static_cast<Float>(n)) + f.torsoForward * 0.235f, f.torsoUp,
              {0.4f, 0.025f, 0.02f}, dark, 0.0f, body.armor);
    }
    // Exhaust pipes on the back.
    for (const Float side : {-1.0f, 1.0f})
    {
        p.Limb(f.chest + f.torsoRight * (0.17f * side) - f.torsoForward * 0.24f,
               f.chest + f.torsoRight * (0.17f * side) - f.torsoForward * 0.26f + f.torsoUp * 0.48f, {0.08f, 0.08f},
               dark, 0.0f, shiny, MeshShape::SPHERE);
    }
    for (int s = 0; s < 2; ++s)
    {
        p.Ball(pose.shoulder[s], f.torsoUp, {0.26f, 0.26f, 0.26f}, metal * 0.85f, 0.0f, shiny);
        p.Limb(pose.shoulder[s], pose.elbow[s], {0.12f, 0.12f}, dark, 0.0f, shiny);
        p.Limb(pose.elbow[s], pose.hand[s], {0.17f, 0.17f}, metal, 0.0f, shiny);
        const FVec3 wrist = math::GetNormalized(pose.hand[s] - pose.elbow[s]);
        // A two-fingered claw.
        const FVec3 across = math::GetNormalized(math::GetCrossProduct(wrist, f.torsoRight) + f.torsoUp * 0.001f);
        for (const Float finger : {-1.0f, 1.0f})
        {
            p.Box(pose.hand[s] + wrist * 0.06f + across * (0.045f * finger), wrist, {0.04f, 0.13f, 0.06f}, dark, 0.0f,
                  shiny);
        }
    }
    if (body.zombie)
    {
        return;
    }
    const Float turn = pose.headTurn;
    p.Limb(pose.neck, pose.neck + f.headUp * 0.08f, {0.12f, 0.12f}, dark, 0.0f, shiny);
    const FVec3 head = f.headCenter + f.headUp * 0.04f;
    p.Box(head, f.headUp, {0.42f, 0.34f, 0.38f}, metal, 0.0f, shiny, turn);
    // The eye: a dark socket and a big glowing lens.
    p.Box(head + f.headForward * 0.19f, f.headUp, {0.26f, 0.16f, 0.03f}, dark, 0.0f, body.armor, turn);
    const Bool out = body.player->emote == Emote::PLAY_DEAD && pose.lie > 0.5f;
    p.Box(head + f.headForward * 0.205f, f.headUp, {0.15f, 0.1f, 0.02f}, out ? dark : suit, out ? 0.0f : 1.0f,
          body.armor, turn);
    // Ear bolts and the antenna with its blinking tip.
    for (const Float side : {-1.0f, 1.0f})
    {
        p.Ball(head + f.headRight * (0.22f * side), f.headRight, {0.1f, 0.06f, 0.1f}, dark, 0.0f, shiny, turn);
    }
    const FVec3 tip = head + f.headUp * 0.42f - f.headRight * 0.08f;
    p.Limb(head + f.headUp * 0.17f - f.headRight * 0.08f, tip, {0.025f, 0.025f}, dark, 0.0f, shiny);
    const Float blink = 0.5f + 0.5f * std::sin(real_time * 5.0f + static_cast<Float>(body.player->colorIndex));
    p.Ball(tip, f.headUp, {0.07f, 0.07f, 0.07f}, suit, blink, body.armor);
}

// SIR CLANK: plate armour, a slit visor and a plume in the team colour.
void DrawKnight(const Painter &p, const Frames &f, const BodyDraw &body)
{
    const PlayerPose &pose = p.pose;
    const FVec3 &suit = body.suit;
    const Float glow = body.suitGlow;
    const FVec3 steel = body.zombie ? FVec3{0.45f, 0.52f, 0.4f} : FVec3{0.72f, 0.74f, 0.78f};
    const FVec3 leather{0.3f, 0.19f, 0.1f};
    const SurfaceStyle plate{0.85f, body.armor.sun};
    for (int s = 0; s < 2; ++s)
    {
        p.Limb(pose.hip[s], pose.knee[s], {0.22f, 0.25f}, steel * 0.9f, 0.0f, plate);
        p.Limb(pose.knee[s], pose.foot[s], {0.2f, 0.23f}, steel, 0.0f, plate);
        p.Ball(pose.knee[s] + FVec3{0.0f, 0.0f, 0.08f}, {0.0f, 1.0f, 0.0f}, {0.17f, 0.15f, 0.12f}, steel, 0.0f, plate);
        p.Box(pose.foot[s] + FVec3{0.0f, 0.03f, 0.07f}, {0.0f, 1.0f, 0.0f}, {0.22f, 0.12f, 0.38f}, steel * 0.85f,
              0.0f, plate);
    }
    // A tabard in the team colour over the breastplate, and a leather belt.
    p.Box(f.chest, f.torsoUp, {0.6f, 0.66f, 0.38f}, steel, 0.0f, plate);
    p.Box(f.chest - f.torsoUp * 0.1f + f.torsoForward * 0.195f, f.torsoUp, {0.36f, 0.7f, 0.02f}, suit * 0.8f,
          glow * 0.6f, body.cloth);
    p.Box(f.chest + f.torsoUp * 0.02f + f.torsoForward * 0.21f, f.torsoUp, {0.06f, 0.3f, 0.01f},
          {0.95f, 0.8f, 0.3f}, 0.2f, body.cloth);
    p.Box(f.chest + f.torsoUp * 0.08f + f.torsoForward * 0.21f, f.torsoUp, {0.22f, 0.06f, 0.01f},
          {0.95f, 0.8f, 0.3f}, 0.2f, body.cloth);
    p.Box(pose.pelvis + f.torsoUp * 0.04f, f.torsoUp, {0.52f, 0.1f, 0.36f}, leather, 0.0f, body.cloth);
    // A cape down the back.
    p.Box(f.chest - f.torsoUp * 0.2f - f.torsoForward * 0.22f, f.torsoUp, {0.52f, 0.95f, 0.03f}, suit * 0.45f, 0.0f,
          body.cloth);
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        p.Ball(pose.shoulder[s] + f.torsoUp * 0.02f, f.torsoUp + f.torsoRight * (0.3f * side), {0.3f, 0.2f, 0.36f},
               steel, 0.0f, plate);
        p.Limb(pose.shoulder[s], pose.elbow[s], {0.15f, 0.16f}, steel * 0.9f, 0.0f, plate);
        p.Limb(pose.elbow[s], pose.hand[s], {0.15f, 0.16f}, steel, 0.0f, plate);
        const FVec3 wrist = math::GetNormalized(pose.hand[s] - pose.elbow[s]);
        p.Box(pose.hand[s] + wrist * 0.04f, wrist, {0.14f, 0.13f, 0.14f}, steel * 0.8f, 0.0f, plate);
    }
    if (body.zombie)
    {
        return;
    }
    // A great helm: a slit visor with breaths, and a plume.
    const Float turn = pose.headTurn;
    const FVec3 head = f.headCenter + f.headUp * 0.02f;
    p.Box(head, f.headUp, {0.36f, 0.4f, 0.38f}, steel, 0.0f, plate, turn);
    p.Box(head + f.headForward * 0.192f + f.headUp * 0.04f, f.headUp, {0.3f, 0.035f, 0.01f}, {0.04f, 0.04f, 0.05f},
          0.0f, body.armor, turn);
    p.Box(head + f.headForward * 0.192f - f.headUp * 0.03f, f.headUp, {0.035f, 0.12f, 0.01f}, {0.04f, 0.04f, 0.05f},
          0.0f, body.armor, turn);
    for (int n = 0; n < 4; ++n)
    {
        const Float fn = static_cast<Float>(n);
        p.Ball(head + f.headUp * (0.24f + 0.03f * fn) - f.headForward * (0.06f * fn - 0.04f), f.headUp,
               {0.07f, 0.16f, 0.12f}, suit, 0.3f + glow, body.cloth, turn);
    }
}

// ZORP: a skinny alien in a jumpsuit, all head and eyes.
void DrawAlien(const Painter &p, const Frames &f, const BodyDraw &body, const Float real_time)
{
    const PlayerPose &pose = p.pose;
    const FVec3 &suit = body.suit;
    const Float glow = body.suitGlow;
    const FVec3 skin = body.zombie ? FVec3{0.47f, 0.6f, 0.36f} : FVec3{0.56f, 0.82f, 0.62f};
    const FVec3 jumpsuit = suit * 0.55f + FVec3{0.12f, 0.12f, 0.16f};
    const SurfaceStyle smooth{0.55f, body.armor.sun};
    for (int s = 0; s < 2; ++s)
    {
        p.Limb(pose.hip[s], pose.knee[s], {0.13f, 0.13f}, jumpsuit, glow * 0.3f, body.cloth);
        p.Limb(pose.knee[s], pose.foot[s], {0.11f, 0.11f}, jumpsuit, glow * 0.3f, body.cloth);
        // Long, three-toed feet.
        p.Ball(pose.foot[s] + FVec3{0.0f, 0.03f, 0.08f}, {0.0f, 0.0f, 1.0f}, {0.16f, 0.34f, 0.08f}, skin * 0.8f,
               0.0f, smooth);
    }
    p.Box(pose.pelvis, f.torsoUp, {0.36f, 0.16f, 0.24f}, jumpsuit, glow * 0.3f, body.cloth);
    p.Ball(f.chest - f.torsoUp * 0.02f, f.torsoUp, {0.44f, 0.6f, 0.3f}, jumpsuit, glow * 0.3f, body.cloth);
    // A glowing ray-gun holster belt and a chest emblem.
    p.Box(pose.pelvis + f.torsoUp * 0.06f, f.torsoUp, {0.4f, 0.05f, 0.28f}, {0.15f, 0.15f, 0.2f}, 0.0f, smooth);
    p.Ball(f.chest + f.torsoUp * 0.1f + f.torsoForward * 0.14f, f.torsoForward, {0.12f, 0.03f, 0.12f}, suit,
           0.8f + glow, body.armor);
    for (int s = 0; s < 2; ++s)
    {
        p.Limb(pose.shoulder[s], pose.elbow[s], {0.09f, 0.09f}, skin, 0.0f, smooth, MeshShape::SPHERE);
        p.Limb(pose.elbow[s], pose.hand[s], {0.08f, 0.08f}, skin, 0.0f, smooth, MeshShape::SPHERE);
        const FVec3 wrist = math::GetNormalized(pose.hand[s] - pose.elbow[s]);
        p.Ball(pose.hand[s] + wrist * 0.05f, wrist, {0.1f, 0.14f, 0.07f}, skin, 0.0f, smooth);
    }
    if (body.zombie)
    {
        return;
    }
    const Float turn = pose.headTurn;
    p.Limb(pose.neck - f.torsoUp * 0.02f, pose.neck + f.headUp * 0.1f, {0.07f, 0.07f}, skin, 0.0f, smooth);
    // A big upside-down egg of a head.
    const FVec3 head = f.headCenter + f.headUp * 0.12f;
    p.Ball(head, f.headUp, {0.44f, 0.5f, 0.4f}, skin, 0.0f, smooth, turn);
    p.Ball(head - f.headUp * 0.15f + f.headForward * 0.04f, f.headUp, {0.26f, 0.26f, 0.28f}, skin, 0.0f, smooth,
           turn);
    // Huge black eyes, tilted, with a glint.
    const Bool out = body.player->emote == Emote::PLAY_DEAD && pose.lie > 0.5f;
    for (const Float side : {-1.0f, 1.0f})
    {
        const FVec3 eye = head + f.headForward * 0.165f + f.headRight * (0.1f * side) - f.headUp * 0.02f;
        const FVec3 slant = math::GetNormalized(f.headRight * (0.6f * side) + f.headUp);
        p.Ball(eye, slant, {0.11f, out ? 0.03f : 0.2f, 0.06f}, {0.03f, 0.03f, 0.05f}, 0.0f, SurfaceStyle{1.0f, 1.0f},
               turn);
        if (!out)
        {
            p.Ball(eye + f.headForward * 0.025f + f.headUp * 0.04f + f.headRight * (0.02f * side), f.headUp,
                   {0.025f, 0.025f, 0.02f}, {1.0f, 1.0f, 1.0f}, 1.0f, body.armor);
        }
    }
    // Two antennae, bobbing, with glowing tips.
    for (const Float side : {-1.0f, 1.0f})
    {
        const Float bob = 0.03f * std::sin(real_time * 3.0f + side);
        const FVec3 root = head + f.headUp * 0.22f + f.headRight * (0.08f * side);
        const FVec3 tip = root + f.headUp * 0.2f + f.headRight * (0.1f * side + bob) - f.headForward * 0.03f;
        p.Limb(root, tip, {0.02f, 0.02f}, skin * 0.8f, 0.0f, smooth);
        p.Ball(tip, f.headUp, {0.06f, 0.06f, 0.06f}, suit, 1.0f, body.armor);
    }
}

// RATTLES: a skeleton in a team-coloured bandana.
void DrawSkeleton(const Painter &p, const Frames &f, const BodyDraw &body)
{
    const PlayerPose &pose = p.pose;
    const FVec3 &suit = body.suit;
    const Float glow = body.suitGlow;
    const FVec3 bone = body.zombie ? FVec3{0.62f, 0.7f, 0.5f} : FVec3{0.9f, 0.88f, 0.8f};
    const SurfaceStyle matte{0.2f, body.armor.sun};
    const FVec3 hollow{0.05f, 0.04f, 0.04f};
    for (int s = 0; s < 2; ++s)
    {
        p.Limb(pose.hip[s], pose.knee[s], {0.07f, 0.07f}, bone, 0.0f, matte);
        p.Limb(pose.knee[s], pose.foot[s], {0.065f, 0.065f}, bone, 0.0f, matte);
        p.Ball(pose.knee[s], {0.0f, 1.0f, 0.0f}, {0.11f, 0.1f, 0.11f}, bone, 0.0f, matte);
        p.Box(pose.foot[s] + FVec3{0.0f, 0.02f, 0.06f}, {0.0f, 1.0f, 0.0f}, {0.12f, 0.05f, 0.26f}, bone, 0.0f,
              matte);
    }
    // Pelvis, the spine and a ribcage.
    p.Box(pose.pelvis, f.torsoUp, {0.38f, 0.14f, 0.18f}, bone, 0.0f, matte);
    p.Limb(pose.pelvis, pose.neck, {0.07f, 0.07f}, bone * 0.92f, 0.0f, matte);
    for (int n = 0; n < 4; ++n)
    {
        const Float fn = static_cast<Float>(n);
        const Float width = 0.5f - 0.06f * std::fabs(fn - 1.0f);
        p.Box(f.chest + f.torsoUp * (0.18f - 0.1f * fn), f.torsoUp, {width, 0.045f, 0.3f - 0.03f * fn}, bone, 0.0f,
              matte);
    }
    p.Box(f.chest + f.torsoUp * 0.03f + f.torsoForward * 0.14f, f.torsoUp, {0.06f, 0.36f, 0.03f}, bone, 0.0f, matte);
    // A bandana in the team colour round the neck.
    p.Box(pose.neck - f.torsoUp * 0.02f, f.torsoUp, {0.3f, 0.08f, 0.24f}, suit, 0.25f + glow, body.cloth);
    p.Box(pose.neck - f.torsoUp * 0.08f + f.torsoForward * 0.11f, f.torsoUp, {0.14f, 0.12f, 0.03f}, suit * 0.85f,
          0.25f + glow, body.cloth);
    for (int s = 0; s < 2; ++s)
    {
        p.Ball(pose.shoulder[s], f.torsoUp, {0.13f, 0.11f, 0.13f}, bone, 0.0f, matte);
        p.Limb(pose.shoulder[s], pose.elbow[s], {0.06f, 0.06f}, bone, 0.0f, matte);
        p.Ball(pose.elbow[s], f.torsoUp, {0.09f, 0.09f, 0.09f}, bone, 0.0f, matte);
        p.Limb(pose.elbow[s], pose.hand[s], {0.055f, 0.055f}, bone, 0.0f, matte);
        const FVec3 wrist = math::GetNormalized(pose.hand[s] - pose.elbow[s]);
        p.Box(pose.hand[s] + wrist * 0.04f, wrist, {0.1f, 0.1f, 0.05f}, bone, 0.0f, matte);
    }
    if (body.zombie)
    {
        return;
    }
    // The skull: a round cranium, a jaw, dark sockets with a glint in the team colour.
    const Float turn = pose.headTurn;
    const FVec3 head = f.headCenter + f.headUp * 0.03f;
    p.Ball(head + f.headUp * 0.03f, f.headUp, {0.34f, 0.32f, 0.36f}, bone, 0.0f, matte, turn);
    p.Box(head - f.headUp * 0.13f + f.headForward * 0.04f, f.headUp, {0.22f, 0.08f, 0.22f}, bone * 0.95f, 0.0f,
          matte, turn);
    const Bool out = body.player->emote == Emote::PLAY_DEAD && pose.lie > 0.5f;
    for (const Float side : {-1.0f, 1.0f})
    {
        const FVec3 socket = head + f.headForward * 0.155f + f.headRight * (0.075f * side);
        p.Ball(socket, f.headUp, {0.1f, 0.09f, 0.05f}, hollow, 0.0f, matte, turn);
        if (!out)
        {
            p.Ball(socket + f.headForward * 0.02f, f.headUp, {0.03f, 0.03f, 0.02f}, suit, 1.0f, body.armor);
        }
    }
    p.Box(head - f.headUp * 0.05f + f.headForward * 0.175f, f.headUp, {0.05f, 0.05f, 0.02f}, hollow, 0.0f, matte,
          turn);
    for (int n = 0; n < 4; ++n)
    {
        p.Box(head - f.headUp * 0.115f + f.headForward * 0.15f + f.headRight * (static_cast<Float>(n) * 0.035f - 0.0525f),
              f.headUp, {0.022f, 0.035f, 0.01f}, hollow, 0.0f, matte, turn);
    }
}
} // namespace

void GameScene::DrawBody(BodyDraw &body)
{
    const PlayerPose &pose = *body.pose;
    const Painter painter{renderer, pose, body.base, body.yaw, body.yaw + pose.spin, pose.scale};
    const Frames frames = ComputeFrames(pose);
    body.chestWorld = painter.W(frames.chest);
    body.headWorld = painter.W(frames.headCenter);

    const CharacterId character = CharacterFromIndex(body.player->character);
    if (character == CharacterId::GILLIAN && gillianRig.IsLoaded())
    {
        // The model from the character designer, skinned on the GPU. Status effects tint it.
        std::vector<Mat4> bones;
        FVec3 head_forward;
        gillianRig.Pose(pose, body.base, body.yaw, bones, body.headWorld, head_forward);
        FVec3 tint{1.0f, 1.0f, 1.0f};
        Float emissive = 0.0f;
        if (body.zombie)
        {
            tint = {0.55f, 0.85f, 0.45f};
        }
        if (body.frozen)
        {
            tint = {0.7f, 0.9f, 1.15f};
            emissive = 0.12f;
        }
        else if (body.dancing)
        {
            tint = math::GetLerp(FVec3{1.0f, 1.0f, 1.0f}, body.suit, 0.45f);
            emissive = body.suitGlow * 0.25f;
        }
        renderer.DrawSkinned(gillianRig.GetMesh(), gillianRig.GetTexture(), bones, body.base, tint, emissive,
                             body.cloth);
        if (body.zombie)
        {
            // Red eyes, blazing mid-jumpscare.
            const FVec3 right = math::GetNormalized(math::GetCrossProduct(FVec3{0.0f, 1.0f, 0.0f}, head_forward));
            const Float scare = body.scare >= 0.0f ? math::Clamp(body.scare / 0.12f, 0.0f, 1.0f) : 0.0f;
            for (const Float side : {-1.0f, 1.0f})
            {
                const FVec3 eye = body.headWorld + head_forward * (0.2f * pose.scale) + right * (0.08f * side * pose.scale);
                renderer.DrawShape(MeshShape::SPHERE, eye, FVec3{0.06f, 0.05f, 0.04f} * (pose.scale * (1.0f + scare)),
                                   {1.0f, 0.1f, 0.05f}, 1.0f);
                renderer.DrawGlow(eye, (0.08f + 0.1f * scare) * pose.scale, {1.0f, 0.1f, 0.05f}, 0.5f + 0.4f * scare);
            }
        }
        return;
    }
    switch (character)
    {
    case CharacterId::ROBOT:
        DrawRobot(painter, frames, body, realTime);
        break;
    case CharacterId::KNIGHT:
        DrawKnight(painter, frames, body);
        break;
    case CharacterId::ALIEN:
        DrawAlien(painter, frames, body, realTime);
        break;
    case CharacterId::SKELETON:
        DrawSkeleton(painter, frames, body);
        break;
    default:
        DrawTrooper(painter, frames, body);
        break;
    }
    if (body.zombie)
    {
        DrawZombieHead(painter, frames, body, realTime);
    }
}
} // namespace evo
