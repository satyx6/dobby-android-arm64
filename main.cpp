#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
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

// ✅ RVA OFFSETS (saare RVA hi use kiye hain)
#define OFF_NPCRegistry_Start             0x1C25BC0
#define OFF_NPCRegistry_UnregisterNPC     0x1C25C6C
#define OFF_NPCRegistry_FindClosestTarget 0x1C26174
#define OFF_PlayerCharacter_Update        0x1B1BC8C
#define OFF_FPSPlayer_ApplyDamage         0x1B0F778
#define OFF_Transform_get_position_Inj    0x3A158E8
#define OFF_Camera_get_main               0x39D9E08
#define OFF_Camera_WorldToScreen_Inj      0x39D9804

#define OFF_NPCRegistry_Npcs              0x28
#define OFF_NPCRegistry_FPSWalker         0x20
#define OFF_FPSWalker_FPSPlayer           0x28
#define OFF_FPSPlayer_AIComponent         0x80
#define OFF_AI_CharacterDamage            0x78
#define OFF_AI_NPCSpawner                 0x80
#define OFF_AI_FactionNum                 0xF8
#define OFF_AI_MyTransform                0x108
#define OFF_CharacterDamage_hitPoints     0x40
#define OFF_CharacterDamage_myTransform   0xE8
#define OFF_CharacterDamage_ragdoll       0x88
#define OFF_NPCSpawner_Npcs               0x40
#define OFF_NPCSpawner_AIcomponent        0x60
#define OFF_PlayerChar_SmoothMouseLook    0x78
#define OFF_SmoothMouseLook_recoilX       0xA8
#define OFF_SmoothMouseLook_recoilY       0xAC

typedef void* (*get_main_t)();
typedef void (*WorldToScreen_Injected_t)(void* _unity_self, Vector3* pos, int eye, Vector3* ret);
typedef void (*get_position_Injected_t)(void* _unity_self, Vector3* ret);
typedef void (*Start_t)(void* __this);
typedef void (*UnregisterNPC_t)(void* __this, void* NpcAI);
typedef void (*FindClosestTarget_t)(void* __this, void* NPC, void* NpcAIcomponent, Vector3 myPos, float distance, int myFaction);
typedef void (*Update_t)(void* __this);
typedef void (*ApplyDamage_t)(void* __this, float damage, int targetId, void* attacker, bool isMelee, int killType);

static get_main_t orig_get_main = nullptr;
static WorldToScreen_Injected_t fn_world_to_screen = nullptr;
static get_position_Injected_t fn_get_position = nullptr;
static Start_t orig_Start = nullptr;
static UnregisterNPC_t orig_UnregisterNPC = nullptr;
static FindClosestTarget_t orig_FindClosestTarget = nullptr;
static Update_t orig_Update = nullptr;
static ApplyDamage_t orig_ApplyDamage = nullptr;

static void* g_NPCRegistry = nullptr;
static void* g_NPCSpawner = nullptr;
static void* g_CameraMain = nullptr;
static void* g_PlayerChar = nullptr;
static void* g_SmoothMouseLook = nullptr;

#define MAX_AI 128
static void* g_AIList[MAX_AI];
static int g_AICount = 0;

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

static void add_ai(void* ai) {
    if (!ai) return;
    for (int i = 0; i < g_AICount; i++) {
        if (g_AIList[i] == ai) return;
    }
    if (g_AICount < MAX_AI) {
        g_AIList[g_AICount++] = ai;
    }
}

static void collect_ai_from_list(void* list, const char* tag, FILE* hf) {
    if (!list) return;
    void** items = *(void***)((uintptr_t)list + 0x10);
    int size18 = *(int*)((uintptr_t)list + 0x18);
    int size1c = *(int*)((uintptr_t)list + 0x1C);
    int size20 = *(int*)((uintptr_t)list + 0x20);
    if (hf) fprintf(hf, "%s: list=%p items=%p size@18=%d size@1c=%d size@20=%d\n", tag, list, items, size18, size1c, size20);
    if (items && size18 > 0 && size18 < 200) {
        for (int i = 0; i < size18; i++) {
            void* ai = items[i];
            if (ai) add_ai(ai);
        }
    }
}

// ===== HOOK 1: NPCRegistry_Start =====
static void NPCRegistry_Start_Hook(void* __this) {
    g_NPCRegistry = __this;
    FILE* f = fopen("/storage/emulated/0/Download/start_called.txt", "a");
    if (f) { fprintf(f, "Start hook: this=%p\n", __this); fclose(f); }

    // FPSWalker -> FPSPlayer -> AIComponent
    if (__this) {
        void* walker = *(void**)((uintptr_t)__this + OFF_NPCRegistry_FPSWalker);
        if (walker) {
            void* fpsPlayer = *(void**)((uintptr_t)walker + OFF_FPSWalker_FPSPlayer);
            if (fpsPlayer) {
                void* ai = *(void**)((uintptr_t)fpsPlayer + OFF_FPSPlayer_AIComponent);
                if (ai) add_ai(ai);
            }
        }
    }

    if (orig_Start) orig_Start(__this);
}

// ===== HOOK 2: NPCRegistry_UnregisterNPC =====
static void NPCRegistry_UnregisterNPC_Hook(void* __this, void* NpcAI) {
    add_ai(NpcAI);
    if (NpcAI) {
        void* spawner = *(void**)((uintptr_t)NpcAI + OFF_AI_NPCSpawner);
        if (spawner) g_NPCSpawner = spawner;
    }
    if (orig_UnregisterNPC) orig_UnregisterNPC(__this, NpcAI);
}

// ===== HOOK 3: NPCRegistry_FindClosestTarget =====
static void NPCRegistry_FindClosestTarget_Hook(void* __this, void* NPC, void* NpcAIcomponent, Vector3 myPos, float distance, int myFaction) {
    add_ai(NpcAIcomponent);
    if (NpcAIcomponent) {
        void* spawner = *(void**)((uintptr_t)NpcAIcomponent + OFF_AI_NPCSpawner);
        if (spawner) g_NPCSpawner = spawner;
    }
    if (orig_FindClosestTarget) orig_FindClosestTarget(__this, NPC, NpcAIcomponent, myPos, distance, myFaction);
}

// ===== HOOK 4: Camera.get_main (har frame) =====
static void* Camera_get_main_Hook() {
    void* cam = orig_get_main ? orig_get_main() : nullptr;
    if (cam) g_CameraMain = cam;

    static int frame = 0;
    if (++frame % 60 == 0) {
        FILE* hf = fopen("/storage/emulated/0/Download/hook_log.txt", "a");
        if (hf) {
            fprintf(hf, "=== Frame %d ===\n", frame);
            fprintf(hf, "NPCRegistry=%p NPCSpawner=%p CameraMain=%p AICount=%d\n", g_NPCRegistry, g_NPCSpawner, g_CameraMain, g_AICount);

            // 1. NPCRegistry.Npcs
            if (g_NPCRegistry) {
                void* list = *(void**)((uintptr_t)g_NPCRegistry + OFF_NPCRegistry_Npcs);
                collect_ai_from_list(list, "NPCRegistry.Npcs", hf);
            }

            // 2. NPCSpawner.Npcs aur AIcomponent
            if (g_NPCSpawner) {
                void* spList = *(void**)((uintptr_t)g_NPCSpawner + OFF_NPCSpawner_Npcs);
                collect_ai_from_list(spList, "NPCSpawner.Npcs", hf);
                void* spAI = *(void**)((uintptr_t)g_NPCSpawner + OFF_NPCSpawner_AIcomponent);
                if (spAI) { add_ai(spAI); fprintf(hf, "NPCSpawner.AIcomponent=%p\n", spAI); }
            }

            // 3. Captured AI list se data nikalo
            for (int i = 0; i < g_AICount; i++) {
                void* ai = g_AIList[i];
                if (!ai) continue;

                void* spawner = *(void**)((uintptr_t)ai + OFF_AI_NPCSpawner);
                if (spawner) g_NPCSpawner = spawner;

                void* charDmg = *(void**)((uintptr_t)ai + OFF_AI_CharacterDamage);
                if (!charDmg) { fprintf(hf, "AI[%d]=%p charDmg=NULL\n", i, ai); continue; }
                float hp = *(float*)((uintptr_t)charDmg + OFF_CharacterDamage_hitPoints);
                bool dead = *(bool*)((uintptr_t)charDmg + OFF_CharacterDamage_ragdoll);
                int faction = *(int*)((uintptr_t)ai + OFF_AI_FactionNum);
                void* trans = *(void**)((uintptr_t)charDmg + OFF_CharacterDamage_myTransform);
                if (!trans) trans = *(void**)((uintptr_t)ai + OFF_AI_MyTransform);

                Vector3 pos{0,0,0};
                Vector3 screen{0,0,0};
                if (trans && fn_get_position) fn_get_position(trans, &pos);
                if (g_CameraMain && fn_world_to_screen) fn_world_to_screen(g_CameraMain, &pos, 0, &screen);

                fprintf(hf, "AI[%d]=%p HP=%.1f dead=%d faction=%d pos=(%.1f,%.1f,%.1f) screen=(%.1f,%.1f,%.1f)\n",
                        i, ai, hp, dead, faction, pos.x, pos.y, pos.z, screen.x, screen.y, screen.z);
            }
            fclose(hf);
        }
    }
    return cam;
}

// ===== HOOK 5: PlayerCharacter_Update =====
static void PlayerCharacter_Update_Hook(void* __this) {
    if (__this) {
        g_PlayerChar = __this;
        g_SmoothMouseLook = *(void**)((uintptr_t)__this + OFF_PlayerChar_SmoothMouseLook);
    }
    if (g_SmoothMouseLook && g_Aimbot) {
        *(float*)((uintptr_t)g_SmoothMouseLook + OFF_SmoothMouseLook_recoilX) = 0.0f;
        *(float*)((uintptr_t)g_SmoothMouseLook + OFF_SmoothMouseLook_recoilY) = 0.0f;
    }
    if (orig_Update) orig_Update(__this);
}

// ===== HOOK 6: ApplyDamage =====
static void FPSPlayer_ApplyDamage_Hook(void* __this, float damage, int targetId, void* attacker, bool isMelee, int killType) {
    if (orig_ApplyDamage) orig_ApplyDamage(__this, damage, targetId, attacker, isMelee, killType);
}

// ===== JNI_OnLoad =====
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

    fn_world_to_screen = (WorldToScreen_Injected_t)(g_base + OFF_Camera_WorldToScreen_Inj);
    fn_get_position = (get_position_Injected_t)(g_base + OFF_Transform_get_position_Inj);

    int r1 = DobbyHook((void*)(g_base + OFF_NPCRegistry_Start), (void*)NPCRegistry_Start_Hook, (void**)&orig_Start);
    int r2 = DobbyHook((void*)(g_base + OFF_NPCRegistry_UnregisterNPC), (void*)NPCRegistry_UnregisterNPC_Hook, (void**)&orig_UnregisterNPC);
    int r3 = DobbyHook((void*)(g_base + OFF_NPCRegistry_FindClosestTarget), (void*)NPCRegistry_FindClosestTarget_Hook, (void**)&orig_FindClosestTarget);
    int r4 = DobbyHook((void*)(g_base + OFF_PlayerCharacter_Update), (void*)PlayerCharacter_Update_Hook, (void**)&orig_Update);
    int r5 = DobbyHook((void*)(g_base + OFF_FPSPlayer_ApplyDamage), (void*)FPSPlayer_ApplyDamage_Hook, (void**)&orig_ApplyDamage);
    int r6 = DobbyHook((void*)(g_base + OFF_Camera_get_main), (void*)Camera_get_main_Hook, (void**)&orig_get_main);

    f = fopen("/storage/emulated/0/Download/jni_test.txt", "a");
    if (f) { fprintf(f, "DobbyHook results: r1=%d r2=%d r3=%d r4=%d r5=%d r6=%d\n", r1, r2, r3, r4, r5, r6); fclose(f); }

    return JNI_VERSION_1_6;
}
