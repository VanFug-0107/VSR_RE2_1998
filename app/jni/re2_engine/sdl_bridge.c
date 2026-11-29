#include <SDL.h>
#include <android/log.h>

extern void RunRE2Engine(void);

int SDL_main(int argc, char *argv[]) {
    __android_log_print(ANDROID_LOG_INFO, "VSR_RE2", "SDL_main entered, calling RunRE2Engine...");
    RunRE2Engine();
    __android_log_print(ANDROID_LOG_INFO, "VSR_RE2", "RunRE2Engine returned.");
    return 0;
}
