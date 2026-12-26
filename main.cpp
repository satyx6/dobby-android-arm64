#include <jni.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

extern "C" __attribute__((visibility("default")))
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    FILE* f = fopen("/storage/emulated/0/Download/jni_test.txt", "w");
    if (f) {
        fprintf(f, "JNI_OnLoad called successfully!\n");
        fclose(f);
    }
    return JNI_VERSION_1_6;
}
