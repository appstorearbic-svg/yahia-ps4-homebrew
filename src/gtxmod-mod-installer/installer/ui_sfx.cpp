#include "ui_sfx.hpp"

#include <orbis/libkernel.h>
#include <orbis/AudioOut.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>

#include <stdint.h>
#include <string.h>
#include <atomic>
#include <mutex>
#include <thread>

// Soft UI sounds, synthesized at runtime (no external audio assets)
namespace {

const int kRate = 48000;
const int kBlock = 256;                 // frames per output call
const int kMaxFrames = 24 * kBlock;     // max sound length ~128 ms

int32_t gHandle = -1;
std::atomic<bool> gRun(false);
std::atomic<bool> gEnabled(true);
std::thread gThread;
std::mutex gMutex;
int gQueue[4];
int gQueueCount = 0;
float gSin[257];
int16_t gBuf[kMaxFrames * 2];
int16_t gSilence[kBlock * 2];

struct Spec {
    float f0, f1;      // start/end frequency
    float amp;         // level (calm)
    float decay;       // per-sample decay
    float h2, h3;      // light harmonics for warmth
    int attack;        // soft attack (samples)
    int frames;        // total length (multiple of 256)
};

const Spec kSpecs[4] = {
    { 780.00f, 600.00f, 0.160f, 0.998265395f, 0.10f, 0.00f,  96,  9 * kBlock }, // MOVE
    { 523.25f, 523.25f, 0.250f, 0.999256229f, 0.30f, 0.12f, 144, 21 * kBlock }, // CLICK
    { 987.77f, 987.77f, 0.190f, 0.998513011f, 0.16f, 0.00f,  72, 12 * kBlock }, // KEY
    { 466.16f, 311.13f, 0.200f, 0.999132321f, 0.12f, 0.00f,  96, 17 * kBlock }  // BACK
};

void buildTable()
{
    for (int i = 0; i <= 256; ++i) {
        float x = (float)i * (6.28318531f / 256.0f);
        if (x > 3.14159265f) x -= 6.28318531f;
        float ax = x < 0.0f ? -x : x;
        float y = 1.27323954f * x - 0.40528473f * x * ax;
        float ay = y < 0.0f ? -y : y;
        gSin[i] = 0.225f * (y * ay - y) + y;   // accurate sine approximation, no libm
    }
}

inline uint32_t stepOf(float hz)
{
    return (uint32_t)((double)hz * 4294967296.0 / (double)kRate);
}

inline float wave(uint32_t phase)
{
    uint32_t idx = phase >> 24;
    float frac = (float)((phase >> 16) & 0xFF) / 256.0f;
    float a = gSin[idx];
    return a + (gSin[idx + 1] - a) * frac;
}

int render(int kind, int16_t *out)
{
    const Spec &s = kSpecs[kind];
    const int32_t st0 = (int32_t)stepOf(s.f0);
    const int32_t delta = (int32_t)stepOf(s.f1) - st0;
    const float norm = 1.0f / (1.0f + s.h2 + s.h3);
    const int tail = 144;
    uint32_t p1 = 0, p2 = 0, p3 = 0;
    float dec = 1.0f, lp = 0.0f;

    for (int i = 0; i < s.frames; ++i) {
        float t = (float)i / (float)s.frames;
        uint32_t step = (uint32_t)(st0 + (int32_t)((float)delta * t));
        p1 += step; p2 += step * 2; p3 += step * 3;

        float v = (wave(p1) + s.h2 * wave(p2) + s.h3 * wave(p3)) * norm;
        dec *= s.decay;
        float env = dec;
        if (i < s.attack) env *= (float)i / (float)s.attack;
        if (i > s.frames - tail) env *= (float)(s.frames - i) / (float)tail;

        v *= s.amp * env;
        lp += 0.45f * (v - lp);          // gentle low-pass to soften the tone
        int32_t smp = (int32_t)(lp * 32767.0f);
        if (smp > 32767) smp = 32767;
        if (smp < -32768) smp = -32768;
        out[i * 2] = (int16_t)smp;
        out[i * 2 + 1] = (int16_t)smp;
    }
    return s.frames;
}

void worker()
{
    while (gRun.load()) {
        int kind = -1;
        {
            std::lock_guard<std::mutex> lock(gMutex);
            if (gQueueCount > 0) {
                kind = gQueue[0];
                for (int i = 1; i < gQueueCount; ++i) gQueue[i - 1] = gQueue[i];
                --gQueueCount;
            }
        }
        if (kind < 0) { sceKernelUsleep(4000); continue; }
        if (gHandle <= 0 || !gEnabled.load()) continue;

        int frames = render(kind, gBuf);
        for (int off = 0; off < frames && gRun.load(); off += kBlock) {
            sceAudioOutOutput(gHandle, NULL);
            if (sceAudioOutOutput(gHandle, gBuf + off * 2) < 0) { gEnabled.store(false); break; }
        }
        memset(gSilence, 0, sizeof(gSilence));
        sceAudioOutOutput(gHandle, NULL);
        sceAudioOutOutput(gHandle, gSilence);
    }
}

} // namespace

namespace gtxsfx {

void init()
{
    if (gHandle > 0) return;
    buildTable();
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_AUDIOOUT);
    sceAudioOutInit();
    gHandle = sceAudioOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM, ORBIS_AUDIO_OUT_PORT_TYPE_MAIN,
                              0, kBlock, kRate, ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
    if (gHandle <= 0) { gHandle = -1; return; }   // keep the app running silently if audio fails
    gRun.store(true);
    try { gThread = std::thread(worker); }
    catch (...) { gRun.store(false); sceAudioOutClose(gHandle); gHandle = -1; }
}

void play(Kind kind)
{
    if (gHandle <= 0 || !gRun.load() || !gEnabled.load()) return;
    std::lock_guard<std::mutex> lock(gMutex);
    if (gQueueCount >= 3) return;   // do not pile up sounds behind the button presses
    gQueue[gQueueCount++] = (int)kind;
}

void setEnabled(bool on) { gEnabled.store(on); }
bool isEnabled() { return gEnabled.load(); }

void shutdown()
{
    if (gHandle <= 0) return;
    gRun.store(false);
    if (gThread.joinable()) gThread.join();
    sceAudioOutClose(gHandle);
    gHandle = -1;
}

}
