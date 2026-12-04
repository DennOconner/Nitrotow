#pragma once
#include <cstdint>
#include <dlfcn.h>

typedef uintptr_t (*GetLibAddrFn)(const char* soName);
typedef bool (*HookFn)(void* handle, void* origAddr, void* newAddr, void** origCall);

struct AML_API {
    uint32_t version;
    GetLibAddrFn GetLib;
    HookFn Hook;
};

inline AML_API* GetAMLInterface() {
    void* hAml = dlopen("libaml.so", RTLD_LAZY);
    if (!hAml) return nullptr;
    auto fn = (AML_API* (*)())dlsym(hAml, "GetAMLInterface");
    return fn ? fn() : nullptr;
}
