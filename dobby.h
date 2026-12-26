#ifndef DOBBY_H
#define DOBBY_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    kMemoryOperationSuccess = 0,
    kMemoryOperationError,
} MemoryOperationError;

typedef enum {
    kMemoryPermissionRead = 1 << 0,
    kMemoryPermissionWrite = 1 << 1,
    kMemoryPermissionExecute = 1 << 2,
} MemoryPermission;

typedef struct {
    void *address;
    size_t size;
    MemoryPermission permission;
} MemoryRegion;

int DobbyHook(void *address, void *replace_func, void **origin_func);
int DobbyDestroy(void *address);
int DobbyCodePatch(void *address, const uint8_t *buffer, uint32_t buffer_size);
const char *DobbySymbolResolver(const char *image_name, const char *symbol_name);
int DobbyGlobalOffsetTableReplace(const char *image_name, const char *symbol_name, void *replace_func, void **origin_func);
void *DobbyGetCallerAddress();
void DobbySetNearBranchRange(int range);
int DobbyRegisterImageCallback(void (*callback)(const char *image_name, void *image_address));

#ifdef __cplusplus
}
#endif

#endif // DOBBY_H
