#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "VSR_RE2_CPP", __VA_ARGS__)

static GLuint gProgram = 0;
static float gPulse = 0.0f;
static int gRoomsCount = 0;

static void writeLog(const char* msg) {
    FILE* f = fopen("/sdcard/Download/re2_log.txt", "a");
    if (f) {
        fprintf(f, "%s\n", msg);
        fclose(f);
    }
}

static int countFiles(const char* dirPath) {
    DIR* d = opendir(dirPath);
    if (!d) return 0;
    int c = 0;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        if (ent->d_name[0] != '.') c++;
    }
    closedir(d);
    return c;
}

extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_GameActivity_NativeInit(JNIEnv* env, jclass clazz, jint width, jint height) {
    remove("/sdcard/Download/re2_log.txt");
    writeLog("1. Pure C++ NativeInit started!");
    glViewport(0, 0, width, height);

    int commonFiles = countFiles("/sdcard/VSR_RE2_1998/data/Common");
    int pl0Files = countFiles("/sdcard/VSR_RE2_1998/data/Pl0");
    int pl1Files = countFiles("/sdcard/VSR_RE2_1998/data/Pl1");
    gRoomsCount = commonFiles + pl0Files + pl1Files;

    char buf[256];
    snprintf(buf, sizeof(buf), "2. C++ Data scan: Common=%d, Pl0=%d, Pl1=%d", commonFiles, pl0Files, pl1Files);
    writeLog(buf);
    writeLog("3. Pure C++ OpenGL ES 3.0 READY!");
}

extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_GameActivity_NativeStep(JNIEnv* env, jclass clazz) {
    gPulse += 0.02f;
    float r = 0.12f + 0.08f * __builtin_sinf(gPulse);
    glClearColor(r, 0.02f, 0.03f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

extern "C" JNIEXPORT void JNICALL
Java_org_libsdl_app_GameActivity_NativeTouch(JNIEnv* env, jclass clazz, jfloat x, jfloat y, jint down) {
    if (down) {
        gPulse += 0.25f;
    }
}
