#include <android/log.h>
#include <cstdint>
#include <cstring>
#include "aml/aml.h"

#define LOG_TAG "TowNitroSplit"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

constexpr uintptr_t OFFSET_CVEHICLE_PROCESS_CONTROL = 0x00000000;
constexpr uintptr_t OFFSET_CPAD_UPDATE              = 0x00000000;

constexpr uintptr_t FIELD_VEHICLE_MODEL_ID          = 0x005C;
constexpr uintptr_t FIELD_VEHICLE_NITRO_LEVEL       = 0x0000;
constexpr uintptr_t FIELD_VEHICLE_TOW_STATE         = 0x0000;

constexpr uint16_t MODEL_TOWTRUCK = 525;

static uintptr_t g_gtasaBase = 0;
static bool g_nitroTriggered = false;
static bool g_towHookActive = false;

static void (*Orig_CVehicle_ProcessControl)(void* self) = nullptr;
static void (*Orig_CPad_Update)(void* self) = nullptr;

static inline uint16_t GetVehicleModelId(void* vehicle) {
    if (!vehicle) return 0;
    return *reinterpret_cast<uint16_t*>(reinterpret_cast<uintptr_t>(vehicle) + FIELD_VEHICLE_MODEL_ID);
}

static void Hooked_CVehicle_ProcessControl(void* self) {
    uint16_t model = GetVehicleModelId(self);

    if (model == MODEL_TOWTRUCK) {
        g_towHookActive = true;
        if (FIELD_VEHICLE_NITRO_LEVEL != 0) {
            volatile auto* nitroPtr = reinterpret_cast<float*>(
                reinterpret_cast<uintptr_t>(self) + FIELD_VEHICLE_NITRO_LEVEL
            );
            float prevNitro = *nitroPtr;
            if (Orig_CVehicle_ProcessControl) {
                Orig_CVehicle_ProcessControl(self);
            }
            if (g_nitroTriggered && *nitroPtr == 0.0f && prevNitro > 0.0f) {
                *nitroPtr = prevNitro;
            }
            return;
        }
    } else {
        g_towHookActive = false;
    }

    if (Orig_CVehicle_ProcessControl) {
        Orig_CVehicle_ProcessControl(self);
    }
}

static void Hooked_CPad_Update(void* self) {
    if (Orig_CPad_Update) {
        Orig_CPad_Update(self);
    }

    if (g_towHookActive && self) {
        // Pemetaan input khusus nitro / kaitan setelah offset CPad diverifikasi
    }
}

extern "C" __attribute__((visibility("default"))) void OnModLoad() {
    AML_API* aml = GetAMLInterface();
    if (!aml || !aml->GetLib || !aml->Hook) {
        LOGE("Gagal memuat interface AML");
        return;
    }

    g_gtasaBase = aml->GetLib("libGTASA.so");
    if (!g_gtasaBase) {
        LOGE("Base address libGTASA.so tidak ditemukan");
        return;
    }

    LOGI("libGTASA.so base: 0x%x", static_cast<unsigned int>(g_gtasaBase));

    if (OFFSET_CVEHICLE_PROCESS_CONTROL != 0) {
        void* targetProc = reinterpret_cast<void*>(g_gtasaBase + OFFSET_CVEHICLE_PROCESS_CONTROL);
        aml->Hook(nullptr, targetProc, reinterpret_cast<void*>(&Hooked_CVehicle_ProcessControl),
                  reinterpret_cast<void**>(&Orig_CVehicle_ProcessControl));
        LOGI("Hook CVehicle::ProcessControl terpasang");
    }

    if (OFFSET_CPAD_UPDATE != 0) {
        void* targetPad = reinterpret_cast<void*>(g_gtasaBase + OFFSET_CPAD_UPDATE);
        aml->Hook(nullptr, targetPad, reinterpret_cast<void*>(&Hooked_CPad_Update),
                  reinterpret_cast<void**>(&Orig_CPad_Update));
        LOGI("Hook CPad::Update terpasang");
    }
}
