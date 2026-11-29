#include <jni.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <vector>
#include <string>
#include <dirent.h>

static uint32_t* gTitlePixels = nullptr;
static bool gHasTitle = false;
static std::string gBasePath;
static int gChar = 0, gMode = 0, gJoyDir = 0, gCamIdx = 0, gRoomNum = 0, gMuzzleTimer = 0;
static bool gRunning = false;
static float gPX = 0.0f, gPZ = 0.0f, gPAngle = 0.0f;

struct BitReader {
  const uint8_t* data; size_t size, bytePos; int bitPos;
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
  int dataCount; std::vector<UnpackEntry> ptr8; std::vector<Node> tree;
  UnpackArray(int c) : dataCount(c), ptr8(c), tree(c * 2 + 4) { for (auto& n : tree) { n.left = -1; n.right = -1; } }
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
    uint32_t st = a.ptr8.at(i).start, ln = a.ptr8.at(i).length; curLen = a.dataCount;
    for (uint32_t j = 0; j < ln; j++) {
      int off = ((1 << (ln - j - 1)) & st) != 0 ? 1 : 0;
      int* slot = (off == 0) ? &a.tree.at(curLen).left : &a.tree.at(curLen).right;
      if (j + 1 == ln) { *slot = i; break; }
      if (*slot == -1) { *slot = curIdx; a.tree.at(curIdx).left = a.tree.at(curIdx).right = -1; curLen = curIdx++; }
      else curLen = *slot;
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


static uint32_t* gBgPx = nullptr;
static bool gHasBg = false;
static bool loadRoomBg(int idx) {
  if (!gBgPx) gBgPx = (uint32_t*)malloc(320 * 240 * 4);
  std::string bp = findCI(findCI(findCI(gBasePath, "Common"), "Data"), "Roomcut.bin");
  FILE* f = fopen(bp.c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  uint32_t foff = 0; if (fread(&foff, 4, 1, f) != 1 || foff < 8) { fclose(f); return false; }
  int n = (int)(foff / 4), id = idx % n;
  fseek(f, id * 4, SEEK_SET);
  uint32_t o1 = 0, o2 = (uint32_t)sz; fread(&o1, 4, 1, f);
  if (id + 1 < n) fread(&o2, 4, 1, f);
  if (o2 <= o1 || o2 > (uint32_t)sz) { fclose(f); return false; }
  std::string tmp = "/data/data/com.vanfug.vsrre2/cache/bg.adt";
  std::vector<uint8_t> b(o2 - o1); fseek(f, o1, SEEK_SET); fread(b.data(), 1, b.size(), f); fclose(f);
  FILE* out = fopen(tmp.c_str(), "wb"); if (!out) return false;
  fwrite(b.data(), 1, b.size(), out); fclose(out);
  return decodeADT(tmp, gBgPx);
}

struct RoomCam { float cx, cy, cz, tx, ty, tz; };
static std::vector<RoomCam> gCams;
static std::string gRoomStatus = "ROOM1000.RDT";

static void loadRoomRDT(int charIdx, int roomIdx) {
  gCams.clear();
  std::string rdpDir = findCI(findCI(gBasePath, charIdx == 0 ? "Pl0" : "Pl1"), "RDP");
  std::vector<char> rName(32, 0); snprintf(rName.data(), 32, "ROOM10%X0.RDT", roomIdx & 0xF);
  FILE* f = fopen(findCI(rdpDir, rName.data()).c_str(), "rb");
  if (f) {
    std::vector<uint8_t> hdr(64, 0); fread(hdr.data(), 1, 64, f);
    int nCam = hdr.at(1); uint32_t camOff = *(uint32_t*)(hdr.data() + 36);
    if (nCam > 0 && nCam <= 16 && camOff > 0) {
      fseek(f, camOff, SEEK_SET);
      for (int i = 0; i < nCam; i++) {
        std::vector<uint8_t> cRec(32, 0);
        if (fread(cRec.data(), 1, 32, f) == 32) {
          int32_t vx = *(int32_t*)(cRec.data() + 4), vy = *(int32_t*)(cRec.data() + 8), vz = *(int32_t*)(cRec.data() + 12);
          int32_t tx = *(int32_t*)(cRec.data() + 16), ty = *(int32_t*)(cRec.data() + 20), tz = *(int32_t*)(cRec.data() + 24);
          gCams.push_back({vx / 1000.0f, -vy / 1000.0f, vz / 1000.0f, tx / 1000.0f, -ty / 1000.0f, tz / 1000.0f});
        }
      }
    }
    fclose(f);
    std::vector<char> st(128, 0); snprintf(st.data(), 128, "%s (%d CAMERAS) • CAM 1", rName.data(), (int)gCams.size()); gRoomStatus = st.data();
  } else gRoomStatus = std::string(rName.data()) + " (3D STAGE)";
  if (gCams.empty()) { gCams.push_back({0.0f, 3.8f, -6.5f, 0.0f, 1.0f, 0.0f}); gCams.push_back({-5.5f, 4.2f, -4.0f, 0.0f, 1.0f, 0.0f}); }
  gCamIdx = 0; gHasBg = loadRoomBg(roomIdx * 6 + gCamIdx);
}

static void drawBox3D(jint* px, float cx, float cy, float cz, float w, float h, float camX, float camY, float camZ, float lookX, float lookY, float lookZ, uint32_t col) {
  float fx = lookX - camX, fy = lookY - camY, fz = lookZ - camZ;
  float fl = sqrtf(fx*fx + fy*fy + fz*fz); if (fl < 0.001f) fl = 1.0f; fx /= fl; fy /= fl; fz /= fl;
  float rx = fz, rz = -fx; float rl = sqrtf(rx*rx + rz*rz); if (rl < 0.001f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; } rx /= rl; rz /= rl;
  float ux = -rz * fy, uy = rz * fx - rx * fz, uz = rx * fy;
  float dx = cx - camX, dy = cy - camY, dz = cz - camZ;
  float zCam = dx * fx + dy * fy + dz * fz; if (zCam < 0.8f) return;
  int sx = 160 + (int)(((dx * rx + dz * rz) * 240.0f) / zCam);
  int sy = 120 + (int)(((dx * ux + dy * uy + dz * uz) * 240.0f) / zCam);
  int sw = (int)((w * 240.0f) / zCam); if (sw < 2) sw = 2;
  int sh = (int)((h * 240.0f) / zCam); if (sh < 2) sh = 2;
  for (int y = sy - sh; y <= sy + sh; y++) {
    if (y < 0 || y >= 240) continue;
    for (int x = sx - sw; x <= sx + sw; x++) {
      if (x < 0 || x >= 320) continue;
      *(px + y * 320 + x) = (x > sx) ? (((col & 0xFEFEFE) >> 1) | 0xFF000000u) : col;
    }
  }
}

extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_GameActivity_NativeInit(JNIEnv* env, jclass, jstring jPath) {
  const char* raw = env->GetStringUTFChars(jPath, nullptr); gBasePath = raw ? raw : ""; if (raw) env->ReleaseStringUTFChars(jPath, raw);
  if (!gTitlePixels) gTitlePixels = (uint32_t*)malloc(320 * 240 * sizeof(uint32_t));
  std::string f = findCI(findCI(findCI(gBasePath, "Common"), "DATP"), "Tit_bg.adt");
  if (!f.empty() && decodeADT(f, gTitlePixels)) { gHasTitle = true; return env->NewStringUTF("RESIDENT EVIL 2 (1998)"); }
  return env->NewStringUTF("VSR_RE2_1998 READY");
}

extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_GameActivity_NativeGetStatus(JNIEnv* env, jclass) {
  return env->NewStringUTF(gMode == 0 ? "RESIDENT EVIL 2 (1998) — ORIGINAL TITLE" : gRoomStatus.c_str());
}

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeAction(JNIEnv*, jclass, jint cmd, jint arg) {
  if (cmd == 1) { gChar = arg; gMode = 1; gRoomNum = 0; gPX = 0.0f; gPZ = 0.0f; gPAngle = 0.0f; loadRoomRDT(gChar, gRoomNum); }
  else if (cmd == 2) gJoyDir = arg; else if (cmd == 3) { if (arg == 1) gMuzzleTimer = 6; } else if (cmd == 4) gMode = 0;
  else if (cmd == 5) { if (!gCams.empty()) { gCamIdx = (gCamIdx + 1) % (int)gCams.size(); gHasBg = loadRoomBg(gRoomNum * 6 + gCamIdx); std::vector<char> st(128, 0); snprintf(st.data(), 128, "ROOM10%X0.RDT • CAMERA %d/%d", gRoomNum & 0xF, gCamIdx + 1, (int)gCams.size()); gRoomStatus = st.data(); } }
  else if (cmd == 6) { gRoomNum = (gRoomNum + 1) % 8; gPX = 0.0f; gPZ = 0.0f; loadRoomRDT(gChar, gRoomNum); }
  else if (cmd == 7) gRunning = (arg != 0);
}

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeRender(JNIEnv* env, jclass, jintArray buf) {
  jint* px = env->GetIntArrayElements(buf, nullptr); if (!px) return;
  if (gMode == 0) {
    if (gHasTitle) memcpy(px, gTitlePixels, 320 * 240 * sizeof(uint32_t));
    else for (int i = 0; i < 320 * 240; i++) *(px + i) = 0xFF120305;
  } else {
    float spd = gRunning ? 0.14f : 0.07f;
    if (gJoyDir == 3) gPAngle -= 0.07f; if (gJoyDir == 4) gPAngle += 0.07f;
    if (gJoyDir == 1) { gPX += sinf(gPAngle) * spd; gPZ += cosf(gPAngle) * spd; }
    if (gJoyDir == 2) { gPX -= sinf(gPAngle) * spd * 0.6f; gPZ -= cosf(gPAngle) * spd * 0.6f; }
    if (gPX < -6.0f) gPX = -6.0f; if (gPX > 6.0f) gPX = 6.0f; if (gPZ < -6.0f) gPZ = -6.0f; if (gPZ > 6.0f) gPZ = 6.0f;
    RoomCam c = gCams.empty() ? RoomCam{0.0f, 3.8f, -6.5f, 0.0f, 1.0f, 0.0f} : gCams.at(gCamIdx % (int)gCams.size());
    float camX = sinf(gCamIdx * 1.4f) * 5.2f, camY = 3.4f, camZ = -cosf(gCamIdx * 1.4f) * 5.2f;
    if (!gCams.empty() && fabsf(c.cx) + fabsf(c.cz) > 0.2f && fabsf(c.cx) < 40.0f) { camX = c.cx * 0.25f; camY = 3.2f; camZ = c.cz * 0.25f; }
    if (gHasBg && gBgPx) memcpy(px, gBgPx, 320 * 240 * 4); else for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) {
      if (y < 95) { int glow = ((x + gRoomNum * 37) % 90 < 30) ? 28 : 12; *(px + y * 320 + x) = 0xFF000000u | ((18 + glow) << 16) | (10 << 8) | 18; }
      else { float d = (float)(y - 94) / 146.0f; int tile = (((int)(x * 0.12f / (d + 0.15f)) + (int)(12.0f / (d + 0.15f))) & 1); int b = tile ? 48 : 34; *(px + y * 320 + x) = 0xFF000000u | ((b + 8) << 16) | (b << 8) | (b + 4); }
    }
    drawBox3D(px, -3.2f, 0.9f, 3.2f, 0.9f, 0.9f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFF8B2518);
    drawBox3D(px, 3.2f, 1.2f, 3.2f, 0.5f, 1.2f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFF4A4E58);
    drawBox3D(px, 1.8f, 0.75f, 2.2f, 0.28f, 0.75f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFF4F6D4A);
    drawBox3D(px, 1.8f, 1.65f, 2.2f, 0.18f, 0.18f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFF9AE6B4);
    uint32_t suit = (gChar == 0) ? 0xFF2B6CB0 : 0xFFC53030;
    drawBox3D(px, gPX, 0.35f, gPZ, 0.22f, 0.35f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFF1A202C);
    drawBox3D(px, gPX, 0.95f, gPZ, 0.30f, 0.32f, camX, camY, camZ, gPX, 0.8f, gPZ, suit);
    drawBox3D(px, gPX, 1.45f, gPZ, 0.18f, 0.18f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFFFBD38D);
    float gx = gPX + sinf(gPAngle) * 0.55f, gz = gPZ + cosf(gPAngle) * 0.55f;
    uint32_t flash = (gMuzzleTimer > 0) ? 0xFFFFE040 : 0xFFCBD5E0; if (gMuzzleTimer > 0) gMuzzleTimer--;
    drawBox3D(px, gx, 1.05f, gz, 0.10f, 0.10f, camX, camY, camZ, gPX, 0.8f, gPZ, flash);
  }
  env->ReleaseIntArrayElements(buf, px, 0);
}
