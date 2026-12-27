extern "C" __attribute__((visibility("default")))
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    FILE* f = fopen("/storage/emulated/0/Download/jni_test.txt", "w");
    if (f) {
        fprintf(f, "JNI_OnLoad started!\n");
        fclose(f);
    }
    
    // 1. Khud load karne ki koshish karo
    void* h = dlopen("libil2cpp.so", RTLD_NOW | RTLD_GLOBAL);
    f = fopen("/storage/emulated/0/Download/jni_test.txt", "a");
    if (f) {
        fprintf(f, "dlopen result = %p\n", h);
        fclose(f);
    }
    
    // 2. 60 second tak wait karo (600 baar 100ms)
    for (int i = 0; i < 600; i++) {
        g_base = get_library_base("libil2cpp.so");
        if (g_base) break;
        usleep(100000);
    }
    
    f = fopen("/storage/emulated/0/Download/jni_test.txt", "a");
    if (f) {
        fprintf(f, "libil2cpp base = 0x%lx\n", (unsigned long)g_base);
        fclose(f);
    }
    
    if (!g_base) return JNI_VERSION_1_6;

    fn_get_main = (get_main_Injected_t)(g_base + OFF_Camera_get_main_Inj);
    fn_world_to_screen = (WorldToScreen_Injected_t)(g_base + OFF_Camera_WorldToScreen_Inj);
    fn_get_position = (get_position_Injected_t)(g_base + OFF_Transform_get_position_Inj);

    int r1 = DobbyHook((void*)(g_base + OFF_NPCRegistry_Start), (void*)NPCRegistry_Start_Hook, (void**)&orig_Start);
    int r2 = DobbyHook((void*)(g_base + OFF_PlayerCharacter_Update), (void*)PlayerCharacter_Update_Hook, (void**)&orig_Update);
    int r3 = DobbyHook((void*)(g_base + OFF_FPSPlayer_ApplyDamage), (void*)FPSPlayer_ApplyDamage_Hook, (void**)&orig_ApplyDamage);

    f = fopen("/storage/emulated/0/Download/jni_test.txt", "a");
    if (f) {
        fprintf(f, "DobbyHook results: r1=%d r2=%d r3=%d\n", r1, r2, r3);
        fclose(f);
    }

    return JNI_VERSION_1_6;
}
