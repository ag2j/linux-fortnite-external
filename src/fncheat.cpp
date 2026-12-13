// SPDX-License-Identifier: MIT
// external esp/aimbot for fortnite on proton. reads via pagemap + kcore.
#include <cstdio>
#include <cfloat>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <thread>
#include <chrono>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <system_error>
#include <unordered_map>
#include <cwchar>

#include "mem.h"
#include "input.h"
#include "arial_font.h"
#include <pwd.h>

#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_opengl3.h"

#define GLFW_EXPOSE_NATIVE_X11
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>
#include <X11/extensions/shape.h>

namespace off {
    constexpr uint64_t GNamesRVA  = 0x1BC84D18;
    constexpr uint64_t GEngineRVA = 0x1BDD1CC8;
    constexpr uint64_t GWorldRVA  = 0x1BDD0240;   // encoded, see world()
    constexpr uint64_t FNamePool_Blocks = 0x10;

    constexpr uint64_t UObject_ClassPrivate = 0x20;
    constexpr uint64_t UObject_NamePrivate  = 0x18;
    constexpr uint64_t UStruct_SuperStruct  = 0x40;

    constexpr uint64_t UEngine_GameViewport      = 0xB70;
    constexpr uint64_t UGameViewportClient_World = 0x78;

    constexpr uint64_t UWorld_PersistentLevel    = 0x40;
    constexpr uint64_t UWorld_Levels             = 0x1E8;
    constexpr uint64_t UWorld_OwningGameInstance = 0x248;
    constexpr uint64_t UWorld_GameState          = 0x1D0;
    constexpr uint64_t UWorld_Seconds            = 0x198;  // double
    constexpr uint64_t UWorld_ServerWorldTime    = 0x2B0;
    constexpr uint64_t ULevel_Actors             = 0xA0;
    constexpr uint64_t UGameInstance_LocalPlayers = 0x38;
    constexpr uint64_t ULocalPlayer_PlayerController = 0x30;

    constexpr uint64_t AGameState_PlayerArray = 0x290;

    constexpr uint64_t APlayerController_PlayerState = 0x280;
    constexpr uint64_t APlayerController_AcknowledgedPawn = 0x320;
    constexpr uint64_t APlayerController_PlayerCameraManager = 0x330;
    constexpr uint64_t APlayerController_NetConnection    = 0x4B0;
    constexpr uint64_t APlayerController_RotationInput    = 0x4B8;
    constexpr uint64_t APlayerController_FovMultiplier    = 0x37C;

    constexpr uint64_t AFortPC_TargetedFortPawn    = 0x17B8;
    constexpr uint64_t AFortPC_LocationUnderReticle = 0x2280;
    constexpr uint64_t AFortPC_PlayerAimOffset      = 0x2410;
    constexpr uint64_t AFortPC_WeaponRecoilOffset   = 0x2428;
    constexpr uint64_t AFortPC_WeaponOffsetCorrection = 0x2440;

    constexpr uint64_t APlayerCameraManager_CameraCache = 0x15A0;
    constexpr uint64_t APlayerCameraManager_DefaultFOV  = 0x28C;
    constexpr uint64_t APlayerCameraManager_LockedFOV   = 0x290;
    constexpr uint64_t POV_Location   = 0x15B0;
    constexpr uint64_t POV_Rotation   = 0x15C8;   // degrees
    constexpr uint64_t POV_FOV        = 0x15E0;

    constexpr uint64_t UWorld_CachedViewLocation = 0x178;
    constexpr uint64_t UWorld_CachedViewMatrix   = 0x188;

    constexpr uint64_t AActor_RootComponent = 0x1B0;
    constexpr uint64_t AActor_ClassPrivate  = 0x20;

    constexpr uint64_t ABuildingContainer_HighestRarity  = 0xD30;  // u8
    constexpr uint64_t ABuildingContainer_SearchedFlags  = 0xD32;  // u8 bitfield
    constexpr uint64_t ABuildingContainer_SpawnSourceOverride = 0xBC8;
    constexpr uint64_t ABuildingContainer_SearchText     = 0xD90;
    constexpr uint64_t ABuildingContainer_ChosenRandomUpgrade = 0xC14;
    constexpr uint8_t  ABuildingContainer_SearchedBit    = 4;

    constexpr uint64_t ACharacter_Mesh = 0x2F8;
    constexpr uint64_t USceneComponent_ComponentToWorld = 0x1E0;
    constexpr uint64_t USkinnedMesh_BoneSpaceTransforms  = 0x660;
    constexpr uint64_t USkinnedMesh_ComponentSpaceTransforms = 0x670;
    constexpr uint64_t USkinnedMesh_LastRenderTime = 0x328;  // float

    constexpr uint64_t APawn_PlayerState = 0x298;
    constexpr uint64_t APawn_CurrentWeapon = 0x9F8;
    constexpr uint64_t APawn_bIsDying = 0x738;
    constexpr uint64_t APawn_bIsDBNO  = 0x8A8;

    constexpr uint64_t APS_TeamIndex       = 0x1001;
    constexpr uint64_t APS_bIsABot         = 0x282;   // bit 0x08
    constexpr uint64_t APS_bIsSpectator    = 0x282;   // bit 0x02
    constexpr uint64_t APS_StartTime       = 0x284;
    constexpr uint64_t APS_UniqueID        = 0x288;
    constexpr uint64_t APS_KillScore       = 0x1018;
    constexpr uint64_t APS_PlayerRole      = 0x394;
    constexpr uint64_t APS_Platform        = 0x408;
    constexpr uint64_t APS_bIsCrouched     = 0x440;
    constexpr uint64_t APS_PlayerOSSName   = 0x9A8;   // FName
    constexpr uint64_t APS_TrustedPlatformType = 0x9AC; // u8 ETrustedPlatformType
    constexpr uint64_t APS_AnalyticsPlatform = 0x9B0;
    constexpr uint64_t APS_HabaneroComponent = 0x9A0;
    constexpr uint64_t APS_PlayerName      = 0xA70;
    constexpr uint64_t APS_PlayerNamePriv  = 0x310;
    constexpr uint64_t APS_PawnPrivate     = 0x2F0;

    constexpr uint64_t AFortGameStateAthena_SpectatorArray = 0x1890;
    constexpr uint64_t AFortGameStateAthena_PartyMemberSpectatorArray = 0x18A0;
    constexpr uint64_t APlayerController_SpectatorPawn = 0x660;

    constexpr uint64_t AFortWeapon_WeaponData        = 0x698;
    constexpr uint64_t AFortWeapon_AmmoCount         = 0x1228;
    constexpr uint64_t AFortWeapon_bIsReloading      = 0x3C9;
    constexpr uint64_t AFortWeapon_LastFireTime      = 0x1124;
    constexpr uint64_t AFortWeapon_LastFireTimeVerified = 0x112C;
    constexpr uint64_t AFortPawn_LastDamagedTime     = 0xE84;
    constexpr uint64_t AFortWeapon_ProjectileSpeed   = 0x2728;
    constexpr uint64_t AFortWeapon_ProjectileGravity = 0x2448;
    constexpr uint64_t UItemDefinition_ItemName      = 0x38;

    constexpr uint64_t AFortPickup_PrimaryPickupItemEntry = 0x370;
    constexpr uint64_t FItemEntry_ItemDefinition          = 0x10;
    constexpr uint64_t FItemEntry_ItemDataList            = 0x28;
    constexpr uint64_t UFortItemDefinition_DataList       = 0x68;
    constexpr uint64_t UFortWeaponItemDefinition_DisplayTier = 0x296;
    constexpr uint64_t AFortPickup_PickupFlags            = 0x294;
    constexpr uint64_t AFortPickup_PickupExtendedFlags    = 0x295;
    constexpr uint64_t AFortPickup_PickupLocationData     = 0x418;
}

// bone ids
namespace bones {
    constexpr int Neck = 66, ArmL = 9, ElbowL = 10, HandL = 11;
    constexpr int ArmR = 38, ElbowR = 39, HandR = 40, Pelvis = 2;
    constexpr int ThighL = 71, CalfL = 72, ThighR = 78, CalfR = 79;
    constexpr int FootL = 75, FootR = 82, Root = 0, Head = 68, HeadCircle = 67;
    constexpr int Count = 17;
    static const int order[17] = {
        Neck, ArmL, ElbowL, HandL, ArmR, ElbowR, HandR,
        Pelvis, ThighL, CalfL, ThighR, CalfR, FootL, FootR,
        Root, Head, HeadCircle
    };
}

struct Vec3 { double x, y, z; };
struct Vec2 { float x, y; };
struct Quat { double x, y, z, w; };

static inline Vec3 qrot(const Quat &q, const Vec3 &v) {
    double tx = 2.0 * (q.y * v.z - q.z * v.y);
    double ty = 2.0 * (q.z * v.x - q.x * v.z);
    double tz = 2.0 * (q.x * v.y - q.y * v.x);
    Vec3 r;
    r.x = v.x + q.w * tx + (q.y * tz - q.z * ty);
    r.y = v.y + q.w * ty + (q.z * tx - q.x * tz);
    r.z = v.z + q.w * tz + (q.x * ty - q.y * tx);
    return r;
}

// FTransform: quat @0, translation @0x20, scale @0x40.
struct Transform { Quat q; Vec3 t; Vec3 s; };
static inline Transform read_transform(Mem *m, uint64_t addr) {
    Transform tr{};
    tr.q.x = rd<double>(m, addr + 0x00);
    tr.q.y = rd<double>(m, addr + 0x08);
    tr.q.z = rd<double>(m, addr + 0x10);
    tr.q.w = rd<double>(m, addr + 0x18);
    tr.t.x = rd<double>(m, addr + 0x20);
    tr.t.y = rd<double>(m, addr + 0x28);
    tr.t.z = rd<double>(m, addr + 0x30);
    tr.s.x = rd<double>(m, addr + 0x40);
    tr.s.y = rd<double>(m, addr + 0x48);
    tr.s.z = rd<double>(m, addr + 0x50);
    return tr;
}
static inline Vec3 transform_pos(const Transform &tr, const Vec3 &v) {
    Vec3 sv{ v.x * tr.s.x, v.y * tr.s.y, v.z * tr.s.z };
    Vec3 r = qrot(tr.q, sv);
    return { r.x + tr.t.x, r.y + tr.t.y, r.z + tr.t.z };
}

struct Camera {
    Vec3 loc;
    double pitch, yaw, roll;
    float fov;
    Vec3 fwd{}, right{}, up{};
    bool haveBasis = false;
};

static inline bool world_to_screen(const Vec3 &w, const Camera &c, int W, int H, Vec2 &out) {
    const double D2R = 3.14159265358979323846 / 180.0;
    Vec3 fwd, right, up;
    if (c.haveBasis) {
        fwd = c.fwd; right = c.right; up = c.up;
    } else {
        double P = c.pitch * D2R, Y = c.yaw * D2R;
        fwd = { cos(P) * cos(Y), cos(P) * sin(Y), sin(P) };
        right = { -sin(Y), cos(Y), 0.0 };
        // forward x right; right x forward points down
        up = { fwd.y * right.z - fwd.z * right.y,
               fwd.z * right.x - fwd.x * right.z,
               fwd.x * right.y - fwd.y * right.x };
    }
    Vec3 d{ w.x - c.loc.x, w.y - c.loc.y, w.z - c.loc.z };
    double depth = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
    if (depth <= 1.0) return false;
    double half = tan(c.fov * 0.5 * D2R);
    if (half < 1e-6) return false;
    double sx = (W * 0.5) + (d.x * right.x + d.y * right.y + d.z * right.z) * (W * 0.5) / (depth * half);
    double sy = (H * 0.5) - (d.x * up.x + d.y * up.y + d.z * up.z) * (W * 0.5) / (depth * half);
    if (!std::isfinite(sx) || !std::isfinite(sy) || fabs(sx) > 1e6 || fabs(sy) > 1e6) return false;
    out.x = (float)sx; out.y = (float)sy;
    return true;
}

static inline uint32_t fname_decrypt_index(uint32_t raw) {
    if (!raw) return 0;
    uint32_t v = raw * 0x6caa3117u + 0x84f10bdbu;
    return v ? v : 0x84f10bdbu;
}
static inline uint32_t fname_decrypt_number(uint32_t raw) {
    return raw * 0x6caa3117u + 0x5e8dc568u;
}
static inline uint32_t fname_key_step(uint32_t s) {
    uint32_t t = s * 0x1f6du + 0x37c4a2u;
    uint32_t r = t ^ (t >> 10);
    uint32_t q = s ^ ((s << 26) | (s >> 6));
    return r + q;
}
static std::string fname_decode(Mem *m, uint32_t cmp, uint32_t number = 0) {
    uint64_t names = m->base + off::GNamesRVA;
    uint32_t index = fname_decrypt_index(cmp);
    for (int hop = 0; index && hop < 8; hop++) {
        uint64_t chunk = rd64(m, names + off::FNamePool_Blocks +
                              (uint64_t)(index >> 16) * 8);
        if (!ptr_ok(m, chunk)) return {};
        uint64_t e = chunk + (uint64_t)(uint16_t)index * 2;
        uint16_t hdr = rd<uint16_t>(m, e);
        if (((hdr >> 1) & 0x3FFu) == 0x2ADu) {
            index = fname_decrypt_index(rd<uint32_t>(m, e + 6));
            continue;
        }
        uint32_t len = ((uint32_t)(hdr >> 1) & 0x3FFu) ^ 0x2ADu;
        bool wide = (hdr & 1u) != 0;
        if (!len || len > 1024u) return {};
        uint32_t bytes = wide ? len * 2u : len;
        std::vector<uint8_t> src(bytes), out(bytes);
        if (mem_rd(m, e + 2, src.data(), bytes) != (ssize_t)bytes) return {};
        uint32_t st = len;
        st = fname_key_step(st);
        st = fname_key_step(st);
        for (uint32_t i = 0; i < bytes; i++) {
            uint32_t v = (src[i] - (st & 0xFFu)) & 0xFFu;
            v = (v * 0x15u) & 0xFFu;
            out[bytes - 1u - i] = (uint8_t)v;
            st = fname_key_step(st);
        }
        std::string s;
        s.reserve(len);
        for (uint32_t i = 0; i < len; i++)
            s.push_back((char)out[wide ? i * 2u : i]);
        auto z = s.find('\0');
        if (z != std::string::npos) s.erase(z);
        uint32_t n = fname_decrypt_number(number);
        if (n > 0) { s += '_'; s += std::to_string(n - 1); }
        return s;
    }
    return {};
}
static std::string object_name(Mem *m, uint64_t obj) {
    if (!ptr_ok(m, obj)) return {};
    return fname_decode(m, rd<uint32_t>(m, obj + off::UObject_NamePrivate),
                        rd<uint32_t>(m, obj + off::UObject_NamePrivate + 4));
}

static inline uint64_t resolve_world(Mem *m) {
    uint64_t engSlot = m->base + off::GEngineRVA;
    uint64_t eng = rd64(m, engSlot);
    if (ptr_ok(m, eng)) {
        uint64_t gvp = rd64(m, eng + off::UEngine_GameViewport);
        if (ptr_ok(m, gvp)) {
            uint64_t world = rd64(m, gvp + off::UGameViewportClient_World);
            if (ptr_ok(m, world)) return world;
        }
    }
    // encoded GWorld* fallback (decryptions/uworld.cpp)
    uint64_t enc = rd64(m, m->base + off::GWorldRVA);
    uint64_t dec = enc * 0xa1ead673b74b067full + 0xa336886803746e49ull;
    if (ptr_ok(m, dec)) return dec;
    return 0;
}

enum ActorKind { AK_Other = 0, AK_Pawn = 1, AK_Container = 2 };

static std::unordered_map<uint64_t, int> g_akCache;
static std::unordered_map<uint64_t, std::string> g_clsNameCache;
static inline void actor_kind_reset() {
    g_akCache.clear();
    g_clsNameCache.clear();
}

static const std::string &class_name(Mem *m, uint64_t cls) {
    auto it = g_clsNameCache.find(cls);
    if (it != g_clsNameCache.end()) return it->second;
    if (g_clsNameCache.size() > 20000) g_clsNameCache.clear();
    return g_clsNameCache.emplace(cls, object_name(m, cls)).first->second;
}

static inline int actor_kind(Mem *m, uint64_t cls) {
    auto it = g_akCache.find(cls);
    if (it != g_akCache.end()) return it->second;

    int kind = AK_Other;
    uint64_t c = cls;
    for (int i = 0; i < 32 && ptr_ok(m, c); i++) {
        std::string n = class_name(m, c);
        std::string l;
        l.reserve(n.size());
        for (char ch : n) l.push_back((char)std::tolower((unsigned char)ch));
        if (l.find("playerpawn") != std::string::npos) { kind = AK_Pawn; break; }
        if (l.find("buildingcontainer") != std::string::npos) { kind = AK_Container; break; }
        if (l.empty() || l == "object") break;
        c = rd64(m, c + off::UStruct_SuperStruct);
    }
    if (g_akCache.size() > 20000) g_akCache.clear();
    g_akCache.emplace(cls, kind);
    return kind;
}

struct Entity {
    uint64_t pawn = 0;
    uint64_t playerState = 0;
    std::string name;
    std::string platform;      // "PC", "PS5", "XBOX", ... empty if unknown
    int platformId = 0;        // Platform enum, used for the label color
    int team = 0;
    bool isBot = false;
    bool isSpectator = false;  // bIsSpectator, we don't want them in the player list
    Vec3 bones[bones::Count];
    bool bonesValid = false;
    Vec3 worldPos{};
    double distance = 0;
    bool visible = false;   // mesh rendered in the last 60ms
    bool dying   = false;   // bIsDying, corpse not cleaned up yet
};

// Decode a UE FString (TArray<UTF-16 TCHAR>: data ptr, Num, Max) with sanity
// checks on the pointer, the length fields and every character. Without those
// checks a stale offset happily turns arbitrary memory into "random letters".
static bool decode_fstring(Mem *m, uint64_t fieldAddr, std::string &out) {
    uint64_t data = rd64(m, fieldAddr);
    int32_t  num  = rd<int32_t>(m, fieldAddr + 0x8);
    int32_t  cap  = rd<int32_t>(m, fieldAddr + 0xC);

    if (!ptr_ok(m, data)) return false;
    if (num <= 0 || num > 64) return false;       // sane display-name length
    if (cap < num || cap > 4096) return false;    // TArray Num/Max invariant

    uint16_t buf[66] = {};
    int n = num > 64 ? 64 : num;
    if (mem_rd(m, data, buf, (size_t)n * 2) <= 0) return false;

    std::string s;
    for (int k = 0; k < n && buf[k]; k++) {
        uint32_t c = buf[k];
        if (c == 0) break;
        if (c < 0x20 || c == 0x7F) return false;             // control chars
        if (c >= 0xD800 && c <= 0xDBFF) {                    // surrogate pair
            uint32_t lo = (k + 1 < n) ? buf[k + 1] : 0;
            if (lo < 0xDC00 || lo > 0xDFFF) return false;
            c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
            k++;
        } else if (c >= 0xDC00 && c <= 0xDFFF) {
            return false;                                    // lone low surrogate
        }
        if (c < 0x80) s.push_back((char)c);
        else if (c < 0x800) { s.push_back((char)(0xC0 | (c >> 6))); s.push_back((char)(0x80 | (c & 0x3F))); }
        else if (c < 0x10000) { s.push_back((char)(0xE0 | (c >> 12))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
        else { s.push_back((char)(0xF0 | (c >> 18))); s.push_back((char)(0x80 | ((c >> 12) & 0x3F))); s.push_back((char)(0x80 | ((c >> 6) & 0x3F))); s.push_back((char)(0x80 | (c & 0x3F))); }
    }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    if (s.empty()) return false;
    out.swap(s);
    return true;
}

// Cheap plausibility gate for player names: no engine/class strings, no
// digits-only junk, at least one letter, printable text only.
static bool plausible_name(const std::string &s) {
    if (s.size() < 2 || s.size() > 32) return false;
    if (s.front() == ' ' || s.back() == ' ') return false;
    bool hasAlpha = false;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c == 0x7F) return false;
        if (c < 0x80) {
            if (c >= 'A' && c <= 'Z') hasAlpha = true;
            if (c >= 'a' && c <= 'z') hasAlpha = true;
        } else {
            // allow UTF-8 continuation/lead bytes (non-latin display names)
            if (c < 0xA0 && c != 0xC2 && c != 0xC3) return false;
            hasAlpha = true;
        }
    }
    if (!hasAlpha) return false;
    if (s.find("Default_") == 0 || s.find('/') != std::string::npos) return false;
    static const char *bad[] = { "None", "True", "False", "Null", "NULL",
                                 "PlayerState", "Pawn", "Item", "Server" };
    for (const char *b : bad)
        if (s == b) return false;
    return true;
}

// --- player name -----------------------------------------------------------
// PlayerNamePrivate / PlayerName are stored obfuscated: an FString whose code
// units were wrapped with a per-string keystream before replication. The key
// seed is derived from Num (the terminator is included in Num, not in the
// keystream), so two PlayerStates showing the same name hold different bytes.
namespace namecrypt {
    constexpr uint32_t startMask = 0x3;   // seed = (Num - 1) & 3
    constexpr uint32_t startAdd  = 0x3;   // v = seed + 3
    constexpr uint32_t charMask  = 0x7;   // code unit += v & 7
    constexpr uint32_t step      = 0x3;   // v += 3 per code unit
    constexpr int32_t  maxLen    = 63;    // display names, terminator included

    inline uint32_t key(uint32_t count) {
        return (((count - 1) & startMask) + startAdd);
    }

    // in place; count includes the terminator, which is not touched
    inline void decode(char16_t *s, int32_t count) {
        if (count < 2) return;
        uint32_t v = key((uint32_t)count);
        for (int32_t i = 0; i < count - 1; i++, v += step)
            s[i] = (char16_t)(s[i] + (v & charMask));
    }

    // Gate on the *decoded* row: the NUL has to land exactly at count - 1, so a
    // stale Num is rejected instead of being painted on screen as junk.
    inline bool plausible(const char16_t *s, int32_t count) {
        if (count < 2 || count > maxLen) return false;
        const int32_t n = count - 1;
        if (s[n] != 0) return false;
        bool hasAlpha = false;
        for (int32_t i = 0; i < n; i++) {
            const char16_t c = s[i];
            if (c < 0x20 || c == 0x7F) return false;
            if (c >= 0xDC00 && c <= 0xDFFF) return false;   // lone low surrogate
            if ((c >= u'a' && c <= u'z') || (c >= u'A' && c <= u'Z')) hasAlpha = true;
        }
        return hasAlpha;
    }

    inline void to_utf8(const char16_t *s, int32_t n, std::string &out) {
        for (int32_t k = 0; k < n; k++) {
            uint32_t c = s[k];
            if (c >= 0xD800 && c <= 0xDBFF && k + 1 < n) {
                const uint32_t lo = s[k + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
                    k++;
                }
            }
            if (c < 0x80) out.push_back((char)c);
            else if (c < 0x800) { out.push_back((char)(0xC0 | (c >> 6))); out.push_back((char)(0x80 | (c & 0x3F))); }
            else if (c < 0x10000) { out.push_back((char)(0xE0 | (c >> 12))); out.push_back((char)(0x80 | ((c >> 6) & 0x3F))); out.push_back((char)(0x80 | (c & 0x3F))); }
            else { out.push_back((char)(0xF0 | (c >> 18))); out.push_back((char)(0x80 | ((c >> 12) & 0x3F))); out.push_back((char)(0x80 | ((c >> 6) & 0x3F))); out.push_back((char)(0x80 | (c & 0x3F))); }
        }
    }
}

static bool read_name_obf(Mem *m, uint64_t playerState, uint64_t off,
                          std::string &out) {
    const uint64_t data = rd64(m, playerState + off);
    const int32_t  num  = rd<int32_t>(m, playerState + off + 0x8);
    const int32_t  cap  = rd<int32_t>(m, playerState + off + 0xC);

    if (!ptr_ok(m, data)) return false;
    if (num < 2 || num > namecrypt::maxLen) return false;   // includes NUL
    if (cap < num || cap > 4096) return false;              // TArray invariant

    char16_t buf[namecrypt::maxLen + 1] = {};
    if (mem_rd(m, data, buf, (size_t)num * sizeof(char16_t))
        != (ssize_t)(num * sizeof(char16_t)))
        return false;

    namecrypt::decode(buf, num);
    if (!namecrypt::plausible(buf, num)) return false;

    std::string s;
    namecrypt::to_utf8(buf, num - 1, s);
    if (!plausible_name(s)) return false;
    out.swap(s);
    return true;
}

static bool read_name_at(Mem *m, uint64_t playerState, uint64_t off,
                         std::string &out) {
    std::string s;
    if (!decode_fstring(m, playerState + off, s)) return false;
    if (!plausible_name(s)) return false;
    out.swap(s);
    return true;
}

// Last-resort recovery: sweep the PlayerState for an FString that looks like a
// display name, remembering the offset that worked so this runs once per actor.
static std::unordered_map<uint64_t, uint64_t> g_nameOffCache;

static bool scan_player_name(Mem *m, uint64_t playerState, std::string &out) {
    auto it = g_nameOffCache.find(playerState);
    if (it != g_nameOffCache.end()) {
        if (read_name_at(m, playerState, it->second, out)) return true;
        g_nameOffCache.erase(it);
    }
    if (g_nameOffCache.size() > 20000) g_nameOffCache.clear();

    for (uint64_t off = 0x100; off < 0x1200; off += 0x8) {
        std::string s;
        if (!decode_fstring(m, playerState + off, s)) continue;
        if (!plausible_name(s)) continue;
        // skip strings that look like asset paths or class names
        if (s.find("BP_") != std::string::npos || s.find("_C") == s.size() - 2) continue;
        g_nameOffCache.emplace(playerState, off);
        out.swap(s);
        return true;
    }
    return false;
}

static bool read_name(Mem *m, uint64_t playerState, std::string &out) {
    // PlayerNamePrivate is the replicated Fortnite display name; PlayerName is
    // kept as a secondary candidate for builds where the layout differs. Both
    // are obfuscated, so try the keystream decode before the plain FString
    // paths, which only match servers that already sent the name in the clear.
    if (read_name_obf(m, playerState, off::APS_PlayerNamePriv, out)) return true;
    if (read_name_obf(m, playerState, off::APS_PlayerName, out)) return true;
    if (read_name_at(m, playerState, off::APS_PlayerNamePriv, out)) return true;
    if (read_name_at(m, playerState, off::APS_PlayerName, out)) return true;
    return scan_player_name(m, playerState, out);
}

// --- platform --------------------------------------------------------------
// Two independent sources. TrustedPlatformType is a u8 enum that only covers
// consoles (PS4/PS5/XboxOne/Switch). The Platform FString is the plain,
// unencrypted string the kill feed shows; it is the only source that names
// PC ("WIN"). Prefer the enum when it is set, fall back to the string, and
// never treat "unreadable" as "PC".
enum Platform {
    PLAT_UNKNOWN = 0,
    PLAT_PC,
    PLAT_PS4,
    PLAT_PS5,
    PLAT_XBOX,
    PLAT_SWITCH,
    PLAT_MOBILE,
    PLAT_COUNT
};

static Platform platform_from_enum(uint8_t v) {
    switch (v) {
        case 2: return PLAT_PS4;
        case 3: return PLAT_PS5;
        case 4: return PLAT_XBOX;
        case 5: return PLAT_SWITCH;
        default: return PLAT_UNKNOWN;
    }
}

static Platform platform_from_text(const std::string &s) {
    // uppercase copy, the game sends the same tag the OSS uses
    std::string u;
    u.reserve(s.size());
    for (char ch : s) u.push_back((char)std::toupper((unsigned char)ch));
    if (u.empty()) return PLAT_UNKNOWN;

    auto has = [&](const char *k) { return u.find(k) != std::string::npos; };
    if (has("PS5") || has("PLAYSTATION5")) return PLAT_PS5;
    if (has("PS4") || has("PLAYSTATION4") || has("PLAYSTATION")) return PLAT_PS4;
    if (has("XSX") || has("XSS") || has("XBOX") || has("GDK")) return PLAT_XBOX;
    if (has("SWT") || has("SWITCH") || has("NX")) return PLAT_SWITCH;
    if (has("AND") || has("IOS") || has("MOB") || has("IPHN") || has("IPAD")) return PLAT_MOBILE;
    if (has("WIN") || has("PC") || has("MAC") || has("LINUX")) return PLAT_PC;
    return PLAT_UNKNOWN;
}

struct PlatformInfo {
    Platform id = PLAT_UNKNOWN;
    std::string label;      // short tag drawn next to the name
};

static PlatformInfo read_platform(Mem *m, uint64_t playerState) {
    PlatformInfo pi;
    std::string text;

    // plain FString first: it separates PC from console, which the enum cannot
    if (decode_fstring(m, playerState + off::APS_Platform, text) && plausible_name(text))
        pi.id = platform_from_text(text);

    const uint8_t tpt = rd<uint8_t>(m, playerState + off::APS_TrustedPlatformType);
    const Platform e = platform_from_enum(tpt);
    if (e != PLAT_UNKNOWN) pi.id = e;

    // OSS name is an encrypted FName: last word on which storefront it came from
    if (pi.id == PLAT_UNKNOWN) {
        std::string oss = fname_decode(m, rd<uint32_t>(m, playerState + off::APS_PlayerOSSName),
                                       rd<uint32_t>(m, playerState + off::APS_PlayerOSSName + 4));
        if (!oss.empty()) pi.id = platform_from_text(oss);
    }
    if (pi.id == PLAT_UNKNOWN)
        if (decode_fstring(m, playerState + off::APS_AnalyticsPlatform, text) && !text.empty())
            pi.id = platform_from_text(text);

    switch (pi.id) {
        case PLAT_PC:     pi.label = "PC";   break;
        case PLAT_PS4:    pi.label = "PS4";  break;
        case PLAT_PS5:    pi.label = "PS5";  break;
        case PLAT_XBOX:   pi.label = "XBOX"; break;
        case PLAT_SWITCH: pi.label = "SWT";  break;
        case PLAT_MOBILE: pi.label = "MOB";  break;
        default:          pi.label.clear();  break;
    }
    return pi;
}

// --- spectators ------------------------------------------------------------
// AFortGameStateAthena holds the live spectator PlayerStates. There is no
// SpectateStartTime in this build, so the duration is stamped locally the
// first time a UniqueID shows up in the list and cleared when it leaves.
struct Spectator {
    std::string name;
    std::string platform;
    double seconds = 0.0;
};

struct SpectatorTracker {
    std::unordered_map<uint64_t, double> since;   // UniqueID ptr -> first sighting
    std::vector<Spectator> list;

    void reset() { since.clear(); list.clear(); }

    void update(Mem *m, const std::vector<uint64_t> &states, double now) {
        if (since.size() > 4096) since.clear();
        std::unordered_map<uint64_t, double> next;
        std::vector<Spectator> out;

        for (size_t i = 0; i < states.size(); i++) {
            const uint64_t ps = states[i];
            // FUniqueNetIdRepl: first qword is the netid pointer, stable across
            // respawns. Without one, fall back to the PlayerState address.
            uint64_t id = rd64(m, ps + off::APS_UniqueID);
            if (!ptr_ok(m, id)) id = ps;

            auto it = since.find(id);
            const double t0 = (it != since.end()) ? it->second : now;
            next.emplace(id, t0);

            Spectator s;
            if (!read_name(m, ps, s.name)) continue;    // bots / junk drop out here
            s.platform = read_platform(m, ps).label;
            s.seconds = now > t0 ? now - t0 : 0.0;
            out.push_back(std::move(s));
        }
        since.swap(next);
        list.swap(out);
    }
};

static SpectatorTracker g_spec;

// Pull AFortPlayerState* out of a TArray, skipping anything that is not a
// live, non-bot player in the Player role.
static void read_spectator_array(Mem *m, uint64_t arrAddr, std::vector<uint64_t> &out) {
    const uint64_t data = rd64(m, arrAddr);
    const int32_t num = rd<int32_t>(m, arrAddr + 0x8);
    const int32_t cap = rd<int32_t>(m, arrAddr + 0xC);
    if (!ptr_ok(m, data) || num <= 0 || num > 256 || cap < num) return;
    for (int32_t i = 0; i < num; i++) {
        uint64_t ps = rd64(m, data + (uint64_t)i * 8);
        if (!ptr_ok(m, ps)) continue;
        const uint8_t flags = rd<uint8_t>(m, ps + off::APS_bIsABot);
        if (flags & 0x08) continue;                       // bIsABot
        const uint8_t role = rd<uint8_t>(m, ps + off::APS_PlayerRole);
        if (role == 2 || role == 3) continue;             // replay spec / inactive
        out.push_back(ps);
    }
}

static std::vector<uint64_t> collect_spectators(Mem *m, uint64_t world) {
    std::vector<uint64_t> ps;
    const uint64_t gs = rd64(m, world + off::UWorld_GameState);
    if (!ptr_ok(m, gs)) return ps;

    read_spectator_array(m, gs + off::AFortGameStateAthena_SpectatorArray, ps);
    read_spectator_array(m, gs + off::AFortGameStateAthena_PartyMemberSpectatorArray, ps);

    // Fallback: some game states do not fill the Athena arrays (arena / custom
    // modes). Sweep the roster for PlayerStates that carry bIsSpectator.
    if (ps.empty()) {
        const uint64_t data = rd64(m, gs + off::AGameState_PlayerArray);
        const int32_t num = rd<int32_t>(m, gs + off::AGameState_PlayerArray + 0x8);
        const int32_t cap = rd<int32_t>(m, gs + off::AGameState_PlayerArray + 0xC);
        if (ptr_ok(m, data) && num > 0 && num <= 256 && cap >= num) {
            for (int32_t i = 0; i < num; i++) {
                uint64_t p = rd64(m, data + (uint64_t)i * 8);
                if (!ptr_ok(m, p)) continue;
                const uint8_t flags = rd<uint8_t>(m, p + off::APS_bIsABot);
                if (!(flags & 0x02)) continue;                 // bIsSpectator
                if (flags & 0x08) continue;                    // bIsABot
                const uint8_t role = rd<uint8_t>(m, p + off::APS_PlayerRole);
                if (role == 2 || role == 3) continue;
                ps.push_back(p);
            }
        }
    }

    std::sort(ps.begin(), ps.end());
    ps.erase(std::unique(ps.begin(), ps.end()), ps.end());
    return ps;
}

static bool read_bones(Mem *m, uint64_t pawn, Vec3 out[bones::Count], Vec3 &origin,
                       uint64_t *meshOut = nullptr) {
    uint64_t mesh = rd64(m, pawn + off::ACharacter_Mesh);
    if (meshOut) *meshOut = mesh;
    if (!ptr_ok(m, mesh)) return false;
    uint64_t arr = rd64(m, mesh + off::USkinnedMesh_ComponentSpaceTransforms);
    int32_t num = rd<int32_t>(m, mesh + off::USkinnedMesh_ComponentSpaceTransforms + 0x8);
    if (!ptr_ok(m, arr) || num < 90 || num > 2000) return false;

    Transform ctw = read_transform(m, mesh + off::USceneComponent_ComponentToWorld);
    origin = ctw.t;

    int maxId = 0;
    for (int i = 0; i < bones::Count; i++)
        if (bones::order[i] > maxId) maxId = bones::order[i];
    size_t span = ((size_t)maxId + 1) * 0x60;

    static thread_local std::vector<uint8_t> raw;
    raw.resize(span);
    if (mem_rd(m, arr, raw.data(), span) != (ssize_t)span) return false;

    auto rdD = [&](size_t off) {
        double v;
        memcpy(&v, raw.data() + off, sizeof v);
        return v;
    };

    for (int i = 0; i < bones::Count; i++) {
        int id = bones::order[i];
        if (id >= num) { out[i] = {}; continue; }
        size_t off = (size_t)id * 0x60;
        Vec3 t{ rdD(off + 0x20), rdD(off + 0x28), rdD(off + 0x30) };
        out[i] = transform_pos(ctw, t);
    }
    return true;
}

struct LootItem {
    Vec3 pos{};
    int  rarity = 0;     // 0..8
    bool opened = false;
};

struct SharedState {
    std::mutex mu;
    std::vector<Entity> ents;
    std::vector<LootItem> loot;
    std::vector<Spectator> specs;
    Camera cam{};
    bool haveCam = false;
    int localTeam = -1;
    int localWeaponCat = -1;
    bool worldOk = false;
    uint64_t pc = 0;
    double fps = 0;
    int dbgActors = 0, dbgBoxes = 0, dbgPawns = 0;
    int dbgLevels = 0;
};

static SharedState g_state;
static std::atomic<bool> g_run{true};
static std::atomic<bool> g_scanLoot{true};
static Mem g_mem;

struct Frame {
    std::vector<Entity> ents;
    std::vector<LootItem> loot;
    std::vector<Spectator> specs;
    int dbgActors = 0, dbgBoxes = 0, dbgPawns = 0;
    int dbgLevels = 0;
    Camera cam{};
    bool haveCam = false;
    int localTeam = -1;
    bool worldOk = false;
    uint64_t pc = 0;
    int localWeaponCat = -1;
    double worldSeconds = 0;   // UWorld::Seconds
};

static void build_frame(Mem *m, Frame &f, uint64_t skipPawn = 0) {
    f = Frame{};
    uint64_t world = resolve_world(m);
    if (!world) return;

    f.worldSeconds = rd<double>(m, world + off::UWorld_Seconds);
    if (!std::isfinite(f.worldSeconds) || f.worldSeconds < 0.0 || f.worldSeconds > 1.0e9)
        f.worldSeconds = 0.0;

    uint64_t level = rd64(m, world + off::UWorld_PersistentLevel);
    if (!ptr_ok(m, level)) level = rd64(m, world + 0x40);
    uint64_t gi = rd64(m, world + off::UWorld_OwningGameInstance);

    uint64_t localPawn = skipPawn, localPS = 0;
    if (ptr_ok(m, gi)) {
        uint64_t lpArr = rd64(m, gi + off::UGameInstance_LocalPlayers);
        if (ptr_ok(m, lpArr)) {
            uint64_t lp = rd64(m, lpArr);
            if (ptr_ok(m, lp)) {
                uint64_t pc = rd64(m, lp + off::ULocalPlayer_PlayerController);
                if (ptr_ok(m, pc)) {
                    localPS = rd64(m, pc + off::APlayerController_PlayerState);
                    if (!localPawn) localPawn = rd64(m, pc + off::APlayerController_AcknowledgedPawn);
                    if (!localPawn) localPawn = rd64(m, pc + 0x2B8);
                    uint64_t pcm = rd64(m, pc + off::APlayerController_PlayerCameraManager);
                    f.pc = pc;

                    // fov = camera fov * controller multiplier
                    float fov = 80.0f;
                    {
                        float baseFov = ptr_ok(m, pcm) ? rdF(m, pcm + 0x28C) : 0.0f;
                        float mul = rdF(m, pc + 0x37C);
                        if (baseFov < 30.0f || baseFov > 140.0f) baseFov = 90.0f;
                        if (!(mul > 0.05f && mul < 3.0f)) mul = 1.0f;
                        float cf = baseFov * mul;
                        if (cf >= 30.0f && cf <= 140.0f) fov = cf;
                    }

                    auto try_view = [&](uint64_t clp, uint64_t rvp) -> bool {
                        if (!ptr_ok(m, clp) || !ptr_ok(m, rvp)) return false;
                        double locd[3] = {0, 0, 0};
                        mem_rd(m, clp, locd, sizeof locd);

                        // rows at 0x00/0x20/0x40, padded to 0x20
                        double rows[12] = {0};
                        mem_rd(m, rvp, rows, sizeof rows);
                        Vec3 right{ rows[0], rows[4], rows[8] };
                        Vec3 up   { rows[1], rows[5], rows[9] };
                        Vec3 fwd  { rows[2], rows[6], rows[10] };

                        auto vlen = [](const Vec3 &v) { return sqrt(v.x*v.x + v.y*v.y + v.z*v.z); };
                        auto vnrm = [](const Vec3 &v, double l) { return Vec3{ v.x/l, v.y/l, v.z/l }; };
                        double lr = vlen(right), lu = vlen(up), lf = vlen(fwd);
                        double ll = sqrt(locd[0]*locd[0] + locd[1]*locd[1] + locd[2]*locd[2]);
                        double dru = right.x*up.x + right.y*up.y + right.z*up.z;
                        double drf = right.x*fwd.x + right.y*fwd.y + right.z*fwd.z;
                        double duf = up.x*fwd.x + up.y*fwd.y + up.z*fwd.z;

                        if (!(fabs(lr-1) < 0.05 && fabs(lu-1) < 0.05 && fabs(lf-1) < 0.05 &&
                              fabs(dru) < 0.05 && fabs(drf) < 0.05 && fabs(duf) < 0.05 &&
                              ll > 1.0 && ll < 2.0e6))
                            return false;

                        // derive fov from the projection matrix
                        double m00 = 0.0;
                        mem_rd(m, rvp + 0x80, &m00, sizeof m00);
                        float cfov = fov;
                        if (m00 > 0.2 && m00 < 8.0) {
                            float pf = (float)(2.0 * atan(1.0 / m00) * 180.0 / 3.14159265358979323846);
                            if (pf > 30.0f && pf < 150.0f) cfov = pf;
                        }

                        const double D2R = 3.14159265358979323846 / 180.0;
                        f.cam.loc   = Vec3{ locd[0], locd[1], locd[2] };
                        f.cam.right = vnrm(right, lr);
                        f.cam.up    = vnrm(up, lu);
                        f.cam.fwd   = vnrm(fwd, lf);
                        f.cam.fov   = cfov;
                        f.cam.pitch = asin(fmax(-1.0, fmin(1.0, f.cam.fwd.z))) / D2R;
                        f.cam.yaw   = atan2(f.cam.fwd.y, f.cam.fwd.x) / D2R;
                        f.cam.roll  = 0.0;
                        f.cam.haveBasis = true;
                        f.haveCam = true;
                        return true;
                    };
                    if (!try_view(rd64(m, world + off::UWorld_CachedViewLocation),
                                  rd64(m, world + off::UWorld_CachedViewMatrix)))
                        try_view(rd64(m, world + 0x170), rd64(m, world + 0x180));

                    // fallback: CameraCache POV
                    if (!f.haveCam && ptr_ok(m, pcm)) {
                        Vec3 loc{ rd<double>(m, pcm + off::POV_Location + 0x00),
                                  rd<double>(m, pcm + off::POV_Location + 0x08),
                                  rd<double>(m, pcm + off::POV_Location + 0x10) };
                        double p = rd<double>(m, pcm + off::POV_Rotation + 0x00);
                        double y = rd<double>(m, pcm + off::POV_Rotation + 0x08);
                        float pf = rdF(m, pcm + off::POV_FOV);
                        auto vlen = [](const Vec3 &v) { return sqrt(v.x*v.x + v.y*v.y + v.z*v.z); };
                        if (vlen(loc) > 1.0 && vlen(loc) < 2.0e6 && fabs(p) <= 89.0) {
                            f.cam.loc = loc;
                            f.cam.pitch = p; f.cam.yaw = y; f.cam.roll = 0.0;
                            f.cam.fov = (pf >= 30.0f && pf <= 140.0f) ? pf : fov;
                            f.cam.haveBasis = false;
                            f.haveCam = true;
                        }
                    }
                }
            }
        }
    }
    if (ptr_ok(m, localPS))
        f.localTeam = (int)rd<uint8_t>(m, localPS + off::APS_TeamIndex);
    if (!localPawn && ptr_ok(m, localPS))
        localPawn = rd64(m, localPS + off::APS_PawnPrivate);

    // spectator list: independent of the actor scan, only needs the game state
    g_spec.update(m, collect_spectators(m, world), f.worldSeconds);
    f.specs = g_spec.list;

    if (!ptr_ok(m, level)) return;

    std::vector<uint64_t> actors;
    std::vector<uint64_t> lvlActors;
    auto add_level = [&](uint64_t L) {
        if (ptr_ok(m, localPawn)) {
            uint64_t cw = rd64(m, localPawn + off::APawn_CurrentWeapon);
            if (ptr_ok(m, cw)) {
                uint64_t wd = rd64(m, cw + off::AFortWeapon_WeaponData);
                if (ptr_ok(m, wd)) {
                    std::string wn = object_name(m, wd);
                    for (char &c : wn) c = (char)tolower((unsigned char)c);
                    if (wn.find("shotgun") != std::string::npos || wn.find("pump") != std::string::npos)
                        f.localWeaponCat = 1;
                    else if (wn.find("smg") != std::string::npos || wn.find("submachine") != std::string::npos || wn.find("pdw") != std::string::npos)
                        f.localWeaponCat = 2;
                    else if (wn.find("sniper") != std::string::npos || wn.find("dmr") != std::string::npos || wn.find("marksman") != std::string::npos || wn.find("hunting") != std::string::npos)
                        f.localWeaponCat = 3;
                    else if (wn.find("pistol") != std::string::npos || wn.find("revolver") != std::string::npos || wn.find("handcannon") != std::string::npos)
                        f.localWeaponCat = 4;
                    else if (wn.find("assault") != std::string::npos || wn.find("rifle") != std::string::npos || wn.find("ar_") != std::string::npos || wn.find("carbine") != std::string::npos)
                        f.localWeaponCat = 0;
                }
            }
        }
        if (!ptr_ok(m, L)) return;
        uint64_t data = rd64(m, L + off::ULevel_Actors);
        int32_t n = rd<int32_t>(m, L + off::ULevel_Actors + 0x8);
        if (!ptr_ok(m, data) || n <= 0 || n > 200000) return;
        f.worldOk = true;
        lvlActors.assign((size_t)n, 0);
        size_t off = 0;
        while (off < (size_t)n) {
            size_t want = (size_t)n - off;
            if (want > 512) want = 512;
            ssize_t got = mem_rd(m, data + off * 8, lvlActors.data() + off, want * 8);
            if (got <= 0) { off += want; continue; }
            off += (size_t)got / 8;
            if ((size_t)got < want * 8) off += 0;   // partial read, keep going
        }
        for (size_t i = 0; i < (size_t)n; i++)
            if (lvlActors[i] && ptr_ok(m, lvlActors[i])) actors.push_back(lvlActors[i]);
    };
    add_level(level);
    uint64_t levelsArr = rd64(m, world + off::UWorld_Levels);
    int32_t levelsNum = rd<int32_t>(m, world + off::UWorld_Levels + 0x8);
    f.dbgLevels = levelsNum;
    if (ptr_ok(m, levelsArr) && levelsNum > 0 && levelsNum < 4096) {
        for (int i = 0; i < levelsNum; i++)
            add_level(rd64(m, levelsArr + (uint64_t)i * 8));
    }
    if (!f.worldOk) return;

    std::sort(actors.begin(), actors.end());
    actors.erase(std::unique(actors.begin(), actors.end()), actors.end());

    f.ents.reserve(actors.size() + 4);
    const bool wantLoot = g_scanLoot.load(std::memory_order_relaxed);

    for (uint64_t a : actors) {
        if (a == localPawn) continue;
        uint64_t cls = rd64(m, a + off::AActor_ClassPrivate);
        int kind = actor_kind(m, cls);
        f.dbgActors++;
        if (kind == AK_Container) f.dbgBoxes++;
        if (kind == AK_Pawn) f.dbgPawns++;

        if (kind == AK_Container) {
            if (!wantLoot) continue;
            uint64_t rc = rd64(m, a + off::AActor_RootComponent);
            if (!ptr_ok(m, rc)) continue;
            Vec3 p{ rd<double>(m, rc + off::USceneComponent_ComponentToWorld + 0x20),
                    rd<double>(m, rc + off::USceneComponent_ComponentToWorld + 0x28),
                    rd<double>(m, rc + off::USceneComponent_ComponentToWorld + 0x30) };
            double len = fabs(p.x) + fabs(p.y) + fabs(p.z);
            if (!(len > 1.0) || len > 6.0e6) continue;
            LootItem li;
            li.pos = p;
            li.rarity = (int)rd<uint8_t>(m, a + off::ABuildingContainer_HighestRarity);
            li.opened = ((rd<uint8_t>(m, a + off::ABuildingContainer_SearchedFlags)
                          >> off::ABuildingContainer_SearchedBit) & 1) != 0;
            if (li.rarity > 8) li.rarity = 0;
            f.loot.push_back(li);
            continue;
        }

        if (kind != AK_Pawn) continue;

        Entity e;
        e.pawn = a;
        e.playerState = rd64(m, a + off::APawn_PlayerState);
        if (ptr_ok(m, e.playerState)) {
            const uint8_t flags = rd<uint8_t>(m, e.playerState + off::APS_bIsABot);
            e.isBot = (flags & 0x08) != 0;
            e.isSpectator = (flags & 0x02) != 0;
            e.team = (int)rd<uint8_t>(m, e.playerState + off::APS_TeamIndex);
            if (e.isBot) {
                // bots have no platform and no real name, the label is always BOT
                e.name = "BOT";
            } else {
                if (!read_name(m, e.playerState, e.name))
                    e.name = "Player";
                PlatformInfo pi = read_platform(m, e.playerState);
                e.platformId = (int)pi.id;
                e.platform.swap(pi.label);
            }
        } else {
            // lobby pawn, no playerstate yet
            e.playerState = 0;
            e.name = "Player";
        }

        if (read_bones(m, a, e.bones, e.worldPos)) {
            e.bonesValid = true;
            if (f.haveCam) {
                double dx = e.worldPos.x - f.cam.loc.x;
                double dy = e.worldPos.y - f.cam.loc.y;
                double dz = e.worldPos.z - f.cam.loc.z;
                e.distance = sqrt(dx * dx + dy * dy + dz * dz) / 100.0; // uu to m
            }
        }

        {
            uint64_t mesh = rd64(m, a + off::ACharacter_Mesh);
            if (ptr_ok(m, mesh) && f.worldSeconds > 0.0) {
                float last = rdF(m, mesh + off::USkinnedMesh_LastRenderTime);
                if (last > 0.0f && (float)(f.worldSeconds - (double)last) <= 0.06f)
                    e.visible = true;
            }
            e.dying = rd<uint8_t>(m, a + off::APawn_bIsDying) != 0;
        }

        f.ents.push_back(std::move(e));
    }
}

static void reader_thread() {
    using namespace std::chrono;
    Frame f;
    auto lastFlush = steady_clock::now();
    while (g_run) {
        auto t0 = steady_clock::now();
        if (duration_cast<milliseconds>(t0 - lastFlush).count() >= 2000) {
            mem_cache_reset(&g_mem);      // cache goes stale between maps
            actor_kind_reset();           // class ptrs get reused
            lastFlush = t0;
        }
        build_frame(&g_mem, f, 0);
        {
            std::lock_guard<std::mutex> lk(g_state.mu);
            g_state.ents.swap(f.ents);
            g_state.loot.swap(f.loot);
            g_state.specs.swap(f.specs);
            g_state.dbgActors = f.dbgActors;
            g_state.dbgBoxes = f.dbgBoxes;
            g_state.dbgPawns = f.dbgPawns;
            g_state.dbgLevels = f.dbgLevels;
            g_state.cam = f.cam;
            g_state.haveCam = f.haveCam;
            g_state.localTeam = f.localTeam;
            g_state.localWeaponCat = f.localWeaponCat;
            g_state.worldOk = f.worldOk;
            g_state.pc = f.pc;
        }
        auto t1 = steady_clock::now();
        double ms = duration<double, std::milli>(t1 - t0).count();
        {
            std::lock_guard<std::mutex> lk(g_state.mu);
            g_state.fps = ms > 0 ? 1000.0 / ms : 0;
        }
        std::this_thread::sleep_for(milliseconds(1));
    }
}

struct Settings {
    bool enabled = true;
    bool box = true;
    bool skeleton = true;
    bool names = true;
    bool distance = true;
    bool teamCheck = false;
    bool showMenu = true;

    Bind menuBind{ BIND_KEY, 0 };     // insert, set at startup
    Bind aimBind { BIND_NONE, 0 };

    float espDistance = 0.0f;

    bool snapline = false;
    int  snaplinePos = 2;   // top / center / bottom

    bool  aimEnabled = false;
    int   aimMode = 0;      // hold / toggle
    int   aimBone = 0;      // head / neck / chest
    float aimFov = 150.0f;  // px
    float aimSmooth = 12.0f;
    float aimSwitchDelay = 0.0f; // ms
    bool  aimTeamCheck = true;
    bool  aimDrawFov = true;
    bool  aimVisibleOnly = false;
    bool  aimDrawTarget = true;

    struct WeaponOverride {
        bool  enabled = false;
        Bind  bind{};
        int   mode    = 0;
        int   bone    = 0;
        float fov     = 150.0f;
        float smooth  = 12.0f;
        float switchDelay = 0.0f;
    };
    WeaponOverride weaponCfg[5] = {};

    bool  trigEnabled = false;
    Bind  trigBind{};
    int   trigMode = 0;         // hold / toggle
    float trigDelay = 0.0f;     // ms
    bool  trigTeamCheck = true;
    bool  trigVisibleOnly = true;
    struct TrigWeaponOverride {
        bool  enabled = false;
        Bind  bind{};
        int   mode    = 0;
        float delay   = 0.0f;
    };
    TrigWeaponOverride trigWeaponCfg[5] = {};

    bool  boxFill = false;
    bool  headCircle = false;
    bool  watermark = true;
    bool  platform = true;      // platform tag next to player names
    bool  spectateList = true;  // draggable spectator box
    float specPos[2] = { 24.0f, 320.0f };

    float colPlat[PLAT_COUNT][4] = {
        { 1.00f, 1.00f, 1.00f, 1.00f },   // Unknown
        { 0.90f, 0.93f, 1.00f, 1.00f },   // PC
        { 0.30f, 0.55f, 1.00f, 1.00f },   // PS4
        { 0.20f, 0.75f, 1.00f, 1.00f },   // PS5
        { 0.30f, 0.90f, 0.35f, 1.00f },   // Xbox
        { 1.00f, 0.25f, 0.28f, 1.00f },   // Switch
        { 0.95f, 0.60f, 0.20f, 1.00f },   // Mobile
    };
    float colBox[4]      = { 1.00f, 1.00f, 1.00f, 1.00f };
    float colBoxFill[4]  = { 0.10f, 0.60f, 1.00f, 0.22f };
    float colSkel[4]     = { 1.00f, 1.00f, 1.00f, 0.78f };
    float colName[4]     = { 1.00f, 1.00f, 1.00f, 1.00f };
    float colSnapline[4] = { 1.00f, 1.00f, 1.00f, 0.58f };
    float colFov[4]      = { 1.00f, 1.00f, 1.00f, 0.47f };
    float colTarget[4]   = { 1.00f, 0.31f, 0.31f, 0.90f };

    bool  chestEsp = false;
    bool  chestHideOpened = true;
    bool  chestLabels = true;
    float chestRange = 120.0f;      // m
    float colChest[5][4] = {
        { 0.86f, 0.88f, 0.92f, 0.95f },   // common / uncommon
        { 0.30f, 0.62f, 1.00f, 0.95f },   // rare
        { 0.72f, 0.36f, 1.00f, 0.95f },   // epic
        { 1.00f, 0.60f, 0.16f, 0.95f },   // legendary
        { 1.00f, 0.84f, 0.20f, 0.95f },   // mythic+
    };
};

static Settings g_cfg;
static int g_aimBindWaitCat = -2; // -2: none, -1: global, 0..4: weapon category
static bool g_aimToggleState = false;
static int g_trigBindWaitCat = -2;
static bool g_trigToggleState = false;
static RawInput g_raw;

namespace cfg {
    static const char *kDir = "configs";
    static std::string current = "default";
    static char nameBuf[64] = "default";
    static int  selected = 0;
    static bool waitingKey = false;
    static std::vector<std::string> list;

    static void ensure_dir() {
        std::error_code ec;
        std::filesystem::create_directories(kDir, ec);
    }

    static std::vector<std::string> refresh() {
        std::vector<std::string> out;
        std::error_code ec;
        if (std::filesystem::exists(kDir, ec)) {
            for (auto &e : std::filesystem::directory_iterator(kDir, ec)) {
                if (e.is_regular_file(ec) && e.path().extension() == ".cfg")
                    out.push_back(e.path().stem().string());
            }
        }
        std::sort(out.begin(), out.end());
        list = out;
        if (selected >= (int)list.size()) selected = list.empty() ? 0 : (int)list.size() - 1;
        return out;
    }

    static void save(const std::string &name) {
        if (name.empty()) return;
        ensure_dir();
        std::ofstream f(std::filesystem::path(kDir) / (name + ".cfg"), std::ios::trunc);
        if (!f) return;
        f << "enabled="   << (g_cfg.enabled   ? 1 : 0) << "\n";
        f << "box="       << (g_cfg.box       ? 1 : 0) << "\n";
        f << "headCircle="<< (g_cfg.headCircle? 1 : 0) << "\n";
        f << "watermark=" << (g_cfg.watermark ? 1 : 0) << "\n";
        f << "skeleton="  << (g_cfg.skeleton  ? 1 : 0) << "\n";
        f << "names="     << (g_cfg.names     ? 1 : 0) << "\n";
        f << "platform="  << (g_cfg.platform  ? 1 : 0) << "\n";
        f << "speclist="  << (g_cfg.spectateList ? 1 : 0) << "\n";
        f << "specpos="    << g_cfg.specPos[0] << "," << g_cfg.specPos[1] << "\n";
        f << "distance="  << (g_cfg.distance  ? 1 : 0) << "\n";
        f << "teamcheck=" << (g_cfg.teamCheck ? 1 : 0) << "\n";
        f << "menubt="    << g_cfg.menuBind.type << "\n";
        f << "menubc="    << g_cfg.menuBind.code << "\n";
        f << "espdist="   << g_cfg.espDistance << "\n";
        f << "snapline="  << (g_cfg.snapline ? 1 : 0) << "\n";
        f << "snappos="   << g_cfg.snaplinePos << "\n";
        f << "aimon="     << (g_cfg.aimEnabled ? 1 : 0) << "\n";
        f << "aimmode="   << g_cfg.aimMode << "\n";
        f << "aimbt="     << g_cfg.aimBind.type << "\n";
        f << "aimbc="     << g_cfg.aimBind.code << "\n";
        f << "aimbone="   << g_cfg.aimBone << "\n";
        f << "aimfov="    << g_cfg.aimFov << "\n";
        f << "aimsmooth=" << g_cfg.aimSmooth << "\n";
        f << "aimswitchdelay=" << g_cfg.aimSwitchDelay << "\n";
        for (int i = 0; i < 5; i++) {
            f << "wcat" << i << "_en="     << (g_cfg.weaponCfg[i].enabled ? 1 : 0) << "\n";
            f << "wcat" << i << "_bt="     << g_cfg.weaponCfg[i].bind.type << "\n";
            f << "wcat" << i << "_bc="     << g_cfg.weaponCfg[i].bind.code << "\n";
            f << "wcat" << i << "_mode="   << g_cfg.weaponCfg[i].mode << "\n";
            f << "wcat" << i << "_bone="   << g_cfg.weaponCfg[i].bone << "\n";
            f << "wcat" << i << "_fov="    << g_cfg.weaponCfg[i].fov << "\n";
            f << "wcat" << i << "_smooth=" << g_cfg.weaponCfg[i].smooth << "\n";
            f << "wcat" << i << "_switchdelay=" << g_cfg.weaponCfg[i].switchDelay << "\n";
        }
        f << "aimteam="   << (g_cfg.aimTeamCheck ? 1 : 0) << "\n";
        f << "aimdrawfov="<< (g_cfg.aimDrawFov ? 1 : 0) << "\n";
        f << "aimdrawtgt="<< (g_cfg.aimDrawTarget ? 1 : 0) << "\n";
        f << "aimvis="    << (g_cfg.aimVisibleOnly ? 1 : 0) << "\n";
        f << "trigon="    << (g_cfg.trigEnabled ? 1 : 0) << "\n";
        f << "trigbt="    << g_cfg.trigBind.type << "\n";
        f << "trigbc="    << g_cfg.trigBind.code << "\n";
        f << "trigmode="  << g_cfg.trigMode << "\n";
        f << "trigdelay=" << g_cfg.trigDelay << "\n";
        f << "trigteam="  << (g_cfg.trigTeamCheck ? 1 : 0) << "\n";
        f << "trigvis="   << (g_cfg.trigVisibleOnly ? 1 : 0) << "\n";
        for (int i = 0; i < 5; i++) {
            f << "tcat" << i << "_en="    << (g_cfg.trigWeaponCfg[i].enabled ? 1 : 0) << "\n";
            f << "tcat" << i << "_bt="    << g_cfg.trigWeaponCfg[i].bind.type << "\n";
            f << "tcat" << i << "_bc="    << g_cfg.trigWeaponCfg[i].bind.code << "\n";
            f << "tcat" << i << "_mode="  << g_cfg.trigWeaponCfg[i].mode << "\n";
            f << "tcat" << i << "_delay=" << g_cfg.trigWeaponCfg[i].delay << "\n";
        }
        f << "boxfill="   << (g_cfg.boxFill ? 1 : 0) << "\n";
        f << "cheston="   << (g_cfg.chestEsp ? 1 : 0) << "\n";
        f << "chesthide=" << (g_cfg.chestHideOpened ? 1 : 0) << "\n";
        f << "chestlabels=" << (g_cfg.chestLabels ? 1 : 0) << "\n";
        f << "chestrange=" << g_cfg.chestRange << "\n";
        auto col = [&](const char *k, const float c[4]) {
            f << k << "=" << c[0] << "," << c[1] << "," << c[2] << "," << c[3] << "\n";
        };
        col("colbox",      g_cfg.colBox);
        col("colboxfill",  g_cfg.colBoxFill);
        col("colskel",     g_cfg.colSkel);
        col("colname",     g_cfg.colName);
        col("colsnapline", g_cfg.colSnapline);
        col("colfov",      g_cfg.colFov);
        col("coltarget",   g_cfg.colTarget);
        col("colplat0",    g_cfg.colPlat[0]);
        col("colplat1",    g_cfg.colPlat[1]);
        col("colplat2",    g_cfg.colPlat[2]);
        col("colplat3",    g_cfg.colPlat[3]);
        col("colplat4",    g_cfg.colPlat[4]);
        col("colplat5",    g_cfg.colPlat[5]);
        col("colplat6",    g_cfg.colPlat[6]);
        for (int i = 0; i < 5; i++) {
            char k[16];
            snprintf(k, sizeof k, "colchest%d", i);
            col(k, g_cfg.colChest[i]);
        }
        current = name;
        refresh();
    }

    static bool load(const std::string &name) {
        if (name.empty()) return false;
        std::ifstream f(std::filesystem::path(kDir) / (name + ".cfg"));
        if (!f) return false;
        std::string line;
        while (std::getline(f, line)) {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            int iv = atoi(v.c_str());
            if      (k == "enabled")   g_cfg.enabled   = iv != 0;
            else if (k == "box")       g_cfg.box       = iv != 0;
            else if (k == "headCircle")g_cfg.headCircle= iv != 0;
            else if (k == "watermark") g_cfg.watermark = iv != 0;
            else if (k == "skeleton")  g_cfg.skeleton  = iv != 0;
            else if (k == "names")     g_cfg.names     = iv != 0;
            else if (k == "platform")  g_cfg.platform  = iv != 0;
            else if (k == "speclist")  g_cfg.spectateList = iv != 0;
            else if (k == "specpos") {
                float a, b;
                if (sscanf(v.c_str(), "%f,%f", &a, &b) == 2) {
                    g_cfg.specPos[0] = a; g_cfg.specPos[1] = b;
                }
            }
            else if (k == "distance")  g_cfg.distance  = iv != 0;
            else if (k == "teamcheck") g_cfg.teamCheck = iv != 0;
            else if (k == "menubt")    { if (iv >= 0 && iv <= 2) g_cfg.menuBind.type = iv; }
            else if (k == "menubc")    { if (iv >= 0 && iv <= 255) g_cfg.menuBind.code = iv; }
            else if (k == "menukey")   { if (iv >= 8 && iv <= 255) { g_cfg.menuBind.type = BIND_KEY; g_cfg.menuBind.code = iv; } }
            else if (k == "espdist")   g_cfg.espDistance = (float)atof(v.c_str());
            else if (k == "snapline")  g_cfg.snapline = iv != 0;
            else if (k == "snappos")   { if (iv >= 0 && iv <= 2) g_cfg.snaplinePos = iv; }
            else if (k == "aimon")     g_cfg.aimEnabled = iv != 0;
            else if (k == "aimmode")   { if (iv >= 0 && iv <= 1) g_cfg.aimMode = iv; }
            else if (k == "aimbt")     { if (iv >= 0 && iv <= 2) g_cfg.aimBind.type = iv; }
            else if (k == "aimbc")     { if (iv >= 0 && iv <= 255) g_cfg.aimBind.code = iv; }
            else if (k == "aimkey")    { if (iv >= 8 && iv <= 255) { g_cfg.aimBind.type = BIND_KEY; g_cfg.aimBind.code = iv; } }
            else if (k == "aimbone")   { if (iv >= 0 && iv <= 4) g_cfg.aimBone = iv; }
            else if (k == "aimfov")    g_cfg.aimFov = (float)atof(v.c_str());
            else if (k == "aimsmooth") g_cfg.aimSmooth = (float)atof(v.c_str());
            else if (k == "aimswitchdelay") g_cfg.aimSwitchDelay = (float)atof(v.c_str());
            else if (k.rfind("wcat", 0) == 0 && k.size() >= 7 && k[4] >= '0' && k[4] <= '4' && k[5] == '_') {
                int idx = k[4] - '0';
                std::string sub = k.substr(6);
                if (sub == "en")          g_cfg.weaponCfg[idx].enabled = iv != 0;
                else if (sub == "bt")     { if (iv >= 0 && iv <= 2) g_cfg.weaponCfg[idx].bind.type = iv; }
                else if (sub == "bc")     { if (iv >= 0 && iv <= 255) g_cfg.weaponCfg[idx].bind.code = iv; }
                else if (sub == "mode")   { if (iv >= 0 && iv <= 1) g_cfg.weaponCfg[idx].mode = iv; }
                else if (sub == "bone")   { if (iv >= 0 && iv <= 4) g_cfg.weaponCfg[idx].bone = iv; }
                else if (sub == "fov")    g_cfg.weaponCfg[idx].fov = (float)atof(v.c_str());
                else if (sub == "smooth") g_cfg.weaponCfg[idx].smooth = (float)atof(v.c_str());
                else if (sub == "switchdelay") g_cfg.weaponCfg[idx].switchDelay = (float)atof(v.c_str());
            }
            else if (k == "aimteam")   g_cfg.aimTeamCheck = iv != 0;
            else if (k == "aimdrawfov")g_cfg.aimDrawFov = iv != 0;
            else if (k == "aimdrawtgt")g_cfg.aimDrawTarget = iv != 0;
            else if (k == "aimvis")    g_cfg.aimVisibleOnly = iv != 0;
            else if (k == "trigon")    g_cfg.trigEnabled = iv != 0;
            else if (k == "trigbt")    { if (iv >= 0 && iv <= 2) g_cfg.trigBind.type = iv; }
            else if (k == "trigbc")    { if (iv >= 0 && iv <= 255) g_cfg.trigBind.code = iv; }
            else if (k == "trigmode")  { if (iv >= 0 && iv <= 1) g_cfg.trigMode = iv; }
            else if (k == "trigdelay") g_cfg.trigDelay = (float)atof(v.c_str());
            else if (k == "trigteam")  g_cfg.trigTeamCheck = iv != 0;
            else if (k == "trigvis")   g_cfg.trigVisibleOnly = iv != 0;
            else if (k.rfind("tcat", 0) == 0 && k.size() >= 7 && k[4] >= '0' && k[4] <= '4' && k[5] == '_') {
                int idx = k[4] - '0';
                std::string sub = k.substr(6);
                if (sub == "en")         g_cfg.trigWeaponCfg[idx].enabled = iv != 0;
                else if (sub == "bt")    { if (iv >= 0 && iv <= 2) g_cfg.trigWeaponCfg[idx].bind.type = iv; }
                else if (sub == "bc")    { if (iv >= 0 && iv <= 255) g_cfg.trigWeaponCfg[idx].bind.code = iv; }
                else if (sub == "mode")  { if (iv >= 0 && iv <= 1) g_cfg.trigWeaponCfg[idx].mode = iv; }
                else if (sub == "delay") g_cfg.trigWeaponCfg[idx].delay = (float)atof(v.c_str());
            }
            else if (k == "boxfill")   g_cfg.boxFill = iv != 0;
            else if (k == "cheston")   g_cfg.chestEsp = iv != 0;
            else if (k == "chesthide") g_cfg.chestHideOpened = iv != 0;
            else if (k == "chestlabels") g_cfg.chestLabels = iv != 0;
            else if (k == "chestrange") g_cfg.chestRange = (float)atof(v.c_str());
            else if (k.size() > 3 && k.compare(0, 3, "col") == 0) {
                float c[4];
                if (sscanf(v.c_str(), "%f,%f,%f,%f", &c[0], &c[1], &c[2], &c[3]) == 4) {
                    float *dst = nullptr;
                    if      (k == "colbox")      dst = g_cfg.colBox;
                    else if (k == "colboxfill")  dst = g_cfg.colBoxFill;
                    else if (k == "colskel")     dst = g_cfg.colSkel;
                    else if (k == "colname")     dst = g_cfg.colName;
                    else if (k == "colsnapline") dst = g_cfg.colSnapline;
                    else if (k == "colfov")      dst = g_cfg.colFov;
                    else if (k == "coltarget")   dst = g_cfg.colTarget;
                    else if (k.size() == 8 && k.compare(0, 7, "colplat") == 0) {
                        int idx = k[7] - '0';
                        if (idx >= 0 && idx < PLAT_COUNT) dst = g_cfg.colPlat[idx];
                    }
                    else if (k.size() == 9 && k.compare(0, 8, "colchest") == 0) {
                        int idx = k[8] - '0';
                        if (idx >= 0 && idx < 5) dst = g_cfg.colChest[idx];
                    }
                    if (dst) for (int i = 0; i < 4; i++) dst[i] = c[i];
                }
            }
        }
        current = name;
        snprintf(nameBuf, sizeof nameBuf, "%s", name.c_str());
        return true;
    }

    static void rename_cfg(const std::string &from, const std::string &to) {
        if (from.empty() || to.empty() || from == to) return;
        std::error_code ec;
        auto a = std::filesystem::path(kDir) / (from + ".cfg");
        auto b = std::filesystem::path(kDir) / (to + ".cfg");
        std::filesystem::rename(a, b, ec);
        if (!ec) { current = to; refresh(); }
    }
}

static Display *g_dpy = nullptr;
static Window   g_gameWin = 0;   // where mouse deltas go
static UInputMouse g_uinput;

static int x_keycode(const char *keysym_name) {
    if (!g_dpy) return 0;
    KeySym ks = XStringToKeysym(keysym_name);
    if (ks == NoSymbol) return 0;
    return (int)XKeysymToKeycode(g_dpy, ks);
}

static bool x_key_down(int kc) {
    if (!g_dpy || kc <= 0) return false;
    char keys[32];
    XQueryKeymap(g_dpy, keys);
    return (keys[kc / 8] >> (kc % 8)) & 1;
}


static bool   g_aimHasTarget = false;
static Vec2   g_aimTargetScreen{};

static double g_xtAccX = 0.0, g_xtAccY = 0.0;

static double g_mxGain = 1.0, g_myGain = 1.0;
static double g_prevEx = 0.0, g_prevEy = 0.0;

static inline uint64_t now_ms() {
    using namespace std::chrono;
    return (uint64_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// smoothing divisor, 1 = snap
static inline void active_aim_cfg(int weaponCat, Bind &bind, int &mode, int &bone, float &fov, float &smooth, float &switchDelay) {
    if (weaponCat >= 0 && weaponCat < 5 && g_cfg.weaponCfg[weaponCat].enabled) {
        bind        = g_cfg.weaponCfg[weaponCat].bind;
        mode        = g_cfg.weaponCfg[weaponCat].mode;
        bone        = g_cfg.weaponCfg[weaponCat].bone;
        fov         = g_cfg.weaponCfg[weaponCat].fov;
        smooth      = g_cfg.weaponCfg[weaponCat].smooth;
        switchDelay = g_cfg.weaponCfg[weaponCat].switchDelay;
    } else {
        bind        = g_cfg.aimBind;
        mode        = g_cfg.aimMode;
        bone        = g_cfg.aimBone;
        fov         = g_cfg.aimFov;
        smooth      = g_cfg.aimSmooth;
        switchDelay = g_cfg.aimSwitchDelay;
    }
}

static inline void active_aim_cfg(int weaponCat, Bind &bind, int &mode, int &bone, float &fov, float &smooth) {
    float sd = 0.0f;
    active_aim_cfg(weaponCat, bind, mode, bone, fov, smooth, sd);
}

static inline void active_aim_cfg(int weaponCat, int &bone, float &fov, float &smooth) {
    Bind b{}; int m = 0;
    active_aim_cfg(weaponCat, b, m, bone, fov, smooth);
}

static inline double aim_frac(float smooth) {
    double s = (double)smooth;
    if (s < 1.0) s = 1.0;
    if (s <= 1.0) return 1.0;
    return 1.0 / (1.0 + (s - 1.0) * 0.55);
}

static inline void active_trig_cfg(int weaponCat, Bind &bind, int &mode, float &delay) {
    if (weaponCat >= 0 && weaponCat < 5 && g_cfg.trigWeaponCfg[weaponCat].enabled) {
        bind  = g_cfg.trigWeaponCfg[weaponCat].bind;
        mode  = g_cfg.trigWeaponCfg[weaponCat].mode;
        delay = g_cfg.trigWeaponCfg[weaponCat].delay;
    } else {
        bind  = g_cfg.trigBind;
        mode  = g_cfg.trigMode;
        delay = g_cfg.trigDelay;
    }
}

static uint64_t g_trigAcqMs      = 0;
static uint64_t g_trigLastShotMs = 0;

static void trig_tick(int W, int H) {
    if (!g_cfg.trigEnabled || g_cfg.showMenu) {
        g_trigAcqMs = 0;
        return;
    }

    Bind trigBind = g_cfg.trigBind;
    int trigMode = g_cfg.trigMode;
    float trigDelay = g_cfg.trigDelay;
    {
        std::lock_guard<std::mutex> lk(g_state.mu);
        active_trig_cfg(g_state.localWeaponCat, trigBind, trigMode, trigDelay);
    }

    bool want;
    if (trigBind.type == BIND_NONE) want = true;
    else if (trigMode == 1)         want = g_trigToggleState;
    else                            want = g_raw.down(trigBind);
    if (!want) {
        g_trigAcqMs = 0;
        return;
    }

    const float cx = W * 0.5f, cy = H * 0.5f;
    bool onTarget = false;
    {
        std::lock_guard<std::mutex> lk(g_state.mu);
        if (!g_state.haveCam || g_state.ents.empty() || !g_state.pc) return;
        const Camera &cam = g_state.cam;

        for (const Entity &e : g_state.ents) {
            if (!e.bonesValid || !e.pawn) continue;
            if (e.dying) continue;
            if (g_cfg.trigTeamCheck && g_state.localTeam >= 0 && e.team == g_state.localTeam) continue;
            if (g_cfg.trigVisibleOnly && !e.visible) continue;

            float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
            int valid = 0;
            for (int i = 0; i < bones::Count; i++) {
                Vec2 sp;
                if (!world_to_screen(e.bones[i], cam, W, H, sp)) continue;
                if (sp.x < minX) minX = sp.x;
                if (sp.y < minY) minY = sp.y;
                if (sp.x > maxX) maxX = sp.x;
                if (sp.y > maxY) maxY = sp.y;
                valid++;
            }
            if (valid < 4) continue;
            if (cx >= minX - 2.0f && cx <= maxX + 2.0f &&
                cy >= minY - 2.0f && cy <= maxY + 2.0f) {
                onTarget = true;
                break;
            }
        }
    }

    if (!onTarget) {
        g_trigAcqMs = 0;
        return;
    }

    uint64_t now = now_ms();
    if (g_trigAcqMs == 0) g_trigAcqMs = now;
    if (now - g_trigAcqMs < (uint64_t)trigDelay) return;
    if (now - g_trigLastShotMs < 120) return;

    Display *d = g_dpy;
    if (!d) return;
    Window cur = 0; int rev = 0;
    XGetInputFocus(d, &cur, &rev);
    if (g_gameWin && cur != g_gameWin) return;

    XTestFakeButtonEvent(d, 1, True, CurrentTime);
    XTestFakeButtonEvent(d, 1, False, CurrentTime);
    XFlush(d);
    g_trigLastShotMs = now;
}

static uint64_t g_lastTargetPawn   = 0;
static uint64_t g_switchBlockUntil = 0;

static void aim_tick(int W, int H) {
    g_aimHasTarget = false;
    if (!g_cfg.aimEnabled || g_cfg.showMenu) {
        g_lastTargetPawn = 0;
        g_switchBlockUntil = 0;
        return;
    }

    const float cx = W * 0.5f, cy = H * 0.5f;
    Bind aimBind = g_cfg.aimBind;
    int aimMode = g_cfg.aimMode;
    int aimBone = g_cfg.aimBone;
    float fov = g_cfg.aimFov, aimSmooth = g_cfg.aimSmooth, switchDelay = g_cfg.aimSwitchDelay;
    {
        std::lock_guard<std::mutex> lk(g_state.mu);
        active_aim_cfg(g_state.localWeaponCat, aimBind, aimMode, aimBone, fov, aimSmooth, switchDelay);
    }

    bool want;
    if (aimBind.type == BIND_NONE) want = true;  // unbound = on
    else if (aimMode == 1)         want = g_aimToggleState;
    else                           want = g_raw.down(aimBind);
    if (!want) {
        g_lastTargetPawn = 0;
        g_switchBlockUntil = 0;
        return;
    }

    const float hard2 = fov * fov;

    Camera cam{};
    Vec3 targetPos{};
    Vec2 targetSp{};
    uint64_t bestPawn = 0;
    bool haveScreen = false;
    bool haveTarget = false;

    {
        std::lock_guard<std::mutex> lk(g_state.mu);
        if (!g_state.haveCam || g_state.ents.empty() || !g_state.pc) return;
        cam = g_state.cam;

        float bestD2 = hard2;
        static constexpr int kCandBones[3] = { 15, 0, 7 }; // Head, Neck, Chest/Pelvis
        for (const Entity &e : g_state.ents) {
            if (!e.bonesValid || !e.pawn) continue;
            if (e.dying) continue;
            if (g_cfg.aimTeamCheck && g_state.localTeam >= 0 && e.team == g_state.localTeam) continue;
            if (g_cfg.aimVisibleOnly && !e.visible) continue;

            if (aimBone == 4) {
                for (int bi : kCandBones) {
                    Vec2 sp;
                    if (!world_to_screen(e.bones[bi], cam, W, H, sp)) continue;
                    if (sp.x < -64 || sp.x > W + 64 || sp.y < -64 || sp.y > H + 64) continue;

                    float dx = sp.x - cx, dy = sp.y - cy;
                    float d2 = dx * dx + dy * dy;
                    if (d2 > hard2 || d2 >= bestD2) continue;

                    bestD2     = d2;
                    bestPawn   = e.pawn;
                    targetPos  = e.bones[bi];
                    targetSp   = sp;
                    haveScreen = true;
                    haveTarget = true;
                }
            } else {
                const int bi = (aimBone == 0) ? 15 : (aimBone == 1 ? 0 : 7);
                Vec2 sp;
                if (!world_to_screen(e.bones[bi], cam, W, H, sp)) continue;
                if (sp.x < -64 || sp.x > W + 64 || sp.y < -64 || sp.y > H + 64) continue;

                float dx = sp.x - cx, dy = sp.y - cy;
                float d2 = dx * dx + dy * dy;
                if (d2 > hard2 || d2 >= bestD2) continue;

                bestD2     = d2;
                bestPawn   = e.pawn;
                targetPos  = e.bones[bi];
                targetSp   = sp;
                haveScreen = true;
                haveTarget = true;
            }
        }
    }

    if (!haveTarget) {
        g_lastTargetPawn = 0;
        return;
    }

    if (bestPawn != g_lastTargetPawn) {
        if (g_lastTargetPawn != 0 && switchDelay > 0.0f)
            g_switchBlockUntil = now_ms() + (uint64_t)switchDelay;
        g_lastTargetPawn = bestPawn;
    }
    if (now_ms() < g_switchBlockUntil) return;

    g_aimHasTarget = haveScreen;
    if (haveScreen) g_aimTargetScreen = targetSp;

    const double frac = aim_frac(aimSmooth);

    Display *d = g_dpy;
    if (!d) return;
    Window cur = 0; int rev = 0;
    XGetInputFocus(d, &cur, &rev);
    if (g_gameWin && cur != g_gameWin) return;

    double ex, ey;
    if (haveScreen) {
        ex = targetSp.x - cx;
        ey = targetSp.y - cy;
    } else {
        const double D2R = 3.14159265358979323846 / 180.0;
        const double PI2 = 6.28318530717958647692;
        Vec3 fwd = cam.fwd;
        if (!cam.haveBasis) {
            double P = cam.pitch * D2R, Y = cam.yaw * D2R;
            fwd = { cos(P) * cos(Y), cos(P) * sin(Y), sin(P) };
        }
        double ddx = targetPos.x - cam.loc.x;
        double ddy = targetPos.y - cam.loc.y;
        double ddz = targetPos.z - cam.loc.z;
        double tYawA   = atan2(ddy, ddx);
        double tPitchA = atan2(ddz, sqrt(ddx * ddx + ddy * ddy));
        double cYawA   = atan2(fwd.y, fwd.x);
        double cPitchA = asin(fmax(-1.0, fmin(1.0, fwd.z)));
        double dYawA = tYawA - cYawA;
        while (dYawA >  3.14159265358979323846) dYawA -= PI2;
        while (dYawA < -3.14159265358979323846) dYawA += PI2;
        double dPitchA = tPitchA - cPitchA;

        double fovr   = (double)cam.fov * D2R;
        double fovv_r = 2.0 * atan(tan(fovr * 0.5) * (double)H / (double)W);
        if (fovr < 1e-4 || fovv_r < 1e-4) return;
        ex =  dYawA   * ((double)W / fovr);
        ey = -dPitchA * ((double)H / fovv_r);
    }

    if (ex * g_prevEx < 0.0) g_mxGain = fmax(0.25, g_mxGain * 0.6);
    else                     g_mxGain = fmin(1.0, g_mxGain * 1.2);
    if (ey * g_prevEy < 0.0) g_myGain = fmax(0.25, g_myGain * 0.6);
    else                     g_myGain = fmin(1.0, g_myGain * 1.2);
    g_prevEx = ex; g_prevEy = ey;

    double mx = ex * frac * g_mxGain;
    double my = ey * frac * g_myGain;
    const double CAP = 600.0;                  // max delta per tick
    if (mx >  CAP) mx =  CAP;
    if (mx < -CAP) mx = -CAP;
    if (my >  CAP) my =  CAP;
    if (my < -CAP) my = -CAP;

    g_xtAccX += mx; g_xtAccY += my;
    int ix = (int)g_xtAccX, iy = (int)g_xtAccY;
    g_xtAccX -= ix; g_xtAccY -= iy;
    if (!ix && !iy) return;

    // send in chunks, the engine clamps big deltas
    while (ix || iy) {
        int sx = ix, sy = iy;
        if (sx >  200) sx =  200;
        if (sx < -200) sx = -200;
        if (sy >  200) sy =  200;
        if (sy < -200) sy = -200;
        if (!g_uinput.move(sx, sy)) xtest_move(g_dpy, sx, sy);
        ix -= sx; iy -= sy;
    }
}

static void draw_text_outlined(ImDrawList *dl, ImVec2 p, ImU32 col, const char *txt) {
    dl->AddText(ImVec2(p.x + 1, p.y + 1), IM_COL32(0, 0, 0, 220), txt);
    dl->AddText(p, col, txt);
}

static inline ImU32 c4(const float c[4]) {
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3]));
}

static void render_esp(ImDrawList *dl, int W, int H) {
    std::lock_guard<std::mutex> lk(g_state.mu);
    if (!g_state.haveCam || !g_cfg.enabled) return;
    const Camera &cam = g_state.cam;

    for (const Entity &e : g_state.ents) {
        if (g_cfg.teamCheck && g_state.localTeam >= 0 && e.team == g_state.localTeam) continue;
        if (g_cfg.espDistance > 0.0f && e.distance > (double)g_cfg.espDistance) continue;
        if (!e.bonesValid) continue;

        Vec2 sp[bones::Count];
        bool ok[bones::Count];
        for (int i = 0; i < bones::Count; i++)
            ok[i] = world_to_screen(e.bones[i], cam, W, H, sp[i]);

        // root to head
        const int iRoot = 14, iHead = 15, iHeadC = 16;
        if (g_cfg.box && ok[iRoot] && ok[iHead]) {
            float top = sp[iHead].y, bot = sp[iRoot].y;
            float hgt = bot - top;
            if (hgt > 4 && hgt < H * 2) {
                float w = hgt * 0.45f;
                float cx = (sp[iRoot].x + sp[iHead].x) * 0.5f;
                ImVec2 a(cx - w * 0.5f, top), b(cx + w * 0.5f, bot);
                if (g_cfg.boxFill) dl->AddRectFilled(a, b, c4(g_cfg.colBoxFill));
                dl->AddRect(a, b, c4(g_cfg.colBox), 0, 0, 1.4f);
            }
        }

        if (g_cfg.headCircle && ok[iHead] && ok[iHeadC]) {
            float r = fabsf(sp[iHead].y - sp[iHeadC].y) * 0.7f + 2.0f;
            dl->AddCircle(ImVec2(sp[iHead].x, sp[iHead].y - r * 0.3f), r, c4(g_cfg.colBox), 16, 1.2f);
        }

        if (g_cfg.skeleton) {
            static const int chains[][6] = {
                {0, 1, 2, 3, -1, 0},   // left arm
                {0, 4, 5, 6, -1, 0},   // right arm
                {7, 0, -1, 0, 0, 0},   // spine
                {7, 8, 9, 12, -1, 0},  // left leg
                {7, 10, 11, 13, -1, 0},// right leg
            };
            ImU32 sk = c4(g_cfg.colSkel);
            for (auto &ch : chains) {
                for (int k = 0; k + 1 < 6 && ch[k + 1] >= 0; k++) {
                    int a = ch[k], b = ch[k + 1];
                    if (ok[a] && ok[b])
                        dl->AddLine(ImVec2(sp[a].x, sp[a].y), ImVec2(sp[b].x, sp[b].y), sk, 1.3f);
                }
            }
        }

        if (g_cfg.names && ok[iHead]) {
            // build "Name" or "[PS5] Name" with the tag in its own color
            const bool hasPlat = g_cfg.platform && !e.platform.empty() && !e.isBot;
            char tag[16] = {};
            if (hasPlat) snprintf(tag, sizeof tag, "[%s]", e.platform.c_str());

            const char *nm = e.name.c_str();
            ImVec2 tsN = ImGui::CalcTextSize(nm);
            ImVec2 tsT = hasPlat ? ImGui::CalcTextSize(tag) : ImVec2(0, 0);
            float total = tsT.x + tsN.x + (hasPlat ? 4.0f : 0.0f);
            float x0 = sp[iHead].x - total * 0.5f;
            float y0 = sp[iHead].y - 18.0f;
            if (hasPlat) {
                ImU32 pc = c4(g_cfg.colPlat[(e.platformId >= 0 && e.platformId < PLAT_COUNT)
                                            ? e.platformId : 0]);
                draw_text_outlined(dl, ImVec2(x0, y0), pc, tag);
                x0 += tsT.x + 4.0f;
            }
            // bots get their own color so BOT is readable at a glance
            ImU32 nc = e.isBot ? IM_COL32(255, 90, 90, 255) : c4(g_cfg.colName);
            draw_text_outlined(dl, ImVec2(x0, y0), nc, nm);
        }

        if (g_cfg.distance && e.distance > 0) {
            float bx = 0, by = 0;
            bool havePos = false;
            float maxY = -1e9f, sumX = 0; int cnt = 0;
            for (int i = 0; i < bones::Count; i++) {
                if (!ok[i]) continue;
                if (sp[i].y > maxY) maxY = sp[i].y;
                sumX += sp[i].x; cnt++;
            }
            if (cnt >= 2) { bx = sumX / cnt; by = maxY + 4.0f; havePos = true; }
            else if (ok[iHead]) { bx = sp[iHead].x; by = sp[iHead].y + 18.0f; havePos = true; }
            if (havePos) {
                char dbuf[32];
                snprintf(dbuf, sizeof dbuf, "%.0fm", e.distance);
                ImVec2 ts = ImGui::CalcTextSize(dbuf);
                draw_text_outlined(dl, ImVec2(bx - ts.x * 0.5f, by), c4(g_cfg.colName), dbuf);
            }
        }

        if (g_cfg.snapline && ok[iHead]) {
            float ay = (g_cfg.snaplinePos == 0) ? 0.0f
                     : (g_cfg.snaplinePos == 1) ? H * 0.5f
                     : (float)H;
            dl->AddLine(ImVec2(W * 0.5f, ay), ImVec2(sp[iHead].x, sp[iHead].y),
                        c4(g_cfg.colSnapline), 1.0f);
        }
    }
}

static void render_loot(ImDrawList *dl, int W, int H) {
    std::lock_guard<std::mutex> lk(g_state.mu);
    if (!g_state.haveCam || !g_cfg.chestEsp) return;
    const Camera &cam = g_state.cam;

    double range = (double)g_cfg.chestRange;
    if (range <= 0.0) range = 1.0e9;

    for (const LootItem &li : g_state.loot) {
        if (li.opened && g_cfg.chestHideOpened) continue;

        double dx = li.pos.x - cam.loc.x;
        double dy = li.pos.y - cam.loc.y;
        double dz = li.pos.z - cam.loc.z;
        double dist = sqrt(dx * dx + dy * dy + dz * dz) / 100.0;   // uu to m
        if (dist > range) continue;

        Vec3 top{ li.pos.x, li.pos.y, li.pos.z + 78.0 };
        Vec2 a, b;
        if (!world_to_screen(li.pos, cam, W, H, a)) continue;
        if (!world_to_screen(top, cam, W, H, b)) continue;

        float hgt = a.y - b.y;
        if (!(hgt > 2.0f && hgt < (float)H * 1.5f)) continue;
        float wid = hgt * 0.78f;

        int bucket = li.rarity <= 1 ? 0 : (li.rarity == 2 ? 1 : (li.rarity == 3 ? 2 : (li.rarity == 4 ? 3 : 4)));
        float col[4] = { g_cfg.colChest[bucket][0], g_cfg.colChest[bucket][1],
                         g_cfg.colChest[bucket][2], g_cfg.colChest[bucket][3] };
        if (li.opened) col[3] *= 0.35f;
        // fade over the last third of the range
        float fade = 1.0f;
        if (dist > range * 0.66) fade = (float)(1.0 - (dist - range * 0.66) / (range * 0.34));
        if (fade < 0.15f) fade = 0.15f;
        col[3] *= fade;
        ImU32 c = c4(col);

        ImVec2 p0(a.x - wid * 0.5f, b.y), p1(a.x + wid * 0.5f, a.y);
        dl->AddRect(p0, p1, c, 0.0f, 0, 1.3f);

        float tick = wid * 0.28f;
        dl->AddLine(ImVec2(p0.x, p0.y), ImVec2(p0.x + tick, p0.y), c, 1.8f);
        dl->AddLine(ImVec2(p0.x, p0.y), ImVec2(p0.x, p0.y + tick), c, 1.8f);
        dl->AddLine(ImVec2(p1.x, p0.y), ImVec2(p1.x - tick, p0.y), c, 1.8f);
        dl->AddLine(ImVec2(p1.x, p0.y), ImVec2(p1.x, p0.y + tick), c, 1.8f);
        dl->AddLine(ImVec2(p0.x, p1.y), ImVec2(p0.x + tick, p1.y), c, 1.8f);
        dl->AddLine(ImVec2(p0.x, p1.y), ImVec2(p0.x, p1.y - tick), c, 1.8f);
        dl->AddLine(ImVec2(p1.x, p1.y), ImVec2(p1.x - tick, p1.y), c, 1.8f);
        dl->AddLine(ImVec2(p1.x, p1.y), ImVec2(p1.x, p1.y - tick), c, 1.8f);

        if (g_cfg.chestLabels) {
            char buf[48];
            snprintf(buf, sizeof buf, "%.0fm", dist);
            ImVec2 ts = ImGui::CalcTextSize(buf);
            draw_text_outlined(dl, ImVec2(a.x - ts.x * 0.5f, a.y + 1.0f), c, buf);
        }
    }
}

// fov ring + target marker, ignores the esp master switch
static void render_aim_ui(ImDrawList *dl, int W, int H) {
    if (g_cfg.aimEnabled && g_cfg.aimDrawFov) {
        int cat = -1;
        { std::lock_guard<std::mutex> lk(g_state.mu); cat = g_state.localWeaponCat; }
        int b; float fov, sm;
        active_aim_cfg(cat, b, fov, sm);
        dl->AddCircle(ImVec2(W * 0.5f, H * 0.5f), fov,
                      c4(g_cfg.colFov), 64, 1.0f);
    }
    if (g_cfg.aimDrawTarget && g_aimHasTarget) {
        dl->AddCircle(ImVec2(g_aimTargetScreen.x, g_aimTargetScreen.y), 7.0f,
                      c4(g_cfg.colTarget), 18, 1.6f);
    }
}

// Draggable spectator box. Lives in its own ImGui window so the user can move
// it by the title bar; that needs the menu open, because the overlay is a
// click-through window the rest of the time.
static void render_spectators() {
    if (!g_cfg.spectateList) return;

    std::vector<Spectator> list;
    {
        std::lock_guard<std::mutex> lk(g_state.mu);
        list = g_state.specs;
    }
    if (list.empty()) return;

    ImGui::SetNextWindowPos(ImVec2(g_cfg.specPos[0], g_cfg.specPos[1]), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(210.0f, 0.0f), ImGuiCond_FirstUseEver);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.063f, 0.067f, 0.078f, 0.94f));
    ImGui::Begin("Spectators", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                 ImGuiWindowFlags_NoScrollbar);

    for (const Spectator &s : list) {
        int secs = (int)(s.seconds + 0.5);
        ImGui::TextUnformatted(s.name.c_str());
        if (!s.platform.empty()) {
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::TextDisabled("%s", s.platform.c_str());
        }
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::TextDisabled("[%ds]", secs);
    }

    const ImVec2 pos = ImGui::GetWindowPos();
    if (pos.x != g_cfg.specPos[0] || pos.y != g_cfg.specPos[1]) {
        g_cfg.specPos[0] = pos.x;
        g_cfg.specPos[1] = pos.y;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !cfg::current.empty())
            cfg::save(cfg::current);
    }

    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

static void make_override_redirect(GLFWwindow *win) {
    Display *dpy = glfwGetX11Display();
    Window xwin = glfwGetX11Window(win);
    XSetWindowAttributes attrs;
    attrs.override_redirect = True;
    XChangeWindowAttributes(dpy, xwin, CWOverrideRedirect, &attrs);
    XFlush(dpy);
}

static void set_input_interactive(GLFWwindow *win, bool interactive) {
    Display *dpy = glfwGetX11Display();
    Window xwin = glfwGetX11Window(win);
    static int last = -1;   // force first apply
    if ((int)interactive == last) return;
    last = (int)interactive;
#ifdef GLFW_MOUSE_PASSTHROUGH
    glfwSetWindowAttrib(win, GLFW_MOUSE_PASSTHROUGH, interactive ? GLFW_FALSE : GLFW_TRUE);
#endif
    if (!interactive) {
        XRectangle r{ 0, 0, 0, 0 };
        XShapeCombineRectangles(dpy, xwin, ShapeInput, 0, 0, &r, 1, ShapeSet, Unsorted);
    } else {
        XRectangle r{ 0, 0, 32767, 32767 };
        XShapeCombineRectangles(dpy, xwin, ShapeInput, 0, 0, &r, 1, ShapeSet, Unsorted);
    }
    XFlush(dpy);
}

static void raise_overlay(GLFWwindow *win) {
    Display *dpy = glfwGetX11Display();
    Window xwin = glfwGetX11Window(win);
    XRaiseWindow(dpy, xwin);
    XFlush(dpy);
}

static inline void field(const char *label) {
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1);
}

static inline void color_row(const char *label, const char *id, float c[4]) {
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1);
    ImGui::ColorEdit4(id, c, ImGuiColorEditFlags_NoInputs |
                             ImGuiColorEditFlags_AlphaBar  |
                             ImGuiColorEditFlags_AlphaPreviewHalf);
}

int main(int argc, char **argv) {
    const char *proc = "FortniteClient-Win64-Shipping.exe";
    if (argc > 1 && argv[1][0] != '-') proc = argv[1];

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--nametest")) {
            // Round-trip the keystream against known display names. Encoding is
            // the inverse of namecrypt::decode, so a correct decoder must give
            // back the original string, NUL included.
            static const char *vectors[] = { "Player", "Ninja", "Bob",
                                             "xX_sweat_Xx", "A", "PurpleFrog42" };
            int fails = 0;
            for (const char *v : vectors) {
                char16_t buf[namecrypt::maxLen + 1] = {};
                int32_t n = 0;
                for (const char *p = v; *p && n < namecrypt::maxLen - 1; p++)
                    buf[n++] = (char16_t)(unsigned char)*p;
                char16_t want[namecrypt::maxLen + 1] = {};
                for (int32_t k = 0; k < n; k++) want[k] = buf[k];

                const int32_t count = n + 1;   // terminator included
                uint32_t key = namecrypt::key((uint32_t)count);
                for (int32_t k = 0; k < n; k++, key += namecrypt::step)
                    buf[k] = (char16_t)(buf[k] - (key & namecrypt::charMask));

                namecrypt::decode(buf, count);
                const bool ok = namecrypt::plausible(buf, count) &&
                                memcmp(buf, want, (size_t)count * sizeof(char16_t)) == 0;
                std::string s;
                if (ok) namecrypt::to_utf8(buf, n, s);
                printf("[nametest] %-14s count=%2d ok=%d -> '%s'\n",
                       v, count, ok ? 1 : 0, s.c_str());
                if (!ok) fails++;
            }
            printf("[nametest] %d/%zu passed\n",
                   (int)(sizeof(vectors) / sizeof(vectors[0])) - fails,
                   sizeof(vectors) / sizeof(vectors[0]));
            return fails ? 1 : 0;
        }
        if (!strcmp(argv[i], "--configtest")) {
            cfg::ensure_dir();
            cfg::refresh();
            g_cfg.box = false; g_cfg.names = false;
            g_cfg.menuBind = Bind{ BIND_KEY, 118 };
            cfg::save("selftestcfg");
            g_cfg.box = true; g_cfg.names = true;
            g_cfg.menuBind = Bind{ BIND_NONE, 0 };
            bool ok = cfg::load("selftestcfg");
            printf("[configtest] load=%d box=%d names=%d menutype=%d menucode=%d list=%zu current=%s\n",
                   ok, g_cfg.box, g_cfg.names, g_cfg.menuBind.type, g_cfg.menuBind.code,
                   cfg::list.size(), cfg::current.c_str());
            return 0;
        }
    }

    int rc = mem_open(&g_mem, proc);
    if (rc != 0) {
        fprintf(stderr, "[!] could not open target '%s' (rc=%d)\n", proc, rc);
        fprintf(stderr, "    pid=%d base=0x%lx\n", g_mem.pid, (unsigned long)g_mem.base);
        return 1;
    }
    printf("[+] target pid=%d base=0x%lx\n", g_mem.pid, (unsigned long)g_mem.base);

    bool selftest = false, dumpBones = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--selftest")) selftest = true;
        if (!strcmp(argv[i], "--bones")) dumpBones = true;
    }
    if (selftest) {
        Frame f;
        // keep local pawn for lobby validation
        uint64_t world = resolve_world(&g_mem);
        uint64_t localPawn = 0;
        if (world) {
            uint64_t gi = rd64(&g_mem, world + off::UWorld_OwningGameInstance);
            uint64_t lpArr = ptr_ok(&g_mem, gi) ? rd64(&g_mem, gi + off::UGameInstance_LocalPlayers) : 0;
            uint64_t lp = ptr_ok(&g_mem, lpArr) ? rd64(&g_mem, lpArr) : 0;
            uint64_t pc = ptr_ok(&g_mem, lp) ? rd64(&g_mem, lp + off::ULocalPlayer_PlayerController) : 0;
            localPawn = ptr_ok(&g_mem, pc) ? rd64(&g_mem, pc + off::APlayerController_AcknowledgedPawn) : 0;
        }
        (void)localPawn;
        printf("[selftest] localPawn(from AcknowledgedPawn)=0x%lx\n", (unsigned long)localPawn);
        {
            uint64_t gi2 = world ? rd64(&g_mem, world + off::UWorld_OwningGameInstance) : 0;
            uint64_t lpArr2 = ptr_ok(&g_mem, gi2) ? rd64(&g_mem, gi2 + off::UGameInstance_LocalPlayers) : 0;
            uint64_t lp2 = ptr_ok(&g_mem, lpArr2) ? rd64(&g_mem, lpArr2) : 0;
            uint64_t pc2 = ptr_ok(&g_mem, lp2) ? rd64(&g_mem, lp2 + off::ULocalPlayer_PlayerController) : 0;
            printf("[selftest] pc=0x%lx  pc+0x2B8(Pawn)=0x%lx  pc+0x320(AckPawn)=0x%lx  pc+0x280(PS)=0x%lx\n",
                   (unsigned long)pc2,
                   (unsigned long)(ptr_ok(&g_mem, pc2) ? rd64(&g_mem, pc2 + 0x2B8) : 0),
                   (unsigned long)(ptr_ok(&g_mem, pc2) ? rd64(&g_mem, pc2 + 0x320) : 0),
                   (unsigned long)(ptr_ok(&g_mem, pc2) ? rd64(&g_mem, pc2 + 0x280) : 0));
        }
        build_frame(&g_mem, f, 0);
        printf("[selftest] worldOk=%d haveCam=%d localTeam=%d entities=%zu worldSeconds=%.2f\n",
               f.worldOk, f.haveCam, f.localTeam, f.ents.size(), f.worldSeconds);
        if (f.haveCam)
            printf("  cam loc=(%.1f, %.1f, %.1f) pitch=%.1f yaw=%.1f fov=%.1f\n",
                   f.cam.loc.x, f.cam.loc.y, f.cam.loc.z, f.cam.pitch, f.cam.yaw, f.cam.fov);
        int onscreen = 0, total = 0;
        for (auto &e : f.ents) {
            printf("  ent pawn=0x%lx ps=0x%lx name='%s' plat='%s' team=%d bot=%d spec=%d dist=%.1fm bones=%d vis=%d dying=%d\n",
                   (unsigned long)e.pawn, (unsigned long)e.playerState, e.name.c_str(),
                   e.platform.c_str(), e.team, e.isBot, e.isSpectator, e.distance, e.bonesValid,
                   e.visible ? 1 : 0, e.dying ? 1 : 0);
            if (e.bonesValid) {
                for (int i = 0; i < bones::Count; i++) {
                    Vec2 p;
                    total++;
                    if (world_to_screen(e.bones[i], f.cam, 1920, 1080, p)) {
                        if (p.x >= 0 && p.x < 1920 && p.y >= 0 && p.y < 1080) onscreen++;
                    }
                }
                Vec2 hp;
                if (world_to_screen(e.bones[15], f.cam, 1920, 1080, hp))
                    printf("      head screen=(%.0f, %.0f)\n", hp.x, hp.y);

                // dump all bones to find the real head
                uint64_t mesh = rd64(&g_mem, e.pawn + off::ACharacter_Mesh);
                uint64_t arr = rd64(&g_mem, mesh + off::USkinnedMesh_ComponentSpaceTransforms);
                int32_t num = rd<int32_t>(&g_mem, mesh + off::USkinnedMesh_ComponentSpaceTransforms + 0x8);
                Transform ctw = read_transform(&g_mem, mesh + off::USceneComponent_ComponentToWorld);
                if (dumpBones) {
                    printf("      --- bone dump (%d) ---\n", num);
                    int best = -1; double bestZ = -1e30;
                    for (int id = 0; id < num && id < 200; id++) {
                        Transform bt = read_transform(&g_mem, arr + (uint64_t)id * 0x60);
                        Vec3 w = transform_pos(ctw, bt.t);
                        if (w.z > bestZ) { bestZ = w.z; best = id; }
                        if (id < 20 || (id >= 60 && id <= 90)) {
                            Vec2 sp2;
                            bool on = world_to_screen(w, f.cam, 1920, 1080, sp2);
                            printf("      bone[%3d] w=(%.1f,%.1f,%.1f) scr=(%.0f,%.0f)%s\n",
                                   id, w.x, w.y, w.z, on ? sp2.x : -1, on ? sp2.y : -1, on ? "" : " BEHIND");
                        }
                    }
                    printf("      HIGHEST bone id=%d z=%.1f\n", best, bestZ);
                }
            }
        }
        printf("[selftest] bones projected onscreen %d/%d\n", onscreen, total);
        printf("[selftest] spectators=%zu\n", f.specs.size());
        for (auto &s : f.specs)
            printf("  spec name='%s' plat='%s' [%ds]\n", s.name.c_str(), s.platform.c_str(), (int)(s.seconds + 0.5));
        return 0;
    }

    cfg::ensure_dir();
    cfg::refresh();

    if (!glfwInit()) { fprintf(stderr, "[!] glfwInit failed\n"); return 1; }

    g_dpy = glfwGetX11Display();
    g_raw.open();                         // xi2 raw input
    if (!g_uinput.open()) {
        xtest_load();                         // fallback if /dev/uinput unavailable
    }
    int endKeycode = x_keycode("End");

    if (std::filesystem::exists(std::filesystem::path(cfg::kDir) / "default.cfg"))
        cfg::load("default");
    else
        cfg::save("default");

    if (g_cfg.menuBind.type == BIND_NONE) {
        g_cfg.menuBind = Bind{ BIND_KEY, x_keycode("Insert") };
        cfg::save(cfg::current.empty() ? "default" : cfg::current);
    }

    glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    glfwWindowHint(GLFW_FLOATING, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
#ifdef GLFW_MOUSE_PASSTHROUGH
    glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, GLFW_TRUE);
#endif
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor *mon = glfwGetPrimaryMonitor();
    const GLFWvidmode *vm = glfwGetVideoMode(mon);
    int W = vm ? vm->width : 1920;
    int H = vm ? vm->height : 1080;

    GLFWwindow *win = glfwCreateWindow(W, H, "ez.gg", nullptr, nullptr);
    if (!win) { fprintf(stderr, "[!] window create failed\n"); glfwTerminate(); return 1; }
    make_override_redirect(win);      // before map
    glfwSetWindowPos(win, 0, 0);
    glfwShowWindow(win);
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    {
        ImFontConfig fc{};
        fc.FontDataOwnedByAtlas = false;
        io.Fonts->AddFontFromMemoryTTF((void *)arial_ttf, (int)sizeof(arial_ttf), 15.0f, &fc);
    }
    ImGui::StyleColorsDark();
    {
        ImGuiStyle &st = ImGui::GetStyle();
        st.WindowTitleAlign  = ImVec2(0.5f, 0.5f);
        st.WindowRounding    = 0.0f;
        st.ChildRounding     = 0.0f;
        st.FrameRounding     = 0.0f;
        st.PopupRounding     = 0.0f;
        st.ScrollbarRounding = 0.0f;
        st.GrabRounding      = 0.0f;
        st.TabRounding       = 0.0f;
        st.WindowBorderSize  = 1.0f;
        st.ChildBorderSize   = 1.0f;
        st.FrameBorderSize   = 1.0f;
        st.TabBorderSize     = 0.0f;
        st.WindowPadding     = ImVec2(12.0f, 12.0f);
        st.FramePadding      = ImVec2(8.0f, 5.0f);
        st.ItemSpacing       = ImVec2(8.0f, 6.0f);
        ImVec4 *c = st.Colors;
        c[ImGuiCol_Text]                 = ImVec4(0.898f, 0.898f, 0.910f, 1.00f); // #E5E5E8
        c[ImGuiCol_TextDisabled]         = ImVec4(0.573f, 0.576f, 0.612f, 1.00f); // #92939C
        c[ImGuiCol_WindowBg]             = ImVec4(0.063f, 0.067f, 0.078f, 1.00f); // #101114
        c[ImGuiCol_ChildBg]              = ImVec4(0.098f, 0.102f, 0.122f, 1.00f); // #191A1F
        c[ImGuiCol_PopupBg]              = ImVec4(0.082f, 0.086f, 0.102f, 1.00f); // #15161A
        c[ImGuiCol_Border]               = ImVec4(0.188f, 0.192f, 0.220f, 1.00f); // #303138
        c[ImGuiCol_BorderShadow]         = ImVec4(0.000f, 0.000f, 0.000f, 0.00f);
        c[ImGuiCol_TitleBg]              = ImVec4(0.063f, 0.067f, 0.078f, 1.00f);
        c[ImGuiCol_TitleBgActive]        = ImVec4(0.082f, 0.086f, 0.102f, 1.00f);
        c[ImGuiCol_FrameBg]              = ImVec4(0.125f, 0.129f, 0.153f, 1.00f); // #202127
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.155f, 0.160f, 0.188f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.185f, 0.190f, 0.225f, 1.00f);
        c[ImGuiCol_CheckMark]            = ImVec4(0.259f, 0.549f, 0.980f, 1.00f); // #428CFA
        c[ImGuiCol_SliderGrab]           = ImVec4(0.259f, 0.549f, 0.980f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = ImVec4(0.350f, 0.620f, 1.000f, 1.00f);
        c[ImGuiCol_Button]               = ImVec4(0.125f, 0.129f, 0.153f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.165f, 0.170f, 0.200f, 1.00f);
        c[ImGuiCol_ButtonActive]         = ImVec4(0.259f, 0.549f, 0.980f, 1.00f);
        c[ImGuiCol_Tab]                  = ImVec4(0.082f, 0.086f, 0.102f, 1.00f);
        c[ImGuiCol_TabHovered]           = ImVec4(0.145f, 0.150f, 0.176f, 1.00f);
        c[ImGuiCol_TabActive]            = ImVec4(0.125f, 0.129f, 0.153f, 1.00f);
        c[ImGuiCol_Header]               = ImVec4(0.125f, 0.129f, 0.153f, 1.00f);
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.165f, 0.170f, 0.200f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(0.259f, 0.549f, 0.980f, 0.35f);
        c[ImGuiCol_Separator]            = ImVec4(0.18f, 0.19f, 0.23f, 1.00f);
    }
    ImGui_ImplGlfw_InitForOpenGL(win, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    set_input_interactive(win, g_cfg.showMenu);

    std::thread reader(reader_thread);

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();

        g_raw.poll();

        int pressType = BIND_NONE, pressCode = 0;
        if (g_raw.nPress > 0) {
            pressType = g_raw.presses[0] >> 16;
            pressCode = g_raw.presses[0] & 0xFFFF;
        }

        if (cfg::waitingKey) {
            if (pressType) {
                g_cfg.menuBind = Bind{ pressType, pressCode };
                cfg::waitingKey = false;
                cfg::save(cfg::current);
            }
        } else if (g_aimBindWaitCat >= -1) {
            if (pressType) {
                if (g_aimBindWaitCat == -1)
                    g_cfg.aimBind = Bind{ pressType, pressCode };
                else if (g_aimBindWaitCat >= 0 && g_aimBindWaitCat < 5)
                    g_cfg.weaponCfg[g_aimBindWaitCat].bind = Bind{ pressType, pressCode };
                g_aimBindWaitCat = -2;
                g_aimToggleState = false;
                cfg::save(cfg::current);
            }
        } else if (g_trigBindWaitCat >= -1) {
            if (pressType) {
                if (g_trigBindWaitCat == -1)
                    g_cfg.trigBind = Bind{ pressType, pressCode };
                else if (g_trigBindWaitCat >= 0 && g_trigBindWaitCat < 5)
                    g_cfg.trigWeaponCfg[g_trigBindWaitCat].bind = Bind{ pressType, pressCode };
                g_trigBindWaitCat = -2;
                g_trigToggleState = false;
                cfg::save(cfg::current);
            }
        } else if (pressType && g_cfg.menuBind.type == pressType && g_cfg.menuBind.code == pressCode) {
            g_cfg.showMenu = !g_cfg.showMenu;
        }

        // toggle mode
        {
            int cat = -1;
            { std::lock_guard<std::mutex> lk(g_state.mu); cat = g_state.localWeaponCat; }
            Bind activeBind{}; int activeMode = 0, b = 0; float f = 0.0f, s = 0.0f;
            active_aim_cfg(cat, activeBind, activeMode, b, f, s);
            if (activeMode == 1 && activeBind.type != BIND_NONE) {
                for (int i = 0; i < g_raw.nPress; i++) {
                    int t = g_raw.presses[i] >> 16, c = g_raw.presses[i] & 0xFFFF;
                    if (t == activeBind.type && c == activeBind.code)
                        g_aimToggleState = !g_aimToggleState;
                }
            } else {
                g_aimToggleState = false;
            }
        }
        {
            int cat = -1;
            { std::lock_guard<std::mutex> lk(g_state.mu); cat = g_state.localWeaponCat; }
            Bind activeBind{}; int activeMode = 0; float d = 0.0f;
            active_trig_cfg(cat, activeBind, activeMode, d);
            if (activeMode == 1 && activeBind.type != BIND_NONE) {
                for (int i = 0; i < g_raw.nPress; i++) {
                    int t = g_raw.presses[i] >> 16, c = g_raw.presses[i] & 0xFFFF;
                    if (t == activeBind.type && c == activeBind.code)
                        g_trigToggleState = !g_trigToggleState;
                }
            } else {
                g_trigToggleState = false;
            }
        }

        if (endKeycode && x_key_down(endKeycode)) break;

        // keep on top, sync input mode
        static auto lastRaise = std::chrono::steady_clock::now();
        auto nowT = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(nowT - lastRaise).count() >= 200) {
            raise_overlay(win);
            lastRaise = nowT;
        }
        set_input_interactive(win, g_cfg.showMenu);

        static bool focusMine = false;
        static Window prevFocus = 0;
        {
            Display *d = glfwGetX11Display();
            Window xw = glfwGetX11Window(win);
            Window cur = 0; int rev = 0;
            XGetInputFocus(d, &cur, &rev);
            if (cur && cur != xw && cur != PointerRoot && cur != None) g_gameWin = cur;

            if (g_cfg.showMenu && !focusMine) {
                if (g_gameWin) prevFocus = g_gameWin;
                XRaiseWindow(d, xw);
                XSetInputFocus(d, xw, RevertToParent, CurrentTime);
                XFlush(d);
                focusMine = true;
            } else if (!g_cfg.showMenu && focusMine) {
                if (prevFocus) XSetInputFocus(d, prevFocus, RevertToParent, CurrentTime);
                XFlush(d);
                focusMine = false;
            }
        }

        glfwGetFramebufferSize(win, &W, &H);

        g_scanLoot.store(g_cfg.chestEsp, std::memory_order_relaxed);

        if (getenv("FCHEAT_DEBUG")) {
            static auto lastDbg = std::chrono::steady_clock::now();
            auto nowDbg = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(nowDbg - lastDbg).count() > 1000) {
                lastDbg = nowDbg;
                std::lock_guard<std::mutex> lk(g_state.mu);
                double md = 1e18;
                int inr = 0;
                for (const LootItem &li : g_state.loot) {
                    double dx = li.pos.x - g_state.cam.loc.x;
                    double dy = li.pos.y - g_state.cam.loc.y;
                    double dz = li.pos.z - g_state.cam.loc.z;
                    double d = sqrt(dx * dx + dy * dy + dz * dz) / 100.0;
                    if (d < md) md = d;
                    if (d <= (double)g_cfg.chestRange) inr++;
                }
                fprintf(stderr, "[loot] n=%zu chest=%d nearest=%.1fm inRange=%d actors=%d boxes=%d pawns=%d ents=%zu levels=%d\n",
                        g_state.loot.size(), (int)g_cfg.chestEsp,
                        g_state.loot.empty() ? -1.0 : md, inr,
                        g_state.dbgActors, g_state.dbgBoxes, g_state.dbgPawns, g_state.ents.size(),
                        g_state.dbgLevels);
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImDrawList *dl = ImGui::GetBackgroundDrawList();
        aim_tick(W, H);
        trig_tick(W, H);
        render_esp(dl, W, H);
        render_loot(dl, W, H);
        render_aim_ui(dl, W, H);

        if (g_cfg.watermark) {
            static const char *wmUser = []() -> const char * {
                const char *u = getenv("SUDO_USER");
                if (!u || !*u) u = getenv("USER");
                if (!u || !*u) {
                    struct passwd *pw = getpwuid(getuid());
                    if (pw && pw->pw_name) u = pw->pw_name;
                }
                return (u && *u) ? u : "user";
            }();
            char wm[128];
            snprintf(wm, sizeof wm, "ez.gg | %s | %.0f fps", wmUser, io.Framerate);
            ImVec2 ts = ImGui::CalcTextSize(wm);
            ImVec2 p0(12.0f, 12.0f);
            ImVec2 p1(p0.x + ts.x + 16.0f, p0.y + ts.y + 10.0f);
            dl->AddRectFilled(p0, p1, IM_COL32(18, 18, 23, 235));
            dl->AddRect(p0, p1, IM_COL32(51, 54, 64, 255));
            dl->AddRectFilled(p0, ImVec2(p1.x, p0.y + 2.0f), IM_COL32(66, 140, 250, 255));
            dl->AddText(ImVec2(p0.x + 8.0f, p0.y + 5.0f), IM_COL32(235, 238, 245, 255), wm);
        }

        render_spectators();

        if (g_cfg.showMenu) {
            ImGui::SetNextWindowPos(ImVec2(20, 20), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(540, 460), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSizeConstraints(ImVec2(440, 340), ImVec2(FLT_MAX, FLT_MAX));
            ImGui::Begin("ez.gg", nullptr, ImGuiWindowFlags_NoCollapse);

            bool changed = false;
            auto inline_color = [&](const char *id, float col[4]) {
                ImGui::SameLine();
                changed |= ImGui::ColorEdit4(id, col,
                    ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_AlphaBar);
            };

            static int activeTab = 0; // 0:Aimbot, 1:Triggerbot, 2:Player, 3:World, 4:Other, 5:Config, 6:Debug
            ImGui::BeginChild("##sidebar", ImVec2(125.0f, 0.0f), true);
            {
                auto sub_item = [&](int id, const char *label) {
                    ImGui::Indent(8.0f);
                    if (ImGui::Selectable(label, activeTab == id, 0, ImVec2(0.0f, 22.0f)))
                        activeTab = id;
                    ImGui::Unindent(8.0f);
                };

                ImGui::TextDisabled("Legit");
                sub_item(0, "Aimbot");
                sub_item(1, "Triggerbot");
                ImGui::Spacing();

                ImGui::TextDisabled("Visuals");
                sub_item(2, "Player");
                sub_item(3, "World");
                ImGui::Spacing();

                ImGui::TextDisabled("Misc");
                sub_item(4, "Other");
                sub_item(5, "Config");
                sub_item(6, "Debug");
            }
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::BeginChild("##content", ImVec2(0.0f, 0.0f), false);

            if (activeTab == 0) {
                    static const char *modes[]     = { "Hold", "Toggle" };
                    static const char *boneItems[] = { "Head", "Neck", "Chest", "Penis", "Nearest" };
                    static const char *wcatNames[] = { "Global", "AR", "Shotgun", "SMG", "Sniper", "Pistol" };

                    auto draw_aim_profile = [&](int cat, Bind &bind, int &mode, int &bone, float &fov, float &smooth, float &switchDelay) {
                        ImGui::Text("Aim bind: %s", bind_name(g_dpy, bind));
                        if (ImGui::Button(g_aimBindWaitCat == cat ? "Press any key/button...##ab" : "Set aim bind##ab"))
                            g_aimBindWaitCat = cat;
                        ImGui::SameLine();
                        if (ImGui::Button("Clear##aimbind")) {
                            bind = Bind{};
                            if (g_aimBindWaitCat == cat) g_aimBindWaitCat = -2;
                            changed = true;
                        }

                        field("Aim mode");
                        changed |= ImGui::Combo("##aimmode", &mode, modes, 2);

                        field("Target bone");
                        changed |= ImGui::Combo("##aimbone", &bone, boneItems, 5);

                        field("FOV");
                        changed |= ImGui::SliderFloat("##aimfov", &fov, 10.0f, 600.0f, "%.0f px");

                        field("Smooth");
                        char smoothFmt[32];
                        snprintf(smoothFmt, sizeof smoothFmt, smooth <= 1.5f ? "%%.1f (snap)" : "%%.1f");
                        changed |= ImGui::SliderFloat("##aimsmooth", &smooth, 1.0f, 30.0f, smoothFmt);

                        field("Switch delay");
                        changed |= ImGui::SliderFloat("##aimswdelay", &switchDelay, 0.0f, 1000.0f, "%.0f ms");
                    };

                    if (ImGui::BeginTabBar("##aim_wep_tabs")) {
                        for (int t = 0; t < 6; t++) {
                            if (ImGui::BeginTabItem(wcatNames[t])) {
                                ImGui::Spacing();
                                if (t == 0) {
                                    changed |= ImGui::Checkbox("Enable##aim", &g_cfg.aimEnabled);
                                    changed |= ImGui::Checkbox("Visible only##aim", &g_cfg.aimVisibleOnly);
                                    changed |= ImGui::Checkbox("Team check##aim", &g_cfg.aimTeamCheck);
                                    changed |= ImGui::Checkbox("Draw FOV circle", &g_cfg.aimDrawFov);
                                    inline_color("##cfov", g_cfg.colFov);
                                    changed |= ImGui::Checkbox("Draw target", &g_cfg.aimDrawTarget);
                                    inline_color("##ctarget", g_cfg.colTarget);
                                    ImGui::Separator();
                                    ImGui::PushID(-1);
                                    draw_aim_profile(-1, g_cfg.aimBind, g_cfg.aimMode, g_cfg.aimBone, g_cfg.aimFov, g_cfg.aimSmooth, g_cfg.aimSwitchDelay);
                                    ImGui::PopID();
                                } else {
                                    int wi = t - 1;
                                    ImGui::PushID(wi);
                                    changed |= ImGui::Checkbox("Enable override##wen", &g_cfg.weaponCfg[wi].enabled);
                                    ImGui::Separator();
                                    if (!g_cfg.weaponCfg[wi].enabled) ImGui::BeginDisabled();
                                    draw_aim_profile(wi, g_cfg.weaponCfg[wi].bind, g_cfg.weaponCfg[wi].mode,
                                                     g_cfg.weaponCfg[wi].bone, g_cfg.weaponCfg[wi].fov,
                                                     g_cfg.weaponCfg[wi].smooth, g_cfg.weaponCfg[wi].switchDelay);
                                    if (!g_cfg.weaponCfg[wi].enabled) ImGui::EndDisabled();
                                    ImGui::PopID();
                                }
                                ImGui::EndTabItem();
                            }
                        }
                        ImGui::EndTabBar();
                    }
                } else if (activeTab == 1) {
                    static const char *modes[]     = { "Hold", "Toggle" };
                    static const char *wcatNames[] = { "Global", "AR", "Shotgun", "SMG", "Sniper", "Pistol" };

                    auto draw_trig_profile = [&](int cat, Bind &bind, int &mode, float &delay) {
                        ImGui::Text("Trigger bind: %s", bind_name(g_dpy, bind));
                        if (ImGui::Button(g_trigBindWaitCat == cat ? "Press any key/button...##tb" : "Set trigger bind##tb"))
                            g_trigBindWaitCat = cat;
                        ImGui::SameLine();
                        if (ImGui::Button("Clear##trigbind")) {
                            bind = Bind{};
                            if (g_trigBindWaitCat == cat) g_trigBindWaitCat = -2;
                            changed = true;
                        }

                        field("Trigger mode");
                        changed |= ImGui::Combo("##trigmode", &mode, modes, 2);

                        field("Delay");
                        changed |= ImGui::SliderFloat("##trigdelay", &delay, 0.0f, 500.0f, "%.0f ms");
                    };

                    if (ImGui::BeginTabBar("##trig_wep_tabs")) {
                        for (int t = 0; t < 6; t++) {
                            if (ImGui::BeginTabItem(wcatNames[t])) {
                                ImGui::Spacing();
                                if (t == 0) {
                                    changed |= ImGui::Checkbox("Enable##trig", &g_cfg.trigEnabled);
                                    changed |= ImGui::Checkbox("Visible only##trig", &g_cfg.trigVisibleOnly);
                                    changed |= ImGui::Checkbox("Team check##trig", &g_cfg.trigTeamCheck);
                                    ImGui::Separator();
                                    ImGui::PushID(-1);
                                    draw_trig_profile(-1, g_cfg.trigBind, g_cfg.trigMode, g_cfg.trigDelay);
                                    ImGui::PopID();
                                } else {
                                    int wi = t - 1;
                                    ImGui::PushID(wi);
                                    changed |= ImGui::Checkbox("Enable override##twen", &g_cfg.trigWeaponCfg[wi].enabled);
                                    ImGui::Separator();
                                    if (!g_cfg.trigWeaponCfg[wi].enabled) ImGui::BeginDisabled();
                                    draw_trig_profile(wi, g_cfg.trigWeaponCfg[wi].bind,
                                                      g_cfg.trigWeaponCfg[wi].mode, g_cfg.trigWeaponCfg[wi].delay);
                                    if (!g_cfg.trigWeaponCfg[wi].enabled) ImGui::EndDisabled();
                                    ImGui::PopID();
                                }
                                ImGui::EndTabItem();
                            }
                        }
                        ImGui::EndTabBar();
                    }
                } else if (activeTab == 2) {
                    changed |= ImGui::Checkbox("Master", &g_cfg.enabled);
                    changed |= ImGui::Checkbox("Box", &g_cfg.box);
                    inline_color("##cbox", g_cfg.colBox);
                    changed |= ImGui::Checkbox("Head circle", &g_cfg.headCircle);
                    changed |= ImGui::Checkbox("Box fill", &g_cfg.boxFill);
                    inline_color("##cboxfill", g_cfg.colBoxFill);
                    changed |= ImGui::Checkbox("Skeleton", &g_cfg.skeleton);
                    inline_color("##cskel", g_cfg.colSkel);
                    changed |= ImGui::Checkbox("Names", &g_cfg.names);
                    inline_color("##cname", g_cfg.colName);
                    changed |= ImGui::Checkbox("Platform tag", &g_cfg.platform);
                    changed |= ImGui::Checkbox("Spectator list", &g_cfg.spectateList);
                    changed |= ImGui::Checkbox("Distance", &g_cfg.distance);
                    changed |= ImGui::Checkbox("Team check", &g_cfg.teamCheck);

                    field("ESP distance");
                    changed |= ImGui::SliderFloat("##espdist", &g_cfg.espDistance, 0.0f, 500.0f,
                                                  g_cfg.espDistance <= 0.0f ? "unlimited" : "%.0f m");

                    changed |= ImGui::Checkbox("Snaplines", &g_cfg.snapline);
                    inline_color("##csnapline", g_cfg.colSnapline);
                    static const char *snapItems[] = { "Top", "Center", "Bottom" };
                    field("Snap position");
                    changed |= ImGui::Combo("##snappos", &g_cfg.snaplinePos, snapItems, 3);

                    ImGui::Separator();
                    ImGui::TextUnformatted("Platform colors");
                    color_row("Unknown", "##cpl0", g_cfg.colPlat[PLAT_UNKNOWN]);
                    color_row("PC",      "##cpl1", g_cfg.colPlat[PLAT_PC]);
                    color_row("PS4",     "##cpl2", g_cfg.colPlat[PLAT_PS4]);
                    color_row("PS5",     "##cpl3", g_cfg.colPlat[PLAT_PS5]);
                    color_row("Xbox",    "##cpl4", g_cfg.colPlat[PLAT_XBOX]);
                    color_row("Switch",  "##cpl5", g_cfg.colPlat[PLAT_SWITCH]);
                    color_row("Mobile",  "##cpl6", g_cfg.colPlat[PLAT_MOBILE]);

                } else if (activeTab == 3) {
                    ImGui::TextUnformatted("Loot");
                    changed |= ImGui::Checkbox("Chest ESP", &g_cfg.chestEsp);
                    changed |= ImGui::Checkbox("Hide opened##chest", &g_cfg.chestHideOpened);
                    changed |= ImGui::Checkbox("Distance labels##chest", &g_cfg.chestLabels);
                    field("Chest range");
                    changed |= ImGui::SliderFloat("##chestrange", &g_cfg.chestRange, 10.0f, 500.0f, "%.0f m");

                    ImGui::Separator();
                    ImGui::TextUnformatted("Chest colors (by rarity)");
                    color_row("Common",       "##cch0", g_cfg.colChest[0]);
                    color_row("Rare",         "##cch1", g_cfg.colChest[1]);
                    color_row("Epic",         "##cch2", g_cfg.colChest[2]);
                    color_row("Legendary",    "##cch3", g_cfg.colChest[3]);
                    color_row("Mythic",       "##cch4", g_cfg.colChest[4]);
                    if (ImGui::Button("Reset colors")) {
                        static const float dBox[4]      = { 1.00f, 1.00f, 1.00f, 1.00f };
                        static const float dBoxFill[4]  = { 0.10f, 0.60f, 1.00f, 0.22f };
                        static const float dSkel[4]     = { 1.00f, 1.00f, 1.00f, 0.78f };
                        static const float dName[4]     = { 1.00f, 1.00f, 1.00f, 1.00f };
                        static const float dSnap[4]     = { 1.00f, 1.00f, 1.00f, 0.58f };
                        static const float dFov[4]      = { 1.00f, 1.00f, 1.00f, 0.47f };
                        static const float dTarget[4]   = { 1.00f, 0.31f, 0.31f, 0.90f };
                        static const float dChest[5][4] = {
                            { 0.86f, 0.88f, 0.92f, 0.95f },
                            { 0.30f, 0.62f, 1.00f, 0.95f },
                            { 0.72f, 0.36f, 1.00f, 0.95f },
                            { 1.00f, 0.60f, 0.16f, 0.95f },
                            { 1.00f, 0.84f, 0.20f, 0.95f },
                        };
                        memcpy(g_cfg.colBox,      dBox,     sizeof dBox);
                        memcpy(g_cfg.colBoxFill,  dBoxFill, sizeof dBoxFill);
                        memcpy(g_cfg.colSkel,     dSkel,    sizeof dSkel);
                        memcpy(g_cfg.colName,     dName,    sizeof dName);
                        memcpy(g_cfg.colSnapline, dSnap,    sizeof dSnap);
                        memcpy(g_cfg.colFov,      dFov,     sizeof dFov);
                        memcpy(g_cfg.colTarget,   dTarget,  sizeof dTarget);
                        for (int i = 0; i < 5; i++)
                            memcpy(g_cfg.colChest[i], dChest[i], sizeof dChest[i]);
                        changed = true;
                    }
                } else if (activeTab == 4) {
                    changed |= ImGui::Checkbox("Watermark", &g_cfg.watermark);
                    ImGui::Separator();
                    ImGui::Text("Toggle bind: %s", bind_name(g_dpy, g_cfg.menuBind));
                    if (ImGui::Button(cfg::waitingKey ? "Press any key/button..." : "Set menu bind"))
                        cfg::waitingKey = true;
                    ImGui::SameLine();
                    if (ImGui::Button("Reset to INSERT")) {
                        g_cfg.menuBind = Bind{ BIND_KEY, x_keycode("Insert") };
                        cfg::save(cfg::current);
                    }
                } else if (activeTab == 5) {
                    cfg::refresh();

                    ImGui::TextUnformatted("Config");
                    field("Config name");
                    ImGui::InputTextWithHint("##cfgname", "config name",
                                             cfg::nameBuf, sizeof cfg::nameBuf);

                    const char *cur = (!cfg::list.empty() && cfg::selected < (int)cfg::list.size())
                                          ? cfg::list[cfg::selected].c_str() : "(none)";
                    field("Saved configs");
                    if (ImGui::BeginCombo("##cfglist", cur)) {
                        for (int i = 0; i < (int)cfg::list.size(); i++) {
                            bool sel = (i == cfg::selected);
                            if (ImGui::Selectable(cfg::list[i].c_str(), sel)) cfg::selected = i;
                            if (sel) ImGui::SetItemDefaultFocus();
                        }
                        ImGui::EndCombo();
                    }

                    if (ImGui::Button("Save")) {
                        cfg::save(cfg::nameBuf);
                        for (int i = 0; i < (int)cfg::list.size(); i++)
                            if (cfg::list[i] == cfg::nameBuf) cfg::selected = i;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Load")) {
                        if (!cfg::list.empty() && cfg::selected < (int)cfg::list.size())
                            cfg::load(cfg::list[cfg::selected]);
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Rename")) {
                        if (!cfg::list.empty() && cfg::selected < (int)cfg::list.size())
                            cfg::rename_cfg(cfg::list[cfg::selected], cfg::nameBuf);
                    }

                    ImGui::Separator();
                    ImGui::TextUnformatted("Menu");
                    ImGui::Separator();
                    ImGui::Text("current config: %s", cfg::current.c_str());
                } else if (activeTab == 6) {
                    ImGui::TextUnformatted("Debug");
                    {
                        std::lock_guard<std::mutex> lk(g_state.mu);
                        ImGui::Text("world: %s", g_state.worldOk ? "ok" : "no");
                        ImGui::Text("entities: %zu", g_state.ents.size());
                        ImGui::Text("containers: %zu", g_state.loot.size());
                        ImGui::Text("reader: %.0f hz", g_state.fps);
                        if (g_state.haveCam)
                            ImGui::Text("cam: %.0f, %.0f, %.0f",
                                        g_state.cam.loc.x, g_state.cam.loc.y, g_state.cam.loc.z);
                    }
                    ImGui::Separator();
                    ImGui::TextUnformatted("Credits");
                    ImGui::BulletText("unbound - ez.gg");
                }
            ImGui::EndChild();
            ImGui::End();

            if (changed && !ImGui::IsAnyItemActive()) cfg::save(cfg::current);
        }

        ImGui::Render();
        glViewport(0, 0, W, H);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(win);
    }

    g_run = false;
    reader.join();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
