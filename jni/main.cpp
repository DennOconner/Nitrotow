// TowNitroSplit: di tow truck, tombol HORN memicu nitro.
// Versi diagnosis: tulis log ke file + log crash + bisa mematikan tiap hook lewat file penanda.
#include <android/log.h>
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <mod/amlmod.h>

MYMOD(com.tow.nitrosplit, TowNitroSplit, 1.0, tow)

#define TAG "TowNitroSplit"

static char g_logPath[512] = {0};

static void Log(const char* fmt, ...) {
    char buf[600];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, TAG, "%s", buf);
    if (g_logPath[0]) {
        FILE* f = fopen(g_logPath, "a");
        if (f) { fprintf(f, "%s\n", buf); fclose(f); }
    }
}

typedef void* (*FindPlayerVehicle_t)(int, bool);
typedef bool  (*PadGetHorn_t)(void*, bool);
typedef bool  (*PadGetNitro_t)(void*);
typedef void  (*TowTruckControl_t)(void*);

static FindPlayerVehicle_t g_FindPlayerVehicle = nullptr;
static PadGetHorn_t        g_GetHorn            = nullptr;
static PadGetNitro_t       Orig_GetNitroFired   = nullptr;
static TowTruckControl_t   Orig_TowTruckControl = nullptr;
static volatile int64_t    g_towSeenMs          = 0;

static int64_t NowMs() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void Hook_TowTruckControl(void* self) {
    if (g_FindPlayerVehicle && self && self == g_FindPlayerVehicle(-1, false))
        g_towSeenMs = NowMs();
    if (Orig_TowTruckControl) Orig_TowTruckControl(self);
}

static bool Hook_GetNitroFired(void* self) {
    bool inTow = g_towSeenMs && (NowMs() - g_towSeenMs) < 250;
    if (inTow && g_GetHorn && self)
        return g_GetHorn(self, false);
    return Orig_GetNitroFired ? Orig_GetNitroFired(self) : false;
}

static void* Sym(void* h, const char* name) {
    void* p = (void*)aml->GetSym(h, name);
    Log("%s -> %p", name, p);
    return p;
}

static bool Flag(const char* name) {   // file penanda di folder files game
    char p[600];
    snprintf(p, sizeof(p), "%s/%s", aml->GetAndroidDataPath(), name);
    return access(p, F_OK) == 0;   // libc, tanpa memanggil AML
}

ON_MOD_LOAD() {
    snprintf(g_logPath, sizeof(g_logPath), "%s/TowNitroSplit.log", aml->GetAndroidDataPath());
    Log("=== TowNitroSplit mulai ===");

    void* h = aml->GetLibHandle("libGTASA.so");
    if (!h) { Log("libGTASA.so tidak ditemukan"); return; }

    g_FindPlayerVehicle = (FindPlayerVehicle_t)Sym(h, "_Z17FindPlayerVehicleib");
    g_GetHorn           = (PadGetHorn_t)Sym(h, "_ZN4CPad7GetHornEb");
    void* nitro         = Sym(h, "_ZN4CPad13GetNitroFiredEv");
    void* tow           = Sym(h, "_ZN11CAutomobile15TowTruckControlEv");

    if (!g_FindPlayerVehicle || !g_GetHorn || !nitro || !tow) {
        Log("Ada simbol yang tidak ketemu, mod tidak aktif");
        return;
    }

    Log("Cek penanda...");
    bool skipTow = Flag("tn_skip_tow");
    bool skipNitro = Flag("tn_skip_nitro");
    Log("skipTow=%d skipNitro=%d", skipTow, skipNitro);

    if (!skipTow) {
        Log("Memasang hook TowTruckControl...");
        bool ok = aml->Hook(tow, (void*)Hook_TowTruckControl, (void**)&Orig_TowTruckControl);
        Log("Hook TowTruckControl=%d orig=%p", ok, (void*)Orig_TowTruckControl);
    }
    if (!skipNitro) {
        Log("Memasang hook GetNitroFired...");
        bool ok = aml->Hook(nitro, (void*)Hook_GetNitroFired, (void**)&Orig_GetNitroFired);
        Log("Hook GetNitroFired=%d orig=%p", ok, (void*)Orig_GetNitroFired);
    }
    Log("OnModLoad selesai");
}

ON_GAME_CRASH() {
#ifdef AML32
    uintptr_t pc = mcontext ? (uintptr_t)mcontext->arm_pc : 0;
#else
    uintptr_t pc = mcontext ? (uintptr_t)mcontext->pc : 0;
#endif
    Log("CRASH lib=%s sig=%d code=%d libaddr=%p pc=%p pc_offset=0x%lx",
        library ? library : "?", sig, code, (void*)libaddr, (void*)pc,
        (unsigned long)(pc - libaddr));
}
