// Quarantine: a big walled-off town, built for Infected.
#include "game/arena.h"

#include "compiled/warning_off.h"
#include <cmath>
#include "compiled/warning_on.h"

namespace evo
{
// A grid of streets around a central plaza, closed in by a quarantine wall. Corner tower blocks
// and four mid-sized buildings have launch pads up onto their roofs; two blocks are split by
// alleys. About 160 m across once stretched: room to run, hide and spread out.
void Arena::BuildQuarantine()
{
    const FVec3 asphalt{0.17f, 0.18f, 0.19f};
    const FVec3 paint{0.62f, 0.56f, 0.30f};
    const FVec3 concrete{0.36f, 0.36f, 0.34f};
    const FVec3 bricks[3] = {{0.44f, 0.27f, 0.21f}, {0.34f, 0.35f, 0.37f}, {0.47f, 0.41f, 0.31f}};
    const FVec3 roof_color{0.23f, 0.23f, 0.25f};
    const FVec3 toxic{0.45f, 1.0f, 0.25f};
    const FVec3 warning{1.0f, 0.72f, 0.1f};
    const FVec3 window_lit{1.0f, 0.78f, 0.45f};
    const FVec3 window_dark{0.05f, 0.07f, 0.08f};
    const FVec3 sodium{1.0f, 0.58f, 0.22f};
    const FVec3 crate_color{0.45f, 0.33f, 0.20f};
    const FVec3 army{0.27f, 0.32f, 0.20f};
    const FVec3 sandbag{0.52f, 0.47f, 0.34f};
    const FVec3 pad_color{0.5f, 1.0f, 0.35f};

    // A sickly dusk: murky yellow-green horizon, thin toxic haze.
    theme.skyZenith = {0.05f, 0.06f, 0.10f};
    theme.skyHorizon = {0.62f, 0.55f, 0.30f};
    theme.skyAmbient = {0.30f, 0.31f, 0.30f};
    theme.groundAmbient = {0.15f, 0.15f, 0.12f};
    theme.sunDirection = math::GetNormalized(FVec3{0.35f, 0.6f, -0.5f});
    theme.sunColor = {0.85f, 0.74f, 0.52f};
    theme.fogColor = {0.30f, 0.32f, 0.22f};
    theme.fogDensity = 0.009f;
    theme.clouds = 1.0f;
    theme.stars = 0.3f;

    constexpr Float H = 60.0f;
    constexpr Float WALL = 12.0f;
    constexpr Float STREETS[5] = {-48.0f, -24.0f, 0.0f, 24.0f, 48.0f};
    constexpr Float CELL_LO[4] = {-44.0f, -20.0f, 4.0f, 28.0f};
    constexpr Float CELL_HI[4] = {-28.0f, -4.0f, 20.0f, 44.0f};
    constexpr Float TOWER = 10.0f;
    constexpr Float MID = 6.5f;
    constexpr Float MONUMENT = 1.0f;
    // Launch pads stand this far off the street's centre line, so walking down it misses them.
    constexpr Float PAD_SIDE = 2.6f;

    AddBox({-H, -1.0f, -H}, {H, 0.0f, H}, asphalt);
    AddBox({-H - 1, 0, H}, {H + 1, WALL, H + 1}, concrete);
    AddBox({-H - 1, 0, -H - 1}, {H + 1, WALL, -H}, concrete);
    AddBox({H, 0, -H}, {H + 1, WALL, H}, concrete);
    AddBox({-H - 1, 0, -H}, {-H, WALL, H}, concrete);
    // The quarantine line: hazard stripes along the wall and toxic lamps on top.
    AddGlow({-H, 8.0f, H - 0.12f}, {H, 8.35f, H}, warning);
    AddGlow({-H, 8.0f, -H}, {H, 8.35f, -H + 0.12f}, warning);
    AddGlow({H - 0.12f, 8.0f, -H}, {H, 8.35f, H}, warning);
    AddGlow({-H, 8.0f, -H}, {-H + 0.12f, 8.35f, H}, warning);
    AddGlow({-H, WALL - 0.1f, H - 0.4f}, {H, WALL + 0.1f, H}, toxic);
    AddGlow({-H, WALL - 0.1f, -H}, {H, WALL + 0.1f, -H + 0.4f}, toxic);
    AddGlow({H - 0.4f, WALL - 0.1f, -H}, {H, WALL + 0.1f, H}, toxic);
    AddGlow({-H, WALL - 0.1f, -H}, {-H + 0.4f, WALL + 0.1f, H}, toxic);

    // Faded lane paint down the middle of every street.
    for (const Float s : STREETS)
    {
        // Decorative: nobody trips over paint.
        boxes.push_back(ArenaBox{{{s - 0.1f, 0.0f, -H + 1.0f}, {s + 0.1f, 0.02f, H - 1.0f}}, paint, 0.0f, 0.0f, false});
        boxes.push_back(ArenaBox{{{-H + 1.0f, 0.0f, s - 0.1f}, {H - 1.0f, 0.02f, s + 0.1f}}, paint, 0.0f, 0.0f, false});
    }

    // A building: walls, a roof slab, and a band of windows on every floor (some still lit).
    int building_index = 0;
    const auto building = [&](const Float x0, const Float z0, const Float x1, const Float z1, const Float height,
                              const FVec3 &color)
    {
        ++building_index;
        AddBox({x0, 0.0f, z0}, {x1, height - 0.3f, z1}, color);
        AddBox({x0, height - 0.3f, z0}, {x1, height, z1}, roof_color);
        int floor = 0;
        for (Float y = 1.6f; y + 1.4f < height; y += 3.0f, ++floor)
        {
            for (int face = 0; face < 4; ++face)
            {
                const UInt32 hash = math::GetHash(static_cast<UInt32>(building_index * 31 + floor * 7 + face));
                const FVec3 glass = hash % 3 == 0 ? window_lit * 0.75f : window_dark;
                switch (face)
                {
                case 0:
                    AddGlow({x0 + 0.8f, y, z0 - 0.06f}, {x1 - 0.8f, y + 0.8f, z0}, glass);
                    break;
                case 1:
                    AddGlow({x0 + 0.8f, y, z1}, {x1 - 0.8f, y + 0.8f, z1 + 0.06f}, glass);
                    break;
                case 2:
                    AddGlow({x0 - 0.06f, y, z0 + 0.8f}, {x0, y + 0.8f, z1 - 0.8f}, glass);
                    break;
                default:
                    AddGlow({x1, y, z0 + 0.8f}, {x1 + 0.06f, y + 0.8f, z1 - 0.8f}, glass);
                    break;
                }
            }
        }
    };

    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            const Bool plaza = (i == 1 || i == 2) && (j == 1 || j == 2);
            if (plaza)
            {
                continue;
            }
            const Float x0 = CELL_LO[i] + 1.0f;
            const Float x1 = CELL_HI[i] - 1.0f;
            const Float z0 = CELL_LO[j] + 1.0f;
            const Float z1 = CELL_HI[j] - 1.0f;
            const FVec3 &color = bricks[(i * 3 + j) % 3];
            const Bool corner = (i == 0 || i == 3) && (j == 0 || j == 3);
            if (corner)
            {
                building(x0, z0, x1, z1, TOWER, color);
                continue;
            }
            if ((i + j) % 2 == 1)
            {
                // Two buildings with an alley between them, running between the streets.
                if (i == 0 || i == 3)
                {
                    const Float mid = (z0 + z1) * 0.5f;
                    building(x0, z0, x1, mid - 1.5f, 6.0f, color);
                    building(x0, mid + 1.5f, x1, z1, 4.5f, bricks[(i * 3 + j + 1) % 3]);
                }
                else
                {
                    const Float mid = (x0 + x1) * 0.5f;
                    building(x0, z0, mid - 1.5f, z1, 6.0f, color);
                    building(mid + 1.5f, z0, x1, z1, 4.5f, bricks[(i * 3 + j + 1) % 3]);
                }
                continue;
            }
            building(x0, z0, x1, z1, MID, color);
        }
    }

    // Tower roofs: an air-con unit, a water tank, a toxic beacon, and a pad up from the street.
    for (const Float sx : {-1.0f, 1.0f})
    {
        for (const Float sz : {-1.0f, 1.0f})
        {
            const FVec3 unit = FVec3{39.5f * sx, TOWER, 40.0f * sz};
            AddBox(unit - FVec3{1.2f, 0.0f, 1.2f}, unit + FVec3{1.2f, 1.4f, 1.2f}, concrete);
            const FVec3 tank = FVec3{40.0f * sx, TOWER, 31.5f * sz};
            AddBox(tank - FVec3{1.3f, 0.0f, 1.3f}, tank + FVec3{1.3f, 3.0f, 1.3f}, bricks[1] * 0.8f);
            AddGlow(FVec3{43.0f * sx, TOWER, 43.0f * sz} - FVec3{0.3f, 0.0f, 0.3f},
                    FVec3{43.0f * sx, TOWER, 43.0f * sz} + FVec3{0.3f, 2.4f, 0.3f}, toxic);
            lights.push_back(ArenaLight{{36.0f * sx, TOWER + 3.0f, 36.0f * sz}, toxic * 0.8f, 11.0f});
            // A tall arc: the tower wall is close.
            AddLaunchPad({(24.0f + PAD_SIDE) * sx, 0.0f, 36.0f * sz}, {34.0f * sx, TOWER, 36.0f * sz}, TOWER + 8.0f,
                         pad_color);
        }
    }
    // Pads up onto the four mid-sized buildings.
    AddLaunchPad({-24.0f - PAD_SIDE, 0.0f, 12.0f}, {-33.0f, MID, 12.0f}, MID + 3.0f, pad_color);
    AddLaunchPad({24.0f + PAD_SIDE, 0.0f, -12.0f}, {33.0f, MID, -12.0f}, MID + 3.0f, pad_color);
    AddLaunchPad({12.0f, 0.0f, -24.0f - PAD_SIDE}, {12.0f, MID, -33.0f}, MID + 3.0f, pad_color);
    AddLaunchPad({-12.0f, 0.0f, 24.0f + PAD_SIDE}, {-12.0f, MID, 33.0f}, MID + 3.0f, pad_color);

    // The plaza: a stepped monument in the middle, an abandoned army checkpoint in each quarter.
    AddBox({-5.0f, 0.0f, -5.0f}, {5.0f, 0.5f, 5.0f}, concrete);
    AddBox({-3.5f, 0.0f, -3.5f}, {3.5f, MONUMENT, 3.5f}, concrete * 1.1f);
    for (const Float sx : {-1.0f, 1.0f})
    {
        for (const Float sz : {-1.0f, 1.0f})
        {
            // Off the diagonals and the axes, where the bots walk.
            const FVec3 post{2.8f * sx, MONUMENT, 1.4f * sz};
            AddBox(post - FVec3{0.3f, 0.0f, 0.3f}, post + FVec3{0.3f, 2.2f, 0.3f}, concrete * 0.9f);
            AddGlow(post + FVec3{-0.35f, 2.2f, -0.35f}, post + FVec3{0.35f, 2.9f, 0.35f}, toxic);

            const auto box = [&](const FVec3 &a, const FVec3 &b, const FVec3 &color)
            {
                const FVec3 p = Mirror(a, sx, sz);
                const FVec3 q = Mirror(b, sx, sz);
                AddBox({std::min(p.x, q.x), a.y, std::min(p.z, q.z)}, {std::max(p.x, q.x), b.y, std::max(p.z, q.z)}, color);
            };
            // An army truck: cargo bed and cab.
            box({13.0f, 0.0f, 5.0f}, {15.5f, 2.5f, 11.0f}, army);
            box({13.2f, 0.0f, 11.0f}, {15.3f, 1.9f, 12.4f}, army * 0.85f);
            // Crates and sandbags.
            box({6.0f, 0.0f, 15.0f}, {8.0f, 1.2f, 17.0f}, crate_color);
            box({6.4f, 1.2f, 15.4f}, {7.6f, 2.4f, 16.6f}, crate_color);
            box({16.0f, 0.0f, 15.0f}, {19.0f, 1.1f, 15.7f}, sandbag);
            box({18.3f, 0.0f, 12.0f}, {19.0f, 1.1f, 15.0f}, sandbag);
            // A toxic waste barrel or two.
            box({17.0f, 0.0f, 5.5f}, {17.9f, 1.2f, 6.4f}, toxic * 0.35f);
            const FVec3 lid = Mirror({17.45f, 1.2f, 5.95f}, sx, sz);
            AddGlow(lid - FVec3{0.4f, 0.0f, 0.4f}, lid + FVec3{0.4f, 0.08f, 0.4f}, toxic);
        }
    }
    lights.push_back(ArenaLight{{0.0f, 4.0f, 0.0f}, toxic * 0.9f, 12.0f});

    // Wrecked cars parked along the kerbs, clear of the middle of the road.
    for (int k = 0; k < 4; ++k)
    {
        const Float s = k < 2 ? 1.0f : -1.0f;
        const Float along = (k % 2 == 0 ? 36.0f : 12.0f) * s;
        const FVec3 color = bricks[k % 3] * 0.4f + FVec3{0.3f, 0.1f, 0.08f} * static_cast<Float>(k % 2);
        // On the streets x = 48 and x = -48, and z = 48 and z = -48.
        AddBox({48.0f * s + 2.0f, 0.0f, along - 2.2f - 6.0f * s}, {48.0f * s + 3.6f, 1.4f, along + 2.2f - 6.0f * s}, color);
        AddBox({along - 2.2f + 6.0f * s, 0.0f, -48.0f * s - 3.6f}, {along + 2.2f + 6.0f * s, 1.4f, -48.0f * s - 2.0f}, color);
    }

    // Street lamps on alternate corners.
    for (int a = 0; a < 5; ++a)
    {
        for (int b = 0; b < 5; ++b)
        {
            if ((a + b) % 2 != 0 || (a == 2 && b == 2))
            {
                continue;
            }
            // On the corner facing away from the plaza, clear of the routes into it.
            const Float out_x = STREETS[a] < 0.0f ? -1.0f : 1.0f;
            const Float out_z = STREETS[b] < 0.0f ? -1.0f : 1.0f;
            const FVec3 base{STREETS[a] + 4.4f * out_x, 0.0f, STREETS[b] + 4.4f * out_z};
            AddBox(base - FVec3{0.15f, 0.0f, 0.15f}, base + FVec3{0.15f, 6.0f, 0.15f}, concrete * 0.6f);
            AddGlow(base + FVec3{-0.4f, 6.0f, -0.4f}, base + FVec3{0.4f, 6.3f, 0.4f}, sodium);
            lights.push_back(ArenaLight{base + FVec3{0.0f, 5.5f, 0.0f}, sodium * 1.1f, 14.0f});
        }
    }

    for (const Float s : {-1.0f, 1.0f})
    {
        for (const Float m : {-36.0f, -12.0f, 12.0f, 36.0f})
        {
            AddSpawn({48.0f * s, 0.0f, m});
            AddSpawn({m, 0.0f, 48.0f * s});
        }
        AddSpawn({0.0f, 0.0f, 42.0f * s});
        AddSpawn({42.0f * s, 0.0f, 0.0f});
    }

    pickupSpots = {
        {PickupKind::MEGA_HEALTH, {0, MONUMENT, 0}},
        {PickupKind::ARMOR, {36, TOWER, 36}},
        {PickupKind::ARMOR, {-36, TOWER, -36}},
        {PickupKind::WEAPON_RAIL, {-36, TOWER, 36}},
        {PickupKind::WEAPON_RAIL, {36, TOWER, -36}},
        {PickupKind::HEALTH, {9, 0, 9}},
        {PickupKind::HEALTH, {-9, 0, -9}},
        {PickupKind::HEALTH, {9, 0, -9}},
        {PickupKind::HEALTH, {-9, 0, 9}},
        {PickupKind::HEALTH, {48, 0, 0}},
        {PickupKind::HEALTH, {-48, 0, 0}},
        {PickupKind::HEALTH, {0, 0, 48}},
        {PickupKind::HEALTH, {0, 0, -48}},
        {PickupKind::WEAPON_NOVA, {24, 0, 6}},
        {PickupKind::WEAPON_NOVA, {-24, 0, -6}},
        {PickupKind::WEAPON_SCATTER, {-12, 0, 48}},
        {PickupKind::WEAPON_SCATTER, {12, 0, -48}},
        {PickupKind::WEAPON_DUBSTEP, {-36, 0, 48}},
        {PickupKind::WEAPON_DUBSTEP, {36, 0, -48}},
        {PickupKind::WEAPON_PEEL, {0, 0, 12}},
        {PickupKind::WEAPON_PEEL, {0, 0, -12}},
        {PickupKind::WEAPON_CRICKET, {-36, MID, 12}},
        {PickupKind::WEAPON_CRICKET, {36, MID, -12}},
        {PickupKind::WEAPON_GRAV, {12, MID, -36}},
        {PickupKind::WEAPON_SHRINK, {-12, MID, 36}},
        {PickupKind::WEAPON_SWAP, {48, 0, -24}},
        {PickupKind::WEAPON_SINGULARITY, {-48, 0, 24}},
        {PickupKind::WEAPON_FREEZE, {24, 0, 48}},
        {PickupKind::WEAPON_CLUCKER, {-24, 0, -48}},
        {PickupKind::GRENADES, {0, 0, 30}},
        {PickupKind::GRENADES, {0, 0, -30}},
        {PickupKind::MINES, {30, 0, 0}},
        {PickupKind::MINES, {-30, 0, 0}},
    };

    // Bot navigation: every street corner, linked along the streets.
    int grid[5][5];
    for (int a = 0; a < 5; ++a)
    {
        for (int b = 0; b < 5; ++b)
        {
            grid[a][b] = AddWaypoint({STREETS[a], a == 2 && b == 2 ? MONUMENT : 0.0f, STREETS[b]});
        }
    }
    for (int a = 0; a < 5; ++a)
    {
        for (int b = 0; b < 5; ++b)
        {
            if (a + 1 < 5)
            {
                Link(grid[a][b], grid[a + 1][b]);
            }
            if (b + 1 < 5)
            {
                Link(grid[a][b], grid[a][b + 1]);
            }
        }
    }
    const auto node = [&](const Float x, const Float z) { return grid[0][0] + 5 * static_cast<int>(std::lround((x + 48.0f) / 24.0f)) + static_cast<int>(std::lround((z + 48.0f) / 24.0f)); };

    // The plaza's checkpoints.
    for (const Float sx : {-1.0f, 1.0f})
    {
        for (const Float sz : {-1.0f, 1.0f})
        {
            const int q = AddWaypoint({9.0f * sx, 0.0f, 9.0f * sz});
            Link(q, node(0.0f, 0.0f));
            Link(q, node(24.0f * sx, 24.0f * sz));
            Link(q, node(0.0f, 24.0f * sz));
        }
    }

    // Alleys through the split blocks.
    const auto alley = [&](const FVec3 &from, const FVec3 &to, const int from_a, const int from_b, const int to_a,
                           const int to_b)
    {
        const int a = AddWaypoint(from);
        const int b = AddWaypoint(to);
        const int mid = AddWaypoint((from + to) * 0.5f);
        Link(a, from_a);
        Link(a, from_b);
        Link(b, to_a);
        Link(b, to_b);
        Link(a, mid);
        Link(mid, b);
    };
    alley({-48, 0, -12}, {-24, 0, -12}, node(-48, -24), node(-48, 0), node(-24, -24), node(-24, 0));
    alley({48, 0, 12}, {24, 0, 12}, node(48, 24), node(48, 0), node(24, 24), node(24, 0));
    alley({-12, 0, -48}, {-12, 0, -24}, node(-24, -48), node(0, -48), node(-24, -24), node(0, -24));
    alley({12, 0, 48}, {12, 0, 24}, node(24, 48), node(0, 48), node(24, 24), node(0, 24));

    // Up the pads onto the roofs (one way), and back down by stepping off the edge.
    const auto rooftop = [&](const FVec3 &pad, const FVec3 &roof, const int street_a, const int street_b,
                             const int drop)
    {
        const int p = AddWaypoint(pad + FVec3{0.0f, 0.15f, 0.0f});
        const int r = AddWaypoint(roof);
        LinkOneWay(street_a, p);
        LinkOneWay(street_b, p);
        LinkOneWay(p, r);
        LinkOneWay(r, drop);
    };
    for (const Float sx : {-1.0f, 1.0f})
    {
        for (const Float sz : {-1.0f, 1.0f})
        {
            rooftop({(24.0f + PAD_SIDE) * sx, 0.0f, 36.0f * sz}, {36.0f * sx, TOWER, 36.0f * sz},
                    node(24.0f * sx, 24.0f * sz), node(24.0f * sx, 48.0f * sz), node(48.0f * sx, 48.0f * sz));
        }
    }
    rooftop({-24.0f - PAD_SIDE, 0, 12}, {-36, MID, 12}, node(-24, 0), node(-24, 24), node(-48, 24));
    rooftop({24.0f + PAD_SIDE, 0, -12}, {36, MID, -12}, node(24, 0), node(24, -24), node(48, -24));
    rooftop({12, 0, -24.0f - PAD_SIDE}, {12, MID, -36}, node(0, -24), node(24, -24), node(24, -48));
    rooftop({-12, 0, 24.0f + PAD_SIDE}, {-12, MID, 36}, node(0, 24), node(-24, 24), node(-24, 48));
}
} // namespace evo
