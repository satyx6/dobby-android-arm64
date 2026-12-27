#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include "dobby.h"

#define LOG_TAG "SATYAM_CHEAT"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

struct Vector3 { float x, y, z; };

static bool g_Aimbot = true;
static bool g_Headshot = true;
static bool g_EspBox = true;
static bool g_EspLine = true;
static bool g_HealthEsp = true;

static uintptr_t g_base = 0;

// RVA OFFSETS (FIXED)
#define OFF_NPCRegistry_Start             0x1C25BC0
#define OFF_PlayerCharacter_Update        0x1B1BC8C
#define OFF_FPSPlayer_ApplyDamage         0x1B0F778
#define OFF_Transform_get_position_Inj    0x3A158E8
#define OFF_Camera_get_main_Inj           0x39D9E68
#define OFF_Camera_WorldToScreen_Inj      0x39D9804

#define OFF_NPCRegistry_Npcs              0x28
#define OFF_AI_CharacterDamage            0x78
#define OFF_CharacterDamage_hitPoints     0x40
#define OFF_CharacterDamage_myTransform   0xE8
#define OFF_CharacterDamage_ragdoll       0x88
#define OFF_PlayerChar_SmoothMouseLook    0x78
#define OFF_SmoothMouseLook_recoilX       0xA8
#define OFF_SmoothMouseLook_recoilY       0xAC

typedef void* (*get_main_Injected_t)();
typedef void (*WorldToScreen_Injected_t)(void* _unity_self, Vector3* pos, int eye, Vector3* ret);
typedef void (*get_position_Injected_t)(void* _unity_self, Vector3* ret);
typedef void (*Start_t)(void* __this);
typedef void (*Update_t)(void* __this);
typedef void (*ApplyDamage_t)(void* __this, float damage, int targetId, void* attacker, bool isMelee, int killType);

static get_main_Injected_t fn_get_main = nullptr;
static WorldToScreen_Injected_t fn_world_to_screen = nullptr;
static get_position_Injected_t fn_get_position = nullptr;
static Start_t orig_Start = nullptr;
static Update_t orig_Update = nullptr;
static ApplyDamage_t orig_ApplyDamage = nullptr;

static void* g_NPCRegistry = nullptr;
static void* g_CameraMain = nullptr;
static void* g_PlayerChar = nullptr;
static void* g_SmoothMouseLook = nullptr;

static uintptr_t get_library_base(const char* lib_name) {
    FILE* fp = fopen("/proc/self/maps", "r");
    if (!fp) return 0;
    char line[512];
    uintptr_t base = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, lib_name)) {
            base = strtoul(line, nullptr, 16);
            break;
        }
    }
    fclose(fp);
    return base;
}

// ========== ESP DRAW LOGIC (Screen par box) ==========
// NOTE: Ye OpenGL ka use karke screen pe draw karega.
// Unity GL context ke andar draw karne ke liye, hume Unity ke GL hook karna padta hai.
// Filhal hum ek simple approach use kar rahe hain - screen par draw karne ka code niche hai.

static void draw_box(float x, float y, float w, float h, float r, float g, float b) {
    // GLES2 se box draw karna (ye function tabhi kaam karega jab GL context active ho)
    // Ye placeholder hai - actual GL calls Unity ke render thread se hi possible hain
}

// ========== HOOKS ==========

static void NPCRegistry_Start_Hook(void* __this) {
    FILE* tf = fopen("/storage/emulated/0/Download/start_called.txt", "w");
    if (tf) { fprintf(tf, "Start hook called! this=%p\n", __this); fclose(tf); }
    
    g_NPCRegistry = __this;
    
    if (__this) {
        FILE* f = fopen("/storage/emulated/0/Download/hook_log.txt", "a");
        if (f) fprintf(f, "=== NPCRegistry_Start ===\n");
        
        void* list = *(void**)((uintptr_t)__this + 0x28);
        if (f) fprintf(f, "list = %p\n", list);
        
        if (list) {
            void** items = *(void***)((uintptr_t)list + 0x10);
            int size = *(int*)((uintptr_t)list + 0x18);
            if (f) fprintf(f, "items = %p, size = %d\n", items, size);
            
            if (items && size > 0) {
                for (int i = 0; i < size && i < 32; i++) {
                    void* ai = items[i];
                    if (f) fprintf(f, "AI[%d] = %p\n", i, ai);
                    if (!ai) continue;
                    
                    void* charDmg = *(void**)((uintptr_t)ai + 0x78);
                    if (f) fprintf(f, "  charDmg = %p\n", charDmg);
                    if (!charDmg) continue;
                    
                    float hp = *(float*)((uintptr_t)charDmg + 0x40);
                    if (f) fprintf(f, "  HP = %.1f\n", hp);
                }
            }
        }
        if (f) fclose(f);
    }
    
    if (orig_Start) orig_Start(__this);
}

static void PlayerCharacter_Update_Hook(void* __this) {
    static int call_count = 0;
    if (++call_count == 1) {
        FILE* tf = fopen("/storage/emulated/0/Download/update_called.txt", "w");
        if (tf) { fprintf(tf, "Update hook called! this=%p\n", __this); fclose(tf); }
    }
    
    if (__this) {
        g_PlayerChar = __this;
        g_SmoothMouseLook = *(void**)((uintptr_t)__this + OFF_PlayerChar_SmoothMouseLook);
    }
    if (!g_CameraMain && fn_get_main) g_CameraMain = fn_get_main();

    // Recoil zero
    if (g_SmoothMouseLook) {
        *(float*)((uintptr_t)g_SmoothMouseLook + OFF_SmoothMouseLook_recoilX) = 0.0f;
        *(float*)((uintptr_t)g_SmoothMouseLook + OFF_SmoothMouseLook_recoilY) = 0.0f;
    }

    // ESP data log
    if (g_NPCRegistry && g_CameraMain && fn_world_to_screen && fn_get_position) {
        static int frame = 0;
        if (++frame % 60 == 0) {
            void* list = *(void**)((uintptr_t)g_NPCRegistry + OFF_NPCRegistry_Npcs);
            if (list) {
                void** items = *(void***)((uintptr_t)list + 0x10);
                int size = *(int*)((uintptr_t)list + 0x18);
                FILE* f = fopen("/storage/emulated/0/Download/hook_log.txt", "a");
                if (f) fprintf(f, "Enemies: %d\n", size);
                for (int i = 0; i < size && i < 32; i++) {
                    void* ai = items[i];
                    if (!ai) continue;
                    void* charDmg = *(void**)((uintptr_t)ai + OFF_AI_CharacterDamage);
                    if (!charDmg) continue;
                    float hp = *(float*)((uintptr_t)charDmg + OFF_CharacterDamage_hitPoints);
                    bool dead = *(bool*)((uintptr_t)charDmg + OFF_CharacterDamage_ragdoll);
                    if (hp <= 0 || dead) continue;
                    void* trans = *(void**)((uintptr_t)charDmg + OFF_CharacterDamage_myTransform);
                    if (trans && fn_get_position) {
                        Vector3 pos{0,0,0};
                        fn_get_position(trans, &pos);
                        Vector3 screen{0,0,0};
                        fn_world_to_screen(g_CameraMain, &pos, 0, &screen);
                        if (f) fprintf(f, "Enemy %d: HP=%.1f, Screen=(%.1f, %.1f)\n", i, hp, screen.x, screen.y);
                    }
                }
                if (f) fclose(f);
            }
        }
    }
    if (orig_Update) orig_Update(__this);
}

static void FPSPlayer_ApplyDamage_Hook(void* __this, float damage, int targetId, void* attacker, bool isMelee, int killType) {
    if (orig_ApplyDamage) orig_ApplyDamage(__this, damage, targetId, attacker, isMelee, killType);
}

// ========== JNI_OnLoad ==========

extern "C" __attribute__((visibility("default")))
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    FILE* f = fopen("/storage/emulated/0/Download/jni_test.txt", "w");
    if (f) { fprintf(f, "JNI_OnLoad started!\n"); fclose(f); }
    
    void* h = dlopen("libil2cpp.so", RTLD_NOW | RTLD_GLOBAL);
    f = fopen("/storage/emulated/0/Download/jni_test.txt", "a");
    if (f) { fprintf(f, "dlopen result = %p\n", h); fclose(f); }
    
    for (int i = 0; i < 600; i++) {
        g_base = get_library_base("libil2cpp.so");
        if (g_base) break;
        usleep(100000);
    }
    
    f = fopen("/storage/emulated/0/Download/jni_test.txt", "a");
    if (f) { fprintf(f, "libil2cpp base = 0x%lx\n", (unsigned long)g_base); fclose(f); }
    
    if (!g_base) return JNI_VERSION_1_6;

    fn_get_main = (get_main_Injected_t)(g_base + OFF_Camera_get_main_Inj);
    fn_world_to_screen = (WorldToScreen_Injected_t)(g_base + OFF_Camera_WorldToScreen_Inj);
    fn_get_position = (get_position_Injected_t)(g_base + OFF_Transform_get_position_Inj);

    int r1 = DobbyHook((void*)(g_base + OFF_NPCRegistry_Start), (void*)NPCRegistry_Start_Hook, (void**)&orig_Start);
    int r2 = DobbyHook((void*)(g_base + OFF_PlayerCharacter_Update), (void*)PlayerCharacter_Update_Hook, (void**)&orig_Update);
    int r3 = DobbyHook((void*)(g_base + OFF_FPSPlayer_ApplyDamage), (void*)FPSPlayer_ApplyDamage_Hook, (void**)&orig_ApplyDamage);

    f = fopen("/storage/emulated/0/Download/jni_test.txt", "a");
    if (f) { fprintf(f, "DobbyHook results: r1=%d r2=%d r3=%d\n", r1, r2, r3); fclose(f); }

    return JNI_VERSION_1_6;
}
