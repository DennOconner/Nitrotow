// TowNitroSplit: di tow truck, tombol HORN memicu nitro
// (tombol nitro asli berbagi slot VEHICLE_SHOOT dengan kaitan naik/turun).
#include <android/log.h>
#include <dlfcn.h>
#include <time.h>
#include <stdint.h>
#include <mod/amlmod.h>   // header AML asli, taruh di jni/mod/

MYMODCFG(com.tow.nitrosplit, TowNitroSplit, 1.0.0, tow)

#define TAG "TowNitroSplit"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

typedef void* (*FindPlayerVehicle_t)(int, bool);
typedef bool  (*PadGetHorn_t)(void*, bool);
typedef bool  (*PadGetNitro_t)(void*);
typedef void  (*TowTruckControl_t)(void*);

static FindPlayerVehicle_t g_FindPlayerVehicle = nullptr;
static PadGetHorn_t        g_GetHorn           = nullptr;
static PadGetNitro_t       Orig_GetNitroFired  = nullptr;
static TowTruckControl_t   Orig_TowTruckControl = nullptr;

static volatile int64_t g_towSeenMs = 0;

static int64_t NowMs() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

// Dipanggil tiap frame oleh tow truck; tandai jika itu kendaraan pemain.
static void Hook_TowTruckControl(void* self) {
    if (g_FindPlayerVehicle && self && self == g_FindPlayerVehicle(-1, false))
        g_towSeenMs = NowMs();
    if (Orig_TowTruckControl) Orig_TowTruckControl(self);
}

static bool Hook_GetNitroFired(void* self) {
    bool inTow = (NowMs() - g_towSeenMs) < 250;
    if (inTow && g_GetHorn)
        return g_GetHorn(self, false);       // di tow truck: nitro = tombol horn
    return Orig_GetNitroFired ? Orig_GetNitroFired(self) : false;
}

static void* Sym(void* h, const char* name) {
    void* p = dlsym(h, name);
    LOGI("%s -> %p", name, p);
    return p;
}

extern "C" void OnModLoad() {
    void* h = dlopen("libGTASA.so", RTLD_NOW);
    if (!h) { LOGE("libGTASA.so tidak bisa dibuka"); return; }

    g_FindPlayerVehicle = (FindPlayerVehicle_t)Sym(h, "_Z17FindPlayerVehicleib");
    g_GetHorn           = (PadGetHorn_t)Sym(h, "_ZN4CPad7GetHornEb");
    void* nitro         = Sym(h, "_ZN4CPad13GetNitroFiredEv");
    void* tow           = Sym(h, "_ZN11CAutomobile15TowTruckControlEv");

    if (!g_FindPlayerVehicle || !g_GetHorn || !nitro || !tow) {
        LOGE("Ada simbol yang tidak ketemu, mod tidak aktif");
        return;
    }

    bool ok1 = aml->Hook(tow,   (void*)Hook_TowTruckControl, (void**)&Orig_TowTruckControl);
    bool ok2 = aml->Hook(nitro, (void*)Hook_GetNitroFired,   (void**)&Orig_GetNitroFired);
    LOGI("Hook TowTruckControl=%d GetNitroFired=%d", ok1, ok2);
}
