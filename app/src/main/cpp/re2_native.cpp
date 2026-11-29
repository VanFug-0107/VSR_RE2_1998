#include <jni.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include <dirent.h>

static uint32_t* gTitlePixels = nullptr;
static bool gHasTitle = false;
static int gSelectedMenu = 0, gMode = 0, gJoyDir = 0;
static float gPlayerX = 160.0f, gPlayerY = 165.0f;

struct BitReader {
    const uint8_t* data;
    size_t size, bytePos;
    int bitPos;
    BitReader(const uint8_t* d, size_t s, size_t off) : data(d), size(s), bytePos(off), bitPos(0) {}
    int readBit() {
        if (bytePos >= size) return -1;
        int b = (*(data + bytePos) >> (7 - bitPos)) & 1;
        if (++bitPos == 8) { bitPos = 0; bytePos++; }
        return b;
    }
    uint8_t readByte() {
        uint8_t v = 0;
        for (int i = 0; i < 8; i++) { int b = readBit(); if (b < 0) return 0; v = (v << 1) | (uint8_t)b; }
        return v;
    }
    uint32_t readNumBits(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; i++) { int b = readBit(); if (b < 0) return v; v = (v << 1) | (uint32_t)b; }
        return v;
    }
};
struct UnpackEntry { uint32_t start, length; };
struct Node { int left, right; };
struct UnpackArray {
    int dataCount;
    std::vector<UnpackEntry> ptr8;
    std::vector<Node> tree;
    UnpackArray(int c) : dataCount(c), ptr8(c), tree(c * 2 + 4) {
        for (auto& n : tree) { n.left = -1; n.right = -1; }
    }
};

static uint32_t readBinaryNumber(BitReader& br) {
    int z = 0;
    while (true) { int b = br.readBit(); if (b < 0 || b == 1 || ++z > 24) break; }
    uint32_t v = 1;
    for (int i = 0; i < z; i++) { int b = br.readBit(); if (b < 0) break; v = (v << 1) | (uint32_t)b; }
    return v;
}

static void initArrayStart(UnpackArray& a) {
    std::vector<uint16_t> freq(18, 0), tmp(18, 0);
    for (int i = 0; i < a.dataCount; i++) if (a.ptr8.at(i).length <= 16) freq.at(a.ptr8.at(i).length)++;
    for (int i = 0; i < 16; i++) tmp.at(i + 2) = (tmp.at(i + 1) + freq.at(i + 1)) << 1;
    for (int i = 0; i < 18; i++)
        for (int j = 0; j < a.dataCount; j++)
            if ((int)a.ptr8.at(j).length == i) a.ptr8.at(j).start = (tmp.at(i)++) & 0xFFFF;
}

static void initArrayTree(UnpackArray& a) {
    int curLen = a.dataCount, curIdx = curLen + 1;
    a.tree.at(curLen).left = a.tree.at(curLen).right = -1;
    a.tree.at(curIdx).left = a.tree.at(curIdx).right = -1;
    for (int i = 0; i < a.dataCount; i++) {
        uint32_t st = a.ptr8.at(i).start, ln = a.ptr8.at(i).length;
        curLen = a.dataCount;
        for (uint32_t j = 0; j < ln; j++) {
            int off = ((1u << (ln - j - 1)) & st) != 0 ? 1 : 0;
            int* slot = (off == 0) ? &a.tree.at(curLen).left : &a.tree.at(curLen).right;
            if (j + 1 == ln) { *slot = i; break; }
            if (*slot == -1) {
                *slot = curIdx;
                a.tree.at(curIdx).left = a.tree.at(curIdx).right = -1;
                curLen = curIdx++;
            } else curLen = *slot;
        }
    }
}

static int readBitFieldArray(BitReader& br, const UnpackArray& a, int start) {
    int cur = start;
    while (cur >= a.dataCount) {
        int b = br.readBit(); if (b < 0) return 0;
        cur = (b == 0) ? a.tree.at(cur).left : a.tree.at(cur).right;
        if (cur < 0) return 0;
    }
    return cur;
}
static bool decodeADT(const std::string& path, uint32_t* outPixels) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 8) { fclose(f); return false; }
    std::vector<uint8_t> buf(sz); fread(buf.data(), 1, sz, f); fclose(f);

    BitReader br(buf.data(), buf.size(), 4);
    std::vector<uint8_t> tmp16k(16384, 0), img; img.reserve(320 * 256 * 2);
    int tmpOff = 0;

    while (br.bytePos < br.size) {
        uint16_t bLen = (uint16_t)br.readByte() | ((uint16_t)br.readByte() << 8);
        if (bLen == 0) break;
        UnpackArray a1(16), a2(512), a3(16); uint32_t prev = 0;
        for (int i = 0; i < 16; i++) { int b = br.readBit(); if (b < 0) return false; if (b == 1) prev ^= readBinaryNumber(br); a1.ptr8.at(i).length = prev; }
        initArrayStart(a1); initArrayTree(a1);
        std::vector<int> a2t(512, 0); int cb = br.readBit(); if (cb < 0) return false; int j = 0;
        while (j < 512) {
            int cf = (int)readBinaryNumber(br); if (cf <= 0 || j + cf > 512) break;
            for (int i = 0; i < cf; i++) a2t.at(j + i) = (cb == 1) ? readBitFieldArray(br, a1, 16) : 0;
            cb = 1 - cb; j += cf;
        }
        int acc = 0; for (int i = 0; i < 512; i++) { acc ^= a2t.at(i); a2.ptr8.at(i).length = acc; }
        initArrayStart(a2); initArrayTree(a2);
        prev = 0; for (int i = 0; i < 16; i++) { int b = br.readBit(); if (b < 0) return false; if (b == 1) prev ^= readBinaryNumber(br); a3.ptr8.at(i).length = prev; }
        initArrayStart(a3); initArrayTree(a3);
        for (int i = 0; i < (int)bLen; i++) {
            int cf = readBitFieldArray(br, a2, 512);
            if (cf < 256) { img.push_back((uint8_t)cf); tmp16k.at(tmpOff) = (uint8_t)cf; tmpOff = (tmpOff + 1) & 0x3FFF; }
            else {
                int nv = cf - 0xFD, df = readBitFieldArray(br, a3, 16);
                if (df != 0) { int nb = df - 1; df = (int)(br.readNumBits(nb) & 0xFFFF) + (1 << nb); }
                int so = (tmpOff - df - 1) & 0x3FFF;
                for (int k = 0; k < nv; k++) { uint8_t v = tmp16k.at(so); tmp16k.at(tmpOff) = v; img.push_back(v); so = (so + 1) & 0x3FFF; tmpOff = (tmpOff + 1) & 0x3FFF; }
            }
        }
    }
    size_t n16 = img.size() / 2; if (n16 < 256 * 240) return false;
    std::vector<uint16_t> c16(320 * 256, 0), w(320 * 240, 0);
    for (size_t i = 0; i < n16 && i < c16.size(); i++) c16.at(i) = (uint16_t)img.at(i * 2) | ((uint16_t)img.at(i * 2 + 1) << 8);
    for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) w.at(y * 320 + x) = c16.at(256 * y + x);
    int oy = 256;
    for (int y = 0; y < 128; y += 2, oy++) for (int ox = 0; ox < 64; ox++) {
        if ((size_t)(ox + 256 * oy) < c16.size()) w.at(y * 320 + 256 + ox) = c16.at(ox + 256 * oy);
        if ((size_t)(128 + ox + 256 * oy) < c16.size()) w.at((y + 1) * 320 + 256 + ox) = c16.at(128 + ox + 256 * oy);
    }
    oy = 256;
    for (int y = 128; y < 240; y += 2, oy++) for (int ox = 0; ox < 64; ox++) {
        if ((size_t)(64 + ox + 256 * oy) < c16.size()) w.at(y * 320 + 256 + ox) = c16.at(64 + ox + 256 * oy);
        if ((size_t)(192 + ox + 256 * oy) < c16.size()) w.at((y + 1) * 320 + 256 + ox) = c16.at(192 + ox + 256 * oy);
    }
    for (int i = 0; i < 320 * 240; i++) {
        uint16_t p = w.at(i);
        *(outPixels + i) = 0xFF000000u | ((((p & 0x1F) * 255) / 31) << 16) | (((((p >> 5) & 0x1F) * 255) / 31) << 8) | ((((p >> 10) & 0x1F) * 255) / 31);
    }
    return true;
}

static std::string findCI(const std::string& d, const char* t) {
    DIR* dir = opendir(d.c_str()); if (!dir) return "";
    struct dirent* e;
    while ((e = readdir(dir)) != nullptr) if (strcasecmp(e->d_name, t) == 0) { std::string r = d + "/" + e->d_name; closedir(dir); return r; }
    closedir(dir); return "";
}

extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_GameActivity_NativeInit(JNIEnv* env, jclass, jstring jPath) {
    const char* raw = env->GetStringUTFChars(jPath, nullptr); std::string base = raw ? raw : ""; if (raw) env->ReleaseStringUTFChars(jPath, raw);
    if (!gTitlePixels) gTitlePixels = (uint32_t*)malloc(320 * 240 * sizeof(uint32_t));
    std::string f = findCI(findCI(findCI(base, "Common"), "DATP"), "Tit_bg.adt");
    if (!f.empty() && decodeADT(f, gTitlePixels)) { gHasTitle = true; return env->NewStringUTF("RESIDENT EVIL 2 (1998)"); }
    return env->NewStringUTF("VSR_RE2_1998 READY");
}

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeAction(JNIEnv*, jclass, jint cmd, jint arg) {
    if (cmd == 1) { gSelectedMenu = arg; gMode = 1; gPlayerX = 160.0f; gPlayerY = 165.0f; }
    else if (cmd == 2) gJoyDir = arg; else if (cmd == 4) gMode = 0;
}

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeRender(JNIEnv* env, jclass, jintArray buf) {
    jint* px = env->GetIntArrayElements(buf, nullptr); if (!px) return;
    if (gMode == 0) {
        if (gHasTitle) memcpy(px, gTitlePixels, 320 * 240 * sizeof(uint32_t));
        else for (int i = 0; i < 320 * 240; i++) *(px + i) = 0xFF120305;
    } else {
        for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) *(px + y * 320 + x) = (y < 120) ? 0xFF141824 : ((x % 40 == 0 || y % 30 == 0) ? 0xFF1D1B20 : 0xFF28262B);
        if (gJoyDir == 1) gPlayerY -= 1.8f; if (gJoyDir == 2) gPlayerY += 1.8f; if (gJoyDir == 3) gPlayerX -= 1.8f; if (gJoyDir == 4) gPlayerX += 1.8f;
        uint32_t col = (gSelectedMenu == 0) ? 0xFF2B6CB0 : 0xFFC53030;
        for (int dy = -14; dy <= 6; dy++) for (int dx = -6; dx <= 6; dx++) {
            int xx = (int)gPlayerX + dx, yy = (int)gPlayerY + dy;
            if (xx >= 0 && xx < 320 && yy >= 0 && yy < 240) *(px + yy * 320 + xx) = (dy < -8) ? 0xFFFBD38D : col;
        }
    }
    env->ReleaseIntArrayElements(buf, px, 0);
}
