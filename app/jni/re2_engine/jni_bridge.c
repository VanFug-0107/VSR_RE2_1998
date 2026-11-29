#include <jni.h>

extern void NativeInit(int width, int height);
extern void NativeStep(void);
extern void NativeTouch(float x, float y, int down);

JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeInit(JNIEnv *env, jclass clazz, jint width, jint height) {
    NativeInit((int)width, (int)height);
}

JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeStep(JNIEnv *env, jclass clazz) {
    NativeStep();
}

JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeTouch(JNIEnv *env, jclass clazz, jfloat x, jfloat y, jint down) {
    NativeTouch((float)x, (float)y, (int)down);
}
