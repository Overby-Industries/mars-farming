#include "plant_meshes.h"

#include <algorithm>
#include <cmath>

#include "plant.hpp"
#include "species.hpp"

namespace farm {

namespace {

using aevoria::farm::Kind;
using aevoria::farm::kSeedEnd;
using aevoria::farm::kSproutEnd;
using aevoria::farm::Species;
using aevoria::farm::Stage;

constexpr float kGolden = 2.39996323f;  // the golden angle in radians: how leaves spiral around a stem

// A small deterministic generator so one seed always draws the same plant.
struct Rng {
    std::uint32_t s;
    explicit Rng(std::uint32_t seed) : s(seed * 2654435761u + 0x9E3779B9u) {
        if (s == 0) s = 1;
        next();
        next();
    }
    std::uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    float f() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float a, float b) { return a + (b - a) * f(); }
};

float lerpf(float a, float b, float t) { return a + (b - a) * t; }

struct Palette {
    Color leaf_base;
    Color leaf_tip;
    Color stem;
};

Palette palette_for(int species) {
    switch (species) {
        case 0:  // lettuce: deep green outside, pale heart
            return {Color(0.15f, 0.40f, 0.13f), Color(0.55f, 0.78f, 0.30f), Color(0.55f, 0.75f, 0.35f)};
        case 1:  // radish: dark leaves on red stems
            return {Color(0.12f, 0.36f, 0.13f), Color(0.38f, 0.66f, 0.24f), Color(0.62f, 0.18f, 0.26f)};
        case 2:  // tomato
            return {Color(0.11f, 0.34f, 0.11f), Color(0.33f, 0.60f, 0.21f), Color(0.30f, 0.50f, 0.20f)};
        case 3:  // potato
            return {Color(0.13f, 0.37f, 0.12f), Color(0.38f, 0.63f, 0.21f), Color(0.30f, 0.48f, 0.20f)};
        // ---- the crops added after the first four: leaf base, leaf tip, stem ----
        case 4:  // lentil: pale, fine foliage
            return {Color(0.32f, 0.52f, 0.24f), Color(0.62f, 0.78f, 0.44f), Color(0.50f, 0.64f, 0.34f)};
        case 5:  // quinoa: green goosefoot leaves on a reddish stalk
            return {Color(0.16f, 0.40f, 0.17f), Color(0.46f, 0.66f, 0.28f), Color(0.62f, 0.30f, 0.34f)};
        case 6:  // chickpea: grey-green
            return {Color(0.28f, 0.45f, 0.30f), Color(0.56f, 0.70f, 0.50f), Color(0.42f, 0.55f, 0.30f)};
        case 7:  // soybean
            return {Color(0.13f, 0.38f, 0.13f), Color(0.38f, 0.62f, 0.24f), Color(0.36f, 0.52f, 0.22f)};
        case 8:  // wheat: blue-green blades
            return {Color(0.20f, 0.42f, 0.18f), Color(0.50f, 0.68f, 0.28f), Color(0.46f, 0.62f, 0.26f)};
        case 9:  // rice: bright green
            return {Color(0.22f, 0.48f, 0.18f), Color(0.58f, 0.76f, 0.30f), Color(0.50f, 0.68f, 0.28f)};
        case 10:  // maize
            return {Color(0.12f, 0.38f, 0.12f), Color(0.38f, 0.62f, 0.20f), Color(0.42f, 0.60f, 0.24f)};
        case 11:  // barley
            return {Color(0.24f, 0.46f, 0.20f), Color(0.56f, 0.72f, 0.30f), Color(0.50f, 0.66f, 0.28f)};
        case 12:  // oats
            return {Color(0.26f, 0.46f, 0.20f), Color(0.58f, 0.72f, 0.32f), Color(0.52f, 0.66f, 0.28f)};
        case 13:  // bean
            return {Color(0.14f, 0.40f, 0.14f), Color(0.40f, 0.64f, 0.24f), Color(0.34f, 0.52f, 0.20f)};
        case 14:  // pea: blue-green
            return {Color(0.22f, 0.46f, 0.26f), Color(0.50f, 0.72f, 0.40f), Color(0.42f, 0.62f, 0.30f)};
        case 15:  // peanut
            return {Color(0.14f, 0.38f, 0.14f), Color(0.40f, 0.62f, 0.24f), Color(0.45f, 0.45f, 0.25f)};
        case 16:  // sweet potato: green leaves, purple stems
            return {Color(0.16f, 0.38f, 0.16f), Color(0.42f, 0.62f, 0.26f), Color(0.44f, 0.24f, 0.42f)};
        case 17:  // sunflower
            return {Color(0.14f, 0.38f, 0.12f), Color(0.36f, 0.58f, 0.20f), Color(0.38f, 0.52f, 0.22f)};
        case 18:  // carrot: ferny dark green
            return {Color(0.12f, 0.36f, 0.12f), Color(0.36f, 0.62f, 0.22f), Color(0.30f, 0.50f, 0.20f)};
        case 19:  // beet: green leaves on red stems
            return {Color(0.16f, 0.34f, 0.12f), Color(0.38f, 0.56f, 0.20f), Color(0.62f, 0.10f, 0.22f)};
        case 20:  // onion: blue-green tubes
            return {Color(0.20f, 0.46f, 0.26f), Color(0.42f, 0.64f, 0.32f), Color(0.62f, 0.76f, 0.46f)};
        case 21:  // cabbage: blue-green
            return {Color(0.26f, 0.46f, 0.30f), Color(0.52f, 0.72f, 0.46f), Color(0.60f, 0.76f, 0.50f)};
        case 22:  // broccoli
            return {Color(0.16f, 0.40f, 0.28f), Color(0.40f, 0.62f, 0.44f), Color(0.50f, 0.68f, 0.40f)};
        case 23:  // pepper: glossy dark green
            return {Color(0.10f, 0.34f, 0.12f), Color(0.30f, 0.58f, 0.20f), Color(0.28f, 0.46f, 0.18f)};
        case 24:  // cucumber
            return {Color(0.14f, 0.38f, 0.12f), Color(0.36f, 0.60f, 0.20f), Color(0.34f, 0.52f, 0.20f)};
        case 25:  // zucchini: silvery green
            return {Color(0.16f, 0.38f, 0.16f), Color(0.50f, 0.66f, 0.34f), Color(0.36f, 0.54f, 0.24f)};
        case 26:  // spinach: dark green
            return {Color(0.10f, 0.32f, 0.14f), Color(0.28f, 0.55f, 0.22f), Color(0.56f, 0.72f, 0.40f)};
        case 27:  // kale: blue-green
            return {Color(0.12f, 0.30f, 0.24f), Color(0.32f, 0.52f, 0.38f), Color(0.46f, 0.52f, 0.46f)};
        case 28:  // strawberry
            return {Color(0.16f, 0.40f, 0.14f), Color(0.40f, 0.62f, 0.25f), Color(0.42f, 0.56f, 0.24f)};
        default:
            return {Color(0.13f, 0.37f, 0.12f), Color(0.38f, 0.63f, 0.21f), Color(0.30f, 0.48f, 0.20f)};
    }
}

struct Mood {
    float sick = 0.0f;         // 0 healthy .. 1 failing
    float senescence = 0.0f;   // 0 .. 1, foliage yellowing with age
    bool dead = false;
    float droop = 0.0f;        // extra droop added to every leaf
    float size = 1.0f;         // overall size multiplier (a dead plant has collapsed)
};

Color tint(const Color &c, const Mood &m) {
    if (m.dead) return mix(c, Color(0.30f, 0.22f, 0.12f), 0.92f);
    const Color sickly = mix(c, Color(0.66f, 0.60f, 0.18f), m.sick * 0.85f);
    return mix(sickly, Color(0.74f, 0.64f, 0.22f), m.senescence);
}

// ---- parts -----------------------------------------------------------------------------------

void compound_leaf(MeshBuilder &mb, const Vector3 &node, float yaw, float petiole, float leaflet, const Mood &m, const Palette &pal,
                   float shade) {
    const Vector3 dir(std::cos(yaw), 0.0f, std::sin(yaw));
    const float droop = 0.5f + m.droop;
    const Vector3 tip = node + dir * petiole + Vector3(0.0f, petiole * (0.28f - droop * 0.22f), 0.0f);
    const Color stem = tint(pal.stem, m);
    const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, shade * 0.4f), m);
    const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.45f + shade * 0.45f), m);
    mb.rod(node, tip, 0.0015f, 0.0009f, 5, stem, stem);
    mb.leaf(tip, yaw, 0.30f - droop * 0.35f, leaflet, leaflet * 0.55f, droop * 0.8f, 0.3f, c0, c1, 4);
    for (int k = 0; k < 2; ++k) {
        const float along = 0.42f + 0.34f * static_cast<float>(k);
        const Vector3 at = node + (tip - node) * along;
        const float len = leaflet * (0.88f - 0.28f * static_cast<float>(k));
        for (int side = -1; side <= 1; side += 2) {
            mb.leaf(at, yaw + static_cast<float>(side) * 1.15f, 0.28f - droop * 0.35f, len, len * 0.52f, droop * 0.8f, 0.3f, c0, c1, 4);
        }
    }
}

void flower(MeshBuilder &mb, const Vector3 &at, float radius, const Color &petal, const Color &heart, Rng &rng) {
    const float tilt = rng.range(0.1f, 0.5f);
    const float spin = rng.range(0.0f, 6.28f);
    for (int i = 0; i < 5; ++i) {
        const float a = spin + 6.28318f * static_cast<float>(i) / 5.0f;
        mb.leaf(at, a, tilt, radius, radius * 0.75f, 0.2f, 0.0f, petal, mix(petal, Color(1, 1, 1), 0.3f), 2);
    }
    mb.ellipsoid(at + Vector3(0, 0.001f, 0), Vector3(radius * 0.22f, radius * 0.2f, radius * 0.22f), 6, 4, heart, heart);
}

// Two seed leaves on a short stem: every crop starts like this.
void sprout(MeshBuilder &mb, const PlantLook &look, const Palette &pal, const Mood &m, Rng &rng) {
    const float k = smooth(kSeedEnd, kSproutEnd, look.progress);
    const float h = (0.008f + 0.028f * k) * look.scale * m.size;
    const Color stem = tint(Color(0.62f, 0.78f, 0.45f), m);
    mb.rod(Vector3(0, -0.002f, 0), Vector3(0, h, 0), 0.0012f, 0.0008f, 5, stem, stem);
    const float len = (0.012f + 0.012f * k) * look.scale * m.size;
    const float yaw = rng.range(0.0f, 6.28f);
    for (int i = 0; i < 2; ++i) {
        mb.leaf(Vector3(0, h, 0), yaw + 3.14159f * static_cast<float>(i), 0.35f - m.droop * 0.3f, len, len * 0.62f, 0.4f + m.droop, 0.2f,
                tint(pal.leaf_base, m), tint(mix(pal.leaf_base, pal.leaf_tip, 0.6f), m), 3);
    }
}

void seed_mound(MeshBuilder &mb, const PlantLook &look, const Mood &m) {
    const Color top = tint(Color(0.43f, 0.33f, 0.20f), m), bottom = tint(Color(0.30f, 0.22f, 0.13f), m);
    mb.ellipsoid(Vector3(0, 0.0012f, 0), Vector3(0.007f, 0.0045f, 0.007f) * look.scale, 8, 4, top, bottom);
    if (look.progress > 0.03f && !m.dead) {
        const Color pale = Color(0.75f, 0.86f, 0.55f);
        mb.rod(Vector3(0, 0.0f, 0), Vector3(0, 0.006f, 0), 0.0008f, 0.0005f, 4, pale, pale);   // a first shoot
    }
}

// ---- crops -----------------------------------------------------------------------------------

void lettuce(MeshBuilder &mb, const PlantLook &look, const Palette &pal, const Mood &m, Rng &rng) {
    const float t = smooth(kSproutEnd, 1.0f, look.progress);
    const int n = 6 + static_cast<int>(8.0f * t);
    const float lmax = 0.115f * look.scale * m.size;
    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n - 1);   // 0 = heart, 1 = outer leaf
        const float yaw = static_cast<float>(i) * kGolden + rng.range(-0.15f, 0.15f);
        const float pitch = lerpf(1.45f, 0.42f, u) + (m.dead ? -0.3f : 0.0f);
        const float len = lmax * (0.30f + 0.70f * t) * (0.55f + 0.45f * u) * rng.range(0.93f, 1.07f);
        const float width = len * rng.range(0.58f, 0.68f);
        const float droop = lerpf(0.10f, 0.90f, u) + m.droop;
        const Color c0 = tint(mix(pal.leaf_base, pal.stem, 0.25f * (1.0f - u)), m);
        const Color c1 = tint(mix(pal.leaf_tip, Color(0.84f, 0.94f, 0.58f), 0.55f * (1.0f - u)), m);
        mb.leaf(Vector3(rng.range(-0.003f, 0.003f), 0.003f * u, rng.range(-0.003f, 0.003f)), yaw, pitch, len, width, droop, 0.25f, c0, c1, 5);
    }
}

void radish(MeshBuilder &mb, const PlantLook &look, const Palette &pal, const Mood &m, Rng &rng) {
    const float t = smooth(kSproutEnd, 1.0f, look.progress);
    const int n = 5 + static_cast<int>(3.0f * t);
    const float lmax = 0.15f * look.scale * m.size;
    const float r = (0.004f + 0.016f * smooth(0.25f, 1.0f, look.progress)) * look.scale * m.size;   // bulb radius
    for (int i = 0; i < n; ++i) {
        const float yaw = static_cast<float>(i) * kGolden + rng.range(-0.2f, 0.2f);
        const float len = lmax * (0.35f + 0.65f * t) * rng.range(0.85f, 1.1f);
        const float lift = 0.004f + 0.02f * t;
        const Vector3 base(0, r * 0.7f, 0);
        const Vector3 stem_top = base + Vector3(std::cos(yaw) * 0.008f, lift, std::sin(yaw) * 0.008f);
        const Color stem = tint(pal.stem, m);
        mb.rod(base, stem_top, 0.0016f, 0.0011f, 5, stem, stem);
        mb.leaf(stem_top, yaw, rng.range(0.9f, 1.3f) - m.droop * 0.4f, len, len * 0.34f, 0.5f + m.droop, 0.3f, tint(pal.leaf_base, m),
                tint(pal.leaf_tip, m), 5);
    }
    // the bulb sits half out of the soil: red above, paler toward the root
    mb.ellipsoid(Vector3(0, r * 0.55f, 0), Vector3(r, r * 1.05f, r), 12, 8, tint(Color(0.82f, 0.10f, 0.22f), m), tint(Color(0.96f, 0.80f, 0.82f), m));
}

// Tomato and potato are both bushes of compound leaves; the tomato carries fruit, the potato flowers and ages.
void bush(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const bool tomato = sp.kind == Kind::Fruiting;
    const float t = smooth(kSproutEnd, 1.0f, look.progress);
    const Stage stage = static_cast<Stage>(look.stage);
    const int stems = tomato ? 1 : 3;
    const float height = (tomato ? 0.46f : 0.36f) * (0.12f + 0.88f * t) * look.scale * m.size;
    const int nodes = 3 + static_cast<int>(6.0f * t);
    const float ripe = smooth(static_cast<float>(sp.fruit_start), 1.0f, look.progress);

    for (int s = 0; s < stems; ++s) {
        const float lean_yaw = static_cast<float>(s) * 2.094f + rng.range(0.0f, 1.0f);
        const float lean = tomato ? rng.range(0.0f, 0.04f) : rng.range(0.06f, 0.14f) * t;
        const Vector3 lean_dir(std::cos(lean_yaw), 0.0f, std::sin(lean_yaw));
        const float h = height * (s == 0 ? 1.0f : rng.range(0.7f, 0.9f));
        const Color stem = tint(pal.stem, m);

        Vector3 prev(0, 0, 0);
        for (int k = 1; k <= 6; ++k) {
            const float f = static_cast<float>(k) / 6.0f;
            const Vector3 cur = lean_dir * (lean * h * f * f * 4.0f) + Vector3(0.0f, h * f, 0.0f);
            mb.rod(prev, cur, 0.0042f * (1.15f - f * 0.6f), 0.0042f * (1.15f - (f + 0.17f) * 0.6f), 6, stem, stem);
            prev = cur;
        }

        for (int k = 0; k < nodes; ++k) {
            const float f = lerpf(0.22f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
            const Vector3 node = lean_dir * (lean * h * f * f * 4.0f) + Vector3(0.0f, h * f, 0.0f);
            const float yaw = static_cast<float>(k + s * 3) * kGolden + rng.range(-0.2f, 0.2f);
            const float reach = (tomato ? 0.060f : 0.075f) * (0.4f + 0.6f * t) * (1.1f - 0.5f * f) * look.scale * m.size;
            const float leaflet = reach * 0.75f;
            Mood leaf_mood = m;
            if (!tomato) leaf_mood.senescence = std::max(m.senescence, smooth(0.86f, 1.0f, look.progress) * 0.85f);
            compound_leaf(mb, node, yaw, reach, leaflet, leaf_mood, pal, f);

            // flowers (tomato: yellow; potato: white with a yellow heart), only at the Flowering stage
            if (stage == Stage::Flowering && f > 0.5f && !m.dead) {
                const Color petal = tomato ? Color(0.98f, 0.84f, 0.18f) : Color(0.94f, 0.92f, 0.98f);
                const Color heart = tomato ? Color(0.85f, 0.6f, 0.1f) : Color(0.96f, 0.78f, 0.15f);
                flower(mb, node + Vector3(std::cos(yaw + 0.7f) * 0.015f, 0.012f, std::sin(yaw + 0.7f) * 0.015f), 0.009f * look.scale, petal, heart, rng);
            }

            // tomatoes: fruit hangs in small clusters from the middle nodes
            const bool has_fruit = stage == Stage::Fruiting || stage == Stage::Ready || stage == Stage::Overripe ||
                                   (m.dead && look.progress > static_cast<float>(sp.fruit_start));
            if (tomato && has_fruit && k > 0 && k % 2 == 1) {
                const int count = 2 + static_cast<int>(rng.range(0.0f, 2.0f));
                for (int c = 0; c < count; ++c) {
                    const float radius = (0.006f + 0.013f * ripe) * look.scale * m.size;
                    const float a = yaw + 2.2f + static_cast<float>(c) * 1.4f;
                    const Vector3 at = node + Vector3(std::cos(a) * 0.014f, -radius * 0.9f - 0.006f - 0.004f * static_cast<float>(c), std::sin(a) * 0.014f);
                    Color fruit = ripe < 0.5f ? mix(Color(0.35f, 0.62f, 0.20f), Color(0.95f, 0.62f, 0.18f), ripe * 2.0f)
                                              : mix(Color(0.95f, 0.62f, 0.18f), Color(0.82f, 0.13f, 0.10f), (ripe - 0.5f) * 2.0f);
                    if (stage == Stage::Overripe) fruit = mix(fruit, Color(0.50f, 0.07f, 0.06f), 0.7f);
                    if (m.dead) fruit = tint(fruit, m);
                    mb.rod(node, at + Vector3(0, radius, 0), 0.0008f, 0.0008f, 4, tint(pal.stem, m), tint(pal.stem, m));
                    mb.ellipsoid(at, Vector3(radius, radius * 0.92f, radius), 8, 6, fruit, mix(fruit, Color(0.2f, 0.1f, 0.05f), 0.25f));
                }
            }
        }
    }
}

// ---- the crops added after the first four ----------------------------------------------------------------------
// Lettuce, radish, tomato and potato (above) are the original four and are never touched, so their plants look as they always did.
// Every other crop has a drawing of its own, built from the same parts. Each draws a plant standing on y = 0 from its progress, stage,
// health and seed, and keeps below 0.5 m in height and 0.3 m across, so a bed of them fits. The random numbers are always drawn in
// statements of their own: the order a compiler evaluates the arguments of a call in is not defined, and the browser's TypeScript copy
// of these drawings has to draw exactly the same plant.

// What the drawings need to know about where the plant is in its life.
struct Grow {
    float t = 0.0f;           // growth since the seedling, 0 to 1
    float size = 1.0f;        // the plant's scale (a dead plant has collapsed)
    Stage stage = Stage::Vegetative;
    float ripe = 0.0f;        // 0 until fruit, pods or grain begin, 1 when it is ready
    bool flowering = false;
    bool fruiting = false;    // fruit, pods or grain are on the plant
};

Grow grow_of(const PlantLook &look, const Species &sp, const Mood &m) {
    Grow g;
    g.t = smooth(kSproutEnd, 1.0f, look.progress);
    g.size = look.scale * m.size;
    g.stage = static_cast<Stage>(look.stage);
    g.ripe = smooth(static_cast<float>(sp.fruit_start), 1.0f, look.progress);
    g.flowering = g.stage == Stage::Flowering && !m.dead;
    g.fruiting = g.stage == Stage::Fruiting || g.stage == Stage::Ready || g.stage == Stage::Overripe ||
                 (m.dead && look.progress > static_cast<float>(sp.fruit_start));
    return g;
}

// The same mood with the foliage yellowing from `from` (progress) on, up to `amount`: crops that dry down as they ripen.
Mood aged(const Mood &m, const PlantLook &look, float from, float amount) {
    Mood out = m;
    out.senescence = std::max(m.senescence, smooth(from, 1.0f, look.progress) * amount);
    return out;
}

// A stem that bows: `a` to `b` through a midpoint pushed aside by `bow`.
void bent_rod(MeshBuilder &mb, const Vector3 &a, const Vector3 &b, const Vector3 &bow, float ra, float rb, int segs, const Color &c) {
    const Vector3 mid = (a + b) * 0.5f + bow;
    const float rm = (ra + rb) * 0.5f;
    mb.rod(a, mid, ra, rm, segs, c, c);
    mb.rod(mid, b, rm, rb, segs, c, c);
}

// A pinnate leaf: a thin rachis from the node, `pairs` pairs of small leaflets along it and one at the tip.
void pinnate_leaf(MeshBuilder &mb, const Vector3 &node, float yaw, float length, int pairs, float leaflet, float ratio, const Mood &m,
                  const Palette &pal, float shade, int segs) {
    const Vector3 dir(std::cos(yaw), 0.0f, std::sin(yaw));
    const float droop = 0.5f + m.droop;
    const Vector3 tip = node + dir * length + Vector3(0.0f, length * (0.30f - droop * 0.24f), 0.0f);
    const Color stem = tint(pal.stem, m);
    const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, shade * 0.4f), m);
    const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.45f + shade * 0.45f), m);
    mb.rod(node, tip, 0.0010f, 0.0006f, 4, stem, stem);
    mb.leaf(tip, yaw, 0.35f - droop * 0.3f, leaflet, leaflet * ratio, droop * 0.7f, 0.3f, c0, c1, segs);
    for (int k = 0; k < pairs; ++k) {
        const float along = 0.28f + 0.62f * (static_cast<float>(k) + 0.5f) / static_cast<float>(pairs);
        const Vector3 at = node + (tip - node) * along;
        const float len = leaflet * (1.0f - 0.25f * along);
        for (int side = -1; side <= 1; side += 2) {
            mb.leaf(at, yaw + static_cast<float>(side) * 1.2f, 0.3f - droop * 0.3f, len, len * ratio, droop * 0.7f, 0.3f, c0, c1, segs);
        }
    }
}

// A leaf of three leaflets on a petiole: one at the tip, one each side just behind it.
void trifoliate(MeshBuilder &mb, const Vector3 &node, float yaw, float petiole, float leaflet, float ratio, float pitch, const Mood &m,
                const Palette &pal, float shade, int segs) {
    const Vector3 dir(std::cos(yaw), 0.0f, std::sin(yaw));
    const float droop = 0.4f + m.droop;
    const Vector3 tip = node + dir * petiole + Vector3(0.0f, petiole * (0.32f - droop * 0.2f), 0.0f);
    const Color stem = tint(pal.stem, m);
    const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, shade * 0.4f), m);
    const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.45f + shade * 0.45f), m);
    mb.rod(node, tip, 0.0014f, 0.0009f, 4, stem, stem);
    mb.leaf(tip, yaw, pitch - droop * 0.25f, leaflet, leaflet * ratio, droop * 0.6f, 0.3f, c0, c1, segs);
    const Vector3 at = node + (tip - node) * 0.92f;
    for (int side = -1; side <= 1; side += 2) {
        mb.leaf(at, yaw + static_cast<float>(side) * 0.95f, pitch - droop * 0.25f, leaflet * 0.85f, leaflet * 0.85f * ratio, droop * 0.6f, 0.3f,
                c0, c1, segs);
    }
}

// ---- the greens: heads and rosettes ------------------------------------------------------------------------------

// A ball of leaves in a ring of open outer ones.
void cabbage(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const float hr = (0.012f + 0.062f * smooth(0.30f, 1.0f, look.progress)) * g.size;   // the head's radius
    const int n = 7 + static_cast<int>(4.0f * g.t);
    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n - 1);
        const float jitter = rng.range(-0.12f, 0.12f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float len = (0.05f + 0.07f * g.t) * g.size * (0.7f + 0.3f * u);
        const float pitch = lerpf(1.1f, 0.35f, u) + (m.dead ? -0.3f : 0.0f);
        const float droop = lerpf(0.3f, 0.9f, u) + m.droop;
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f), m);
        const Color c1 = tint(mix(pal.leaf_tip, Color(0.82f, 0.92f, 0.72f), 0.25f), m);
        mb.leaf(Vector3(0.0f, 0.004f + 0.006f * u, 0.0f), yaw, pitch, len, len * 0.95f, droop, 0.3f, c0, c1, 5);
    }
    if (look.progress > 0.30f) {
        const Color top = tint(mix(pal.leaf_base, pal.leaf_tip, 0.62f), m);
        const Color bottom = tint(mix(pal.leaf_base, pal.leaf_tip, 0.30f), m);
        mb.ellipsoid(Vector3(0.0f, hr * 0.85f + 0.008f, 0.0f), Vector3(hr, hr * 0.9f, hr), 12, 8, top, bottom);
        for (int i = 0; i < 4; ++i) {      // the leaves that wrap the head
            const float yaw = static_cast<float>(i) * 1.5708f + 0.4f;
            const float len = hr * 2.4f;
            const Vector3 base(std::cos(yaw) * hr * 0.7f, 0.008f, std::sin(yaw) * hr * 0.7f);
            mb.leaf(base, yaw, 1.0f, len, len * 0.75f, 1.9f, 0.35f, bottom, top, 4);
        }
    }
}

// A rosette of long blue-green leaves round a thick stem that ends in a head of tight green buds.
void broccoli(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const int n = 6 + static_cast<int>(5.0f * g.t);
    const float lmax = 0.14f * g.size;
    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n - 1);   // 0 = the heart, 1 = an outer leaf
        const float jitter = rng.range(-0.15f, 0.15f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.92f, 1.08f);
        const float pitch = lerpf(1.25f, 0.6f, u) + (m.dead ? -0.3f : 0.0f);
        const float len = lmax * (0.35f + 0.65f * g.t) * (0.6f + 0.4f * u) * scatter;
        const float droop = lerpf(0.2f, 0.8f, u) + m.droop;
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.10f), m);
        const Color c1 = tint(mix(pal.leaf_tip, Color(0.72f, 0.86f, 0.70f), 0.30f * (1.0f - u)), m);
        mb.leaf(Vector3(0.0f, 0.003f * u, 0.0f), yaw, pitch, len, len * 0.42f, droop, 0.3f, c0, c1, 5);
    }
    const float h = (0.025f + 0.11f * smooth(0.25f, 0.9f, look.progress)) * g.size;
    const Color stem = tint(pal.stem, m);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, h, 0.0f), 0.0075f, 0.0055f, 7, stem, stem);
    if (look.progress > 0.45f) {
        const float hr = (0.006f + 0.044f * smooth(0.45f, 1.0f, look.progress)) * g.size;   // the head's radius
        const float bolt = g.stage == Stage::Overripe ? 0.65f : 0.0f;                         // left too long, it flowers yellow
        const Color top = tint(mix(Color(0.20f, 0.42f, 0.22f), Color(0.92f, 0.82f, 0.20f), bolt), m);
        const Color bottom = tint(mix(Color(0.10f, 0.28f, 0.16f), Color(0.70f, 0.64f, 0.16f), bolt), m);
        const Vector3 c(0.0f, h + hr * 0.55f, 0.0f);
        const float fr = hr * 0.62f;
        mb.ellipsoid(c + Vector3(0.0f, hr * 0.55f, 0.0f), Vector3(fr, fr * 0.85f, fr), 6, 4, top, bottom);
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * 1.0472f + 0.3f;
            mb.ellipsoid(c + Vector3(std::cos(a) * hr * 0.62f, hr * 0.12f, std::sin(a) * hr * 0.62f), Vector3(fr * 0.95f, fr * 0.8f, fr * 0.95f), 6, 4, top,
                         bottom);
        }
        for (int i = 0; i < 6; ++i) {
            const float a = static_cast<float>(i) * 1.0472f + 0.83f;
            mb.ellipsoid(c + Vector3(std::cos(a) * hr * 0.84f, -hr * 0.25f, std::sin(a) * hr * 0.84f), Vector3(fr * 0.8f, fr * 0.7f, fr * 0.8f), 6, 4, top,
                         bottom);
        }
    }
}

// A low, flat rosette of small dark oval leaves on pale stalks.
void spinach(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const int n = 8 + static_cast<int>(5.0f * g.t);
    const float lmax = 0.085f * g.size;
    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n - 1);
        const float jitter = rng.range(-0.15f, 0.15f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.92f, 1.08f);
        const float len = lmax * (0.35f + 0.65f * g.t) * (0.6f + 0.4f * u) * scatter;
        const float pl = (0.012f + 0.03f * g.t) * g.size * (0.6f + 0.4f * u);              // the stalk
        const Vector3 base(0.0f, 0.003f, 0.0f);
        const Vector3 top = base + Vector3(std::cos(yaw) * pl * 0.6f, pl * 0.9f, std::sin(yaw) * pl * 0.6f);
        const Color stem = tint(pal.stem, m);
        mb.rod(base, top, 0.0014f, 0.0009f, 5, stem, stem);
        const float pitch = lerpf(1.1f, 0.5f, u) + (m.dead ? -0.3f : 0.0f);
        const float droop = lerpf(0.3f, 0.8f, u) + m.droop;
        mb.leaf(top, yaw, pitch, len, len * 0.78f, droop, 0.25f, tint(pal.leaf_base, m), tint(pal.leaf_tip, m), 4);
    }
}

// An upright stalk with a crown of dark, ruffled leaves: each leaf is drawn twice, a little turned, to crinkle it.
void kale(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const int n = 9 + static_cast<int>(7.0f * g.t);
    const float h = (0.015f + 0.13f * g.t) * g.size;
    const Color stem = tint(pal.stem, m);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, h, 0.0f), 0.0065f, 0.0040f, 6, stem, stem);
    const float lmax = 0.115f * g.size;
    for (int i = 0; i < n; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(n - 1);       // 0 = the youngest at the top, 1 = the oldest low down
        const float jitter = rng.range(-0.15f, 0.15f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.92f, 1.08f);
        const float len = lmax * (0.35f + 0.65f * g.t) * (0.5f + 0.5f * u) * scatter;
        const float pitch = lerpf(1.35f, 0.4f, u) + (m.dead ? -0.3f : 0.0f);
        const float droop = lerpf(0.15f, 1.0f, u) + m.droop;
        const Vector3 node(0.0f, 0.004f + h * std::pow(1.0f - u, 1.1f), 0.0f);
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.10f), m);
        const Color c1 = tint(mix(pal.leaf_tip, Color(0.62f, 0.76f, 0.58f), 0.25f * (1.0f - u)), m);
        mb.leaf(node, yaw, pitch, len, len * 0.62f, droop, 0.35f, c0, c1, 4);
        mb.leaf(node, yaw + 0.22f, pitch + 0.12f, len * 0.92f, len * 0.5f, droop * 1.1f, 0.35f, c0, c1, 4);
    }
}

// ---- the roots and the bulb ----------------------------------------------------------------------------------------

// An orange shoulder out of the soil under a fountain of feathery fronds.
void carrot(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const float root = smooth(kSproutEnd, 1.0f, look.progress);
    const float rs = (0.003f + 0.011f * root) * g.size;      // the shoulder's radius
    const float vis = (0.004f + 0.016f * root) * g.size;     // how much of the root shows above the soil
    const Color top = tint(Color(0.96f, 0.52f, 0.10f), m), bottom = tint(Color(0.86f, 0.38f, 0.07f), m);
    mb.frustum(Vector3(0.0f, -0.004f, 0.0f), Vector3(0.0f, 1.0f, 0.0f), vis + 0.004f, rs * 1.05f, rs * 0.7f, 10, bottom, top, false, true);
    mb.ellipsoid(Vector3(0.0f, vis, 0.0f), Vector3(rs * 0.7f, rs * 0.35f, rs * 0.7f), 8, 4, tint(pal.leaf_tip, m), tint(pal.leaf_base, m));
    const int n = 5 + static_cast<int>(3.0f * g.t);
    const Color stem = tint(pal.stem, m);
    const Color c0 = tint(pal.leaf_base, m), c1 = tint(pal.leaf_tip, m);
    for (int i = 0; i < n; ++i) {
        const float jitter = rng.range(-0.2f, 0.2f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.8f, 1.1f);
        const float lean = rng.range(0.25f, 0.45f);
        const float h = (0.04f + 0.11f * g.t) * g.size * scatter;
        const Vector3 base(0.0f, vis, 0.0f);
        const Vector3 tip = base + Vector3(std::cos(yaw) * h * lean, h * (1.0f - 0.35f * m.droop), std::sin(yaw) * h * lean);
        mb.rod(base, tip, 0.0014f, 0.0008f, 4, stem, stem);
        const float len = 0.028f * (0.5f + 0.5f * g.t) * g.size;
        for (int k = 0; k < 3; ++k) {
            const float along = 0.45f + 0.23f * static_cast<float>(k);
            const Vector3 at = base + (tip - base) * along;
            const float ll = len * (1.15f - along * 0.5f);
            for (int side = -1; side <= 1; side += 2) {
                mb.leaf(at, yaw + static_cast<float>(side) * 1.0f, 0.5f - m.droop * 0.3f, ll, ll * 0.3f, 0.5f + m.droop, 0.2f, c0, c1, 2);
            }
        }
        mb.leaf(tip, yaw, 0.9f - m.droop * 0.3f, len, len * 0.3f, 0.4f + m.droop, 0.2f, c0, c1, 2);
    }
}

// A dark red globe sitting on the soil, with red stalks and broad leaves.
void beet(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const float root = smooth(kSproutEnd, 1.0f, look.progress);
    const float r = (0.004f + 0.022f * root) * g.size;
    mb.ellipsoid(Vector3(0.0f, r * 0.62f, 0.0f), Vector3(r, r * 0.95f, r), 12, 8, tint(Color(0.62f, 0.10f, 0.24f), m), tint(Color(0.30f, 0.04f, 0.14f), m));
    const int n = 5 + static_cast<int>(4.0f * g.t);
    const Color stem = tint(pal.stem, m);
    const Color c0 = tint(mix(pal.leaf_base, pal.stem, 0.35f), m), c1 = tint(pal.leaf_tip, m);
    for (int i = 0; i < n; ++i) {
        const float jitter = rng.range(-0.2f, 0.2f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.85f, 1.1f);
        const float tilt = rng.range(1.0f, 1.3f);
        const float len = (0.06f + 0.07f * g.t) * g.size * scatter;
        const float lift = (0.02f + 0.045f * g.t) * g.size;
        const Vector3 base(0.0f, r * 1.4f, 0.0f);
        const Vector3 top = base + Vector3(std::cos(yaw) * 0.01f, lift, std::sin(yaw) * 0.01f);
        mb.rod(base, top, 0.0022f, 0.0014f, 5, stem, stem);
        mb.leaf(top, yaw, tilt - m.droop * 0.4f, len, len * 0.55f, 0.55f + m.droop, 0.3f, c0, c1, 4);
    }
}

// A pale bulb at the soil line and blue-green tubes that stand up, and flop over as the bulb ripens.
void onion(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const float root = smooth(kSproutEnd, 1.0f, look.progress);
    const float r = (0.004f + 0.026f * root) * g.size;
    const float skin = smooth(0.70f, 1.0f, look.progress);       // the skin turns from white to brown gold
    const Color top = tint(mix(Color(0.84f, 0.90f, 0.68f), Color(0.84f, 0.60f, 0.28f), skin), m);
    const Color bottom = tint(mix(Color(0.92f, 0.95f, 0.82f), Color(0.92f, 0.78f, 0.48f), skin), m);
    mb.ellipsoid(Vector3(0.0f, r * 0.58f, 0.0f), Vector3(r, r * 0.86f, r), 12, 8, top, bottom);
    const Mood tops = aged(m, look, 0.84f, 0.8f);
    const float fall = m.dead ? 1.0f : smooth(0.82f, 1.0f, look.progress);
    const int n = 5 + static_cast<int>(3.0f * g.t);
    for (int i = 0; i < n; ++i) {
        const float jitter = rng.range(-0.2f, 0.2f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.8f, 1.0f);
        const float lean = rng.range(0.10f, 0.24f);
        const float shade = rng.range(0.25f, 0.75f);
        const float h = (0.05f + 0.15f * g.t) * g.size * scatter;
        const Vector3 dir(std::cos(yaw), 0.0f, std::sin(yaw));
        const Vector3 base = Vector3(0.0f, r * 1.35f, 0.0f) + dir * (r * 0.25f);
        const Vector3 mid = base + dir * (h * lean * 0.5f) + Vector3(0.0f, h * 0.55f, 0.0f);
        const Vector3 end = mid + dir * (h * (0.15f + 0.45f * fall)) + Vector3(0.0f, h * 0.45f * (1.0f - 0.75f * fall), 0.0f);
        const Color c = tint(mix(pal.leaf_base, pal.leaf_tip, shade), tops);
        mb.rod(base, mid, 0.0036f, 0.0030f, 5, c, c);
        mb.rod(mid, end, 0.0030f, 0.0008f, 5, c, c);
    }
}

// ---- vines and bushes: the sweet potato, the peanut, the fruit crops ---------------------------------------------------------

// Vines that run over the soil, heart-shaped leaves held up on stalks, lilac trumpet flowers; the tubers are underground, so only the
// foliage changes, yellowing as the crop ripens.
void sweet_potato(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.86f, 0.85f);
    const int vines = 3 + static_cast<int>(3.0f * g.t);
    const Color stem = tint(pal.stem, m);
    for (int v = 0; v < vines; ++v) {
        const float jitter = rng.range(-0.3f, 0.3f);
        const float yaw = static_cast<float>(v) * kGolden + jitter;
        const float scatter = rng.range(0.8f, 1.1f);
        const float wave = rng.range(0.4f, 1.0f);
        const float length = (0.04f + 0.15f * g.t) * g.size * scatter;
        const Vector3 dir(std::cos(yaw), 0.0f, std::sin(yaw));
        const Vector3 side(-std::sin(yaw), 0.0f, std::cos(yaw));
        Vector3 prev(0.0f, 0.012f, 0.0f);
        for (int k = 1; k <= 5; ++k) {
            const float f = static_cast<float>(k) / 5.0f;
            const Vector3 cur = dir * (length * f) + side * (std::sin(f * 3.0f + wave) * length * 0.10f) +
                                Vector3(0.0f, 0.012f + 0.02f * std::sin(f * 3.14159f), 0.0f);
            mb.rod(prev, cur, 0.0024f * (1.1f - 0.5f * f), 0.0024f * (1.1f - 0.5f * (f + 0.2f)), 5, stem, stem);
            if (k >= 2) {
                const float leaf_yaw = yaw + (k % 2 == 0 ? 0.9f : -0.9f);
                const float len = (0.035f + 0.04f * g.t) * g.size * (1.1f - 0.4f * f);
                const float pl = 0.022f * (0.5f + 0.5f * g.t) * g.size;
                const Vector3 top = cur + Vector3(std::cos(leaf_yaw) * pl * 0.3f, pl, std::sin(leaf_yaw) * pl * 0.3f);
                mb.rod(cur, top, 0.0012f, 0.0008f, 4, stem, stem);
                const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f + 0.3f * f), foliage);
                const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.55f + 0.3f * f), foliage);
                mb.leaf(top, leaf_yaw, 0.85f - foliage.droop * 0.3f, len, len * 0.95f, 0.25f + foliage.droop, 0.3f, c0, c1, 4);
                if (g.flowering && k == 4) {
                    flower(mb, top + Vector3(std::cos(leaf_yaw + 0.8f) * 0.012f, 0.008f, std::sin(leaf_yaw + 0.8f) * 0.012f), 0.012f * look.scale,
                           Color(0.78f, 0.62f, 0.88f), Color(0.55f, 0.30f, 0.65f), rng);
                }
            }
            prev = cur;
        }
    }
}

// A low spreading bush of four-leaflet leaves and small yellow flowers. The pods grow underground: the flowers send pegs down into the soil,
// and at the end a few pods lie on the surface as the bush is pulled up.
void peanut(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.85f, 0.8f);
    const float height = (0.05f + 0.20f * g.t) * g.size;
    const int nodes = 3 + static_cast<int>(4.0f * g.t);
    const Color stem = tint(pal.stem, m);
    const Color peg = tint(Color(0.66f, 0.54f, 0.34f), m);
    for (int s = 0; s < 4; ++s) {
        const float jitter = rng.range(0.0f, 0.8f);
        const float lean_yaw = static_cast<float>(s) * 1.5708f + jitter;
        const float lean = rng.range(0.35f, 0.6f);
        const float scatter = rng.range(0.8f, 1.0f);
        const float h = height * scatter;
        const Vector3 lean_dir(std::cos(lean_yaw), 0.0f, std::sin(lean_yaw));
        const Vector3 base(0.0f, 0.0f, 0.0f);
        const Vector3 top = lean_dir * (h * lean) + Vector3(0.0f, h, 0.0f);
        mb.rod(base, top, 0.0026f, 0.0015f, 5, stem, stem);
        for (int k = 0; k < nodes; ++k) {
            const float f = lerpf(0.25f, 0.95f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
            const Vector3 node = base + (top - base) * f;
            const float jitter2 = rng.range(-0.2f, 0.2f);
            const float yaw = static_cast<float>(k + s * 2) * kGolden + jitter2;
            const float reach = 0.036f * (0.4f + 0.6f * g.t) * look.scale * m.size;
            compound_leaf(mb, node, yaw, reach, reach * 0.7f, foliage, pal, f);
            if (g.flowering && f > 0.3f) {
                flower(mb, node + Vector3(std::cos(yaw + 0.7f) * 0.01f, 0.008f, std::sin(yaw + 0.7f) * 0.01f), 0.007f * look.scale,
                       Color(0.98f, 0.82f, 0.15f), Color(0.90f, 0.55f, 0.10f), rng);
            }
            if (g.fruiting && k % 2 == 0 && f < 0.7f) {
                mb.rod(node, Vector3(node.x * 1.1f, 0.001f, node.z * 1.1f), 0.0009f, 0.0007f, 4, peg, peg);
            }
        }
    }
    if (g.stage == Stage::Ready || g.stage == Stage::Overripe) {
        const Color pod = tint(Color(0.80f, 0.64f, 0.40f), m);
        for (int i = 0; i < 4; ++i) {
            const float a = static_cast<float>(i) * 1.5708f + 0.5f;
            const Vector3 at(std::cos(a) * 0.03f, 0.006f, std::sin(a) * 0.03f);
            const Vector3 along(std::cos(a + 1.2f), 0.0f, std::sin(a + 1.2f));
            mb.rod(at, at + along * 0.024f, 0.0065f, 0.0065f, 6, pod, pod, true);
        }
    }
}

// A compact bush with glossy leaves, small white flowers and peppers hanging from the branches, green then red.
void pepper(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const float height = (0.07f + 0.25f * g.t) * g.size;
    const Color stem = tint(pal.stem, m);
    const float lean_a = rng.range(0.0f, 6.28f);
    const float lean = rng.range(0.0f, 0.05f);
    const float yaw1 = rng.range(0.0f, 6.28f);
    const Vector3 main_top = Vector3(std::cos(lean_a) * lean * height, height, std::sin(lean_a) * lean * height);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), main_top, 0.0040f, 0.0022f, 6, stem, stem);
    const float ripe_c = g.ripe;
    for (int b = 0; b < 4; ++b) {
        Vector3 start(0.0f, 0.0f, 0.0f), end = main_top;
        int nodes = 5 + static_cast<int>(5.0f * g.t);
        if (b > 0) {
            const float by = yaw1 + static_cast<float>(b) * 2.1f;
            const float reach = 0.065f * (0.3f + 0.7f * g.t) * g.size;
            start = main_top * (0.26f + 0.17f * static_cast<float>(b - 1));
            end = start + Vector3(std::cos(by) * reach, height * 0.36f, std::sin(by) * reach);
            mb.rod(start, end, 0.0024f, 0.0014f, 5, stem, stem);
            nodes = 3 + static_cast<int>(3.0f * g.t);
        }
        for (int k = 0; k < nodes; ++k) {
            const float f = lerpf(0.25f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
            const Vector3 node = start + (end - start) * f;
            const float jitter = rng.range(-0.2f, 0.2f);
            const float yaw = static_cast<float>(k + b * 3) * kGolden + jitter;
            const float len = (0.040f + 0.034f * g.t) * g.size * (1.1f - 0.4f * f);
            const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.1f + 0.3f * f), m), c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.6f), m);
            mb.leaf(node, yaw, 0.75f - m.droop * 0.3f, len, len * 0.60f, 0.35f + m.droop, 0.35f, c0, c1, 4);
            if (g.flowering && f > 0.5f) {
                flower(mb, node + Vector3(std::cos(yaw + 0.9f) * 0.008f, 0.006f, std::sin(yaw + 0.9f) * 0.008f), 0.009f * look.scale,
                       Color(0.96f, 0.96f, 0.88f), Color(0.90f, 0.85f, 0.40f), rng);
            }
            if (g.fruiting && k % 2 == 1) {
                const float pl = (0.018f + 0.052f * ripe_c) * g.size;
                const float pr = (0.0050f + 0.0090f * ripe_c) * g.size;
                Color fruit = ripe_c < 0.5f ? mix(Color(0.16f, 0.46f, 0.14f), Color(0.92f, 0.62f, 0.10f), ripe_c * 2.0f)
                                            : mix(Color(0.92f, 0.62f, 0.10f), Color(0.80f, 0.10f, 0.08f), (ripe_c - 0.5f) * 2.0f);
                if (g.stage == Stage::Overripe) fruit = mix(fruit, Color(0.45f, 0.06f, 0.05f), 0.7f);
                if (m.dead) fruit = tint(fruit, m);
                const Vector3 hang = node + Vector3(std::cos(yaw + 2.0f) * 0.016f, -0.004f, std::sin(yaw + 2.0f) * 0.016f);
                mb.rod(node, hang, 0.0008f, 0.0008f, 4, stem, stem);
                mb.frustum(hang, Vector3(0.0f, -1.0f, 0.0f), pl, pr, pr * 0.35f, 7, fruit, mix(fruit, Color(0.2f, 0.1f, 0.05f), 0.2f), true, true);
            }
        }
    }
}

// A leaning vine with big rough leaves, yellow flowers and green cucumbers hanging under it.
void cucumber(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const float height = (0.08f + 0.22f * g.t) * g.size;
    const int nodes = 5 + static_cast<int>(5.0f * g.t);
    const Color stem = tint(pal.stem, m);
    const float lean_a = rng.range(0.0f, 6.28f);
    const float lean = rng.range(0.10f, 0.25f);
    const Vector3 lean_dir(std::cos(lean_a), 0.0f, std::sin(lean_a));
    const Vector3 top = lean_dir * (lean * height) + Vector3(0.0f, height, 0.0f);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), top, 0.0036f, 0.0022f, 6, stem, stem);
    for (int k = 0; k < nodes; ++k) {
        const float f = lerpf(0.2f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
        const Vector3 node = top * f;
        const float jitter = rng.range(-0.2f, 0.2f);
        const float yaw = static_cast<float>(k) * kGolden + jitter;
        const float pl = 0.035f * (0.4f + 0.6f * g.t) * g.size;
        const float len = (0.045f + 0.045f * g.t) * g.size * (1.1f - 0.4f * f);
        const Vector3 tip = node + Vector3(std::cos(yaw) * pl, pl * (0.35f - m.droop * 0.2f), std::sin(yaw) * pl);
        mb.rod(node, tip, 0.0014f, 0.0010f, 4, stem, stem);
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.1f + 0.3f * f), m), c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.65f), m);
        mb.leaf(tip, yaw - 0.35f, 0.5f - m.droop * 0.3f, len, len * 0.95f, 0.45f + m.droop, 0.35f, c0, c1, 4);
        mb.leaf(tip, yaw + 0.35f, 0.5f - m.droop * 0.3f, len * 0.95f, len * 0.9f, 0.45f + m.droop, 0.35f, c0, c1, 4);
        if (g.flowering && f > 0.4f) {
            flower(mb, tip + Vector3(std::cos(yaw + 1.0f) * 0.012f, 0.008f, std::sin(yaw + 1.0f) * 0.012f), 0.012f * look.scale,
                   Color(0.98f, 0.85f, 0.15f), Color(0.85f, 0.60f, 0.10f), rng);
        }
        if (g.fruiting && k > 0 && k % 2 == 0) {
            const float cl = (0.020f + 0.085f * g.ripe) * g.size;
            const float cr = (0.0035f + 0.0095f * g.ripe) * g.size;
            const float a = yaw + 2.2f;
            const Vector3 from = node + Vector3(std::cos(a) * 0.020f, -0.004f, std::sin(a) * 0.020f);
            Color skin = Color(0.10f, 0.30f, 0.10f);
            Color end = Color(0.40f, 0.58f, 0.22f);
            if (g.stage == Stage::Overripe) {
                skin = mix(skin, Color(0.80f, 0.66f, 0.14f), 0.7f);
                end = mix(end, Color(0.90f, 0.76f, 0.20f), 0.7f);
            }
            if (m.dead) {
                skin = tint(skin, m);
                end = tint(end, m);
            }
            mb.rod(node, from, 0.0009f, 0.0009f, 4, stem, stem);
            mb.frustum(from, Vector3(0.0f, -1.0f, 0.0f), cl, cr, cr * 0.8f, 8, skin, end, true, false);
            mb.ellipsoid(from + Vector3(0.0f, -cl, 0.0f), Vector3(cr * 0.8f, cr * 0.8f, cr * 0.8f), 6, 3, end, end);   // the rounded blossom end
        }
    }
}

// A crown of big silvery leaves on long stalks, big yellow flowers and dark green fruit lying on the soil.
void zucchini(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const int n = 5 + static_cast<int>(4.0f * g.t);
    const Color stem = tint(pal.stem, m);
    const Vector3 crown(0.0f, 0.02f, 0.0f);
    for (int i = 0; i < n; ++i) {
        const float jitter = rng.range(-0.2f, 0.2f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.85f, 1.1f);
        const float reach = (0.03f + 0.07f * g.t) * g.size * scatter;
        const float rise = (0.04f + 0.09f * g.t) * g.size * (1.0f - 0.4f * m.droop);
        const Vector3 tip = crown + Vector3(std::cos(yaw) * reach, rise, std::sin(yaw) * reach);
        mb.rod(crown, tip, 0.0032f, 0.0020f, 5, stem, stem);
        const float len = (0.05f + 0.045f * g.t) * g.size * scatter;
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f), m), c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.7f), m);
        for (int k = -1; k <= 1; ++k) {
            mb.leaf(tip, yaw + static_cast<float>(k) * 0.7f, 0.5f - m.droop * 0.3f, len, len * 0.8f, 0.45f + m.droop, 0.35f, c0, c1, 4);
        }
    }
    if (g.flowering) {
        for (int i = 0; i < 2; ++i) {
            const float a = static_cast<float>(i) * 3.1f + 0.6f;
            flower(mb, Vector3(std::cos(a) * 0.035f, 0.055f, std::sin(a) * 0.035f), 0.02f * look.scale, Color(0.98f, 0.80f, 0.10f), Color(0.88f, 0.60f, 0.08f), rng);
        }
    }
    if (g.fruiting) {
        const float fl = (0.02f + 0.11f * g.ripe) * g.size;
        const float fr = (0.005f + 0.017f * g.ripe) * g.size;
        Color skin = Color(0.08f, 0.26f, 0.10f), end = Color(0.22f, 0.46f, 0.16f);
        if (g.stage == Stage::Overripe) {
            skin = mix(skin, Color(0.55f, 0.58f, 0.25f), 0.7f);
            end = mix(end, Color(0.70f, 0.66f, 0.30f), 0.7f);
        }
        if (m.dead) {
            skin = tint(skin, m);
            end = tint(end, m);
        }
        for (int i = 0; i < 2; ++i) {
            const float a = static_cast<float>(i) * 2.4f + 0.7f;
            const Vector3 dir(std::cos(a), 0.0f, std::sin(a));
            const Vector3 base = dir * 0.012f + Vector3(0.0f, fr + 0.004f, 0.0f);
            mb.frustum(base, dir, fl, fr, fr * 0.8f, 8, skin, end, true, true);
            mb.ellipsoid(base + dir * (fl + fr * 0.2f), Vector3(fr * 0.6f, fr * 0.6f, fr * 0.6f), 6, 4, tint(Color(0.92f, 0.78f, 0.15f), m), tint(Color(0.70f, 0.55f, 0.10f), m));
        }
    }
}

// A low rosette of three-leaflet leaves, white flowers on stalks and red berries hanging over the edge.
void strawberry(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const int n = 5 + static_cast<int>(4.0f * g.t);
    const Color stem = tint(pal.stem, m);
    const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f), m), c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.75f), m);
    for (int i = 0; i < n; ++i) {
        const float jitter = rng.range(-0.2f, 0.2f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float scatter = rng.range(0.85f, 1.1f);
        const float pl = (0.025f + 0.04f * g.t) * g.size * scatter;
        const Vector3 base(0.0f, 0.004f, 0.0f);
        const Vector3 top = base + Vector3(std::cos(yaw) * pl * 0.7f, pl * 0.8f, std::sin(yaw) * pl * 0.7f);
        mb.rod(base, top, 0.0013f, 0.0009f, 4, stem, stem);
        const float len = (0.03f + 0.025f * g.t) * g.size * scatter;
        for (int k = -1; k <= 1; ++k) {
            const float scale = k == 0 ? 1.0f : 0.88f;
            mb.leaf(top, yaw + static_cast<float>(k) * 0.75f, 0.55f - m.droop * 0.3f, len * scale, len * scale * 0.8f, 0.35f + m.droop, 0.3f, c0, c1, 3);
        }
    }
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * 1.5708f + 0.5f;
        const float reach = (0.045f + 0.03f * g.t) * g.size;
        if (g.flowering) {
            const Vector3 at(std::cos(a) * reach * 0.8f, 0.045f * g.size, std::sin(a) * reach * 0.8f);
            mb.rod(Vector3(0.0f, 0.004f, 0.0f), at, 0.0009f, 0.0007f, 4, stem, stem);
            flower(mb, at + Vector3(0.0f, 0.003f, 0.0f), 0.009f * look.scale, Color(0.97f, 0.97f, 0.94f), Color(0.95f, 0.80f, 0.18f), rng);
        }
        if (g.fruiting) {
            const float br = (0.004f + 0.010f * g.ripe) * g.size;
            const Vector3 at(std::cos(a) * reach, 0.03f * g.size + br, std::sin(a) * reach);
            mb.rod(Vector3(0.0f, 0.004f, 0.0f), at + Vector3(0.0f, br * 0.8f, 0.0f), 0.0009f, 0.0007f, 4, stem, stem);
            Color berry = g.ripe < 0.4f ? mix(Color(0.58f, 0.72f, 0.38f), Color(0.94f, 0.88f, 0.74f), g.ripe * 2.5f)
                                        : mix(Color(0.94f, 0.88f, 0.74f), Color(0.86f, 0.10f, 0.14f), (g.ripe - 0.4f) / 0.6f);
            if (g.stage == Stage::Overripe) berry = mix(berry, Color(0.40f, 0.05f, 0.08f), 0.6f);
            if (m.dead) berry = tint(berry, m);
            mb.ellipsoid(at, Vector3(br * 0.95f, br * 1.2f, br * 0.95f), 8, 6, berry, mix(berry, Color(0.35f, 0.04f, 0.06f), 0.3f));
            const Color calyx = tint(Color(0.22f, 0.50f, 0.18f), m);
            for (int k = 0; k < 4; ++k) {
                mb.leaf(at + Vector3(0.0f, br * 1.1f, 0.0f), static_cast<float>(k) * 1.5708f + a, 0.25f, br * 1.1f, br * 0.55f, 0.2f, 0.2f, calyx, calyx, 2);
            }
        }
    }
}

// ---- the stalks: the cereals, maize, the sunflower and quinoa ------------------------------------------------------------------

// The four small-grain cereals share one body: a tuft of tillers, each a straw with long narrow blades, and a head at the top once the plant
// has headed. They differ in size, in how many tillers and how the blades hang, and in the head: wheat's close ear, barley's ear with its long
// awns, the oats' loose drooping panicle and the rice's arched panicle of heavy grains.
constexpr int kWheat = 0;
constexpr int kBarley = 1;
constexpr int kOats = 2;
constexpr int kRice = 3;

void grain(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng, int cereal) {
    const Grow g = grow_of(look, sp, m);
    const Mood blades = aged(m, look, 0.80f, 0.70f);
    const bool headed = g.flowering || g.fruiting;
    const float full = cereal == kOats ? 0.44f : (cereal == kWheat ? 0.42f : 0.40f);              // the height of a mature tiller
    const int tillers = (cereal == kRice ? 5 : 4) + static_cast<int>((cereal == kRice ? 4.0f : 3.0f) * g.t);
    const float ripe = g.fruiting ? g.ripe : 0.0f;
    const float head_size = 0.60f + 0.40f * smooth(static_cast<float>(sp.flower_start), 1.0f, look.progress);
    const Color straw = tint(mix(pal.stem, Color(0.84f, 0.72f, 0.36f), smooth(0.80f, 1.0f, look.progress) * 0.85f), m);
    const Color green = Color(0.50f, 0.66f, 0.28f);
    Color gold = Color(0.88f, 0.72f, 0.30f);
    if (cereal == kBarley) gold = Color(0.90f, 0.76f, 0.34f);
    if (cereal == kOats) gold = Color(0.86f, 0.76f, 0.44f);
    if (cereal == kRice) gold = Color(0.92f, 0.80f, 0.32f);
    Color seed = mix(green, gold, ripe);
    if (g.stage == Stage::Overripe) seed = mix(seed, Color(0.62f, 0.46f, 0.20f), 0.55f);
    seed = tint(seed, m);
    const Color awn = tint(mix(Color(0.56f, 0.68f, 0.34f), Color(0.90f, 0.80f, 0.48f), ripe), m);

    for (int i = 0; i < tillers; ++i) {
        const float jitter = rng.range(0.0f, 0.5f);
        const float rad = rng.range(0.004f, 0.016f);
        const float lean = rng.range(0.05f, cereal == kRice ? 0.30f : 0.18f);
        const float scatter = rng.range(0.82f, 1.0f);
        const float yaw = static_cast<float>(i) * kGolden + jitter;
        const float h = (0.05f + (full - 0.05f) * g.t) * g.size * scatter;
        const Vector3 dir(std::cos(yaw), 0.0f, std::sin(yaw));
        const Vector3 perp(-std::sin(yaw), 0.0f, std::cos(yaw));
        const Vector3 base = dir * rad;
        const Vector3 top = base + dir * (h * lean) + Vector3(0.0f, h, 0.0f);
        bent_rod(mb, base, top, dir * (h * lean * 0.12f), 0.0022f, 0.0013f, 5, straw);

        const int count = 2 + static_cast<int>(2.0f * g.t);
        for (int k = 0; k < count; ++k) {
            const float f = 0.12f + 0.52f * static_cast<float>(k) / static_cast<float>(count);
            const float turn = rng.range(-0.4f, 0.4f);
            const float by = yaw + (k % 2 == 0 ? 0.0f : 3.14159f) + turn;
            const float len = full * 0.58f * (0.35f + 0.65f * g.t) * (1.0f - 0.35f * f) * scatter;
            const Vector3 at = base + (top - base) * f;
            const float pitch = (cereal == kRice ? 0.95f : 1.05f) - blades.droop * 0.3f;
            const float bend = (cereal == kRice ? 1.10f : 0.90f) + blades.droop;
            const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f + 0.2f * f), blades);
            const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.70f), blades);
            mb.leaf(at, by, pitch, len, len * 0.085f, bend, 0.35f, c0, c1, 4);
        }

        if (!headed) continue;
        const float hs = head_size * look.scale * m.size;
        if (cereal == kWheat || cereal == kBarley) {
            const float el = (cereal == kBarley ? 0.070f : 0.060f) * hs;
            const int spikelets = cereal == kBarley ? 10 : 9;
            const float sag = cereal == kBarley ? 0.60f * ripe * el : 0.0f;     // a ripe barley ear bows over
            for (int s = 0; s < spikelets; ++s) {
                const float u = static_cast<float>(s) / static_cast<float>(spikelets);
                const float side = s % 2 == 0 ? 1.0f : -1.0f;
                const Vector3 at = top + Vector3(0.0f, el * u, 0.0f) + dir * (sag * u * u) + perp * (side * 0.0038f * hs);
                mb.ellipsoid(at, Vector3(0.0034f * hs, 0.0072f * hs, 0.0027f * hs), 6, 4, seed, mix(seed, Color(0.30f, 0.36f, 0.14f), 0.25f));
                const Vector3 tip = at + Vector3(0.0f, 0.0060f * hs, 0.0f);
                if (cereal == kBarley) {
                    mb.rod(tip, tip + Vector3(0.0f, 0.050f * hs, 0.0f) + perp * (side * 0.012f * hs) + dir * (sag * 0.4f), 0.0005f, 0.0002f, 3, awn, awn);
                } else {
                    mb.rod(tip, tip + Vector3(0.0f, 0.014f * hs, 0.0f) + perp * (side * 0.004f * hs), 0.0004f, 0.0002f, 3, awn, awn);
                }
            }
        } else if (cereal == kOats) {
            for (int b = 0; b < 6; ++b) {
                const float a = yaw + static_cast<float>(b) * 1.0472f;
                const Vector3 out(std::cos(a), 0.0f, std::sin(a));
                const float reach = (0.022f + 0.014f * static_cast<float>(b % 2)) * hs;
                const Vector3 end = top + out * reach + Vector3(0.0f, -0.012f * hs, 0.0f);
                bent_rod(mb, top, end, Vector3(0.0f, 0.006f * hs, 0.0f), 0.0007f, 0.0004f, 3, awn);
                mb.ellipsoid(end + Vector3(0.0f, -0.0055f * hs, 0.0f), Vector3(0.0028f * hs, 0.0078f * hs, 0.0028f * hs), 6, 4, seed,
                             mix(seed, Color(0.30f, 0.36f, 0.14f), 0.2f));
                const Vector3 mid = top + out * (reach * 0.55f) + Vector3(0.0f, -0.003f * hs, 0.0f);
                mb.ellipsoid(mid + Vector3(0.0f, -0.0055f * hs, 0.0f), Vector3(0.0025f * hs, 0.0068f * hs, 0.0025f * hs), 6, 4, seed,
                             mix(seed, Color(0.30f, 0.36f, 0.14f), 0.2f));
            }
        } else {
            Vector3 prev = top;
            for (int s = 1; s <= 10; ++s) {
                const float u = static_cast<float>(s) / 10.0f;
                const float arch = 0.030f * std::sin(u * 2.2f) - 0.050f * u * u * (0.4f + 0.6f * ripe);
                const Vector3 at = top + dir * (0.062f * hs * u) + Vector3(0.0f, arch * hs, 0.0f);
                mb.rod(prev, at, 0.0008f, 0.0007f, 3, straw, straw);
                const float side = s % 2 == 0 ? 1.0f : -1.0f;
                const Vector3 grain_at = at + perp * (side * 0.0038f * hs) + Vector3(0.0f, -0.003f * hs, 0.0f);
                mb.ellipsoid(grain_at, Vector3(0.0034f * hs, 0.0074f * hs, 0.0025f * hs), 5, 3, seed, mix(seed, Color(0.30f, 0.36f, 0.14f), 0.25f));
                prev = at;
            }
        }
    }
}

// One thick straw with long arching blades, a branched tassel at the top and cobs wrapped in husk about half way up.
void maize(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood blades = aged(m, look, 0.82f, 0.80f);
    const bool headed = g.flowering || g.fruiting;
    const float h = (0.05f + 0.38f * g.t) * g.size;
    const Color stem = tint(mix(pal.stem, Color(0.78f, 0.68f, 0.34f), smooth(0.85f, 1.0f, look.progress) * 0.7f), m);
    const float lean_a = rng.range(0.0f, 6.28f);
    const float lean = rng.range(0.0f, 0.04f);
    const float yaw0 = rng.range(0.0f, 6.28f);
    const Vector3 top = Vector3(std::cos(lean_a) * lean * h, h, std::sin(lean_a) * lean * h);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), top, 0.0070f, 0.0044f, 7, stem, stem);
    const int n = 6 + static_cast<int>(6.0f * g.t);
    for (int k = 0; k < n; ++k) {
        const float f = 0.08f + 0.80f * static_cast<float>(k) / static_cast<float>(n - 1);
        const float turn = rng.range(-0.25f, 0.25f);
        const float yaw = yaw0 + static_cast<float>(k) * 3.14159f + turn;
        const float len = (0.09f + 0.16f * g.t) * g.size * (1.0f - 0.55f * std::fabs(f - 0.45f));
        const Vector3 at = top * f;
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f), blades);
        const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.75f), blades);
        mb.leaf(at, yaw, 0.95f - blades.droop * 0.3f, len, len * 0.20f, 0.85f + blades.droop, 0.3f, c0, c1, 5);
    }
    if (!headed) return;
    // the tassel: a spike with branches fanning out, pale yellow
    const Color tassel = tint(mix(Color(0.74f, 0.74f, 0.38f), Color(0.80f, 0.66f, 0.34f), g.ripe), m);
    mb.rod(top, top + Vector3(0.0f, 0.050f * g.size, 0.0f), 0.0016f, 0.0008f, 4, tassel, tassel);
    for (int b = 0; b < 7; ++b) {
        const float a = yaw0 + static_cast<float>(b) * 0.8976f;
        const Vector3 from = top + Vector3(0.0f, 0.010f * g.size, 0.0f);
        const Vector3 to = from + Vector3(std::cos(a) * 0.044f * g.size, 0.034f * g.size, std::sin(a) * 0.044f * g.size);
        bent_rod(mb, from, to, Vector3(0.0f, 0.010f * g.size, 0.0f), 0.0011f, 0.0005f, 3, tassel);
    }
    if (!g.fruiting) return;
    // the cobs: a husk that swells and, as it ripens, turns paper pale, with a tuft of silk at the tip
    for (int c = 0; c < 2; ++c) {
        const float f = c == 0 ? 0.46f : 0.30f;
        const float a = yaw0 + 1.57f + static_cast<float>(c) * 2.9f;
        const Vector3 out(std::cos(a), 0.0f, std::sin(a));
        const Vector3 at = top * f + out * 0.005f;
        const Vector3 axis = (out * 0.35f + Vector3(0.0f, 1.0f, 0.0f)).normalized();
        const float cl = (0.030f + 0.095f * g.ripe) * g.size * (c == 0 ? 1.0f : 0.8f);
        const float cr = (0.007f + 0.012f * g.ripe) * g.size;
        Color husk = mix(Color(0.34f, 0.58f, 0.22f), Color(0.72f, 0.68f, 0.40f), smooth(0.7f, 1.0f, g.ripe));
        if (g.stage == Stage::Overripe) husk = mix(husk, Color(0.62f, 0.50f, 0.30f), 0.6f);
        husk = tint(husk, m);
        mb.frustum(at, axis, cl, cr, cr * 0.45f, 8, husk, mix(husk, Color(0.80f, 0.76f, 0.50f), 0.3f), true, true);
        const Color silk = tint(mix(Color(0.86f, 0.90f, 0.66f), Color(0.50f, 0.32f, 0.16f), smooth(0.4f, 1.0f, g.ripe)), m);
        const Vector3 tip = at + axis * cl;
        for (int s = 0; s < 4; ++s) {
            const float sa = static_cast<float>(s) * 1.5708f + a;
            mb.rod(tip, tip + Vector3(std::cos(sa) * 0.010f, 0.018f * g.size, std::sin(sa) * 0.010f), 0.0007f, 0.0003f, 3, silk, silk);
        }
    }
}

// A thick straight stem, big heart-shaped leaves and a head: a round dark disc ringed with yellow petals that faces the light and then,
// once the seeds are heavy, bows over, the petals gone.
void sunflower(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.80f, 0.80f);
    const bool headed = g.flowering || g.fruiting;
    const float h = (0.06f + 0.38f * g.t) * g.size;
    const Color stem = tint(pal.stem, m);
    const float lean_a = rng.range(0.0f, 6.28f);
    const float lean = rng.range(0.0f, 0.06f);
    const float yaw0 = rng.range(0.0f, 6.28f);
    const Vector3 dir(std::cos(lean_a), 0.0f, std::sin(lean_a));
    const Vector3 top = dir * (lean * h) + Vector3(0.0f, h, 0.0f);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), top, 0.0078f, 0.0050f, 7, stem, stem);
    const int n = 5 + static_cast<int>(5.0f * g.t);
    for (int k = 0; k < n; ++k) {
        const float f = 0.10f + 0.70f * static_cast<float>(k) / static_cast<float>(n - 1);
        const float turn = rng.range(-0.2f, 0.2f);
        const float yaw = yaw0 + static_cast<float>(k) * kGolden + turn;
        const float len = (0.050f + 0.060f * g.t) * g.size * (1.15f - 0.55f * f);
        const float pl = len * 0.45f;
        const Vector3 at = top * f;
        const Vector3 tip = at + Vector3(std::cos(yaw) * pl, pl * (0.45f - foliage.droop * 0.3f), std::sin(yaw) * pl);
        mb.rod(at, tip, 0.0020f, 0.0013f, 4, stem, stem);
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f), foliage);
        const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.7f), foliage);
        mb.leaf(tip, yaw, 0.55f - foliage.droop * 0.3f, len, len * 0.85f, 0.55f + foliage.droop, 0.3f, c0, c1, 4);
    }
    if (!headed) return;
    const float tilt = g.fruiting ? 0.15f + 1.3f * g.ripe : 0.15f;
    const float dr = (0.016f + 0.036f * smooth(static_cast<float>(sp.flower_start), static_cast<float>(sp.fruit_start) + 0.10f, look.progress)) * g.size;
    const Vector3 face = (dir * tilt + Vector3(0.0f, 1.0f, 0.0f)).normalized();
    const Vector3 ref = std::fabs(face.y) < 0.9f ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(1.0f, 0.0f, 0.0f);
    const Vector3 u = face.cross(ref).normalized();
    const Vector3 w = face.cross(u).normalized();
    const Vector3 centre = top + face * 0.004f;
    const Color back = tint(Color(0.34f, 0.48f, 0.20f), m);
    const Color disc = tint(mix(Color(0.40f, 0.26f, 0.10f), Color(0.20f, 0.13f, 0.08f), g.ripe), m);
    const Color inner = tint(mix(Color(0.50f, 0.36f, 0.14f), Color(0.62f, 0.52f, 0.34f), g.ripe), m);
    mb.frustum(centre - face * 0.010f, face, 0.010f, dr * 0.5f, dr, 14, back, disc, true, true);
    mb.frustum(centre, face, 0.003f, dr * 0.55f, dr * 0.5f, 12, inner, inner, false, true);
    if (g.ripe < 0.60f) {                       // the ray petals, until the head is heavy
        const Color p0 = tint(Color(0.98f, 0.80f, 0.10f), m), p1 = tint(Color(0.96f, 0.64f, 0.08f), m);
        for (int ring = 0; ring < 2; ++ring) {
            for (int j = 0; j < 14; ++j) {
                const float b = 6.28318f * (static_cast<float>(j) + 0.5f * static_cast<float>(ring)) / 14.0f;
                const Vector3 pd = u * std::cos(b) + w * std::sin(b);
                const float yaw = std::atan2(pd.z, pd.x);
                const float pitch = std::asin(std::clamp(pd.y, -1.0f, 1.0f));
                const float pl = dr * (ring == 0 ? 0.95f : 0.80f);
                mb.leaf(centre + pd * (dr * 0.9f), yaw, pitch, pl, pl * 0.36f, 0.10f, 0.10f, p0, p1, 2);
            }
        }
    }
}

// A single stem with broad triangular "goosefoot" leaves and, once it heads, a dense plume of small seed clusters that turns from green to
// cream, pink or gold.
void quinoa(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.82f, 0.75f);
    const bool headed = g.flowering || g.fruiting;
    const float h = (0.05f + 0.32f * g.t) * g.size;
    const Color stem = tint(pal.stem, m);
    const float lean_a = rng.range(0.0f, 6.28f);
    const float lean = rng.range(0.0f, 0.05f);
    const float yaw0 = rng.range(0.0f, 6.28f);
    const Vector3 top = Vector3(std::cos(lean_a) * lean * h, h, std::sin(lean_a) * lean * h);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), top, 0.0050f, 0.0028f, 6, stem, stem);
    const int n = 8 + static_cast<int>(8.0f * g.t);
    for (int k = 0; k < n; ++k) {
        const float f = 0.08f + 0.84f * static_cast<float>(k) / static_cast<float>(n - 1);
        const float turn = rng.range(-0.2f, 0.2f);
        const float yaw = yaw0 + static_cast<float>(k) * kGolden + turn;
        const float len = (0.036f + 0.046f * g.t) * g.size * (1.15f - 0.65f * f);
        const float pl = len * 0.5f;
        const Vector3 at = top * f;
        const Vector3 tip = at + Vector3(std::cos(yaw) * pl, pl * (0.35f - foliage.droop * 0.25f), std::sin(yaw) * pl);
        mb.rod(at, tip, 0.0014f, 0.0009f, 4, stem, stem);
        const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.15f), foliage);
        const Color c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.75f), foliage);
        mb.leaf(tip, yaw, 0.60f - foliage.droop * 0.3f, len, len * 0.95f, 0.45f + foliage.droop, 0.2f, c0, c1, 3);
    }
    if (!headed) return;
    const float hs = (0.75f + 0.25f * smooth(static_cast<float>(sp.flower_start), 1.0f, look.progress)) * look.scale * m.size;
    const Color green = Color(0.52f, 0.68f, 0.30f);
    const Color cream = Color(0.92f, 0.84f, 0.54f);
    const Color rose = Color(0.86f, 0.42f, 0.40f);
    const Color branch = tint(mix(pal.stem, Color(0.80f, 0.66f, 0.40f), g.ripe), m);
    mb.rod(top, top + Vector3(0.0f, 0.070f * hs, 0.0f), 0.0024f, 0.0014f, 4, branch, branch);
    for (int b = 0; b < 9; ++b) {
        const float u = static_cast<float>(b) / 9.0f;
        const float a = yaw0 + static_cast<float>(b) * kGolden;
        const Vector3 from = top + Vector3(0.0f, 0.070f * hs * u, 0.0f);
        const Vector3 to = from + Vector3(std::cos(a) * 0.030f * hs * (1.1f - u), 0.020f * hs, std::sin(a) * 0.030f * hs * (1.1f - u));
        mb.rod(from, to, 0.0011f, 0.0006f, 3, branch, branch);
        Color cluster = mix(green, b % 3 == 1 ? rose : cream, g.ripe);
        if (g.stage == Stage::Overripe) cluster = mix(cluster, Color(0.66f, 0.50f, 0.28f), 0.5f);
        cluster = tint(cluster, m);
        const float r = 0.0072f * hs;
        mb.ellipsoid(to + Vector3(0.0f, r * 0.6f, 0.0f), Vector3(r, r * 1.2f, r), 6, 4, cluster, mix(cluster, Color(0.30f, 0.36f, 0.14f), 0.25f));
    }
    mb.ellipsoid(top + Vector3(0.0f, 0.078f * hs, 0.0f), Vector3(0.0095f * hs, 0.016f * hs, 0.0095f * hs), 6, 4,
                 tint(mix(green, cream, g.ripe), m), tint(mix(Color(0.34f, 0.46f, 0.20f), Color(0.80f, 0.68f, 0.40f), g.ripe), m));
}

// ---- the legumes -----------------------------------------------------------------------------------------------------------------

// How a pod looks from setting to ripe: green while it fills, then straw to brown as it dries. `dry` is how far it dries by the time it is
// ready, 1 for a pulse that is harvested dry, less for one eaten green.
Color pod_colour(const Grow &g, const Mood &m, const Color &green, const Color &dried, float dry) {
    Color c = mix(green, dried, smooth(0.6f, 1.0f, g.ripe) * dry);
    if (g.stage == Stage::Overripe) c = mix(c, Color(0.46f, 0.34f, 0.20f), 0.55f);
    return tint(c, m);
}

// Lentil: slender stems of many small feathery leaves, tiny pale flowers and small flat pods.
void lentil(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.84f, 0.80f);
    const float height = (0.06f + 0.22f * g.t) * g.size;
    const int nodes = 5 + static_cast<int>(3.0f * g.t);
    const Color stem = tint(pal.stem, m);
    for (int s = 0; s < 4; ++s) {
        const float jitter = rng.range(0.0f, 0.6f);
        const float lean_yaw = static_cast<float>(s) * 1.5708f + jitter;
        const float lean = rng.range(0.20f, 0.45f);
        const float scatter = rng.range(0.8f, 1.0f);
        const float h = height * scatter;
        const Vector3 dir(std::cos(lean_yaw), 0.0f, std::sin(lean_yaw));
        const Vector3 top = dir * (h * lean) + Vector3(0.0f, h, 0.0f);
        bent_rod(mb, Vector3(0.0f, 0.0f, 0.0f), top, dir * (h * 0.06f), 0.0016f, 0.0008f, 4, stem);
        for (int k = 0; k < nodes; ++k) {
            const float f = lerpf(0.20f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
            const Vector3 node = top * f;
            const float turn = rng.range(-0.3f, 0.3f);
            const float yaw = static_cast<float>(k + s * 2) * kGolden + turn;
            const float length = 0.040f * (0.4f + 0.6f * g.t) * g.size * (1.1f - 0.4f * f);
            pinnate_leaf(mb, node, yaw, length, 4, 0.017f * (0.5f + 0.5f * g.t) * g.size, 0.45f, foliage, pal, f, 2);
            if (g.flowering && f > 0.4f) {
                flower(mb, node + Vector3(std::cos(yaw + 0.8f) * 0.008f, 0.006f, std::sin(yaw + 0.8f) * 0.008f), 0.0065f * look.scale,
                       Color(0.82f, 0.80f, 0.96f), Color(0.62f, 0.55f, 0.80f), rng);
            }
            if (g.fruiting && f > 0.35f && k % 2 == 0) {
                const float pl = (0.005f + 0.009f * g.ripe) * g.size;
                const Color pod = pod_colour(g, m, Color(0.58f, 0.74f, 0.36f), Color(0.72f, 0.58f, 0.34f), 1.0f);
                const Vector3 at = node + Vector3(std::cos(yaw + 2.0f) * 0.008f, -0.005f - pl, std::sin(yaw + 2.0f) * 0.008f);
                mb.rod(node, at + Vector3(0.0f, pl, 0.0f), 0.0006f, 0.0006f, 3, stem, stem);
                mb.ellipsoid(at, Vector3(pl * 0.55f, pl, pl * 0.30f), 6, 4, pod, mix(pod, Color(0.25f, 0.2f, 0.1f), 0.2f));
            }
        }
    }
}

// Chickpea: a bushy plant of many small grey-green leaflets, pale flowers and fat inflated pods hanging singly.
void chickpea(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.84f, 0.80f);
    const float height = (0.06f + 0.30f * g.t) * g.size;
    const int nodes = 4 + static_cast<int>(4.0f * g.t);
    const Color stem = tint(pal.stem, m);
    for (int s = 0; s < 4; ++s) {
        const float jitter = rng.range(0.0f, 0.8f);
        const float lean_yaw = static_cast<float>(s) * 1.5708f + jitter;
        const float lean = rng.range(0.15f, 0.40f);
        const float scatter = rng.range(0.75f, 1.0f);
        const float h = height * scatter;
        const Vector3 dir(std::cos(lean_yaw), 0.0f, std::sin(lean_yaw));
        const Vector3 top = dir * (h * lean) + Vector3(0.0f, h, 0.0f);
        bent_rod(mb, Vector3(0.0f, 0.0f, 0.0f), top, dir * (h * 0.05f), 0.0024f, 0.0011f, 4, stem);
        for (int k = 0; k < nodes; ++k) {
            const float f = lerpf(0.25f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
            const Vector3 node = top * f;
            const float turn = rng.range(-0.3f, 0.3f);
            const float yaw = static_cast<float>(k + s * 2) * kGolden + turn;
            const float length = 0.042f * (0.4f + 0.6f * g.t) * g.size * (1.1f - 0.4f * f);
            pinnate_leaf(mb, node, yaw, length, 4, 0.014f * (0.5f + 0.5f * g.t) * g.size, 0.75f, foliage, pal, f, 2);
            if (g.flowering && f > 0.4f) {
                flower(mb, node + Vector3(std::cos(yaw + 0.8f) * 0.008f, 0.006f, std::sin(yaw + 0.8f) * 0.008f), 0.0075f * look.scale,
                       Color(0.94f, 0.92f, 0.98f), Color(0.70f, 0.60f, 0.82f), rng);
            }
            if (g.fruiting && f > 0.35f && k % 2 == 1) {
                const float pr = (0.0040f + 0.0058f * g.ripe) * g.size;
                const Color pod = pod_colour(g, m, Color(0.56f, 0.72f, 0.36f), Color(0.78f, 0.64f, 0.38f), 1.0f);
                const Vector3 at = node + Vector3(std::cos(yaw + 2.0f) * 0.010f, -pr * 1.5f - 0.005f, std::sin(yaw + 2.0f) * 0.010f);
                mb.rod(node, at + Vector3(0.0f, pr * 1.3f, 0.0f), 0.0007f, 0.0007f, 3, stem, stem);
                mb.ellipsoid(at, Vector3(pr * 0.85f, pr * 1.3f, pr * 0.85f), 6, 4, pod, mix(pod, Color(0.25f, 0.2f, 0.1f), 0.2f));
            }
        }
    }
}

// Soybean: one upright stem with broad three-part leaves, small flowers in the leaf joints and short fuzzy pods in clusters. The leaves go
// yellow and drop as the pods ripen.
void soybean(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.76f, 0.95f);
    const float h = (0.06f + 0.28f * g.t) * g.size;
    const int nodes = 6 + static_cast<int>(5.0f * g.t);
    const Color stem = tint(pal.stem, m);
    const float lean_a = rng.range(0.0f, 6.28f);
    const float lean = rng.range(0.0f, 0.05f);
    const float yaw0 = rng.range(0.0f, 6.28f);
    const Vector3 top = Vector3(std::cos(lean_a) * lean * h, h, std::sin(lean_a) * lean * h);
    mb.rod(Vector3(0.0f, 0.0f, 0.0f), top, 0.0044f, 0.0024f, 6, stem, stem);
    for (int k = 0; k < nodes; ++k) {
        const float f = lerpf(0.16f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
        const Vector3 node = top * f;
        const float turn = rng.range(-0.2f, 0.2f);
        const float yaw = yaw0 + static_cast<float>(k) * 2.2f + turn;
        const float petiole = 0.044f * (0.4f + 0.6f * g.t) * g.size * (1.1f - 0.5f * f);
        const float leaflet = 0.058f * (0.4f + 0.6f * g.t) * g.size * (1.1f - 0.45f * f);
        trifoliate(mb, node, yaw, petiole, leaflet, 0.80f, 0.55f, foliage, pal, f, 3);
        trifoliate(mb, node, yaw + 3.14159f, petiole, leaflet, 0.80f, 0.55f, foliage, pal, f, 3);
        if (g.flowering && f > 0.35f) {
            flower(mb, node + Vector3(std::cos(yaw + 1.5f) * 0.008f, 0.004f, std::sin(yaw + 1.5f) * 0.008f), 0.0065f * look.scale,
                   Color(0.94f, 0.90f, 0.98f), Color(0.62f, 0.45f, 0.78f), rng);
        }
        if (g.fruiting && f > 0.30f && k % 2 == 0) {
            const Color pod = pod_colour(g, m, Color(0.40f, 0.56f, 0.24f), Color(0.74f, 0.62f, 0.40f), 1.0f);
            const float pl = (0.012f + 0.030f * g.ripe) * g.size;
            for (int c = 0; c < 3; ++c) {
                const float a = yaw + 1.6f + static_cast<float>(c) * 0.55f;
                const Vector3 out(std::cos(a), 0.0f, std::sin(a));
                const Vector3 from = node + out * 0.004f;
                const Vector3 to = from + out * (pl * 0.55f) + Vector3(0.0f, -pl * 0.8f, 0.0f);
                mb.rod(from, to, 0.0050f, 0.0044f, 5, pod, pod, true);
            }
        }
    }
}

// Common bean: a bush of broad three-part leaves, white flowers and long slim pods that hang down from the stems.
void bean(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.82f, 0.85f);
    const float height = (0.06f + 0.26f * g.t) * g.size;
    const int nodes = 4 + static_cast<int>(4.0f * g.t);
    const Color stem = tint(pal.stem, m);
    for (int s = 0; s < 3; ++s) {
        const float jitter = rng.range(0.0f, 0.8f);
        const float lean_yaw = static_cast<float>(s) * 2.094f + jitter;
        const float lean = rng.range(0.10f, 0.35f);
        const float scatter = rng.range(0.75f, 1.0f);
        const float h = height * scatter;
        const Vector3 dir(std::cos(lean_yaw), 0.0f, std::sin(lean_yaw));
        const Vector3 top = dir * (h * lean) + Vector3(0.0f, h, 0.0f);
        bent_rod(mb, Vector3(0.0f, 0.0f, 0.0f), top, dir * (h * 0.05f), 0.0030f, 0.0016f, 5, stem);
        for (int k = 0; k < nodes; ++k) {
            const float f = lerpf(0.22f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
            const Vector3 node = top * f;
            const float turn = rng.range(-0.25f, 0.25f);
            const float yaw = static_cast<float>(k + s * 2) * kGolden + turn;
            const float petiole = 0.036f * (0.4f + 0.6f * g.t) * g.size * (1.1f - 0.4f * f);
            const float leaflet = 0.050f * (0.4f + 0.6f * g.t) * g.size * (1.1f - 0.4f * f);
            trifoliate(mb, node, yaw, petiole, leaflet, 0.88f, 0.5f, foliage, pal, f, 3);
            if (g.flowering && f > 0.35f) {
                flower(mb, node + Vector3(std::cos(yaw + 1.4f) * 0.008f, 0.005f, std::sin(yaw + 1.4f) * 0.008f), 0.0075f * look.scale,
                       Color(0.97f, 0.95f, 0.96f), Color(0.86f, 0.70f, 0.84f), rng);
            }
            if (g.fruiting && f > 0.25f && k % 2 == 1) {
                const Color pod = pod_colour(g, m, Color(0.26f, 0.52f, 0.16f), Color(0.80f, 0.72f, 0.44f), 0.8f);
                const float pl = (0.015f + 0.085f * g.ripe) * g.size;
                const float a = yaw + 2.0f;
                const Vector3 out(std::cos(a), 0.0f, std::sin(a));
                const Vector3 from = node + out * 0.012f;
                const Vector3 to = from + out * (pl * 0.20f) + Vector3(0.0f, -pl, 0.0f);
                bent_rod(mb, from, to, out * (pl * 0.10f), 0.0036f, 0.0018f, 5, pod);
            }
        }
    }
}

// Pea: climbing vines with leaves of a few round leaflets, curling tendrils, white flowers and plump pods.
void pea(MeshBuilder &mb, const PlantLook &look, const Species &sp, const Palette &pal, const Mood &m, Rng &rng) {
    const Grow g = grow_of(look, sp, m);
    const Mood foliage = aged(m, look, 0.84f, 0.80f);
    const int nodes = 5 + static_cast<int>(5.0f * g.t);
    const Color stem = tint(pal.stem, m);
    for (int s = 0; s < 2; ++s) {
        const float h = (0.06f + 0.40f * g.t) * g.size * (s == 0 ? 1.0f : 0.72f);
        const float lean_a = rng.range(0.0f, 6.28f);
        const float lean = rng.range(0.05f, 0.14f);
        const float yaw0 = rng.range(0.0f, 6.28f);
        const Vector3 lean_dir(std::cos(lean_a), 0.0f, std::sin(lean_a));
        const Vector3 top = lean_dir * (lean * h) + Vector3(0.0f, h, 0.0f);
        bent_rod(mb, Vector3(0.0f, 0.0f, 0.0f), top, lean_dir * (h * 0.04f), 0.0032f, 0.0014f, 5, stem);
        for (int k = 0; k < nodes; ++k) {
            const float f = lerpf(0.15f, 0.97f, static_cast<float>(k) / static_cast<float>(std::max(1, nodes - 1)));
            const Vector3 node = top * f;
            const float turn = rng.range(-0.2f, 0.2f);
            const float yaw = yaw0 + static_cast<float>(k) * 3.14159f + turn;
            const float length = 0.040f * (0.4f + 0.6f * g.t) * g.size;
            pinnate_leaf(mb, node, yaw, length, 2, 0.032f * (0.5f + 0.5f * g.t) * g.size, 0.80f, foliage, pal, f, 3);
            const Color c0 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.2f), foliage), c1 = tint(mix(pal.leaf_base, pal.leaf_tip, 0.6f), foliage);
            mb.leaf(node, yaw + 1.6f, 0.9f, 0.022f * g.size, 0.014f * g.size, 0.3f, 0.2f, c0, c1, 2);        // the stipule
            if (k % 3 == 2) {                                                                               // a tendril
                const Vector3 from = node + Vector3(std::cos(yaw + 1.5f) * 0.004f, 0.004f, std::sin(yaw + 1.5f) * 0.004f);
                const Vector3 to = from + Vector3(std::cos(yaw + 1.5f) * 0.022f, 0.016f * g.size, std::sin(yaw + 1.5f) * 0.022f);
                bent_rod(mb, from, to, Vector3(0.0f, 0.008f, 0.0f), 0.0007f, 0.0003f, 3, stem);
            }
            if (g.flowering && f > 0.4f) {
                flower(mb, node + Vector3(std::cos(yaw + 1.4f) * 0.01f, 0.006f, std::sin(yaw + 1.4f) * 0.01f), 0.0085f * look.scale,
                       Color(0.97f, 0.96f, 0.98f), Color(0.90f, 0.86f, 0.70f), rng);
            }
            if (g.fruiting && f > 0.30f && k % 2 == 0) {
                const Color pod = pod_colour(g, m, Color(0.36f, 0.62f, 0.20f), Color(0.72f, 0.66f, 0.36f), 0.5f);
                const float pl = (0.014f + 0.058f * g.ripe) * g.size;
                const float a = yaw + 2.2f;
                const Vector3 out(std::cos(a), 0.0f, std::sin(a));
                const Vector3 from = node + out * 0.008f;
                const Vector3 to = from + out * (pl * 0.75f) + Vector3(0.0f, -pl * 0.45f, 0.0f);
                bent_rod(mb, from, to, Vector3(0.0f, pl * 0.12f, 0.0f), 0.0058f, 0.0050f, 6, pod);
                mb.ellipsoid(to, Vector3(0.0050f, 0.0050f, 0.0050f), 6, 3, pod, pod);
            }
        }
    }
}

}  // namespace

void build_plant(MeshBuilder &mb, const PlantLook &look) {
    const Species *sp = aevoria::farm::find_species(look.species);
    if (sp == nullptr) return;
    const Stage stage = static_cast<Stage>(look.stage);
    if (stage == Stage::Empty) return;

    Rng rng(look.seed);
    const Palette pal = palette_for(look.species);
    Mood m;
    m.dead = stage == Stage::Dead;
    m.sick = 1.0f - std::clamp(look.health, 0.0f, 1.0f);
    m.droop = m.sick * 0.5f;
    if (m.dead) {
        m.droop = 1.2f;
        m.size = 0.75f;
    }
    if (stage == Stage::Overripe) m.senescence = 0.55f;

    if (look.progress < static_cast<float>(kSeedEnd)) {
        seed_mound(mb, look, m);
        return;
    }
    if (look.progress < static_cast<float>(kSproutEnd)) {
        seed_mound(mb, look, m);   // the seed coat is still there beside the seedling
        sprout(mb, look, pal, m, rng);
        return;
    }
    // The first four crops keep the drawings they always had; every crop after them has a drawing of its own.
    switch (look.species) {
        case 4: lentil(mb, look, *sp, pal, m, rng); return;
        case 5: quinoa(mb, look, *sp, pal, m, rng); return;
        case 6: chickpea(mb, look, *sp, pal, m, rng); return;
        case 7: soybean(mb, look, *sp, pal, m, rng); return;
        case 8: grain(mb, look, *sp, pal, m, rng, kWheat); return;
        case 9: grain(mb, look, *sp, pal, m, rng, kRice); return;
        case 10: maize(mb, look, *sp, pal, m, rng); return;
        case 11: grain(mb, look, *sp, pal, m, rng, kBarley); return;
        case 12: grain(mb, look, *sp, pal, m, rng, kOats); return;
        case 13: bean(mb, look, *sp, pal, m, rng); return;
        case 14: pea(mb, look, *sp, pal, m, rng); return;
        case 15: peanut(mb, look, *sp, pal, m, rng); return;
        case 16: sweet_potato(mb, look, *sp, pal, m, rng); return;
        case 17: sunflower(mb, look, *sp, pal, m, rng); return;
        case 18: carrot(mb, look, *sp, pal, m, rng); return;
        case 19: beet(mb, look, *sp, pal, m, rng); return;
        case 20: onion(mb, look, *sp, pal, m, rng); return;
        case 21: cabbage(mb, look, *sp, pal, m, rng); return;
        case 22: broccoli(mb, look, *sp, pal, m, rng); return;
        case 23: pepper(mb, look, *sp, pal, m, rng); return;
        case 24: cucumber(mb, look, *sp, pal, m, rng); return;
        case 25: zucchini(mb, look, *sp, pal, m, rng); return;
        case 26: spinach(mb, look, *sp, pal, m, rng); return;
        case 27: kale(mb, look, *sp, pal, m, rng); return;
        case 28: strawberry(mb, look, *sp, pal, m, rng); return;
        default: break;
    }
    switch (sp->kind) {
        case Kind::Leafy: lettuce(mb, look, pal, m, rng); break;
        case Kind::Root: radish(mb, look, pal, m, rng); break;
        case Kind::Tuber:
        case Kind::Fruiting:
        case Kind::Stalk:       // a crop added to the table without a drawing of its own is drawn as a bush
        case Kind::Legume: bush(mb, look, *sp, pal, m, rng); break;
    }
}

}  // namespace farm
