#include "game/player_pose.h"

namespace evo
{
namespace
{
constexpr Float UPPER_ARM = 0.3f;
constexpr Float FOREARM = 0.3f;
constexpr Float THIGH = 0.44f;
constexpr Float SHIN = 0.44f;
constexpr Float HIP_HEIGHT = 0.86f;

Float Smooth(const Float t)
{
    const Float k = math::Clamp(t, 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);
}

FVec3 Lerp(const FVec3 &a, const FVec3 &b, const Float t)
{
    return a + (b - a) * t;
}

// Two-bone reach: where the middle joint goes so the limb runs from `root` to `end`, bending
// towards `hint`. Pulls `end` in if it is out of reach.
FVec3 Bend(const FVec3 &root, FVec3 &end, const Float first, const Float second, const FVec3 &hint)
{
    FVec3 delta = end - root;
    Float distance = math::GetLength(delta);
    if (distance < 0.001f)
    {
        return root + hint * first;
    }
    const FVec3 direction = delta * (1.0f / distance);
    if (distance > first + second - 0.001f)
    {
        distance = first + second - 0.001f;
        end = root + direction * distance;
    }
    const Float along = (first * first - second * second + distance * distance) / (2.0f * distance);
    const Float out = std::sqrt(std::max(0.0f, first * first - along * along));
    FVec3 perpendicular = hint - direction * math::GetDotProduct(hint, direction);
    const Float length = math::GetLength(perpendicular);
    perpendicular = length > 0.001f ? perpendicular * (1.0f / length) : FVec3{0.0f, 0.0f, 1.0f};
    return root + direction * along + perpendicular * out;
}

FVec3 RotateX(const FVec3 &p, const Float angle)
{
    const Float c = std::cos(angle);
    const Float s = std::sin(angle);
    return {p.x, p.y * c - p.z * s, p.y * s + p.z * c};
}

FVec3 RotateZ(const FVec3 &p, const Float angle)
{
    const Float c = std::cos(angle);
    const Float s = std::sin(angle);
    return {p.x * c - p.y * s, p.x * s + p.y * c, p.z};
}

PlayerPose Standing()
{
    PlayerPose pose;
    pose.pelvis = {0.0f, 0.92f, 0.0f};
    pose.neck = {0.0f, 1.49f, 0.0f};
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.shoulder[s] = {0.36f * side, 1.42f, 0.0f};
        pose.hand[s] = {0.4f * side, 0.86f, 0.0f};
        pose.elbow[s] = {0.4f * side, 1.14f, 0.0f};
        pose.hip[s] = {0.14f * side, HIP_HEIGHT, 0.0f};
        pose.foot[s] = {0.15f * side, 0.04f, 0.0f};
    }
    return pose;
}

// Bends the upper body about the pelvis: forward (`pitch`) and sideways (`roll`, to the right).
void BendUpper(PlayerPose &pose, const Float pitch, const Float roll)
{
    const auto apply = [&](FVec3 &p)
    {
        FVec3 local = p - pose.pelvis;
        local = RotateX(local, pitch);
        local = RotateZ(local, -roll);
        p = pose.pelvis + local;
    };
    apply(pose.neck);
    for (int s = 0; s < 2; ++s)
    {
        apply(pose.shoulder[s]);
        apply(pose.hand[s]);
        if (pose.elbowSet[s])
        {
            apply(pose.elbow[s]);
        }
    }
    apply(pose.gun);
}

// Lowers everything above the feet; the knees bend to make up for it.
void Crouch(PlayerPose &pose, const Float amount)
{
    const FVec3 down{0.0f, -amount, 0.0f};
    pose.pelvis = pose.pelvis + down;
    pose.neck = pose.neck + down;
    pose.gun = pose.gun + down;
    for (int s = 0; s < 2; ++s)
    {
        pose.shoulder[s] = pose.shoulder[s] + down;
        pose.hand[s] = pose.hand[s] + down;
        pose.hip[s] = pose.hip[s] + down;
        if (pose.elbowSet[s])
        {
            pose.elbow[s] = pose.elbow[s] + down;
        }
    }
}

// Places the hands relative to the shoulders of an upright body (before any bending).
void Hands(PlayerPose &pose, const FVec3 &right, const FVec3 &left)
{
    pose.hand[0] = right;
    pose.hand[1] = left;
}

void Disco(PlayerPose &pose, const Float t)
{
    // On the beat (120 bpm) the right arm points up and out, then down across the body.
    const Float beats = t / 0.5f;
    const Float w = 0.5f - 0.5f * std::cos(beats * math::PI);
    Hands(pose, Lerp(FVec3{0.85f, 2.05f, 0.15f}, FVec3{-0.15f, 0.8f, 0.4f}, w), {-0.42f, 0.98f, 0.12f});
    pose.roll = 0.1f * std::sin(beats * math::PI);
    pose.spin = 0.3f * std::sin(beats * math::PI * 0.5f);
    pose.headNod = 0.15f * std::fabs(std::sin(beats * math::PI));
    pose.headTilt = 0.15f * std::sin(beats * math::PI);
    const int step = static_cast<int>(beats) % 2;
    pose.foot[step] = pose.foot[step] + FVec3{0.12f * (step == 0 ? 1.0f : -1.0f), 0.08f * w, 0.1f};
    Crouch(pose, 0.06f * std::fabs(std::sin(beats * math::PI)));
}

void Chicken(PlayerPose &pose, const Float t)
{
    // Fists in the armpits, elbows flapping, head pecking, knees bouncing.
    const Float flap = std::sin(t * 15.0f);
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.hand[s] = {0.2f * side, 1.3f, 0.12f};
        pose.elbow[s] = {(0.62f + 0.12f * flap) * side, 1.12f + 0.16f * flap, -0.05f};
        pose.elbowSet[s] = true;
        pose.foot[s] = pose.foot[s] + FVec3{0.08f * side, 0.12f * std::max(0.0f, std::sin(t * 7.5f + s * math::PI)), 0.0f};
    }
    const Float peck = std::max(0.0f, std::sin(t * 7.5f));
    pose.headNod = 0.55f * peck - 0.15f;
    BendUpper(pose, 0.3f + 0.12f * peck, 0.0f);
    Crouch(pose, 0.14f + 0.04f * std::fabs(std::sin(t * 7.5f)));
    pose.spin = 0.5f * std::sin(t * 1.4f);
}

void Flex(PlayerPose &pose, const Float t)
{
    const Float pump = std::pow(std::fabs(std::sin(t * 4.2f)), 3.0f);
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.foot[s] = {0.32f * side, 0.04f, 0.0f};
    }
    if (t < 1.8f)
    {
        // Double biceps: elbows out at shoulder height, fists by the ears.
        for (int s = 0; s < 2; ++s)
        {
            const Float side = s == 0 ? 1.0f : -1.0f;
            pose.elbow[s] = {0.7f * side, 1.45f + 0.05f * pump, -0.02f};
            pose.elbowSet[s] = true;
            pose.hand[s] = {(0.5f - 0.06f * pump) * side, 1.86f + 0.04f * pump, 0.08f};
        }
        BendUpper(pose, -0.12f, 0.0f);
        pose.headNod = -0.2f;
        Crouch(pose, 0.1f);
    }
    else
    {
        // "Most muscular": hunched forward, fists together in front, trembling.
        const Float tremble = 0.012f * std::sin(t * 70.0f);
        for (int s = 0; s < 2; ++s)
        {
            const Float side = s == 0 ? 1.0f : -1.0f;
            pose.hand[s] = {(0.1f + tremble) * side, 1.02f, 0.36f};
            pose.elbow[s] = {0.5f * side, 1.2f, 0.2f};
            pose.elbowSet[s] = true;
        }
        BendUpper(pose, 0.3f, 0.0f);
        pose.headNod = -0.35f;
        Crouch(pose, 0.16f + tremble);
    }
    pose.headTilt = 0.1f * std::sin(t * 2.0f);
}

void Laugh(PlayerPose &pose, const Float t)
{
    const Float shake = std::fabs(std::sin(t * 18.0f));
    if (t < 1.7f)
    {
        // Point and lean back laughing.
        Hands(pose, {0.28f, 1.5f, 0.68f}, {-0.08f, 1.05f, 0.28f});
        pose.elbow[0] = {0.4f, 1.45f, 0.3f};
        pose.elbowSet[0] = true;
        BendUpper(pose, -0.18f - 0.05f * shake, 0.0f);
        pose.headNod = -0.4f;
        pose.lift = 0.03f * shake;
    }
    else
    {
        // Doubled over, slapping a knee.
        Hands(pose, {0.2f, 0.62f + 0.12f * shake, 0.42f}, {-0.1f, 1.05f, 0.3f});
        BendUpper(pose, 0.6f, 0.0f);
        pose.headNod = 0.1f + 0.2f * shake;
        Crouch(pose, 0.08f);
    }
    pose.headTilt = 0.12f * std::sin(t * 9.0f);
}

void Wave(PlayerPose &pose, const Float t)
{
    const Float ramp = Smooth(t / 0.3f) * Smooth((2.4f - t) / 0.3f);
    const FVec3 up{0.5f + 0.22f * std::sin(t * 10.0f), 2.0f, 0.12f};
    pose.hand[0] = Lerp(pose.hand[0], up, ramp);
    pose.elbow[0] = Lerp(FVec3{0.45f, 1.15f, 0.0f}, FVec3{0.62f, 1.6f, 0.05f}, ramp);
    pose.elbowSet[0] = true;
    pose.headTilt = 0.18f * ramp;
    pose.roll = -0.06f * ramp;
    pose.lift = 0.08f * std::max(0.0f, std::sin(t * 5.0f)) * ramp;
}

void PlayDead(PlayerPose &pose, const Float t)
{
    // Clutch the chest, stagger, keel over backwards, twitch a leg in the air, get back up.
    const Float fall = Smooth((t - 0.55f) / 0.45f) * Smooth((4.5f - t) / 0.5f);
    const Float stagger = Smooth(t / 0.3f) * (1.0f - fall);
    Hands(pose, Lerp(FVec3{0.12f, 1.32f, 0.26f}, FVec3{0.95f, 1.4f, -0.1f}, fall),
          Lerp(FVec3{-0.1f, 1.25f, 0.28f}, FVec3{-0.95f, 1.45f, 0.1f}, fall));
    BendUpper(pose, -0.25f * stagger, 0.12f * stagger * std::sin(t * 9.0f));
    pose.headNod = -0.35f * stagger;
    const Float twitch = t > 1.4f ? 0.1f * std::sin(t * 32.0f) * (std::sin(t * 3.0f) > 0.3f ? 1.0f : 0.0f) : 0.0f;
    pose.foot[0] = Lerp(pose.foot[0], FVec3{0.16f, 0.45f + twitch, 0.62f}, fall);
    pose.foot[1] = Lerp(pose.foot[1], FVec3{-0.2f, 0.04f, 0.15f}, fall);
    pose.headTurn = 0.6f * fall;
    pose.lie = fall;
    pose.lift = 0.2f * fall;
}

void DubstepDance(PlayerPose &pose, const Float t, const Float seed)
{
    // Snappy robot arms on every eighth note, head banging to a wobble that speeds up, and a
    // jerky quarter turn on each beat. Swells up just before the drop.
    constexpr Float BEAT = 60.0f / 140.0f;
    static const FVec3 RIGHT[] = {{0.95f, 1.42f, 0.0f}, {0.5f, 2.0f, 0.1f},  {0.16f, 1.38f, 0.5f},
                                  {0.36f, 2.05f, 0.1f}, {0.36f, 1.22f, 0.5f}, {0.9f, 1.9f, 0.2f}};
    static const FVec3 LEFT[] = {{-0.95f, 1.42f, 0.0f}, {-0.5f, 0.85f, 0.1f}, {-0.7f, 1.7f, 0.0f},
                                 {-0.36f, 2.05f, 0.1f}, {-0.36f, 1.22f, 0.5f}, {-0.9f, 0.9f, 0.2f}};
    const auto eighth = static_cast<int>(t / (BEAT * 0.5f));
    const auto pick = [&](const int n) { return static_cast<int>(std::fabs(std::sin(static_cast<Float>(n) * 12.9898f + seed) * 43758.5453f)) % 6; };
    const Float snap = Smooth((t - static_cast<Float>(eighth) * BEAT * 0.5f) / 0.06f);
    const int from = pick(eighth - 1);
    const int to = pick(eighth);
    Hands(pose, Lerp(RIGHT[from], RIGHT[to], snap), Lerp(LEFT[from], LEFT[to], snap));
    const Float urgency = Smooth((t - (DANCE_SECONDS - 0.6f)) / 0.6f);
    const Float wobble = 140.0f / 60.0f * (t < BEAT * 2.0f ? 1.0f : t < BEAT * 4.0f ? 2.0f : 4.0f);
    pose.headNod = 0.5f * (0.5f + 0.5f * std::sin(t * wobble * 2.0f * math::PI)) - 0.15f;
    const auto beats = static_cast<int>(t / BEAT);
    static const Float TURNS[] = {0.0f, 0.785f, 0.0f, -0.785f, 1.57f, 0.785f, -0.785f};
    pose.spin = TURNS[beats % 7];
    Crouch(pose, 0.1f * std::fabs(std::sin(t / BEAT * math::PI)));
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.foot[s] = {0.24f * side, 0.04f + 0.1f * std::max(0.0f, std::sin(t / BEAT * math::PI + s * math::PI)), 0.0f};
        pose.hand[s] = pose.hand[s] + FVec3{std::sin(t * 61.0f + side) * 0.04f, std::sin(t * 53.0f) * 0.04f, 0.0f} * urgency;
    }
    pose.scale = 1.0f + 0.3f * urgency * urgency;
}
void Floating(PlayerPose &pose, const Float t)
{
    // Flailing helplessly: arms windmilling, legs kicking.
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        const Float a = t * 9.0f + static_cast<Float>(s) * math::PI;
        pose.hand[s] = {(0.55f + 0.15f * std::cos(a)) * side, 1.75f + 0.3f * std::sin(a), 0.15f * std::cos(a)};
        pose.foot[s] = {0.2f * side, 0.15f + 0.15f * std::sin(t * 12.0f + static_cast<Float>(s) * math::PI),
                        0.2f * std::cos(t * 12.0f + static_cast<Float>(s) * math::PI)};
    }
    pose.headNod = -0.3f + 0.1f * std::sin(t * 5.0f);
    pose.roll = 0.15f * std::sin(t * 2.3f);
}

// Rectified and flying: stiff as a rocket, arms straight up and feet together, spinning faster
// and faster.
void Rocketing(PlayerPose &pose, const Float t)
{
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.hand[s] = {0.12f * side, 2.25f, 0.04f};
        pose.foot[s] = {0.07f * side, 0.02f + 0.04f * std::sin(t * 30.0f + static_cast<Float>(s) * math::PI), 0.0f};
    }
    pose.headNod = 0.25f;
    pose.spin = t * (8.0f + 10.0f * t);
}

// Lightsaber finisher, attacking: four slashes, high right, high left, low right, low left, each
// landing on its cut time, then a flourish with the blade held up.
void SaberAttack(PlayerPose &pose, const Float t)
{
    const int cut = std::clamp(static_cast<int>(std::floor((t - SABER_FIRST_CUT + 0.22f) / SABER_CUT_GAP)), 0,
                               LIMB_COUNT - 1);
    const Float at = SABER_FIRST_CUT + SABER_CUT_GAP * static_cast<Float>(cut);
    const Float u = Smooth((t - (at - 0.2f)) / 0.28f);
    const Float side = cut % 2 == 0 ? 1.0f : -1.0f;
    const Bool low = cut >= 2;
    if (low)
    {
        Crouch(pose, 0.28f);
    }
    const Float height = low ? 0.78f : 1.32f;
    FVec3 hand{side * (0.45f - 0.9f * u), height + 0.28f * (1.0f - u), 0.42f};
    FVec3 sweep{side * (0.7f - 1.4f * u), 0.2f - 0.3f * u, 1.0f};
    const Float done = Smooth((t - (SABER_FIRST_CUT + SABER_CUT_GAP * static_cast<Float>(LIMB_COUNT - 1) + 0.15f)) / 0.3f);
    if (done > 0.0f)
    {
        // Rise up out of the last cut and hold the blade high.
        hand = Lerp(hand, FVec3{-0.25f, 1.55f, 0.3f}, done);
        sweep = Lerp(sweep, FVec3{0.1f, 1.0f, 0.2f}, done);
    }
    pose.hand[1] = hand;
    pose.hand[0] = hand + FVec3{0.12f, -0.1f, -0.06f};
    pose.spin += -side * (0.35f - 0.7f * u) * (1.0f - done);
    BendUpper(pose, low ? 0.35f : 0.1f, 0.0f);
    pose.blade = true;
    pose.bladeTip = pose.hand[1] + math::GetNormalized(sweep) * 1.05f;
}

// Lightsaber finisher, on the receiving end: reeling from each cut; once the legs are gone the
// torso drops to the floor.
void SaberVictim(PlayerPose &pose, const Float t)
{
    const UInt8 severed = SeveredLimbs(t);
    const Float since = std::fmod(std::max(0.0f, t - SABER_FIRST_CUT), SABER_CUT_GAP);
    const Float jolt = std::exp(-since * 12.0f) * (t >= SABER_FIRST_CUT ? 1.0f : 0.0f);
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.hand[s] = {0.55f * side, 1.35f + 0.25f * std::sin(t * 14.0f + static_cast<Float>(s)), 0.25f};
        pose.foot[s] = {0.2f * side, 0.04f, 0.0f};
    }
    pose.headNod = -0.2f - 0.3f * jolt;
    pose.roll = 0.25f * jolt * std::sin(t * 9.0f);
    BendUpper(pose, -0.25f * jolt, 0.0f);
    if ((severed & 0x0C) == 0x0C)
    {
        const Float last = SABER_FIRST_CUT + SABER_CUT_GAP * static_cast<Float>(LIMB_COUNT - 1);
        pose.lift = -0.84f * Smooth((t - last) / 0.15f);
        pose.headNod = -0.5f;
    }
    pose.severed = severed;
}

// Rectifier finisher, attacking: both hands on the probe, a jab up into the behind in front, then
// a wiggle while the fuse fizzes.
void RectifierAttack(PlayerPose &pose, const Float t)
{
    const Float jab = Smooth((t - 0.12f) / (RECTIFIER_STAB - 0.12f));
    const Float wiggle = t > RECTIFIER_STAB ? 0.03f * std::sin(t * 40.0f) : 0.0f;
    const FVec3 hand{0.05f + wiggle, 1.0f, 0.2f + 0.28f * jab};
    pose.hand[1] = hand;
    pose.hand[0] = hand + FVec3{0.14f, -0.02f, -0.12f};
    BendUpper(pose, 0.15f + 0.15f * jab, 0.0f);
    pose.blade = true;
    pose.bladeTip = pose.hand[1] + math::GetNormalized(FVec3{0.0f, 0.12f, 1.0f}) * 0.7f;
    pose.headNod = -0.2f;
}

// Rectifier finisher, on the receiving end: standing there, a jolt when it goes in, then clutching
// their behind and hopping about while the fuse fizzes.
void RectifierVictim(PlayerPose &pose, const Float t)
{
    if (t < RECTIFIER_STAB)
    {
        return;
    }
    const Float age = t - RECTIFIER_STAB;
    const Float jolt = std::exp(-age * 10.0f);
    const Float hop = std::fabs(std::sin(age * 18.0f));
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.hand[s] = Lerp(FVec3{0.22f * side, 0.95f, -0.28f}, FVec3{0.5f * side, 2.0f, 0.1f}, jolt);
        pose.elbowSet[s] = true;
        pose.elbow[s] = {0.42f * side, 1.15f, -0.12f};
        pose.foot[s] = {0.15f * side, 0.04f + 0.18f * hop * (s == 0 ? 1.0f : 0.4f), 0.05f};
    }
    pose.lift = 0.12f * hop + 0.35f * jolt;
    pose.headNod = -0.35f + 0.6f * jolt;
    pose.headTilt = 0.2f * std::sin(age * 20.0f);
}

// Air pump finisher, attacking: the pump stands on the floor in front; both hands on the T-bar,
// pulling it up and slamming it down, leaning into every stroke.
void PumpAttack(PlayerPose &pose, const Float t)
{
    const Float handle = PumpHandle(t);
    pose.pumpHandle = handle;
    const Float push = 1.0f - handle;
    Crouch(pose, 0.12f * push * (t > PUMP_HOSE ? 1.0f : 0.0f));
    BendUpper(pose, 0.25f + 0.2f * push, 0.0f);
    const Float bar = 1.08f + 0.54f * handle;
    pose.hand[0] = {0.13f, bar, 0.5f};
    pose.hand[1] = {-0.13f, bar, 0.5f};
    if (t < PUMP_HOSE)
    {
        // Feeding the hose in first.
        pose.hand[1] = Lerp(pose.hand[1], FVec3{-0.15f, 1.5f, 0.75f}, std::sin(t / PUMP_HOSE * math::PI));
    }
    pose.headNod = -0.25f;
}

// Air pump finisher, on the receiving end: puffing up like a balloon, arms and legs forced out
// stiff, rising onto tiptoe and starting to float.
void PumpVictim(PlayerPose &pose, const Float t)
{
    const Float swell = PumpSwell(t);
    const Float wobble = std::sin(t * 35.0f) * 0.05f * swell;
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        pose.hand[s] = Lerp(FVec3{0.45f * side, 1.2f, 0.2f}, FVec3{0.75f * side, 1.3f + wobble, 0.0f}, swell);
        pose.foot[s] = Lerp(FVec3{0.15f * side, 0.04f, 0.0f}, FVec3{0.32f * side, 0.12f, 0.0f}, swell);
    }
    pose.headNod = 0.35f * Smooth(t / PUMP_HOSE);
    pose.swell = swell;
    pose.scale *= 1.0f + 0.85f * swell + wobble;
    pose.lift = 0.25f * swell;
}

void Frozen(PlayerPose &pose)
{
    // Caught mid-flinch: arms up in front of the face.
    pose.hand[0] = {0.22f, 1.62f, 0.32f};
    pose.hand[1] = {-0.18f, 1.5f, 0.36f};
    pose.foot[0] = {0.2f, 0.04f, 0.15f};
    pose.foot[1] = {-0.18f, 0.04f, -0.12f};
    BendUpper(pose, -0.12f, 0.05f);
    pose.headNod = -0.2f;
}

void Swing(PlayerPose &pose, const Float t)
{
    // Wind up over the left shoulder, slash across to the right, then recover.
    const FVec3 rest{-0.3f, 1.05f, 0.25f};
    const FVec3 wind{-0.55f, 1.75f, -0.1f};
    const FVec3 strike{0.45f, 1.15f, 0.8f};
    FVec3 hand;
    Float lean = 0.0f;
    if (t < 0.2f)
    {
        hand = Lerp(rest, wind, Smooth(t / 0.2f));
        lean = -0.1f * Smooth(t / 0.2f);
    }
    else if (t < 0.45f)
    {
        const Float k = Smooth((t - 0.2f) / 0.25f);
        hand = Lerp(wind, strike, k);
        lean = -0.1f + 0.4f * k;
    }
    else
    {
        const Float k = Smooth((t - 0.45f) / 0.55f);
        hand = Lerp(strike, rest, k);
        lean = 0.3f * (1.0f - k);
    }
    pose.hand[1] = hand;
    pose.elbowSet[1] = false;
    pose.spin += lean * 0.8f;
    BendUpper(pose, lean * 0.5f, 0.0f);
    pose.blade = true;
    const FVec3 out = math::GetNormalized(hand - (pose.shoulder[1] + FVec3{0.0f, -0.2f, 0.0f}));
    pose.bladeTip = pose.hand[1] + math::GetNormalized(out + FVec3{0.0f, 0.4f, 0.3f}) * 0.62f;
}
} // namespace

PlayerPose ComputePose(const Player &player)
{
    PlayerPose pose = Standing();
    const Float pitch = player.renderPitch;
    const FVec3 aim{0.0f, std::sin(pitch), std::cos(pitch)};
    pose.gun = FVec3{0.26f, 1.27f, 0.0f} + aim * 0.3f;

    if (World::Finishing(player))
    {
        pose.showGun = false;
        const Float t = player.finishTime;
        const Bool attacking = player.finishVictim >= 0;
        switch (FinisherFromIndex(player.finishKind))
        {
        case FinisherId::RECTIFIER:
            attacking ? RectifierAttack(pose, t) : RectifierVictim(pose, t);
            break;
        case FinisherId::PUMP:
            attacking ? PumpAttack(pose, t) : PumpVictim(pose, t);
            break;
        default:
            attacking ? SaberAttack(pose, t) : SaberVictim(pose, t);
            break;
        }
    }
    else if (player.rocketTimer > 0.0f)
    {
        pose.showGun = false;
        Rocketing(pose, World::RocketAge(player));
    }
    else if (player.slipTimer > 0.0f)
    {
        // Feet out from under you: flat on your back, legs and arms flailing, spinning as you skid.
        pose.showGun = false;
        const Float t = SLIP_SECONDS - player.slipTimer;
        const Float down = Smooth(t / 0.18f) * Smooth(player.slipTimer / 0.25f);
        const Float flail = std::sin(t * 30.0f);
        Hands(pose, Lerp(pose.hand[0], FVec3{0.7f, 1.75f + 0.2f * flail, 0.2f}, down),
              Lerp(pose.hand[1], FVec3{-0.7f, 1.75f - 0.2f * flail, 0.2f}, down));
        pose.foot[0] = Lerp(pose.foot[0], FVec3{0.18f, 0.55f + 0.15f * flail, 0.55f}, down);
        pose.foot[1] = Lerp(pose.foot[1], FVec3{-0.18f, 0.55f - 0.15f * flail, 0.55f}, down);
        pose.headNod = -0.4f * down;
        pose.lie = down;
        pose.lift = 0.25f * down;
        pose.spin = t * 9.0f;
    }
    else if (player.freezeTimer > 0.0f)
    {
        pose.showGun = false;
        Frozen(pose);
    }
    else if (player.floatTimer > 0.0f)
    {
        pose.showGun = false;
        Floating(pose, FLOAT_SECONDS - player.floatTimer);
    }
    else if (player.danceTimer > 0.0f)
    {
        pose.showGun = false;
        DubstepDance(pose, DANCE_SECONDS - player.danceTimer, static_cast<Float>(player.colorIndex) * 1.7f);
    }
    else if (player.emote != Emote::NONE)
    {
        pose.showGun = false;
        const Float t = player.emoteTime;
        switch (player.emote)
        {
        case Emote::DISCO:
            Disco(pose, t);
            break;
        case Emote::CHICKEN:
            Chicken(pose, t);
            break;
        case Emote::FLEX:
            Flex(pose, t);
            break;
        case Emote::LAUGH:
            Laugh(pose, t);
            break;
        case Emote::WAVE:
            Wave(pose, t);
            break;
        case Emote::PLAY_DEAD:
            PlayDead(pose, t);
            break;
        default:
            break;
        }
    }
    else
    {
        // Running: legs swing from the hip, tucked up in the air. The hands hold the gun.
        const Float speed = math::Clamp(LengthXZ(player.move.velocity) / 9.5f, 0.0f, 1.0f);
        const Float swing = player.move.onGround ? std::sin(player.walkPhase * 2.0f) * 0.4f * speed : 0.0f;
        const Float tuck = player.move.onGround ? 0.0f : 0.12f;
        for (int s = 0; s < 2; ++s)
        {
            const Float side = s == 0 ? 1.0f : -1.0f;
            const Float angle = side * swing + tuck * 1.5f;
            pose.foot[s] = pose.hip[s] + FVec3{0.01f * side, -std::cos(angle), std::sin(angle)} * (HIP_HEIGHT - 0.04f - tuck);
        }
        pose.hand[0] = pose.gun - aim * 0.12f + FVec3{0.0f, -0.05f, 0.0f};
        pose.hand[1] = pose.gun + aim * 0.2f + FVec3{-0.1f, -0.04f, 0.0f};
        pose.headNod = pitch * 0.5f;
        if (player.infected)
        {
            // Zombie: arms stretched out in front, grasping, head lolling.
            pose.showGun = false;
            const Float grope = std::sin(player.walkPhase * 2.0f) * 0.08f;
            pose.hand[0] = FVec3{0.2f, 1.35f + grope, 0.62f};
            pose.hand[1] = FVec3{-0.2f, 1.35f - grope, 0.62f};
            pose.headTilt = 0.25f * std::sin(player.walkPhase * 0.5f);
            pose.headNod = -0.15f;
        }
        pose.reload = player.infected ? -1.0f : ReloadProgress(player);
        if (pose.reload >= 0.0f && player.meleeTime >= MELEE_SWING)
        {
            // Reloading: the gun comes down and tips up, the off hand goes to the belt for fresh
            // ammo and back up to the gun (twice for weapons that take rounds one by one).
            const Float t = pose.reload;
            const Float hold = Smooth(t / 0.15f) * Smooth((1.0f - t) / 0.15f);
            pose.gun = pose.gun + FVec3{-0.06f, -0.12f, 0.04f} * hold;
            pose.gunTilt = 0.45f * hold;
            const Float trips = player.weapon == WeaponId::NOVA || player.weapon == WeaponId::SCATTER ||
                                        player.weapon == WeaponId::BEES || player.weapon == WeaponId::JELLY
                                    ? 2.0f
                                    : 1.0f;
            const Float work = math::Clamp((t - 0.15f) / 0.7f, 0.0f, 1.0f);
            const Float reach = 0.5f - 0.5f * std::cos(work * trips * 2.0f * math::PI);
            const FVec3 at_gun = pose.gun + FVec3{-0.08f, -0.06f, 0.06f};
            const FVec3 at_belt{-0.3f, 0.98f, 0.12f};
            pose.hand[0] = pose.gun - aim * 0.12f + FVec3{0.0f, -0.05f, 0.0f};
            pose.hand[1] = Lerp(pose.hand[1], Lerp(at_gun, at_belt, reach), hold);
            pose.headNod += (0.35f - pose.headNod) * hold;
        }
        if (player.meleeTime < MELEE_SWING)
        {
            Swing(pose, player.meleeTime / MELEE_SWING);
        }
    }
    if (player.shrinkTimer > 0.0f)
    {
        pose.scale *= SHRINK_SCALE;
    }
    else if (player.power == PowerKind::TITAN)
    {
        pose.scale *= TITAN_SCALE;
    }

    // Elbows and knees: emotes may set the elbows; otherwise they bend out and down.
    for (int s = 0; s < 2; ++s)
    {
        const Float side = s == 0 ? 1.0f : -1.0f;
        FVec3 elbow_hint = FVec3{0.5f * side, -1.0f, -0.4f};
        if (pose.elbowSet[s])
        {
            elbow_hint = pose.elbow[s] - (pose.shoulder[s] + pose.hand[s]) * 0.5f;
        }
        pose.elbow[s] = Bend(pose.shoulder[s], pose.hand[s], UPPER_ARM, FOREARM, elbow_hint);
        pose.knee[s] = Bend(pose.hip[s], pose.foot[s], THIGH, SHIN, FVec3{0.08f * side, 0.0f, 1.0f});
    }
    // Cut-off limbs shrink to stumps at the shoulder or hip.
    for (int s = 0; s < 2; ++s)
    {
        if ((pose.severed & (1U << s)) != 0)
        {
            const FVec3 out = math::GetNormalized(pose.shoulder[s] - pose.neck + FVec3{0.0f, -0.3f, 0.0f});
            pose.elbow[s] = pose.shoulder[s] + out * 0.04f;
            pose.hand[s] = pose.shoulder[s] + out * 0.08f;
        }
        if ((pose.severed & (1U << (2 + s))) != 0)
        {
            pose.knee[s] = pose.hip[s] + FVec3{0.0f, -0.04f, 0.0f};
            pose.foot[s] = pose.hip[s] + FVec3{0.0f, -0.08f, 0.01f};
        }
    }
    return pose;
}

Float ReloadProgress(const Player &player)
{
    if (player.reloadTimer <= 0.0f || player.reloadWeapon != player.weapon)
    {
        return -1.0f;
    }
    return math::Clamp(1.0f - player.reloadTimer / WeaponReloadTime(player.weapon), 0.0f, 1.0f);
}

FVec3 PoseToWorld(const PlayerPose &pose, const FVec3 &base, const Float yaw, const FVec3 &point)
{
    FVec3 p = point * pose.scale;
    p = RotateX(p, -pose.lie * math::PI * 0.5f);
    p = RotateZ(p, -pose.roll);
    p.y += pose.lift;
    const Float turned = yaw + pose.spin;
    return base + RightXZ(turned) * p.x + FVec3{0.0f, p.y, 0.0f} + ForwardXZ(turned) * p.z;
}
} // namespace evo
