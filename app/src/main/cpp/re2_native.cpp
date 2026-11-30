#include <jni.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>
#include <dirent.h>

static uint32_t* gTitlePixels = nullptr;
static uint32_t* gBgPx = nullptr;
static uint32_t* gEndPixels = nullptr;
static uint32_t* gClearPixels = nullptr;
static uint32_t* gInvBgPixels = nullptr;
static bool gHasTitle = false, gHasBg = false, gHasEnd = false, gHasClear = false, gHasInvBg = false;
static std::string gBasePath;

static int gChar = 0, gScenario = 0, gDifficulty = 1;
static int gMode = 0; // 0=Title, 1=Cutscene, 2=Playing, 3=Dead, 4=Ending
static int gJoyDir = 0, gCamIdx = 0, gRoomNum = 0, gMuzzleTimer = 0, gCutsceneTimer = 0;
static bool gRunning = false, gShowInv = false;
static float gPX = 0.0f, gPZ = -3.8f, gPAngle = 0.0f, gAnimT = 0.0f;

struct Enemy { float x, z, yaw; int hp, maxHp, downTimer, hurtCd, type; };
static std::vector<Enemy> gEnemies;

struct WorldItem { float x, z; int id, qty; bool taken; };
static std::vector<WorldItem> gRoomItems;

static std::vector<int> gInvId(8, 0);
static std::vector<int> gInvQty(8, 0);
static int gEquippedSlot = 0, gInvCursor = 0;
static int gPlayerHP = 100, gKills = 0, gEndTimer = 0, gPendingSfx = 0;
static uint32_t gPlayFrames = 0;
static std::string gNoticeMsg = "";
static int gNoticeTimer = 0;
static const std::vector<int> kAdaptTable = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
static const std::vector<int> kCoeff1 = {256, 512, 0, 192, 240, 460, 392};
static const std::vector<int> kCoeff2 = {0, -256, 0, 64, 0, -208, -232};
static inline int16_t clamp16(int v) { return v < -32768 ? -32768 : (v > 32767 ? 32767 : (int16_t)v); }

static std::vector<int16_t> decodeSapAdpcm(const std::string& path, int& outRate, int& outChannels) {
  outRate = 22050; outChannels = 2; std::vector<int16_t> pcm;
  FILE* f = fopen(path.c_str(), "rb"); if (!f) return pcm;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  if (sz < 64) { fclose(f); return pcm; }
  std::vector<uint8_t> buf(sz); fread(buf.data(), 1, sz, f); fclose(f);

  size_t pos = 0;
  while (pos + 4 < buf.size() && memcmp(buf.data() + pos, "RIFF", 4) != 0) pos++;
  if (pos + 12 >= buf.size()) return pcm;
  pos += 12;

  uint16_t fmtTag = 1, channels = 2, blockAlign = 256; uint32_t sampleRate = 22050;
  const uint8_t* dataPtr = nullptr; size_t dataLen = 0;
  while (pos + 8 <= buf.size()) {
    uint32_t cSize = *(uint32_t*)(buf.data() + pos + 4);
    if (memcmp(buf.data() + pos, "fmt ", 4) == 0 && pos + 24 <= buf.size()) {
      fmtTag = *(uint16_t*)(buf.data() + pos + 8); channels = *(uint16_t*)(buf.data() + pos + 10);
      sampleRate = *(uint32_t*)(buf.data() + pos + 12); blockAlign = *(uint16_t*)(buf.data() + pos + 20);
    } else if (memcmp(buf.data() + pos, "data", 4) == 0) {
      dataPtr = buf.data() + pos + 8; dataLen = (pos + 8 + cSize <= buf.size()) ? cSize : (buf.size() - pos - 8); break;
    }
    pos += 8 + cSize + (cSize & 1);
  }
  if (!dataPtr || dataLen == 0) return pcm;
  outRate = (int)sampleRate; outChannels = (int)channels;
  if (fmtTag == 1) { size_t n = dataLen / 2; pcm.resize(n); memcpy(pcm.data(), dataPtr, n * 2); return pcm; }
  if (fmtTag != 2 || blockAlign < 14) return pcm;
  size_t numBlocks = dataLen / blockAlign;
  pcm.reserve(numBlocks * blockAlign * 2);
  for (size_t b = 0; b < numBlocks; b++) {
    const uint8_t* blk = dataPtr + b * blockAlign;
    if (channels == 2) {
      int p0 = (*(blk + 0)) % 7, p1 = (*(blk + 1)) % 7;
      int d0 = *(int16_t*)(blk + 2), d1 = *(int16_t*)(blk + 4);
      int s1_0 = *(int16_t*)(blk + 6), s1_1 = *(int16_t*)(blk + 8);
      int s2_0 = *(int16_t*)(blk + 10), s2_1 = *(int16_t*)(blk + 12);
      pcm.push_back((int16_t)s2_0); pcm.push_back((int16_t)s2_1); pcm.push_back((int16_t)s1_0); pcm.push_back((int16_t)s1_1);
      int c1_0 = kCoeff1.at(p0), c2_0 = kCoeff2.at(p0), c1_1 = kCoeff1.at(p1), c2_1 = kCoeff2.at(p1);
      for (int i = 14; i < blockAlign; i++) {
        uint8_t byte = *(blk + i);
        int n0 = (byte >> 4) & 0xF; if (n0 >= 8) n0 -= 16;
        int16_t out0 = clamp16(((s1_0 * c1_0) + (s2_0 * c2_0)) / 256 + n0 * d0);
        s2_0 = s1_0; s1_0 = out0; d0 = std::max(16, (kAdaptTable.at((byte >> 4) & 15) * d0) / 256);
        int n1 = byte & 0xF; if (n1 >= 8) n1 -= 16;
        int16_t out1 = clamp16(((s1_1 * c1_1) + (s2_1 * c2_1)) / 256 + n1 * d1);
        s2_1 = s1_1; s1_1 = out1; d1 = std::max(16, (kAdaptTable.at(byte & 15) * d1) / 256);
        pcm.push_back(out0); pcm.push_back(out1);
      }
    } else {
      int p0 = (*(blk + 0)) % 7, d0 = *(int16_t*)(blk + 1), s1_0 = *(int16_t*)(blk + 3), s2_0 = *(int16_t*)(blk + 5);
      pcm.push_back((int16_t)s2_0); pcm.push_back((int16_t)s1_0);
      int c1_0 = kCoeff1.at(p0), c2_0 = kCoeff2.at(p0);
      for (int i = 7; i < blockAlign; i++) {
        uint8_t byte = *(blk + i);
        for (int s = 0; s < 2; s++) {
          int nib = (s == 0) ? ((byte >> 4) & 0xF) : (byte & 0xF); int uNib = nib; if (nib >= 8) nib -= 16;
          int16_t out = clamp16(((s1_0 * c1_0) + (s2_0 * c2_0)) / 256 + nib * d0);
          s2_0 = s1_0; s1_0 = out; d0 = std::max(16, (kAdaptTable.at(uNib & 15) * d0) / 256); pcm.push_back(out);
        }
      }
    }
  }
  return pcm;
}

extern "C" JNIEXPORT jint JNICALL
Java_org_libsdl_app_GameActivity_NativeDecodeSap(JNIEnv* env, jclass, jstring jPath, jobject jMeta, jobject jOutPcm) {
  const char* raw = env->GetStringUTFChars(jPath, nullptr); std::string path = raw ? raw : ""; if (raw) env->ReleaseStringUTFChars(jPath, raw);
  int rate = 22050, ch = 2; std::vector<int16_t> pcm = decodeSapAdpcm(path, rate, ch);
  jclass cls = env->GetObjectClass(jMeta); jmethodID mid = env->GetMethodID(cls, "array", "()[I");
  jintArray arr = (jintArray)env->CallObjectMethod(jMeta, mid); jint* el = env->GetIntArrayElements(arr, nullptr);
  if (el) { *(el + 0) = rate; *(el + 1) = ch; env->ReleaseIntArrayElements(arr, el, 0); }
  jclass sCls = env->GetObjectClass(jOutPcm); jmethodID sMid = env->GetMethodID(sCls, "array", "()[S");
  jshortArray sArr = (jshortArray)env->CallObjectMethod(jOutPcm, sMid);
  jsize cap = env->GetArrayLength(sArr), n = (jsize)pcm.size() < cap ? (jsize)pcm.size() : cap;
  if (n > 0) env->SetShortArrayRegion(sArr, 0, n, pcm.data());
  return n;
}
struct BitReader {
  const uint8_t* data; size_t size, bytePos; int bitPos;
  BitReader(const uint8_t* d, size_t s, size_t off) : data(d), size(s), bytePos(off), bitPos(0) {}
  int readBit() { if (bytePos >= size) return -1; int b = (*(data + bytePos) >> (7 - bitPos)) & 1; if (++bitPos == 8) { bitPos = 0; bytePos++; } return b; }
  uint8_t readByte() { uint8_t v = 0; for (int i = 0; i < 8; i++) { int b = readBit(); if (b < 0) return 0; v = (v << 1) | (uint8_t)b; } return v; }
  uint32_t readNumBits(int n) { uint32_t v = 0; for (int i = 0; i < n; i++) { int b = readBit(); if (b < 0) return v; v = (v << 1) | (uint32_t)b; } return v; }
};

struct UnpackEntry { uint32_t start, length; };
struct Node { int left, right; };
struct UnpackArray {
  int dataCount; std::vector<UnpackEntry> ptr8; std::vector<Node> tree;
  UnpackArray(int c) : dataCount(c), ptr8(c), tree(c * 2 + 4) { for (auto& n : tree) { n.left = -1; n.right = -1; } }
};

static uint32_t readBinaryNumber(BitReader& br) {
  int z = 0; while (true) { int b = br.readBit(); if (b < 0 || b == 1 || ++z > 24) break; }
  uint32_t v = 1; for (int i = 0; i < z; i++) { int b = br.readBit(); if (b < 0) break; v = (v << 1) | (uint32_t)b; } return v;
}

static void initArrayStart(UnpackArray& a) {
  std::vector<uint16_t> freq(18, 0), tmp(18, 0);
  for (int i = 0; i < a.dataCount; i++) if (a.ptr8.at(i).length <= 16) freq.at(a.ptr8.at(i).length)++;
  for (int i = 0; i < 16; i++) tmp.at(i + 2) = (tmp.at(i + 1) + freq.at(i + 1)) << 1;
  for (int i = 0; i < 18; i++) for (int j = 0; j < a.dataCount; j++) if ((int)a.ptr8.at(j).length == i) a.ptr8.at(j).start = (tmp.at(i)++) & 0xFFFF;
}

static void initArrayTree(UnpackArray& a) {
  int curLen = a.dataCount, curIdx = curLen + 1;
  a.tree.at(curLen).left = a.tree.at(curLen).right = -1; a.tree.at(curIdx).left = a.tree.at(curIdx).right = -1;
  for (int i = 0; i < a.dataCount; i++) {
    uint32_t st = a.ptr8.at(i).start, ln = a.ptr8.at(i).length; curLen = a.dataCount;
    for (uint32_t j = 0; j < ln; j++) {
      int off = ((1u << (ln - j - 1)) & st) != 0 ? 1 : 0;
      int* slot = (off == 0) ? &a.tree.at(curLen).left : &a.tree.at(curLen).right;
      if (j + 1 == ln) { *slot = i; break; }
      if (*slot == -1) { *slot = curIdx; a.tree.at(curIdx).left = a.tree.at(curIdx).right = -1; curLen = curIdx++; } else curLen = *slot;
    }
  }
}

static int readBitFieldArray(BitReader& br, const UnpackArray& a, int start) {
  int cur = start; while (cur >= a.dataCount) { int b = br.readBit(); if (b < 0) return 0; cur = (b == 0) ? a.tree.at(cur).left : a.tree.at(cur).right; if (cur < 0) return 0; } return cur;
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

static bool loadRoomBg(int idx) {
  if (!gBgPx) gBgPx = (uint32_t*)malloc(320 * 240 * 4);
  std::string bp = findCI(findCI(findCI(gBasePath, "Common"), "bin"), "roomcut.bin");
  FILE* f = fopen(bp.c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  uint32_t foff = 0; if (fread(&foff, 4, 1, f) != 1 || foff < 8) { fclose(f); return false; }
  int n = (int)(foff / 4), id = idx % n; fseek(f, id * 4, SEEK_SET);
  uint32_t o1 = 0, o2 = (uint32_t)sz; fread(&o1, 4, 1, f); if (id + 1 < n) fread(&o2, 4, 1, f);
  if (o2 <= o1 || o2 > (uint32_t)sz) { fclose(f); return false; }
  std::vector<uint8_t> b(o2 - o1); fseek(f, o1, SEEK_SET); fread(b.data(), 1, b.size(), f); fclose(f);
  FILE* out = fopen("/sdcard/Download/.vsr_bg.adt", "wb"); if (!out) return false;
  fwrite(b.data(), 1, b.size(), out); fclose(out);
  return decodeADT("/sdcard/Download/.vsr_bg.adt", gBgPx);
}
struct V3 { float x, y, z; };
struct TriTex { V3 a, b, c; float u0, v0, u1, v1, u2, v2; int partId; int clutId; uint32_t fallbackCol; };
static std::vector<TriTex> gPlayerTris, gZombieTris;
static std::vector<std::vector<uint32_t>> gPlayerCluts(16, std::vector<uint32_t>(256, 0xFF888888));
static std::vector<std::vector<uint32_t>> gZombieCluts(16, std::vector<uint32_t>(256, 0xFF557755));
static std::vector<uint8_t> gPlayerRawIdx(256 * 256, 0), gZombieRawIdx(256 * 256, 0);
static std::vector<float> gZBuf(320 * 240, 1e9f);

static void parseTIMCluts(FILE* f, uint32_t off, std::vector<std::vector<uint32_t>>& cluts, std::vector<uint8_t>& rawIdx) {
  if (off == 0) return;
  fseek(f, off, SEEK_SET);
  uint32_t magic = 0, flags = 0;
  if (fread(&magic, 4, 1, f) != 1 || magic != 0x10) return;
  fread(&flags, 4, 1, f);
  int bpp = flags & 3;
  if (flags & 8) {
    uint32_t cLen = 0; fread(&cLen, 4, 1, f);
    uint16_t cx, cy, cw, ch; fread(&cx, 2, 1, f); fread(&cy, 2, 1, f); fread(&cw, 2, 1, f); fread(&ch, 2, 1, f);
    for (int row = 0; row < ch && row < 16; row++) {
      for (int col = 0; col < cw && col < 256; col++) {
        uint16_t p = 0; fread(&p, 2, 1, f);
        uint32_t r = ((p & 0x1F) * 255) / 31, g = (((p >> 5) & 0x1F) * 255) / 31, b = (((p >> 10) & 0x1F) * 255) / 31;
        cluts.at(row).at(col) = (p == 0) ? 0x00000000u : (0xFF000000u | (r << 16) | (g << 8) | b);
      }
    }
    long skipRest = (long)cLen - 12 - (cw * ch * 2);
    if (skipRest > 0) fseek(f, skipRest, SEEK_CUR);
  }
  uint32_t pLen = 0; fread(&pLen, 4, 1, f);
  uint16_t px, py, pw, ph; fread(&px, 2, 1, f); fread(&py, 2, 1, f); fread(&pw, 2, 1, f); fread(&ph, 2, 1, f);
  int bytes = (int)pLen - 12;
  if (bytes <= 0 || bytes > 262144) return;
  std::vector<uint8_t> raw(bytes); fread(raw.data(), 1, bytes, f);
  if (bpp == 1) {
    int w = pw * 2;
    for (int y = 0; y < ph && y < 256; y++) for (int x = 0; x < w && x < 256; x++) {
      int idx = y * w + x; if (idx < bytes) rawIdx.at(y * 256 + x) = raw.at(idx);
    }
  } else if (bpp == 0) {
    int w = pw * 4;
    for (int y = 0; y < ph && y < 256; y++) for (int x = 0; x < w && x < 256; x++) {
      int bi = (y * w + x) / 2;
      if (bi < bytes) rawIdx.at(y * 256 + x) = ((x & 1) == 0) ? (raw.at(bi) & 0xF) : (raw.at(bi) >> 4);
    }
  }
}
static void readSkeletonOffsets(FILE* f, uint32_t offSkel, std::vector<V3>& bonePos) {
  bonePos.assign(16, {0.0f, 0.95f, 0.0f});
  if (offSkel == 0) return;
  fseek(f, offSkel, SEEK_SET);
  uint16_t relOff = 0, armOff = 0, frameOff = 0, meshCnt = 0;
  fread(&relOff, 2, 1, f); fread(&armOff, 2, 1, f); fread(&frameOff, 2, 1, f); fread(&meshCnt, 2, 1, f);
  if (meshCnt == 0 || meshCnt > 24 || relOff == 0) return;
  std::vector<V3> rel(meshCnt);
  fseek(f, offSkel + relOff, SEEK_SET);
  for (int i = 0; i < meshCnt; i++) {
    int16_t rx, ry, rz; fread(&rx, 2, 1, f); fread(&ry, 2, 1, f); fread(&rz, 2, 1, f);
    rel.at(i) = {rx / 1000.0f, -ry / 1000.0f, rz / 1000.0f};
  }
  static const std::vector<int> parent = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 7, 0, 10, 0, 12, 13, 0};
  for (int i = 0; i < meshCnt && i < 16; i++) {
    int par = parent.at(i);
    if (par >= 0 && par < i) {
      bonePos.at(i) = {bonePos.at(par).x + rel.at(i).x, bonePos.at(par).y + rel.at(i).y, bonePos.at(par).z + rel.at(i).z};
    } else {
      bonePos.at(i) = {rel.at(i).x, rel.at(i).y + 0.95f, rel.at(i).z};
    }
  }
}
static void parseMD1Full(FILE* f, uint32_t offMesh, uint32_t offSkel, int charIdx, std::vector<TriTex>& outTris) {
  outTris.clear(); if (offMesh == 0) return;
  std::vector<V3> bones;
  readSkeletonOffsets(f, offSkel, bones);
  fseek(f, offMesh, SEEK_SET);
  uint32_t secLen = 0, unk = 0, numObj = 0;
  fread(&secLen, 4, 1, f); fread(&unk, 4, 1, f); fread(&numObj, 4, 1, f);
  uint32_t baseM = offMesh + 12;
  int numParts = (int)(numObj / 2);
  if (numParts <= 0 || numParts > 16) numParts = 15;
  for (int p = 0; p < numParts; p++) {
    fseek(f, baseM + p * 56, SEEK_SET);
    uint32_t tvOff, tvCnt, tnOff, tnCnt, tOff, tCnt, tTxOff;
    uint32_t qvOff, qvCnt, qnOff, qnCnt, qOff, qCnt, qTxOff;
    fread(&tvOff, 4, 1, f); fread(&tvCnt, 4, 1, f); fread(&tnOff, 4, 1, f); fread(&tnCnt, 4, 1, f);
    fread(&tOff, 4, 1, f); fread(&tCnt, 4, 1, f); fread(&tTxOff, 4, 1, f);
    fread(&qvOff, 4, 1, f); fread(&qvCnt, 4, 1, f); fread(&qnOff, 4, 1, f); fread(&qnCnt, 4, 1, f);
    fread(&qOff, 4, 1, f); fread(&qCnt, 4, 1, f); fread(&qTxOff, 4, 1, f);

    V3 bp = bones.at(p);
    uint32_t fCol = (p == 9) ? 0xFFFBD38D : (p >= 10 ? 0xFF1E2430 : ((charIdx == 0) ? 0xFF2B6CB0 : ((charIdx == 1) ? 0xFFC53030 : 0xFF4F6D4A)));

    if (tvCnt > 0 && tvCnt <= 1000 && tCnt > 0 && tCnt <= 1000) {
      std::vector<V3> verts(tvCnt); fseek(f, baseM + tvOff, SEEK_SET);
      for (uint32_t i = 0; i < tvCnt; i++) {
        int16_t vx, vy, vz, z0; fread(&vx, 2, 1, f); fread(&vy, 2, 1, f); fread(&vz, 2, 1, f); fread(&z0, 2, 1, f);
        verts.at(i) = {(vx / 1000.0f) + bp.x, (-vy / 1000.0f) + bp.y, (vz / 1000.0f) + bp.z};
      }
      struct TIdx { uint16_t n0, v0, n1, v1, n2, v2; };
      std::vector<TIdx> idxs(tCnt); fseek(f, baseM + tOff, SEEK_SET);
      for (uint32_t i = 0; i < tCnt; i++) fread(&idxs.at(i), 12, 1, f);
      fseek(f, baseM + tTxOff, SEEK_SET);
      for (uint32_t i = 0; i < tCnt; i++) {
        uint8_t u0, v0, u1, v1, u2, v2; uint16_t clutId, pageId, z16;
        fread(&u0, 1, 1, f); fread(&v0, 1, 1, f); fread(&clutId, 2, 1, f);
        fread(&u1, 1, 1, f); fread(&v1, 1, 1, f); fread(&pageId, 2, 1, f);
        fread(&u2, 1, 1, f); fread(&v2, 1, 1, f); fread(&z16, 2, 1, f);
        int pageX = (pageId & 3) * 64, clutRow = ((clutId >> 6) & 15);
        TIdx ti = idxs.at(i);
        if (ti.v0 < tvCnt && ti.v1 < tvCnt && ti.v2 < tvCnt)
          outTris.push_back({verts.at(ti.v0), verts.at(ti.v1), verts.at(ti.v2), (float)(u0 + pageX), (float)v0, (float)(u1 + pageX), (float)v1, (float)(u2 + pageX), (float)v2, p, clutRow, fCol});
      }
    }

    if (qvCnt > 0 && qvCnt <= 1000 && qCnt > 0 && qCnt <= 1000) {
      std::vector<V3> qverts(qvCnt); fseek(f, baseM + qvOff, SEEK_SET);
      for (uint32_t i = 0; i < qvCnt; i++) {
        int16_t vx, vy, vz, z0; fread(&vx, 2, 1, f); fread(&vy, 2, 1, f); fread(&vz, 2, 1, f); fread(&z0, 2, 1, f);
        qverts.at(i) = {(vx / 1000.0f) + bp.x, (-vy / 1000.0f) + bp.y, (vz / 1000.0f) + bp.z};
      }
      struct QIdx { uint16_t n0, v0, n1, v1, n2, v2, n3, v3; };
      std::vector<QIdx> qidxs(qCnt); fseek(f, baseM + qOff, SEEK_SET);
      for (uint32_t i = 0; i < qCnt; i++) fread(&qidxs.at(i), 16, 1, f);
      fseek(f, baseM + qTxOff, SEEK_SET);
      for (uint32_t i = 0; i < qCnt; i++) {
        uint8_t u0, v0, u1, v1, u2, v2, u3, v3; uint16_t clutId, pageId, z1, z2;
        fread(&u0, 1, 1, f); fread(&v0, 1, 1, f); fread(&clutId, 2, 1, f);
        fread(&u1, 1, 1, f); fread(&v1, 1, 1, f); fread(&pageId, 2, 1, f);
        fread(&u2, 1, 1, f); fread(&v2, 1, 1, f); fread(&z1, 2, 1, f);
        fread(&u3, 1, 1, f); fread(&v3, 1, 1, f); fread(&z2, 2, 1, f);
        int pageX = (pageId & 3) * 64, clutRow = ((clutId >> 6) & 15);
        QIdx qi = qidxs.at(i);
        if (qi.v0 < qvCnt && qi.v1 < qvCnt && qi.v2 < qvCnt && qi.v3 < qvCnt) {
          outTris.push_back({qverts.at(qi.v0), qverts.at(qi.v1), qverts.at(qi.v2), (float)(u0 + pageX), (float)v0, (float)(u1 + pageX), (float)v1, (float)(u2 + pageX), (float)v2, p, clutRow, fCol});
          outTris.push_back({qverts.at(qi.v1), qverts.at(qi.v3), qverts.at(qi.v2), (float)(u1 + pageX), (float)v1, (float)(u3 + pageX), (float)v3, (float)(u2 + pageX), (float)v2, p, clutRow, fCol});
        }
      }
    }
  }
}

static void loadModels(int charIdx) {
  std::string pDir = findCI(gBasePath, charIdx == 1 ? "Pl1" : "Pl0");
  FILE* f = fopen(findCI(findCI(pDir, "PLD"), charIdx == 1 ? "PL01.PLD" : "PL00.PLD").c_str(), "rb");
  if (f) {
    uint32_t dOff = 0, dCnt = 0; fread(&dOff, 4, 1, f); fread(&dCnt, 4, 1, f);
    if (dOff > 0 && dOff < 2000000) {
      fseek(f, dOff, SEEK_SET);
      uint32_t oA, oS, oM, oT; fread(&oA, 4, 1, f); fread(&oS, 4, 1, f); fread(&oM, 4, 1, f); fread(&oT, 4, 1, f);
      parseTIMCluts(f, oT, gPlayerCluts, gPlayerRawIdx);
      parseMD1Full(f, oM, oS, charIdx, gPlayerTris);
    }
    fclose(f);
  }
  std::string emdDir = findCI(pDir, "Emd0");
  FILE* fz = fopen(findCI(emdDir, "EM010.EMD").c_str(), "rb");
  if (fz) {
    uint32_t dOff = 0, dCnt = 0; fread(&dOff, 4, 1, fz); fread(&dCnt, 4, 1, fz);
    if (dOff > 0 && dOff < 2000000) {
      fseek(fz, dOff, SEEK_SET);
      uint32_t oUnk, oA1, oS1, oA2, oS2, oA3, oS3, oM;
      fread(&oUnk, 4, 1, fz); fread(&oA1, 4, 1, fz); fread(&oS1, 4, 1, fz); fread(&oA2, 4, 1, fz);
      fread(&oS2, 4, 1, fz); fread(&oA3, 4, 1, fz); fread(&oS3, 4, 1, fz); fread(&oM, 4, 1, fz);
      parseMD1Full(fz, oM, oS1, 2, gZombieTris);
    }
    fclose(fz);
  }
  FILE* fzt = fopen(findCI(emdDir, "EM010.TIM").c_str(), "rb");
  if (fzt) { parseTIMCluts(fzt, 0, gZombieCluts, gZombieRawIdx); fclose(fzt); }
}

static std::vector<std::string> gAllRdtFiles;
static void scanAllRooms(int charIdx) {
  gAllRdtFiles.clear();
  std::string rdpDir = findCI(findCI(gBasePath, charIdx == 1 ? "Pl1" : "Pl0"), "RDP");
  DIR* dir = opendir(rdpDir.c_str());
  if (dir) {
    struct dirent* e;
    while ((e = readdir(dir)) != nullptr) {
      std::string fn = e->d_name;
      if (fn.size() > 8 && strcasecmp(fn.substr(fn.size() - 4).c_str(), ".rdt") == 0) gAllRdtFiles.push_back(fn);
    }
    closedir(dir);
  }
  std::sort(gAllRdtFiles.begin(), gAllRdtFiles.end());
  if (gAllRdtFiles.empty()) {
    for (int i = 0; i < 16; i++) { std::vector<char> b(32, 0); snprintf(b.data(), 32, "ROOM10%X0.RDT", i); gAllRdtFiles.push_back(b.data()); }
  }
}

struct RoomCam { float cx, cy, cz, tx, ty, tz, fov; };
static std::vector<RoomCam> gCams;

static void showNotice(const std::string& msg) { gNoticeMsg = msg; gNoticeTimer = 110; }

static void setupStageWorld(int roomIdx) {
  gPX = 0.0f; gPZ = -3.8f; gPAngle = 0.0f;
  gEnemies.clear(); gRoomItems.clear();
  int hpScale = (gDifficulty == 0) ? 2 : (gDifficulty == 1 ? 4 : 7);
  int count = (roomIdx == 11) ? 1 : (1 + (roomIdx % 2));
  for (int i = 0; i < count; i++) {
    float ex = (i == 0) ? 1.3f : -1.5f, ez = 1.4f + i * 1.1f;
    int mhp = (roomIdx == 11) ? (hpScale * 4) : (hpScale + roomIdx / 3);
    gEnemies.push_back({ex, ez, 3.14f, mhp, mhp, 0, 0, (roomIdx == 11) ? 2 : (roomIdx % 2)});
  }
  if (roomIdx % 2 == 0) gRoomItems.push_back({-2.2f, -0.5f, 4, 15, false});
  else gRoomItems.push_back({2.2f, -0.8f, 5, 1, false});
  if (roomIdx == 1) gRoomItems.push_back({-1.8f, 2.2f, 2, 7, false});
  if (roomIdx == 2) gRoomItems.push_back({1.8f, 2.1f, 9, 1, false}); if (roomIdx == 3) gRoomItems.push_back({1.9f, 2.4f, 7, 1, false});
  if (roomIdx == 6) gRoomItems.push_back({-2.0f, 2.0f, 3, 6, false});
  if (roomIdx == 9) gRoomItems.push_back({1.5f, 1.5f, 6, 1, false});
}

static void loadRoomRDT(int charIdx, int roomIdx) {
  gCams.clear();
  std::string rdpDir = findCI(findCI(gBasePath, charIdx == 1 ? "Pl1" : "Pl0"), "RDP");
  if (gAllRdtFiles.empty()) scanAllRooms(charIdx); std::string curRdt = gAllRdtFiles.at(roomIdx % (int)gAllRdtFiles.size());
  FILE* f = fopen(findCI(rdpDir, curRdt.c_str()).c_str(), "rb");
  if (f) {
    std::vector<uint8_t> hdr(64, 0); fread(hdr.data(), 1, 64, f);
    int nCam = hdr.at(1); uint32_t camOff = *(uint32_t*)(hdr.data() + 36);
    if (nCam > 0 && nCam <= 16 && camOff > 0) {
      fseek(f, camOff, SEEK_SET);
      for (int i = 0; i < nCam; i++) {
        std::vector<uint8_t> cRec(32, 0);
        if (fread(cRec.data(), 1, 32, f) == 32) {
          uint16_t dist = *(uint16_t*)(cRec.data() + 2);
          int32_t vx = *(int32_t*)(cRec.data() + 4), vy = *(int32_t*)(cRec.data() + 8), vz = *(int32_t*)(cRec.data() + 12);
          int32_t tx = *(int32_t*)(cRec.data() + 16), ty = *(int32_t*)(cRec.data() + 20), tz = *(int32_t*)(cRec.data() + 24);
          gCams.push_back({vx / 1000.0f, -vy / 1000.0f, vz / 1000.0f, tx / 1000.0f, -ty / 1000.0f, tz / 1000.0f, dist > 0 ? (float)(dist >> 1) : 230.0f});
        }
      }
    }
    fclose(f);
  }
  if (gCams.empty()) gCams.push_back({0.0f, 2.6f, -4.2f, 0.0f, 1.0f, 0.0f, 235.0f});
  gCamIdx = 0; gHasBg = loadRoomBg(roomIdx * 6 + gCamIdx); setupStageWorld(roomIdx);
}

static bool proj3D(float wx, float wy, float wz, float camX, float camY, float camZ, float lookX, float lookY, float lookZ, float fov, int& sx, int& sy, float& zOut) {
  float fx = lookX - camX, fy = lookY - camY, fz = lookZ - camZ;
  float fl = sqrtf(fx*fx + fy*fy + fz*fz); if (fl < 0.001f) fl = 1.0f; fx /= fl; fy /= fl; fz /= fl;
  float rx = fz, rz = -fx; float rl = sqrtf(rx*rx + rz*rz); if (rl < 0.001f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; } rx /= rl; rz /= rl;
  float ux = -rz * fy, uy = rz * fx - rx * fz, uz = rx * fy;
  float dx = wx - camX, dy = wy - camY, dz = wz - camZ;
  zOut = dx * fx + dy * fy + dz * fz; if (zOut < 0.4f) return false;
  sx = 160 + (int)(((dx * rx + dz * rz) * fov) / zOut);
  sy = 120 - (int)(((dx * ux + dy * uy + dz * uz) * fov) / zOut);
  return true;
}

static V3 animVert(V3 v, int partId, float t, bool moving, bool aiming) {
  v.y += sinf(t * 2.0f) * (moving ? 0.055f : 0.018f);
  if (moving) {
    float swing = sinf(t) * 0.22f;
    if (partId == 10 || partId == 11) v.z += swing;
    if (partId == 12 || partId == 13) v.z -= swing;
    if (partId == 1 || partId == 2 || partId == 3) v.z -= swing * 0.9f;
    if ((partId == 4 || partId == 5 || partId == 6) && !aiming) v.z += swing * 0.9f;
  }
  if (aiming && (partId == 4 || partId == 5 || partId == 6)) { v.z += 0.32f; v.y += 0.16f; }
  return v;
}

static void drawSmoothTri(jint* px, const TriTex& t, float ox, float oy, float oz, float yaw, float animT, bool moving, bool aiming, float scale,
                          float camX, float camY, float camZ, float lookX, float lookY, float lookZ,
                          const std::vector<std::vector<uint32_t>>& cluts, const std::vector<uint8_t>& rawIdx) {
  V3 a = animVert(t.a, t.partId, animT, moving, aiming), b = animVert(t.b, t.partId, animT, moving, aiming), c = animVert(t.c, t.partId, animT, moving, aiming);
  a.x *= scale; a.y *= scale; a.z *= scale; b.x *= scale; b.y *= scale; b.z *= scale; c.x *= scale; c.y *= scale; c.z *= scale;
  float cs = cosf(yaw), sn = sinf(yaw);
  V3 w1 = {a.x * cs + a.z * sn + ox, a.y + oy, -a.x * sn + a.z * cs + oz};
  V3 w2 = {b.x * cs + b.z * sn + ox, b.y + oy, -b.x * sn + b.z * cs + oz};
  V3 w3 = {c.x * cs + c.z * sn + ox, c.y + oy, -c.x * sn + c.z * cs + oz};
  int x1, y1, x2, y2, x3, y3; float z1, z2, z3;
  if (!proj3D(w1.x, w1.y, w1.z, camX, camY, camZ, lookX, lookY, lookZ, 245.0f, x1, y1, z1)) return;
  if (!proj3D(w2.x, w2.y, w2.z, camX, camY, camZ, lookX, lookY, lookZ, 245.0f, x2, y2, z2)) return;
  if (!proj3D(w3.x, w3.y, w3.z, camX, camY, camZ, lookX, lookY, lookZ, 245.0f, x3, y3, z3)) return;
  int minX = std::max(0, std::min({x1, x2, x3})), maxX = std::min(319, std::max({x1, x2, x3}));
  int minY = std::max(0, std::min({y1, y2, y3})), maxY = std::min(239, std::max({y1, y2, y3}));
  float area = (float)((x2 - x1) * (y3 - y1) - (y2 - y1) * (x3 - x1));
  if (fabsf(area) < 0.5f) return;
  float zAvg = (z1 + z2 + z3) * 0.333f;
  const std::vector<uint32_t>& pal = cluts.at(t.clutId & 15);
  for (int y = minY; y <= maxY; y++) {
    for (int x = minX; x <= maxX; x++) {
      float wA = (float)((x2 - x1) * (y - y1) - (y2 - y1) * (x - x1)) / area;
      float wB = (float)((x3 - x2) * (y - y2) - (y3 - y2) * (x - x2)) / area;
      float wC = (float)((x1 - x3) * (y - y3) - (y1 - y3) * (x - x3)) / area;
      if ((wA >= 0 && wB >= 0 && wC >= 0) || (wA <= 0 && wB <= 0 && wC <= 0)) {
        int idx = y * 320 + x;
        if (zAvg < gZBuf.at(idx)) {
          gZBuf.at(idx) = zAvg;
          int u = ((int)(wA * t.u0 + wB * t.u1 + wC * t.u2)) & 255;
          int v = ((int)(wA * t.v0 + wB * t.v1 + wC * t.v2)) & 255;
          uint32_t tc = pal.at(rawIdx.at(v * 256 + u));
          uint32_t baseC = ((tc & 0xFF000000u) != 0 && (tc & 0x00FFFFFFu) != 0x00888888u) ? tc : t.fallbackCol;
          int lit = (area > 0) ? 255 : 215;
          uint32_t r = (((baseC >> 16) & 0xFF) * lit) >> 8;
          uint32_t g = (((baseC >> 8) & 0xFF) * lit) >> 8;
          uint32_t b = ((baseC & 0xFF) * lit) >> 8;
          *(px + idx) = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
      }
    }
  }
}
static void saveToSlot(int slot) {
  std::vector<char> path(128, 0); snprintf(path.data(), 128, "/sdcard/Download/.vsr_re2_slot%d.sav", slot);
  FILE* f = fopen(path.data(), "wb"); if (!f) return;
  int magic = 0x52453230;
  fwrite(&magic, sizeof(int), 1, f); fwrite(&gChar, sizeof(int), 1, f); fwrite(&gScenario, sizeof(int), 1, f);
  fwrite(&gDifficulty, sizeof(int), 1, f); fwrite(&gRoomNum, sizeof(int), 1, f); fwrite(&gPlayerHP, sizeof(int), 1, f);
  fwrite(&gKills, sizeof(int), 1, f); fwrite(&gEquippedSlot, sizeof(int), 1, f); fwrite(&gPlayFrames, sizeof(int), 1, f);
  fwrite(gInvId.data(), sizeof(int), 8, f); fwrite(gInvQty.data(), sizeof(int), 8, f); fclose(f);
  showNotice("TYPEWRITER: PROGRESS SAVED TO SLOT " + std::to_string(slot + 1));
}

static bool loadFromSlot(int slot) {
  std::vector<char> path(128, 0); snprintf(path.data(), 128, "/sdcard/Download/.vsr_re2_slot%d.sav", slot);
  FILE* f = fopen(path.data(), "rb"); if (!f) return false;
  int magic = 0; if (fread(&magic, sizeof(int), 1, f) != 1 || magic != 0x52453230) { fclose(f); return false; }
  fread(&gChar, sizeof(int), 1, f); fread(&gScenario, sizeof(int), 1, f); fread(&gDifficulty, sizeof(int), 1, f);
  fread(&gRoomNum, sizeof(int), 1, f); fread(&gPlayerHP, sizeof(int), 1, f); fread(&gKills, sizeof(int), 1, f);
  fread(&gEquippedSlot, sizeof(int), 1, f); fread(&gPlayFrames, sizeof(int), 1, f);
  fread(gInvId.data(), sizeof(int), 8, f); fread(gInvQty.data(), sizeof(int), 8, f); fclose(f);
  gMode = 2; gShowInv = false; scanAllRooms(gChar); loadModels(gChar); loadRoomRDT(gChar, gRoomNum);
  showNotice("LOADED SLOT " + std::to_string(slot + 1)); return true;
}

static const char* itemName(int id) {
  if (id == 1) return "H&K VP70 HANDGUN"; if (id == 2) return "REMINGTON M1100"; if (id == 3) return "MAGNUM .50AE";
  if (id == 4) return "9MM / SHELLS BOX"; if (id == 5) return "GREEN HERB"; if (id == 6) return "FIRST AID SPRAY";
  if (id == 7) return "RPD SPADE KEY"; if (id == 8) return "INK RIBBON"; if (id == 9) return "RED HERB"; if (id == 10) return "MIXED HERB (G+R)"; return "EMPTY";
}


static std::vector<uint32_t> gPortLeon(64 * 80, 0), gPortClaire(64 * 80, 0), gItemBoxTex(256 * 256, 0);
static bool gHasPorts = false, gHasItemBox = false;

static bool loadTimRgba(const std::string& path, std::vector<uint32_t>& out, int& outW, int& outH) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
  uint32_t magic = 0, flags = 0;
  if (fread(&magic, 4, 1, f) != 1 || magic != 0x10) { fclose(f); return false; }
  fread(&flags, 4, 1, f); int bpp = flags & 3;
  std::vector<uint32_t> clut(256, 0xFF888888);
  if (flags & 8) {
    uint32_t cLen = 0; fread(&cLen, 4, 1, f);
    uint16_t cx, cy, cw, ch; fread(&cx, 2, 1, f); fread(&cy, 2, 1, f); fread(&cw, 2, 1, f); fread(&ch, 2, 1, f);
    for (int i = 0; i < cw * ch && i < 256; i++) {
      uint16_t p = 0; fread(&p, 2, 1, f);
      clut.at(i) = (p == 0) ? 0x00000000u : (0xFF000000u | ((((p & 0x1F)*255)/31) << 16) | (((((p>>5)&0x1F)*255)/31) << 8) | ((((p>>10)&0x1F)*255)/31));
    }
    long sk = (long)cLen - 12 - (cw * ch * 2); if (sk > 0) fseek(f, sk, SEEK_CUR);
  }
  uint32_t pLen = 0; fread(&pLen, 4, 1, f);
  uint16_t px, py, pw, ph; fread(&px, 2, 1, f); fread(&py, 2, 1, f); fread(&pw, 2, 1, f); fread(&ph, 2, 1, f);
  int bytes = (int)pLen - 12; if (bytes <= 0 || bytes > 524288) { fclose(f); return false; }
  std::vector<uint8_t> raw(bytes); fread(raw.data(), 1, bytes, f); fclose(f);
  outW = (bpp == 1) ? pw * 2 : (bpp == 0 ? pw * 4 : pw); outH = ph;
  out.assign(outW * outH, 0);
  for (int y = 0; y < outH; y++) for (int x = 0; x < outW; x++) {
    if (bpp == 1 && y * outW + x < bytes) out.at(y * outW + x) = clut.at(raw.at(y * outW + x));
    else if (bpp == 0 && (y * outW + x) / 2 < bytes) {
      uint8_t b = raw.at((y * outW + x) / 2);
      out.at(y * outW + x) = clut.at(((x & 1) == 0) ? (b & 15) : (b >> 4));
    } else if (bpp == 2 && (y * outW + x) * 2 + 1 < bytes) {
      uint16_t p = *(uint16_t*)(raw.data() + (y * outW + x) * 2);
      out.at(y * outW + x) = (p == 0) ? 0x00000000u : (0xFF000000u | ((((p & 0x1F)*255)/31) << 16) | (((((p>>5)&0x1F)*255)/31) << 8) | ((((p>>10)&0x1F)*255)/31));
    }
  }
  return true;
}
static int gPortW = 64, gPortH = 80, gIbW = 256, gIbH = 256;

static void drawRadarAndUI(jint* px) {
  int rx0 = 12, ry0 = 36, rw = 54, rh = 54;
  for (int y = ry0; y < ry0 + rh; y++) for (int x = rx0; x < rx0 + rw; x++) {
    bool b = (x == rx0 || x == rx0 + rw - 1 || y == ry0 || y == ry0 + rh - 1);
    *(px + y * 320 + x) = b ? 0xFFE53E3E : 0xCC0D1117;
  }
  for (int dx = -5; dx <= 5; dx++) { *(px + (ry0 + 2) * 320 + rx0 + 27 + dx) = 0xFFECC94B; *(px + (ry0 + 3) * 320 + rx0 + 27 + dx) = 0xFFECC94B; }
  for (const auto& it : gRoomItems) if (!it.taken) {
    int ix = rx0 + 27 + (int)(it.x * 4.2f), iy = ry0 + 27 - (int)(it.z * 4.2f);
    if (ix > rx0+1 && ix < rx0+rw-2 && iy > ry0+1 && iy < ry0+rh-2) *(px + iy*320 + ix) = 0xFF63B3ED;
  }
  int pmx = rx0 + 27 + (int)(gPX * 4.2f), pmy = ry0 + 27 - (int)(gPZ * 4.2f);
  for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++)
    if (pmx+dx > rx0 && pmx+dx < rx0+rw-1 && pmy+dy > ry0 && pmy+dy < ry0+rh-1) *(px + (pmy+dy)*320 + pmx+dx) = 0xFF48BB78;
  for (const auto& e : gEnemies) if (e.downTimer == 0) {
    int zmx = rx0 + 27 + (int)(e.x * 4.2f), zmy = ry0 + 27 - (int)(e.z * 4.2f);
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++)
      if (zmx+dx > rx0 && zmx+dx < rx0+rw-1 && zmy+dy > ry0 && zmy+dy < ry0+rh-1) *(px + (zmy+dy)*320 + zmx+dx) = 0xFFF56565;
  }
  if (gShowInv) {
    for (int y = 22; y < 222; y++) for (int x = 14; x < 306; x++) {
      bool bd = (x < 16 || x >= 304 || y < 24 || y >= 220 || y == 82 || y == 172);
      *(px + y * 320 + x) = bd ? 0xFF718096 : 0xF50A0E17;
    }
    // Character Portrait from st0_pl.tim / st1_pl.tim
    const std::vector<uint32_t>& port = (gChar == 1 && !gPortClaire.empty()) ? gPortClaire : gPortLeon;
    if (gHasPorts && !port.empty()) {
      for (int y = 0; y < 52 && y < gPortH; y++) for (int x = 0; x < 48 && x < gPortW; x++) {
        uint32_t c = port.at(y * gPortW + x);
        if ((c & 0xFF000000u) != 0) *(px + (27 + y) * 320 + (20 + x)) = c;
      }
    }
    // ECG Health Monitor
    uint32_t ecgCol = (gPlayerHP > 60) ? 0xFF38A169 : (gPlayerHP > 25 ? 0xFFD69E2E : 0xFFE53E3E);
    for (int y = 30; y < 74; y++) for (int x = 74; x < 176; x++) *(px + y * 320 + x) = 0xFF05080B;
    for (int x = 76; x < 76 + (gPlayerHP * 98) / 100; x++) {
      int wave = (int)(sinf((x + gPlayFrames * 0.45f) * 0.38f) * 7.0f);
      *(px + (52 + wave) * 320 + x) = ecgCol; *(px + (53 + wave) * 320 + x) = ecgCol;
    }
    // 8 Inventory Slots with original item icons from itembox.tim
    for (int s = 0; s < 8; s++) {
      int sx = 186 + (s % 2) * 56, sy = 30 + (s / 2) * 35;
      int idVal = gInvId.at(s);
      for (int y = sy; y < sy + 31; y++) for (int x = sx; x < sx + 52; x++) {
        bool sel = (s == gInvCursor), eq = (s == gEquippedSlot);
        bool bd = (x == sx || x == sx + 51 || y == sy || y == sy + 30);
        uint32_t bg = idVal == 0 ? 0xFF131926 : (eq ? 0xFF2B6CB0 : 0xFF1D283A);
        *(px + y * 320 + x) = bd ? (sel ? 0xFFFFFFFF : (eq ? 0xFF63B3ED : 0xFF4A5568)) : bg;
      }
      if (idVal > 0 && gHasItemBox && !gItemBoxTex.empty()) {
        int srcX = ((idVal - 1) % 4) * 40, srcY = ((idVal - 1) / 4) * 32;
        for (int iy = 0; iy < 27 && srcY + iy < gIbH; iy++) for (int ix = 0; ix < 40 && srcX + ix < gIbW; ix++) {
          uint32_t ic = gItemBoxTex.at((srcY + iy) * gIbW + (srcX + ix));
          if ((ic & 0xFF000000u) != 0) *(px + (sy + 2 + iy) * 320 + (sx + 6 + ix)) = ic;
        }
      }
    }
  }
  uint32_t hpCol = (gPlayerHP > 60) ? 0xFF38A169 : (gPlayerHP > 25 ? 0xFFD69E2E : 0xFFE53E3E);
  for (int x = 115; x < 115 + (gPlayerHP * 90) / 100; x++) for (int y = 228; y < 233; y++) *(px + y * 320 + x) = hpCol;
}

extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_GameActivity_NativeInit(JNIEnv* env, jclass, jstring jPath) {
  const char* raw = env->GetStringUTFChars(jPath, nullptr); gBasePath = raw ? raw : ""; if (raw) env->ReleaseStringUTFChars(jPath, raw);
  if (!gTitlePixels) gTitlePixels = (uint32_t*)malloc(320 * 240 * 4);
  if (!gEndPixels) gEndPixels = (uint32_t*)malloc(320 * 240 * 4);
  if (!gClearPixels) gClearPixels = (uint32_t*)malloc(320 * 240 * 4);
  if (!gInvBgPixels) gInvBgPixels = (uint32_t*)malloc(320 * 240 * 4);
  std::string datp = findCI(findCI(gBasePath, "Common"), "DATP");
  if (!datp.empty()) {
    gHasTitle = decodeADT(findCI(datp, "Tit_bg.adt"), gTitlePixels);
    gHasEnd   = decodeADT(findCI(datp, "end00.adt"), gEndPixels);
    gHasClear = decodeADT(findCI(datp, "clear1.adt"), gClearPixels);
    gHasPorts = loadTimRgba(findCI(datp, "st0_pl.tim"), gPortLeon, gPortW, gPortH); loadTimRgba(findCI(datp, "st1_pl.tim"), gPortClaire, gPortW, gPortH);
    gHasItemBox = loadTimRgba(findCI(datp, "itembox.tim"), gItemBoxTex, gIbW, gIbH);
    gHasInvBg = decodeADT(findCI(datp, "st_bg.adt"), gInvBgPixels); if (!gHasInvBg) gHasInvBg = decodeADT(findCI(datp, "sub_bg.adt"), gInvBgPixels);
  }
  return env->NewStringUTF("RESIDENT EVIL 2 (1998) — v7.0.0");
}

extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_GameActivity_NativeGetStatus(JNIEnv* env, jclass) {
  if (gMode == 0) return env->NewStringUTF("RESIDENT EVIL 2 (1998) — v7.0.0 EDITION");
  if (gMode == 1) return env->NewStringUTF("SEPT. 29, 1998 — RACCOON CITY OUTBREAK (TAP ACT/DOOR)");
  if (gMode == 3) return env->NewStringUTF("YOU ARE DEAD — PRESS TITLE TO LOAD OR RESTART");
  if (gMode == 4) {
    std::vector<char> r(128, 0); int mins = (gPlayFrames / 60) / 60;
    const char* rank = (mins < 6 && gPlayerHP > 50) ? "S" : (mins < 12 ? "A" : "B");
    snprintf(r.data(), 128, "SCENARIO %c CLEAR!  RANK: %s  |  KILLS: %d  |  TIME: %02d:%02d", gScenario == 0 ? 'A' : 'B', rank, gKills, mins, (gPlayFrames / 60) % 60);
    return env->NewStringUTF(r.data());
  }
  if (gShowInv) {
    std::vector<char> inv(180, 0);
    snprintf(inv.data(), 180, "INVENTORY SLOT %d/8: %s (x%d) — ACT=USE/EQUIP | NEXT=SLOT", gInvCursor + 1, itemName(gInvId.at(gInvCursor)), gInvQty.at(gInvCursor));
    return env->NewStringUTF(inv.data());
  }
  if (gNoticeTimer > 0) return env->NewStringUTF(gNoticeMsg.c_str());
  const char* cond = (gPlayerHP > 60) ? "FINE" : (gPlayerHP > 25 ? "CAUTION" : "DANGER");
  bool nearDoor = (gPZ > 3.6f && fabsf(gPX) < 2.1f);
  bool nearItem = false;
  for (const auto& it : gRoomItems) if (!it.taken && hypotf(it.x - gPX, it.z - gPZ) < 1.35f) nearItem = true;
  std::vector<char> st(180, 0);
  snprintf(st.data(), 180, "ROOM %d/%d (%c) • %s • %s (%d) • %s", gRoomNum + 1, (int)gAllRdtFiles.size(), gScenario == 0 ? 'A' : 'B', cond, itemName(gInvId.at(gEquippedSlot)), gInvQty.at(gEquippedSlot),
           nearItem ? "ITEM HERE! TAP ACT" : (nearDoor ? "AT DOOR! TAP ACT" : (gRoomNum + 1 >= (int)gAllRdtFiles.size() ? "BOSS: TYRANT" : "FIND EXIT DOOR")));
  return env->NewStringUTF(st.data());
}
extern "C" JNIEXPORT jint JNICALL Java_org_libsdl_app_GameActivity_NativeAction(JNIEnv*, jclass, jint cmd, jint arg) {
  if (cmd == 10) { gScenario = (gScenario + 1) % 2; return 0; }
  if (cmd == 11) { gDifficulty = (gDifficulty + 1) % 3; return 0; }
  if (cmd == 12) { saveToSlot(arg); return 5; }
  if (cmd == 14) { int s = gPendingSfx; gPendingSfx = 0; return s; }
  if (cmd == 13) { return loadFromSlot(arg) ? 5 : 0; }
  if (cmd == 1) {
    gChar = arg; gMode = 2; gCutsceneTimer = 0; gRoomNum = 0; gPlayerHP = 100; gKills = 0; gPlayFrames = 0; gShowInv = false;
    int startAmmo = (gDifficulty == 0) ? 99 : 15;
    int startWep = (gDifficulty == 0) ? 2 : 1;
    for (int i = 0; i < 8; i++) {
      gInvId.at(i) = (i == 0 ? startWep : (i == 1 ? 4 : (i == 2 ? 5 : (i == 3 ? 8 : 0))));
      gInvQty.at(i) = (i == 0 ? startAmmo : (i == 1 ? 45 : (i == 2 ? 3 : (i == 3 ? 4 : 0))));
    }
    gEquippedSlot = 0; gInvCursor = 0;
    scanAllRooms(gChar); loadModels(gChar); loadRoomRDT(gChar, gRoomNum); return 1;
  }
  if (cmd == 2) { gJoyDir = arg; return 0; }
  if (cmd == 3 && arg == 1 && gMode == 2 && !gShowInv) {
    if (gInvQty.at(gEquippedSlot) <= 0) {
      for (int i = 0; i < 8; i++) if (gInvId.at(i) == 4 && gInvQty.at(i) > 0) { int take = std::min(15, gInvQty.at(i)); gInvQty.at(i) -= take; gInvQty.at(gEquippedSlot) += take; showNotice("RELOADED!"); return 2; }
      showNotice("NO AMMO! CHECK INVENTORY"); return 0;
    }
    gInvQty.at(gEquippedSlot)--; gMuzzleTimer = 6;
    int dmg = (gInvId.at(gEquippedSlot) == 3) ? 4 : (gInvId.at(gEquippedSlot) == 2 ? 2 : 1);
    for (auto& e : gEnemies) if (e.downTimer == 0) {
      float dx = e.x - gPX, dz = e.z - gPZ, dist = hypotf(dx, dz);
      float diff = fabsf(sinf(atan2f(dx, dz) - gPAngle));
      if (dist < 6.8f && diff < 0.50f) {
        e.hp -= dmg; gPendingSfx = 6; e.x += sinf(gPAngle) * 0.45f; e.z += cosf(gPAngle) * 0.45f;
        if (e.hp <= 0) {
          gKills++;
          if (gRoomNum + 1 >= (int)gAllRdtFiles.size()) { gMode = 4; gEndTimer = 240; return 4; }
          e.downTimer = 300; e.hp = e.maxHp;
        }
        break;
      }
    }
    return 1;
  }
  if (cmd == 4) { gMode = 0; gShowInv = false; return 0; }
  if (cmd == 5 && !gCams.empty()) { gCamIdx = (gCamIdx + 1) % (int)gCams.size(); gHasBg = loadRoomBg(gRoomNum * 6 + gCamIdx); return 0; }
  if (cmd == 6 && arg == 1) {
    if (gMode == 1) { gMode = 2; return 5; }
    if (gShowInv) {
      int id = gInvId.at(gInvCursor);
      if (id >= 1 && id <= 3) { gEquippedSlot = gInvCursor; showNotice(std::string("EQUIPPED: ") + itemName(id)); return 5; }
      if (id == 9) {
        for (int s = 0; s < 8; s++) if (gInvId.at(s) == 5 && gInvQty.at(s) > 0) {
          gInvQty.at(s)--; if (gInvQty.at(s) == 0) gInvId.at(s) = 0;
          gInvId.at(gInvCursor) = 10; gInvQty.at(gInvCursor) = 1;
          showNotice("MIXED GREEN + RED HERB (100% HEAL)!"); return 5;
        }
      }
      if ((id == 5 || id == 6 || id == 10) && gInvQty.at(gInvCursor) > 0 && gPlayerHP < 100) {
        gInvQty.at(gInvCursor)--; gPlayerHP = std::min(100, gPlayerHP + ((id == 6 || id == 10) ? 100 : 50));
        if (gInvQty.at(gInvCursor) == 0) gInvId.at(gInvCursor) = 0;
        showNotice("HEALTH RESTORED!"); return 5;
      }
      gInvCursor = (gInvCursor + 1) % 8; return 5;
    }
    for (auto& it : gRoomItems) if (!it.taken && hypotf(it.x - gPX, it.z - gPZ) < 1.35f) {
      it.taken = true;
      for (int s = 0; s < 8; s++) if (gInvId.at(s) == it.id || gInvId.at(s) == 0) { gInvId.at(s) = it.id; gInvQty.at(s) += it.qty; break; }
      showNotice(std::string("OBTAINED: ") + itemName(it.id)); return 5;
    }
    if (gPZ > 3.6f && fabsf(gPX) < 2.1f) {
      if (gRoomNum == 4) {
        bool hasKey = false; for (int s = 0; s < 8; s++) if (gInvId.at(s) == 7) hasKey = true;
        if (!hasKey) { showNotice("LOCKED! REQUIRES RPD SPADE KEY (STAGE 4)"); return 0; }
      }
      if (gRoomNum + 1 < (int)gAllRdtFiles.size()) { gRoomNum++; loadRoomRDT(gChar, gRoomNum); return 3; }
    } else showNotice("WALK CLOSER TO NORTH DOOR OR ITEM!");
  }
  if (cmd == 7) { gRunning = (arg != 0); return 0; }
  if (cmd == 8 && arg == 1 && gMode == 2) { gShowInv = !gShowInv; return 5; }
  if (cmd == 9 && arg == 1 && gMode == 2) { if (gShowInv) gInvCursor = (gInvCursor + 1) % 8; else saveToSlot(0); return 5; }
  return 0;
}

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeRender(JNIEnv* env, jclass, jintArray buf) {
  jint* px = env->GetIntArrayElements(buf, nullptr); if (!px) return;
  if (gMode == 0) { if (gHasTitle) memcpy(px, gTitlePixels, 320 * 240 * 4); else for (int i = 0; i < 320 * 240; i++) *(px + i) = 0xFF120305; }
  else if (gMode == 1) {
    if (gHasBg && gBgPx) memcpy(px, gBgPx, 320 * 240 * 4);
    for (int y = 0; y < 34; y++) for (int x = 0; x < 320; x++) *(px + y * 320 + x) = 0xFF000000;
    for (int y = 206; y < 240; y++) for (int x = 0; x < 320; x++) *(px + y * 320 + x) = 0xFF000000;
    if (--gCutsceneTimer <= 0) gMode = 2;
  } else if (gMode == 3) { for (int i = 0; i < 320 * 240; i++) *(px + i) = 0xFF2A0404; }
  else if (gMode == 4) {
    if (gEndTimer > 0) { gEndTimer--; if (gHasEnd) memcpy(px, gEndPixels, 320 * 240 * 4); }
    else if (gHasClear) memcpy(px, gClearPixels, 320 * 240 * 4);
  } else {
    gPlayFrames++; if (gNoticeTimer > 0) gNoticeTimer--;
    std::fill(gZBuf.begin(), gZBuf.end(), 1e9f);
    bool moving = !gShowInv && (gJoyDir == 1 || gJoyDir == 2);
    float spd = gRunning ? 0.14f : 0.07f;
    gAnimT += moving ? (gRunning ? 0.30f : 0.18f) : 0.06f;
    if (!gShowInv) {
      if (gJoyDir == 3) gPAngle -= 0.07f; if (gJoyDir == 4) gPAngle += 0.07f;
      if (gJoyDir == 1) { gPX += sinf(gPAngle) * spd; gPZ += cosf(gPAngle) * spd; }
      if (gJoyDir == 2) { gPX -= sinf(gPAngle) * spd * 0.6f; gPZ -= cosf(gPAngle) * spd * 0.6f; }
    }
    if (gPX < -4.6f) gPX = -4.6f; if (gPX > 4.6f) gPX = 4.6f; if (gPZ < -4.6f) gPZ = -4.6f; if (gPZ > 4.6f) gPZ = 4.6f;
    if (gRoomNum <= 2 && gPX > -2.3f && gPX < 2.3f && gPZ > -2.2f && gPZ < -0.6f) {
      if (gJoyDir == 1) { gPX -= sinf(gPAngle) * spd; gPZ -= cosf(gPAngle) * spd; }
      if (gJoyDir == 2) { gPX += sinf(gPAngle) * spd * 0.6f; gPZ += cosf(gPAngle) * spd * 0.6f; }
    }
    int autoCam = ((int)((gPX + 6.0f) / 3.0f) + (int)((gPZ + 6.0f) / 4.0f)) % (gCams.empty() ? 1 : (int)gCams.size());
    if (!gCams.empty() && autoCam != gCamIdx && moving) { gCamIdx = autoCam; gHasBg = loadRoomBg(gRoomNum * 6 + gCamIdx); }
    if (gHasBg && gBgPx) memcpy(px, gBgPx, 320 * 240 * 4);
    float camX = sinf(gCamIdx * 1.3f) * 3.8f, camY = 2.4f, camZ = -cosf(gCamIdx * 1.3f) * 3.8f;
    for (auto& e : gEnemies) {
      bool zm = false; if (e.hurtCd > 0) e.hurtCd--;
      if (e.downTimer > 0) e.downTimer--;
      else if (!gShowInv) {
        float dx = gPX - e.x, dz = gPZ - e.z, d = hypotf(dx, dz), zs = (gRoomNum + 1 >= (int)gAllRdtFiles.size()) ? 0.032f : 0.022f;
        if (d > 0.65f) { e.x += (dx / d) * zs; e.z += (dz / d) * zs; zm = true; }
        else if (e.hurtCd == 0) { gPlayerHP -= 15; gPendingSfx = 7; e.hurtCd = 55; if (gPlayerHP <= 0) { gPlayerHP = 0; gMode = 3; } }
      }
      float zy = e.downTimer > 0 ? -0.95f : 0.0f, sc = (gRoomNum + 1 >= (int)gAllRdtFiles.size()) ? 1.65f : 1.35f;
      for (const auto& t : gZombieTris) drawSmoothTri(px, t, e.x, zy, e.z, atan2f(gPX - e.x, gPZ - e.z), gAnimT * 0.8f, zm, true, sc, camX, camY, camZ, gPX, 1.0f, gPZ, gZombieCluts, gZombieRawIdx);
    }

    int shX, shY; float shZ;
    if (proj3D(gPX, 0.02f, gPZ, camX, camY, camZ, gPX, 1.0f, gPZ, 245.0f, shX, shY, shZ)) {
      for (int sy = -4; sy <= 4; sy++) for (int sx = -9; sx <= 9; sx++)
        if (sx*sx + sy*sy*4 <= 81 && shX+sx >= 0 && shX+sx < 320 && shY+sy >= 0 && shY+sy < 240)
          *(px + (shY+sy)*320 + shX+sx) = 0xAA08080C;
    }
    for (const auto& t : gPlayerTris) drawSmoothTri(px, t, gPX, 0.0f, gPZ, gPAngle, gAnimT, moving, gMuzzleTimer > 0, 1.35f, camX, camY, camZ, gPX, 1.0f, gPZ, gPlayerCluts, gPlayerRawIdx);
    if (gMuzzleTimer > 0) gMuzzleTimer--;
    drawRadarAndUI(px);
    if (!gShowInv && gHasBg && gBgPx && gRoomNum <= 2 && gCamIdx == 0 && gPZ > -0.5f) {
      for (int y = 148; y < 240; y++) for (int x = 45; x < 275; x++) *(px + y * 320 + x) = *(gBgPx + y * 320 + x);
    }
  }
  env->ReleaseIntArrayElements(buf, px, 0);
}
