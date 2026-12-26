#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "dobby.h"

#define LOG_TAG "SATYAM_CHEAT"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

struct Vector3 { float x, y, z; };

// Always ON (No Toggle)
static bool g_Aimbot = true;
static bool g_Headshot = true;
static bool g_EspBox = true;
static bool g_EspLine = true;
static bool g_HealthEsp = true;

static uintptr_t g_base = 0;

// Log paths (try in order)
static const char* LOG_PATHS[] = {
    "/storage/emulated/0/Android/data/com.devgame66.csshot/files/cheat_log.txt",
    "/storage/emulated/0/Download/cheat_log.txt",
    "/sdcard/cheat_log.txt"
};

static FILE* open_log(const char* mode) {
    FILE* f = nullptr;
    for (int i = 0; i < 3; i++) {
        f = fopen(LOG_PATHS[i], mode);
        if (f) return f;
    }
    return nullptr;
}

// Offsets (Offset wale)
#define OFF_NPCRegistry_Start             0x1C21BC0
#define OFF_PlayerCharacter_Update        0x1B17C8C
#define OFF_FPSPlayer_ApplyDamage         0x1B0B778
#define OFF_Transform_get_position_Inj    0x3A118E8
#define OFF_Camera_get_main_Inj           0x39D5E68
#define OFF_Camera_WorldToScreen_Inj      0x39D5804

#define OFF_NPCRegistry_Npcs              0x28
#define OFF_NPCRegistry_FPSWalker         0x20
#define OFF_FPSWalker_FPSPlayer           0x28
#define OFF_FPSPlayer_NPCRegistry         0x70
#define OFF_AI_CharacterDamage            0x78
#define OFF_AI_FactionNum                 0xF8
#define OFF_CharacterDamage_hitPoints     0x40
#define OFF_CharacterDamage_initialHP     0x44
#define OFF_CharacterDamage_myTransform   0xE8
#define OFF_CharacterDamage_ragdoll       0x88
#define OFF_PlayerChar_SmoothMouseLook    0x78
#define OFF_SmoothMouseLook_rotX          0x58
#define OFF_SmoothMouseLook_rotY          0x5C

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

static void NPCRegistry_Start_Hook(void* __this) {
    g_NPCRegistry = __this;
    LOGI("NPCRegistry Instance: %p", __this);
    FILE* f = open_log("a");
    if (f) { fprintf(f, "NPCRegistry Instance: %p\n", __this); fclose(f); }
    if (orig_Start) orig_Start(__this);
}

static void PlayerCharacter_Update_Hook(void* __this) {
    if (__this) {
        g_PlayerChar = __this;
        g_SmoothMouseLook = *(void**)((uintptr_t)__this + OFF_PlayerChar_SmoothMouseLook);
    }
    if (!g_CameraMain && fn_get_main) g_CameraMain = fn_get_main();

    if (g_NPCRegistry && g_CameraMain && fn_world_to_screen && fn_get_position) {
        static int frame = 0;
        if (++frame % 120 == 0) {
            void* list = *(void**)((uintptr_t)g_NPCRegistry + OFF_NPCRegistry_Npcs);
            if (list) {
                void** items = *(void***)((uintptr_t)list + 0x10);
                int size = *(int*)((uintptr_t)list + 0x18);
                FILE* f = open_log("a");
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
    LOGI("ApplyDamage called: %.2f", damage);
    if (orig_ApplyDamage) orig_ApplyDamage(__this, damage, targetId, attacker, isMelee, killType);
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    g_base = get_library_base("libil2cpp.so");

    FILE* f = open_log("w");
    if (f) {
        fprintf(f, "JNI_OnLoad called!\nlibil2cpp base = 0x%lx\n", (unsigned long)g_base);
        fclose(f);
    }

    if (!g_base) return JNI_VERSION_1_6;

    fn_get_main = (get_main_Injected_t)(g_base + OFF_Camera_get_main_Inj);
    fn_world_to_screen = (WorldToScreen_Injected_t)(g_base + OFF_Camera_WorldToScreen_Inj);
    fn_get_position = (get_position_Injected_t)(g_base + OFF_Transform_get_position_Inj);

    DobbyHook((void*)(g_base + OFF_NPCRegistry_Start), (void*)NPCRegistry_Start_Hook, (void**)&orig_Start);
    DobbyHook((void*)(g_base + OFF_PlayerCharacter_Update), (void*)PlayerCharacter_Update_Hook, (void**)&orig_Update);
    DobbyHook((void*)(g_base + OFF_FPSPlayer_ApplyDamage), (void*)FPSPlayer_ApplyDamage_Hook, (void**)&orig_ApplyDamage);

    f = open_log("a");
    if (f) {
        fprintf(f, "Hooks Installed via JNI_OnLoad!\n");
        fclose(f);
    }
    return JNI_VERSION_1_6;
}
