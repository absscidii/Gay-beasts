#pragma once
#include <dlfcn.h>
#include <unistd.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <atomic>
#include <android/log.h>

#define GBLOG(...) __android_log_print(ANDROID_LOG_INFO, "GBMenu", __VA_ARGS__)

namespace gb {
struct Api {
    // required
    void* (*domain_get)();
    void** (*domain_get_assemblies)(void*, size_t*);
    void* (*thread_attach)(void*);
    void* (*assembly_get_image)(void*);
    const char* (*image_get_name)(void*);
    void* (*class_from_name)(void*, const char*, const char*);
    void* (*class_get_field)(void*, const char*);
    void* (*class_get_method)(void*, const char*, int);
    int (*field_get_flags)(void*);
    void (*field_static_get)(void*, void*);
    void (*field_static_set)(void*, void*);
    void* (*runtime_invoke)(void*, void*, void**, void**);
    void (*class_init)(void*);
    void* (*object_unbox)(void*);
    // optional (used for fallbacks only; null if the export is missing)
    size_t (*image_class_count)(void*) = nullptr;
    void* (*image_get_class)(void*, size_t) = nullptr;
    const char* (*class_get_name)(void*) = nullptr;
    const char* (*class_get_ns)(void*) = nullptr;
    void* (*field_get_type)(void*) = nullptr;
    int (*type_get_type)(void*) = nullptr;

    bool load() {
        void* h = dlopen("libil2cpp.so", RTLD_NOW | RTLD_NOLOAD);
        if (!h) return false;
#define RES(member, sym) member = (decltype(member))dlsym(h, sym); if (!member) { GBLOG("missing export: %s", sym); return false; }
        RES(domain_get, "il2cpp_domain_get")
        RES(domain_get_assemblies, "il2cpp_domain_get_assemblies")
        RES(thread_attach, "il2cpp_thread_attach")
        RES(assembly_get_image, "il2cpp_assembly_get_image")
        RES(image_get_name, "il2cpp_image_get_name")
        RES(class_from_name, "il2cpp_class_from_name")
        RES(class_get_field, "il2cpp_class_get_field_from_name")
        RES(class_get_method, "il2cpp_class_get_method_from_name")
        RES(field_get_flags, "il2cpp_field_get_flags")
        RES(field_static_get, "il2cpp_field_static_get_value")
        RES(field_static_set, "il2cpp_field_static_set_value")
        RES(runtime_invoke, "il2cpp_runtime_invoke")
        RES(class_init, "il2cpp_runtime_class_init")
        RES(object_unbox, "il2cpp_object_unbox")
#undef RES
#define OPT(member, sym) member = (decltype(member))dlsym(h, sym);
        OPT(image_class_count, "il2cpp_image_get_class_count")
        OPT(image_get_class, "il2cpp_image_get_class")
        OPT(class_get_name, "il2cpp_class_get_name")
        OPT(class_get_ns, "il2cpp_class_get_namespace")
        OPT(field_get_type, "il2cpp_field_get_type")
        OPT(type_get_type, "il2cpp_type_get_type")
#undef OPT
        return true;
    }
};
static Api A;

static void* findImage(const char* name) {
    size_t n = 0;
    void** asms = A.domain_get_assemblies(A.domain_get(), &n);
    if (!asms) return nullptr;
    for (size_t i = 0; i < n; ++i) {
        void* img = A.assembly_get_image(asms[i]);
        if (img && A.image_get_name(img) && strcmp(A.image_get_name(img), name) == 0) return img;
    }
    return nullptr;
}
// Exact namespace lookup first; if the guessed namespace is wrong, fall back to
// scanning the whole image for a class with that name (needs the optional exports).
static void* findClass(const char* image, const char* ns, const char* name) {
    void* img = findImage(image);
    if (!img) return nullptr;
    void* k = A.class_from_name(img, ns, name);
    if (k || !A.image_class_count || !A.image_get_class || !A.class_get_name) return k;
    size_t n = A.image_class_count(img);
    for (size_t i = 0; i < n; ++i) {
        void* c = A.image_get_class(img, i);
        const char* cn = c ? A.class_get_name(c) : nullptr;
        if (cn && strcmp(cn, name) == 0) {
            GBLOG("class %s found in namespace '%s' (expected '%s')", name,
                  A.class_get_ns ? A.class_get_ns(c) : "?", ns);
            return c;
        }
    }
    return nullptr;
}
static void* call(void* method, void* obj = nullptr, void** args = nullptr) {
    if (!method) return nullptr;
    void* exc = nullptr;
    void* r = A.runtime_invoke(method, obj, args, &exc);
    if (exc) { GBLOG("managed exception in invoke"); return nullptr; }
    return r;
}

// Numeric field access that respects the real field type (float / double / int),
// so a wrongly-typed write can't corrupt neighbouring statics.
enum Kind { K_F32, K_F64, K_I32 };
static int fieldKind(void* f) {
    if (!A.field_get_type || !A.type_get_type) return K_F32;
    void* t = A.field_get_type(f);
    if (!t) return K_F32;
    switch (A.type_get_type(t)) {
        case 0x0d: return K_F64;   // IL2CPP_TYPE_R8
        case 0x08: return K_I32;   // IL2CPP_TYPE_I4
        default:   return K_F32;   // IL2CPP_TYPE_R4
    }
}
static float getNum(void* f, int kind) {
    if (kind == K_F64) { double d = 0; A.field_static_get(f, &d); return (float)d; }
    if (kind == K_I32) { int v = 0;    A.field_static_get(f, &v); return (float)v; }
    float v = 0; A.field_static_get(f, &v); return v;
}
static void setNum(void* f, int kind, float x) {
    if (kind == K_F64) { double d = x; A.field_static_set(f, &d); }
    else if (kind == K_I32) { int v = (int)lroundf(x); A.field_static_set(f, &v); }
    else A.field_static_set(f, &x);
}

enum Feat {
    F_PUNCH_FORCE, F_PUNCH_STR, F_GRAB_STR, F_THROW_STR,
    F_BODY, F_HEAD, F_JUMP, F_SPEED, F_DAMAGE, F_GRAVITY,
    F_COUNT
};
struct FeatDef { const char* label; const char* field; };
static const FeatDef kFeats[F_COUNT] = {
    {"Punch Force", "punchForceMul"},
    {"Punch Strength", "punchStrengthMul"},
    {"Grab Strength", "grabStrengthMul"},
    {"Throw Strength", "throwStrengthMul"},
    {"Size", "bodyScaleMul"},
    {"Head Size", "headScaleMul"},
    {"Jump Force", "jumpForceMul"},
    {"Move Speed", "moveSpeedMul"},
    {"Damage Taken", "damageTakenMul"},
    {"Gravity", nullptr},
};

static std::atomic<bool> g_enabled{false};
static std::atomic<bool> g_god{false};
static std::atomic<bool> g_touched[F_COUNT];
static std::atomic<int> g_value[F_COUNT];
static std::atomic<bool> g_resetReq{false};

inline void onFeature(const char* name, int value, bool on) {
    if (!name) return;
    if (strstr(name, "Enable Mods")) { g_enabled = on; return; }
    if (strstr(name, "God Mode")) { g_god = on; return; }
    if (strstr(name, "Reset Everything")) { g_resetReq = true; return; }
    for (int i = 0; i < F_COUNT; ++i) {
        if (strstr(name, kFeats[i].label)) {
            g_value[i] = value;
            g_touched[i] = true;
            // One Size slider controls both bodyScaleMul and headScaleMul.
            if (i == F_BODY) {
                g_value[F_HEAD] = value;
                g_touched[F_HEAD] = true;
            }
            return;
        }
    }
}

static int currentGameType(void* mInstance, void* mGetType) {
    void* inst = call(mInstance);
    if (!inst) return -1;
    void* boxed = call(mGetType, inst);
    if (!boxed) return -1;
    void* unboxed = A.object_unbox(boxed);
    return unboxed ? *(int*)unboxed : -1;
}

inline void run() {
    GBLOG("gb_core starting");
    for (int i = 0; i < F_COUNT; ++i) { g_touched[i] = false; g_value[i] = 100; }
    while (!A.load()) sleep(1);
    while (!A.domain_get()) sleep(1);
    sleep(3);
    A.thread_attach(A.domain_get());

    void *gm = nullptr, *mgr = nullptr, *phys = nullptr;
    while (!(gm = findClass("Assembly-CSharp.dll", "GB.Game.Gameplay", "GameplayModifiers"))) sleep(1);
    while (!(mgr = findClass("Assembly-CSharp.dll", "GB.Game", "GameManagerNew"))) sleep(1);
    phys = findClass("UnityEngine.PhysicsModule.dll", "UnityEngine", "Physics");
    A.class_init(gm);

    void* fld[F_COUNT] = {};
    int kind[F_COUNT] = {};
    for (int i = 0; i < F_COUNT; ++i) {
        if (!kFeats[i].field) continue;
        fld[i] = A.class_get_field(gm, kFeats[i].field);
        if (!fld[i]) GBLOG("field %s not found", kFeats[i].field);
        else if (!(A.field_get_flags(fld[i]) & 0x10)) {
            GBLOG("field %s is not static; skipping", kFeats[i].field);
            fld[i] = nullptr;
        } else kind[i] = fieldKind(fld[i]);
    }
    void* mApply = A.class_get_method(gm, "ApplyUpdates", 0);
    void* mReset = A.class_get_method(gm, "ResetModifiers", 0);
    // Gravity: prefer GameplayModifiers if it has it, otherwise UnityEngine.Physics.gravity.
    void* mGetGrav = A.class_get_method(gm, "get_gravity", 0);
    void* mSetGrav = A.class_get_method(gm, "set_gravity", 1);
    if ((!mGetGrav || !mSetGrav) && phys) {
        mGetGrav = A.class_get_method(phys, "get_gravity", 0);
        mSetGrav = A.class_get_method(phys, "set_gravity", 1);
    }
    void* mInstance = A.class_get_method(mgr, "get_Instance", 0);
    void* mGetType = A.class_get_method(mgr, "get_CurrentGameType", 0);
    GBLOG("resolved apply=%p reset=%p gravity=%p/%p instance=%p type=%p",
          mApply, mReset, mGetGrav, mSetGrav, mInstance, mGetType);

    float baseGrav[3] = {0, 0, 0};
    bool haveGrav = false, applied = false;
    int lastType = -99;

    for (;;) {
        usleep(400 * 1000);
        int type = currentGameType(mInstance, mGetType);
        if (type != lastType) {
            GBLOG("GameType=%d (expected Local=0)", type);
            lastType = type;
        }

        if (mGetGrav && (!g_touched[F_GRAVITY] || g_value[F_GRAVITY] == 100)) {
            void* b = call(mGetGrav);
            if (b) {
                void* unboxed = A.object_unbox(b);
                if (unboxed) { memcpy(baseGrav, unboxed, sizeof(baseGrav)); haveGrav = true; }
            }
        }

        bool allowed = g_enabled.load() && type == 0;
        bool reset = g_resetReq.exchange(false);
        if (reset || (!allowed && applied)) {
            call(mReset);
            if (haveGrav && mSetGrav) {
                float v[3] = {baseGrav[0], baseGrav[1], baseGrav[2]};
                void* args[1] = {v}; call(mSetGrav, nullptr, args);
            }
            if (reset) {
                for (int i = 0; i < F_COUNT; ++i) { g_touched[i] = false; g_value[i] = 100; }
                g_god = false;
                g_enabled = false;
            }
            applied = false;
            GBLOG(reset ? "reset requested" : "mods released outside Local mode");
            if (!allowed) continue;
        }
        if (!allowed) continue;

        bool changed = false;
        for (int i = 0; i < F_GRAVITY; ++i) {
            if (!fld[i]) continue;
            bool god = (i == F_DAMAGE) && g_god.load();
            if (!g_touched[i] && !god) continue;
            float want = god ? 0.0f : g_value[i].load() / 100.0f;
            float cur = getNum(fld[i], kind[i]);
            if (fabsf(cur - want) > 1e-3f) { setNum(fld[i], kind[i], want); changed = true; }
        }
        if (changed) { call(mApply); GBLOG("modifiers applied"); }

        if (g_touched[F_GRAVITY] && haveGrav && mSetGrav && mGetGrav && g_value[F_GRAVITY] != 100) {
            float want[3] = {
                baseGrav[0] * g_value[F_GRAVITY] / 100.0f,
                baseGrav[1] * g_value[F_GRAVITY] / 100.0f,
                baseGrav[2] * g_value[F_GRAVITY] / 100.0f
            };
            void* c = call(mGetGrav);
            void* unboxed = c ? A.object_unbox(c) : nullptr;
            float* cur = (float*)unboxed;
            if (!cur || fabsf(cur[1] - want[1]) > 1e-3f) {
                void* args[1] = {want}; call(mSetGrav, nullptr, args);
            }
        }
        applied = true;
    }
}
} // namespace gb
