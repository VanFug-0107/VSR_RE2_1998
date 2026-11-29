#include <jni.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <dirent.h>
#include <string>

static int gFrame = 0;

static int countItems(const std::string& path) {
    DIR* d = opendir(path.c_str());
    if (!d) return 0;
    int count = 0;
    struct dirent* e;
    while ((e = readdir(d)) != nullptr) {
        if (e->d_name[0] != '.') count++;
    }
    closedir(d);
    return count;
}

static int countCaseInsensitive(const std::string& base, const char* a, const char* b, const char* c) {
    int n = countItems(base + "/" + a);
    if (n > 0) return n;
    n = countItems(base + "/" + b);
    if (n > 0) return n;
    return countItems(base + "/" + c);
}

extern "C" JNIEXPORT jstring JNICALL
Java_org_libsdl_app_GameActivity_NativeInit(JNIEnv* env, jclass clazz, jstring jDataPath) {
    const char* raw = env->GetStringUTFChars(jDataPath, nullptr);
    std::string base = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(jDataPath, raw);

    int c = countCaseInsensitive(base, "Common", "COMMON", "common");
    int p0 = countCaseInsensitive(base, "Pl0", "PL0", "pl0");
    int p1 = countCaseInsensitive(base, "Pl1", "PL1", "pl1");

    char msg[512];
    snprintf(msg, sizeof(msg),
        "VSR_RE2_1998 v0.3.5 NATIVE ENGINE\nPath: %s\nLoaded: Common=%d | Pl0=%d | Pl1=%d",
        base.c_str(), c, p0, p1);
    return env->NewStringUTF(msg);
}

extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_GameActivity_NativeRender(JNIEnv* env, jclass clazz, jintArray pixelBuf, jint w, jint h) {
    jint* pixels = env->GetIntArrayElements(pixelBuf, nullptr);
    if (!pixels) return;
    gFrame++;
    for (int y = 0; y < h; y++) {
        int wave = (int)(22.0f * sinf((y + gFrame * 2) * 0.05f));
        for (int x = 0; x < w; x++) {
            int r = 45 + ((x + y + gFrame) & 63) + wave;
            if (r < 0) r = 0; if (r > 220) r = 220;
            pixels[y * w + x] = (0xFF << 24) | (r << 16) | (6 << 8) | 10;
        }
    }
    env->ReleaseIntArrayElements(pixelBuf, pixels, 0);
}
