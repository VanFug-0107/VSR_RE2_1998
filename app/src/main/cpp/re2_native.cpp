#include <jni.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>

#define RETRO_ENVIRONMENT_SET_PIXEL_FORMAT 10
#define RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY 9
#define RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY 31
#define RETRO_PIXEL_FORMAT_RGB565 2
#define RETRO_DEVICE_JOYPAD 1

struct retro_game_info { const char *path; const void *data; size_t size; const char *meta; };
typedef bool (*retro_environment_t)(unsigned cmd, void *data);
typedef void (*retro_video_refresh_t)(const void *data, unsigned width, unsigned height, size_t pitch);
typedef void (*retro_audio_sample_t)(int16_t left, int16_t right);
typedef size_t (*retro_audio_sample_batch_t)(const int16_t *data, size_t frames);
typedef void (*retro_input_poll_t)(void);
typedef int16_t (*retro_input_state_t)(unsigned port, unsigned device, unsigned index, unsigned id);

static void *lib_handle = nullptr;
static void (*p_retro_init)(void);
static void (*p_retro_deinit)(void);
static void (*p_retro_set_environment)(retro_environment_t);
static void (*p_retro_set_video_refresh)(retro_video_refresh_t);
static void (*p_retro_set_audio_sample)(retro_audio_sample_t);
static void (*p_retro_set_audio_sample_batch)(retro_audio_sample_batch_t);
static void (*p_retro_set_input_poll)(retro_input_poll_t);
static void (*p_retro_set_input_state)(retro_input_state_t);
static bool (*p_retro_load_game)(const struct retro_game_info *game);
static void (*p_retro_run)(void);
static size_t (*p_retro_serialize_size)(void);
static bool (*p_retro_serialize)(void *data, size_t size);
static bool (*p_retro_unserialize)(const void *data, size_t size);

static char g_sys_dir[512] = "/sdcard/VSR_RE2_1998";
static uint32_t g_frame_buf[640 * 480];
static unsigned g_vid_w = 320, g_vid_h = 240;
static pthread_mutex_t g_vid_mtx = PTHREAD_MUTEX_INITIALIZER;

static int16_t g_audio_ring[65536];
static volatile int g_aud_write = 0, g_aud_read = 0;
static volatile uint16_t g_pad_mask = 0;
static volatile bool g_running = false;
static pthread_t g_emu_thread;

static bool env_cb(unsigned cmd, void *data) {
    if (cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT) return (*(int*)data == RETRO_PIXEL_FORMAT_RGB565);
    if (cmd == RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY || cmd == RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY) {
        *(const char**)data = g_sys_dir;
        return true;
    }
    return false;
}

static void video_cb(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (!data || !width || !height) return;
    if (width > 640) width = 640;
    if (height > 480) height = 480;
    pthread_mutex_lock(&g_vid_mtx);
    g_vid_w = width; g_vid_h = height;
    const uint8_t *src = (const uint8_t*)data;
    for (unsigned y = 0; y < height; y++) {
        const uint16_t *row = (const uint16_t*)(src + y * pitch);
        uint32_t *dst = g_frame_buf + y * width;
        for (unsigned x = 0; x < width; x++) {
            uint16_t c = row[x];
            dst[x] = 0xFF000000 | ((((c >> 11) & 0x1F) * 255 / 31) << 16)

                   | ((((c >> 5) & 0x3F) * 255 / 63) << 8) | ((c & 0x1F) * 255 / 31);
        }
    }
    pthread_mutex_unlock(&g_vid_mtx);
}

static void push_audio(const int16_t *samples, size_t count) {
    for (size_t i = 0; i < count; i++) {
        int next = (g_aud_write + 1) & 65535;
        if (next != g_aud_read) { g_audio_ring[g_aud_write] = samples[i]; g_aud_write = next; }
    }
}
static void audio_sample_cb(int16_t l, int16_t r) { int16_t s[2] = {l, r}; push_audio(s, 2); }
static size_t audio_batch_cb(const int16_t *d, size_t f) { push_audio(d, f * 2); return f; }
static void input_poll_cb(void) {}
static int16_t input_state_cb(unsigned p, unsigned d, unsigned i, unsigned id) {
    return (p == 0 && d == RETRO_DEVICE_JOYPAD && id < 16 && (g_pad_mask & (1 << id))) ? 1 : 0;
}
static void* emu_loop(void *arg) { while (g_running) p_retro_run(); return nullptr; }

extern "C" JNIEXPORT jboolean JNICALL
Java_org_libsdl_app_GameActivity_NativeStartVSR(JNIEnv *env, jclass, jstring jRom, jstring jDir) {
    if (g_running) return JNI_TRUE;
    const char *rom = env->GetStringUTFChars(jRom, nullptr);
    const char *dir = env->GetStringUTFChars(jDir, nullptr);
    strncpy(g_sys_dir, dir, sizeof(g_sys_dir) - 1);
    if (!lib_handle) {
        lib_handle = dlopen("libretro.so", RTLD_LAZY);
        if (!lib_handle) return JNI_FALSE;
        p_retro_init = (void(*)())dlsym(lib_handle, "retro_init");
        p_retro_deinit = (void(*)())dlsym(lib_handle, "retro_deinit");
        p_retro_set_environment = (void(*)(retro_environment_t))dlsym(lib_handle, "retro_set_environment");
        p_retro_set_video_refresh = (void(*)(retro_video_refresh_t))dlsym(lib_handle, "retro_set_video_refresh");
        p_retro_set_audio_sample = (void(*)(retro_audio_sample_t))dlsym(lib_handle, "retro_set_audio_sample");
        p_retro_set_audio_sample_batch = (void(*)(retro_audio_sample_batch_t))dlsym(lib_handle, "retro_set_audio_sample_batch");
        p_retro_set_input_poll = (void(*)(retro_input_poll_t))dlsym(lib_handle, "retro_set_input_poll");
        p_retro_set_input_state = (void(*)(retro_input_state_t))dlsym(lib_handle, "retro_set_input_state");
        p_retro_load_game = (bool(*)(const struct retro_game_info*))dlsym(lib_handle, "retro_load_game");
        p_retro_run = (void(*)())dlsym(lib_handle, "retro_run");
        p_retro_serialize_size = (size_t(*)())dlsym(lib_handle, "retro_serialize_size");
        p_retro_serialize = (bool(*)(void*, size_t))dlsym(lib_handle, "retro_serialize");
        p_retro_unserialize = (bool(*)(const void*, size_t))dlsym(lib_handle, "retro_unserialize");
    }
    p_retro_set_environment(env_cb); p_retro_set_video_refresh(video_cb);
    p_retro_set_audio_sample(audio_sample_cb); p_retro_set_audio_sample_batch(audio_batch_cb);
    p_retro_set_input_poll(input_poll_cb); p_retro_set_input_state(input_state_cb);
    p_retro_init();
    struct retro_game_info info = {rom, nullptr, 0, nullptr};
    bool ok = p_retro_load_game(&info);
    env->ReleaseStringUTFChars(jRom, rom); env->ReleaseStringUTFChars(jDir, dir);
    if (!ok) return JNI_FALSE;
    g_running = true; pthread_create(&g_emu_thread, nullptr, emu_loop, nullptr);
    return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_GameActivity_NativeStopVSR(JNIEnv*, jclass) {
    if (!g_running) return;
    g_running = false; pthread_join(g_emu_thread, nullptr); p_retro_deinit();
}

extern "C" JNIEXPORT jint JNICALL
Java_org_libsdl_app_GameActivity_NativePullVideo(JNIEnv *env, jclass, jintArray out) {
    pthread_mutex_lock(&g_vid_mtx);
    unsigned w = g_vid_w, h = g_vid_h, cnt = w * h;
    if ((unsigned)env->GetArrayLength(out) < cnt) cnt = env->GetArrayLength(out);
    env->SetIntArrayRegion(out, 0, cnt, (const jint*)g_frame_buf);
    pthread_mutex_unlock(&g_vid_mtx);
    return (jint)((w << 16) | (h & 0xFFFF));
}

extern "C" JNIEXPORT jint JNICALL
Java_org_libsdl_app_GameActivity_NativePullAudio(JNIEnv *env, jclass, jshortArray out, jint maxS) {
    jshort *dst = env->GetShortArrayElements(out, nullptr);
    int n = 0;
    while (n < maxS && g_aud_read != g_aud_write) { dst[n++] = g_audio_ring[g_aud_read]; g_aud_read = (g_aud_read + 1) & 65535; }
    env->ReleaseShortArrayElements(out, dst, 0);
    return n;
}

extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_GameActivity_NativeSetButton(JNIEnv*, jclass, jint id, jboolean p) {
    if (id >= 0 && id < 16) { if (p) g_pad_mask |= (1 << id); else g_pad_mask &= ~(1 << id); }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_libsdl_app_GameActivity_NativeSnapshot(JNIEnv*, jclass, jboolean load) {
    char path[600]; snprintf(path, sizeof(path), "%s/vsr_re2_snapshot.bin", g_sys_dir);
    size_t sz = p_retro_serialize_size(); if (!sz) return JNI_FALSE;
    void *buf = malloc(sz); if (!buf) return JNI_FALSE;
    bool res = false;
    if (!load) {
        if (p_retro_serialize(buf, sz)) { FILE *f = fopen(path, "wb"); if (f) { fwrite(buf, 1, sz, f); fclose(f); res = true; } }
    } else {
        FILE *f = fopen(path, "rb"); if (f) { if (fread(buf, 1, sz, f) == sz) res = p_retro_unserialize(buf, sz); fclose(f); }
    }
    free(buf); return res ? JNI_TRUE : JNI_FALSE;
}
