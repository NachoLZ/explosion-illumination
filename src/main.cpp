// SPDX-License-Identifier: MIT
// Explosion Illumination: explosions and fires light up their surroundings, by default only in gameplay.
// Reads the title's fire pools and explosion list (build 1.0.2.1) and draws with DRAW_LIGHT_WITH_RANGE.
// It never writes title memory.
#include <pengvin_mod.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace {
constexpr uint32_t BUILD = 0x6af783d4;             // title build these addresses belong to
constexpr uintptr_t EXPLOSIONS = 0x7645500;        // 32 pointers
constexpr uintptr_t FIRES_A = 0xAB83ED0, FIRES_B = 0xAB83F00;  // items, used bits (+8), capacity (+0x20)
constexpr size_t MAX_LIGHTS = 10;

struct Vec { float x, y, z; };
struct Blast { uint64_t id; Vec at; double born; };

struct Fire { Vec at; int count; };
pengvin_config_id_t c_on, c_fire, c_cutscenes, c_power, c_range;
uint64_t n_light, n_cutscene, n_switch, n_loading, n_cam, n_rot, n_closest;
bool known_build;
double test_from = -1;  // when the preview starts
bool resumed;  // first frame after a pause: what had already exploded does not flash
std::vector<Blast> blasts;
// The title's lights are in physical units: 20,000 is barely visible at 5 m, 2,000 is not.
// Much more than this and auto exposure darkens the scene and the flames themselves.
// Colours are linear, measured from the title's own flames.
constexpr float FIRE_POWER = 340, BLAST_POWER = 10000;
const float STRENGTH[] = {0.25f, 0.5f, 1, 2, 4, 8};

double now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
bool good(const Vec &v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) &&
           fabsf(v.x) < 1e5f && fabsf(v.y) < 1e5f && fabsf(v.z) < 1e4f && (v.x != 0 || v.y != 0);
}
float dist2(const Vec &a, const Vec &b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}
template <class T> bool read(uintptr_t at, T *out, size_t n = 1) {
    return at > 0xFFFF && at < 0x7FFFFFFF0000 && pengvin::host->memory.read(at, reinterpret_cast<uint8_t *>(out), sizeof(T) * n);
}
uint64_t xy(const Vec &v) { return pengvin::cell(v.x) | pengvin::cell(v.y) << 32; }

// No answer counts as true: when in doubt, draw nothing.
bool flag(uint64_t hash) {
    uint64_t out[4]{};
    return !pengvin::invoke(hash, {}, out) || (out[0] & 0xFF);
}
// The title's lights of this frame, 0x3D0 bytes each: position, range +0x40, intensity +0x44, flags +0x7C.
constexpr uintptr_t LIGHTS = 0x6B52050, LIGHT_COUNT = 0x88CD814;
constexpr uint32_t NO_SMOKE = 1u << 23;  // light surfaces only: in smoke the light itself shows as a glowing ball
// Sets the flag on the light just added, and only if that entry is certainly ours.
bool hide_source(const Vec &p, float range, float power, int32_t before) {
    int32_t count = 0;
    uint64_t list = 0;
    if (before < 0 || !read(pengvin::host->title_base + LIGHT_COUNT, &count) || count != before + 1 || count > 0x180 ||
        !read(pengvin::host->title_base + LIGHTS, &list))
        return false;
    list += uint64_t(before) * 0x3D0;
    Vec at;
    float r = 0, i = 0;
    uint32_t flags = 0;
    if (!read(list, &at) || !read(list + 0x40, &r) || !read(list + 0x44, &i) || !read(list + 0x7C, &flags) ||
        dist2(at, p) > 0.01f || r != range || i != power || !(flags & 0x10))
        return false;
    flags |= NO_SMOKE;
    return pengvin::host->memory.write(list + 0x7C, reinterpret_cast<const uint8_t *>(&flags), sizeof flags);
}
void add_light(const Vec &p, int r, int g, int b, float range, float power, bool smoke) {
    uint64_t out[4]{};
    int32_t before = -1;
    if (known_build && !smoke) read(pengvin::host->title_base + LIGHT_COUNT, &before);
    pengvin::invoke(n_light, {xy(p), pengvin::cell(p.z), uint64_t(r), uint64_t(g), uint64_t(b),
                              pengvin::cell(range), pengvin::cell(power)}, out);
    if (smoke) return;
    const bool hidden = hide_source(p, range, power, before);
    static int logged = 0;
    if (logged < 3) ++logged, pengvin::log(hidden ? "light added, smoke flag set" : "light added, smoke flag NOT set");
}
// Most of the light skips smoke. A fainter one, under the ground so that it is never seen, tints it from below.
constexpr float SMOKE_SHARE = 0.2f, SMOKE_DEPTH = 2;
void light(const Vec &p, int r, int g, int b, float range, float power) {
    add_light(p, r, g, b, range, power * (1 - SMOKE_SHARE), false);
    add_light({p.x, p.y, p.z - SMOKE_DEPTH}, r, g, b, range, power * SMOKE_SHARE, true);
}

// A title pool: one bit per used slot, items back to back.
void read_pool(uintptr_t pool, size_t stride, bool has_flag, std::vector<Vec> &out) {
    uint64_t data = 0, bits = 0, capacity = 0;
    if (!read(pool, &data) || !read(pool + 8, &bits) || !read(pool + 0x20, &capacity)) return;
    capacity = std::min<uint64_t>(capacity & 0xFFFFFFFF, 4096);
    for (size_t word = 0; word * 32 < capacity && out.size() < 512; ++word) {
        uint32_t used = 0;
        if (!read(bits + word * 4, &used)) return;
        for (; used; used &= used - 1) {
            uintptr_t item = data + (word * 32 + __builtin_ctz(used)) * stride;
            uint8_t active = 1;
            Vec at;
            if (has_flag && (!read(item + 0x124, &active) || !(active & 1))) continue;
            if (read(item + 0x20, &at) && good(at)) out.push_back(at);
        }
    }
}

std::vector<Fire> find_fires(const Vec &cam, float reach) {
    std::vector<Vec> all;
    if (known_build) {
        uintptr_t base = pengvin::host->title_base;
        read_pool(base + FIRES_A, 0x250, true, all);
        read_pool(base + FIRES_B, 0x130, false, all);
    } else {  // unknown build: only the closest fire, through the native
        alignas(16) float at[4]{};
        uint64_t out[4]{};
        if (pengvin::invoke(n_closest, {reinterpret_cast<uint64_t>(at), xy(cam), pengvin::cell(cam.z)}, out) &&
            (out[0] & 0xFF) && good({at[0], at[1], at[2]}))
            all.push_back({at[0], at[1], at[2]});
    }
    // Flames within 3 m share one light.
    std::vector<Fire> groups;
    for (const Vec &p : all) {
        if (dist2(p, cam) > reach * reach) continue;
        bool joined = false;
        for (Fire &g : groups)
            if (dist2(g.at, p) < 9) {
                float k = 1.f / ++g.count;
                g.at = {g.at.x + (p.x - g.at.x) * k, g.at.y + (p.y - g.at.y) * k, g.at.z + (p.z - g.at.z) * k};
                joined = true;
                break;
            }
        if (!joined) groups.push_back({p, 1});
    }
    std::sort(groups.begin(), groups.end(),
              [&](const Fire &a, const Fire &b) { return dist2(a.at, cam) < dist2(b.at, cam); });
    return groups;
}

void find_blasts(const Vec &cam, float reach, double t) {
    uint64_t slots[32]{};
    if (!known_build || !read(pengvin::host->title_base + EXPLOSIONS, slots, 32)) return;
    for (uint64_t id : slots) {
        int32_t type = 0, delay = 0;
        Vec at;
        if (!id || !read(id, &type) || !read(id + 0x111C, &delay) || delay != 0 || !read(id + 0x60, &at) || !good(at))
            continue;
        if (type == 57) continue;  // a broken street light: sparks, no fire
        bool seen = false;
        for (Blast &b : blasts) seen |= b.id == id && dist2(b.at, at) < 4;
        if (seen || dist2(at, cam) > reach * reach) continue;
        blasts.push_back({id, at, resumed ? t - 10 : t});
        if (resumed) continue;
        char line[128];
        snprintf(line, sizeof line, "explosion type %d at %.1f %.1f %.1f", type, at.x, at.y, at.z);
        pengvin::log(line);
    }
    // Forgotten once its flash is over and the title has freed the slot.
    blasts.erase(std::remove_if(blasts.begin(), blasts.end(), [&](const Blast &b) {
        return t - b.born > 3 && std::find(slots, slots + 32, b.id) == slots + 32;
    }), blasts.end());
}

// age: seconds since the explosion. False once its flash is over.
bool blast_light(const Vec &at, float age, float strength) {
    if (age > 2.5f) return false;
    float fade = age < 0.12f ? 1 : expf(-(age - 0.12f) / 0.45f);
    light({at.x, at.y, at.z + 0.6f}, 255, int(68 + 24 * fade), int(20 + 8 * fade), 28, BLAST_POWER * strength * fade);
    return true;
}
// A fire's power: next to nothing for the one to three flames of a burning engine, FIRE_POWER for
// the 18 or so of a whole car. It follows the flames over about a second, so that it never jumps.
float fire_power(const Fire &fire, double t) {
    struct Known { Vec at; double seen; float power; };
    static std::vector<Known> known;
    known.erase(std::remove_if(known.begin(), known.end(), [&](const Known &k) { return t - k.seen > 1; }), known.end());
    const float target = FIRE_POWER * powf(float(std::min(fire.count, 18)) / 18, 1.6f);
    for (Known &k : known)
        if (dist2(k.at, fire.at) < 16) {
            k.power += (target - k.power) * (1 - expf(-float(t - k.seen)));
            k.at = fire.at, k.seen = t;
            return k.power;
        }
    if (known.size() < 64) known.push_back({fire.at, t, 0});
    return 0;
}
// High enough not to burn a white spot into the ground.
void fire_light(const Vec &at, float power, double t, float strength) {
    float seed = at.x * 1.7f + at.y * 2.3f, s = float(fmod(t, 1000));
    float flicker = 1 + 0.10f * sinf(s * 11 + seed) + 0.07f * sinf(s * 23.7f + seed * 2);
    light({at.x, at.y, at.z + 1.2f}, 255, 70, 21, 3 + 9 * sqrtf(power / FIRE_POWER), power * strength * flicker);
}
// An explosion's light, six metres ahead of the camera.
size_t preview(double t, const Vec &cam, float strength) {
    static Vec at;
    static bool placed = false;
    const float age = float(t - test_from);
    if (test_from < 0 || age < 0) { placed = false; return 0; }
    if (age > 3) { test_from = -1; return 0; }
    if (!placed) {
        uint64_t out[4]{};
        Vec rot{};
        at = cam;
        if (pengvin::invoke(n_rot, {2}, out)) memcpy(&rot, out, sizeof rot);
        if (std::isfinite(rot.z)) at.x -= 6 * sinf(rot.z * 0.0174533f), at.y += 6 * cosf(rot.z * 0.0174533f);
        at.z -= 1;
        placed = true;
        pengvin::notify("Explosion Illumination  /  Preview", 3000);
    }
    return blast_light(at, age, strength);
}

uint32_t update() {
    const auto &cfg = pengvin::host->config;
    const double t = now();
    if (!cfg.get_bool(cfg.ctx, c_on)) { blasts.clear(); resumed = true; return 250; }
    if ((!cfg.get_bool(cfg.ctx, c_cutscenes) && flag(n_cutscene)) || flag(n_switch) || flag(n_loading)) { blasts.clear(); resumed = true; return 0; }
    uint64_t out[4]{};
    if (!pengvin::invoke(n_cam, {}, out)) return 0;
    Vec cam;
    memcpy(&cam, out, sizeof cam);
    if (!good(cam)) return 0;

    const float reach = float(cfg.get_float(cfg.ctx, c_range));
    const float strength = STRENGTH[std::min<uint32_t>(cfg.get_choice(cfg.ctx, c_power), 5)];
    size_t used = 0;
    int flames = 0;
    used += preview(t, cam, strength);
    find_blasts(cam, reach, t);
    for (const Blast &b : blasts)
        if (used < MAX_LIGHTS && blast_light(b.at, float(t - b.born), strength)) ++used;
    if (cfg.get_bool(cfg.ctx, c_fire))
        for (const Fire &f : find_fires(cam, reach)) {
            if (used >= MAX_LIGHTS) break;
            const float power = fire_power(f, t);
            if (power <= 0) continue;
            fire_light(f.at, power, t, strength);
            flames = std::max(flames, f.count);
            ++used;
        }
    resumed = false;
    static double next_log = 0;
    if (used && t > next_log) {
        next_log = t + 2;
        char line[128];
        snprintf(line, sizeof line, "lights: %zu, flames: %d (intensity x%g)", used, flames, strength);
        pengvin::log(line);
    }
    return 0;
}

void on_test(uintptr_t, pengvin_config_id_t) { test_from = now() + 4; }
}  // namespace

// Called by pengvin_mod_entry in lib.rs, which Cargo exports from the library.
extern "C" bool explosion_illumination_entry(const pengvin_host_api_t *host, pengvin_mod_callbacks_t *callbacks) {
    if (!pengvin::start_tick(host, callbacks, update)) return false;
    using pengvin::native;
    using pengvin::utf8;
    n_light = native("GRAPHICS::DRAW_LIGHT_WITH_RANGE");
    n_cutscene = native("ANIMSCENE::_IS_CUTSCENE_PLAYING");
    n_switch = native("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS");
    n_loading = native("DLC::GET_IS_LOADING_SCREEN_ACTIVE");
    n_closest = native("FIRE::GET_CLOSEST_FIRE_POS");
    n_cam = native("CAMERA::GET_FINAL_RENDERED_CAM_COORD");
    n_rot = native("CAMERA::GET_FINAL_RENDERED_CAM_ROT");
    known_build = host->title_timestamp == BUILD;
    if (!n_light || !n_cutscene || !n_switch || !n_loading || !n_cam) {
        pengvin::log("this build of the title lacks functions the mod needs; not starting");
        return false;
    }
    const auto &c = host->config;
    c_on = c.register_bool(c.ctx, utf8("enabled"), utf8("Explosion Illumination"), utf8("Explosions and fire light up their surroundings."), true, nullptr, 0);
    c_fire = c.register_bool(c.ctx, utf8("fires"), utf8("Fires"), utf8("A faint flicker around burning things."), true, nullptr, 0);
    c_cutscenes = c.register_bool(c.ctx, utf8("cutscenes"), utf8("Also in cutscenes"), utf8("Keep the light on during cutscenes too. Off by default: it can change how scenes were lit."), false, nullptr, 0);
    const pengvin_utf8_t levels[] = {utf8("x0.25"), utf8("x0.5"), utf8("x1"), utf8("x2"), utf8("x4"), utf8("x8")};
    c_power = c.register_choice(c.ctx, utf8("strength"), utf8("Intensity"), utf8("Raise it if the light is hard to see, lower it if the picture is blown out."), levels, 6, 2, nullptr, 0);
    c_range = c.register_float(c.ctx, utf8("max_distance"), utf8("Max distance"), utf8("Metres from the camera."), 120, 30, 300, 10, nullptr, 0);
    c.register_button(c.ctx, utf8("test_light"), utf8("Test light"), utf8("Go back to the title within 4 seconds: an explosion's light ahead of you."), on_test, 0);
    pengvin::log(known_build ? "ready" : "unknown title build: only the closest fire is lit, no explosions");
    return true;
}
