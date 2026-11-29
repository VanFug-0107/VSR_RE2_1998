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
static bool gHasTitle = false, gHasBg = false, gHasEnd = false, gHasClear = false;
static std::string gBasePath;

static int gChar = 0, gMode = 0, gJoyDir = 0, gCamIdx = 0, gRoomNum = 0, gMuzzleTimer = 0;
static bool gRunning = false, gShowInv = false;
static float gPX = 0.0f, gPZ = -2.5f, gPAngle = 0.0f, gAnimT = 0.0f;
static float gZX = 1.5f, gZZ = 2.0f;
static int gPlayerHP = 100, gAmmo = 15, gHerbs = 3, gKills = 0, gHurtCooldown = 0;
static int gZombieHP = 4, gZombieMaxHP = 4, gZombieDownTimer = 0, gEndTimer = 0;
static uint32_t gPlayFrames = 0;
static const int kAdaptTable[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
static const int kCoeff1[7] = {256, 512, 0, 192, 240, 460, 392};
static const int kCoeff2[7] = {0, -256, 0, 64, 0, -208, -232};
static inline int16_t clamp16(int v) { return v < -32768 ? -32768 : (v > 32767 ? 32767 : (int16_t)v); }

static std::vector<int16_t> decodeSapAdpcm(const std::string& path, int& outRate, int& outChannels) {
  outRate = 22050; outChannels = 2; std::vector<int16_t> pcm;
  FILE* f = fopen(path.c_str(), "rb"); if (!f) return pcm;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  if (sz < 64) { fclose(f); return pcm; }
  std::vector<uint8_t> buf(sz); fread(buf.data(), 1, sz, f); fclose(f);

  size_t pos = 0;
  while (pos + 4 < buf.size() && memcmp(&buf[pos], "RIFF", 4) != 0) pos++;
  if (pos + 12 >= buf.size()) return pcm;
  pos += 12;

  uint16_t fmtTag = 1, channels = 2, blockAlign = 256; uint32_t sampleRate = 22050;
  const uint8_t* dataPtr = nullptr; size_t dataLen = 0;
  while (pos + 8 <= buf.size()) {
    uint32_t cSize = *(uint32_t*)(&buf[pos + 4]);
    if (memcmp(&buf[pos], "fmt ", 4) == 0 && pos + 24 <= buf.size()) {
      fmtTag = *(uint16_t*)(&buf[pos + 8]); channels = *(uint16_t*)(&buf[pos + 10]);
      sampleRate = *(uint32_t*)(&buf[pos + 12]); blockAlign = *(uint16_t*)(&buf[pos + 20]);
    } else if (memcmp(&buf[pos], "data", 4) == 0) {
      dataPtr = &buf[pos + 8]; dataLen = (pos + 8 + cSize <= buf.size()) ? cSize : (buf.size() - pos - 8); break;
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
      int p0 = blk[0] % 7, p1 = blk[1] % 7;
      int d0 = *(int16_t*)(blk + 2), d1 = *(int16_t*)(blk + 4);
      int s1_0 = *(int16_t*)(blk + 6), s1_1 = *(int16_t*)(blk + 8);
      int s2_0 = *(int16_t*)(blk + 10), s2_1 = *(int16_t*)(blk + 12);
      pcm.push_back((int16_t)s2_0); pcm.push_back((int16_t)s2_1); pcm.push_back((int16_t)s1_0); pcm.push_back((int16_t)s1_1);
      int c1_0 = kCoeff1[p0], c2_0 = kCoeff2[p0], c1_1 = kCoeff1[p1], c2_1 = kCoeff2[p1];
      for (int i = 14; i < blockAlign; i++) {
        uint8_t byte = blk[i];
        int n0 = (byte >> 4) & 0xF; if (n0 >= 8) n0 -= 16;
        int16_t out0 = clamp16(((s1_0 * c1_0) + (s2_0 * c2_0)) / 256 + n0 * d0);
        s2_0 = s1_0; s1_0 = out0; d0 = std::max(16, (kAdaptTable[byte >> 4] * d0) / 256);
        int n1 = byte & 0xF; if (n1 >= 8) n1 -= 16;
        int16_t out1 = clamp16(((s1_1 * c1_1) + (s2_1 * c2_1)) / 256 + n1 * d1);
        s2_1 = s1_1; s1_1 = out1; d1 = std::max(16, (kAdaptTable[byte & 0xF] * d1) / 256);
        pcm.push_back(out0); pcm.push_back(out1);
      }
    } else {
      int p0 = blk[0] % 7, d0 = *(int16_t*)(blk + 1), s1_0 = *(int16_t*)(blk + 3), s2_0 = *(int16_t*)(blk + 5);
      pcm.push_back((int16_t)s2_0); pcm.push_back((int16_t)s1_0);
      int c1_0 = kCoeff1[p0], c2_0 = kCoeff2[p0];
      for (int i = 7; i < blockAlign; i++) {
        uint8_t byte = blk[i];
        for (int s = 0; s < 2; s++) {
          int nib = (s == 0) ? ((byte >> 4) & 0xF) : (byte & 0xF); int uNib = nib; if (nib >= 8) nib -= 16;
          int16_t out = clamp16(((s1_0 * c1_0) + (s2_0 * c2_0)) / 256 + nib * d0);
          s2_0 = s1_0; s1_0 = out; d0 = std::max(16, (kAdaptTable[uNib] * d0) / 256); pcm.push_back(out);
        }
      }
    }
  }
  return pcm;
}

extern "C" JNIEXPORT jint JNICALL
Java_org_libsdl_app_GameActivity_NativeDecodeSap(JNIEnv* env, jclass, jstring jPath, jobject jMeta, jobject jOutPcm) {
  const char* raw = env->GetStringUTFChars(jPath, nullptr);
  std::string path = raw ? raw : "";
  if (raw) env->ReleaseStringUTFChars(jPath, raw);
  int rate = 22050, ch = 2;
  std::vector<int16_t> pcm = decodeSapAdpcm(path, rate, ch);
  int* meta = (int*)env->GetDirectBufferAddress(jMeta);
  if (!meta) {
    jclass cls = env->GetObjectClass(jMeta);
    jmethodID mid = env->GetMethodID(cls, "array", "()[I");
    jintArray arr = (jintArray)env->CallObjectMethod(jMeta, mid);
    jint* el = env->GetIntArrayElements(arr, nullptr);
    if (el) { el[0] = rate; el[1] = ch; env->ReleaseIntArrayElements(arr, el, 0); }
  }
  jclass sCls = env->GetObjectClass(jOutPcm);
  jmethodID sMid = env->GetMethodID(sCls, "array", "()[S");
  jshortArray sArr = (jshortArray)env->CallObjectMethod(jOutPcm, sMid);
  jsize cap = env->GetArrayLength(sArr);
  jsize n = (jsize)pcm.size() < cap ? (jsize)pcm.size() : cap;
  if (n > 0) env->SetShortArrayRegion(sArr, 0, n, pcm.data());
  return n;
}

struct BitReader {
  const uint8_t* data; size_t size, bytePos; int bitPos;
  BitReader(const uint8_t* d, size_t s, size_t off) : data(d), size(s), bytePos(off), bitPos(0) {}
  int readBit() { if (bytePos >= size) return -1; int b = (data[bytePos] >> (7 - bitPos)) & 1; if (++bitPos == 8) { bitPos = 0; bytePos++; } return b; }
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
  for (int i = 0; i < a.dataCount; i++) if (a.ptr8[i].length <= 16) freq[a.ptr8[i].length]++;
  for (int i = 0; i < 16; i++) tmp[i + 2] = (tmp[i + 1] + freq[i + 1]) << 1;
  for (int i = 0; i < 18; i++) for (int j = 0; j < a.dataCount; j++) if ((int)a.ptr8[j].length == i) a.ptr8[j].start = (tmp[i]++) & 0xFFFF;
}

static void initArrayTree(UnpackArray& a) {
  int curLen = a.dataCount, curIdx = curLen + 1;
  a.tree[curLen].left = a.tree[curLen].right = -1; a.tree[curIdx].left = a.tree[curIdx].right = -1;
  for (int i = 0; i < a.dataCount; i++) {
    uint32_t st = a.ptr8[i].start, ln = a.ptr8[i].length; curLen = a.dataCount;
    for (uint32_t j = 0; j < ln; j++) {
      int off = ((1u << (ln - j - 1)) & st) != 0 ? 1 : 0;
      int* slot = (off == 0) ? &a.tree[curLen].left : &a.tree[curLen].right;
      if (j + 1 == ln) { *slot = i; break; }
      if (*slot == -1) { *slot = curIdx; a.tree[curIdx].left = a.tree[curIdx].right = -1; curLen = curIdx++; } else curLen = *slot;
    }
  }
}

static int readBitFieldArray(BitReader& br, const UnpackArray& a, int start) {
  int cur = start; while (cur >= a.dataCount) { int b = br.readBit(); if (b < 0) return 0; cur = (b == 0) ? a.tree[cur].left : a.tree[cur].right; if (cur < 0) return 0; } return cur;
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
    for (int i = 0; i < 16; i++) { int b = br.readBit(); if (b < 0) return false; if (b == 1) prev ^= readBinaryNumber(br); a1.ptr8[i].length = prev; }
    initArrayStart(a1); initArrayTree(a1);
    std::vector<int> a2t(512, 0); int cb = br.readBit(); if (cb < 0) return false; int j = 0;
    while (j < 512) {
      int cf = (int)readBinaryNumber(br); if (cf <= 0 || j + cf > 512) break;
      for (int i = 0; i < cf; i++) a2t[j + i] = (cb == 1) ? readBitFieldArray(br, a1, 16) : 0;
      cb = 1 - cb; j += cf;
    }
    int acc = 0; for (int i = 0; i < 512; i++) { acc ^= a2t[i]; a2.ptr8[i].length = acc; }
    initArrayStart(a2); initArrayTree(a2);
    prev = 0; for (int i = 0; i < 16; i++) { int b = br.readBit(); if (b < 0) return false; if (b == 1) prev ^= readBinaryNumber(br); a3.ptr8[i].length = prev; }
    initArrayStart(a3); initArrayTree(a3);
    for (int i = 0; i < (int)bLen; i++) {
      int cf = readBitFieldArray(br, a2, 512);
      if (cf < 256) { img.push_back((uint8_t)cf); tmp16k[tmpOff] = (uint8_t)cf; tmpOff = (tmpOff + 1) & 0x3FFF; }
      else {
        int nv = cf - 0xFD, df = readBitFieldArray(br, a3, 16);
        if (df != 0) { int nb = df - 1; df = (int)(br.readNumBits(nb) & 0xFFFF) + (1 << nb); }
        int so = (tmpOff - df - 1) & 0x3FFF;
        for (int k = 0; k < nv; k++) { uint8_t v = tmp16k[so]; tmp16k[tmpOff] = v; img.push_back(v); so = (so + 1) & 0x3FFF; tmpOff = (tmpOff + 1) & 0x3FFF; }
      }
    }
  }
  size_t n16 = img.size() / 2; if (n16 < 256 * 240) return false;
  std::vector<uint16_t> c16(320 * 256, 0), w(320 * 240, 0);
  for (size_t i = 0; i < n16 && i < c16.size(); i++) c16[i] = (uint16_t)img[i * 2] | ((uint16_t)img[i * 2 + 1] << 8);
  for (int y = 0; y < 240; y++) for (int x = 0; x < 256; x++) w[y * 320 + x] = c16[256 * y + x];
  int oy = 256;
  for (int y = 0; y < 128; y += 2, oy++) for (int ox = 0; ox < 64; ox++) {
    if ((size_t)(ox + 256 * oy) < c16.size()) w[y * 320 + 256 + ox] = c16[ox + 256 * oy];
    if ((size_t)(128 + ox + 256 * oy) < c16.size()) w[(y + 1) * 320 + 256 + ox] = c16[128 + ox + 256 * oy];
  }
  oy = 256;
  for (int y = 128; y < 240; y += 2, oy++) for (int ox = 0; ox < 64; ox++) {
    if ((size_t)(64 + ox + 256 * oy) < c16.size()) w[y * 320 + 256 + ox] = c16[64 + ox + 256 * oy];
    if ((size_t)(192 + ox + 256 * oy) < c16.size()) w[(y + 1) * 320 + 256 + ox] = c16[192 + ox + 256 * oy];
  }
  for (int i = 0; i < 320 * 240; i++) {
    uint16_t p = w[i];
    outPixels[i] = 0xFF000000u | ((((p & 0x1F) * 255) / 31) << 16) | (((((p >> 5) & 0x1F) * 255) / 31) << 8) | ((((p >> 10) & 0x1F) * 255) / 31);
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
static std::vector<std::vector<uint32_t>> gPlayerCluts(4, std::vector<uint32_t>(256, 0xFF888888));
static std::vector<std::vector<uint32_t>> gZombieCluts(4, std::vector<uint32_t>(256, 0xFF557755));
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
    for (int row = 0; row < ch && row < 4; row++) {
      for (int col = 0; col < cw && col < 256; col++) {
        uint16_t p = 0; fread(&p, 2, 1, f);
        uint32_t r = ((p & 0x1F) * 255) / 31, g = (((p >> 5) & 0x1F) * 255) / 31, b = (((p >> 10) & 0x1F) * 255) / 31;
        cluts[row][col] = (p == 0) ? 0x00000000u : (0xFF000000u | (r << 16) | (g << 8) | b);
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
      int idx = y * w + x; if (idx < bytes) rawIdx[y * 256 + x] = raw[idx];
    }
  } else if (bpp == 0) {
    int w = pw * 4;
    for (int y = 0; y < ph && y < 256; y++) for (int x = 0; x < w && x < 256; x++) {
      int bi = (y * w + x) / 2;
      if (bi < bytes) rawIdx[y * 256 + x] = ((x & 1) == 0) ? (raw[bi] & 0xF) : (raw[bi] >> 4);
    }
  }
}
static void parseMD1(FILE* f, uint32_t offMesh, int charIdx, std::vector<TriTex>& outTris) {
  outTris.clear(); if (offMesh == 0) return;
  fseek(f, offMesh, SEEK_SET);
  uint32_t secLen = 0, unk = 0, numObj = 0;
  fread(&secLen, 4, 1, f); fread(&unk, 4, 1, f); fread(&numObj, 4, 1, f);
  uint32_t baseM = offMesh + 12; int maxP = (numObj > 15) ? 15 : (int)numObj;
  for (int p = 0; p < maxP; p++) {
    fseek(f, baseM + p * 56, SEEK_SET);
    uint32_t vOff, vCnt, nOff, nCnt, tOff, tCnt, txOff;
    fread(&vOff, 4, 1, f); fread(&vCnt, 4, 1, f); fread(&nOff, 4, 1, f); fread(&nCnt, 4, 1, f);
    fread(&tOff, 4, 1, f); fread(&tCnt, 4, 1, f); fread(&txOff, 4, 1, f);
    if (vCnt == 0 || vCnt > 600 || tCnt == 0 || tCnt > 600) continue;
    std::vector<V3> verts(vCnt); fseek(f, baseM + vOff, SEEK_SET);
    float bx = 0.0f, by = 1.0f, bz = 0.0f;
    if (p == 0) by = 0.92f;
    else if (p == 9) by = 1.48f;
    else if (p == 1 || p == 2 || p == 3) { bx = -0.22f; by = (p == 1) ? 1.25f : (p == 2 ? 1.02f : 0.82f); }
    else if (p == 4 || p == 5 || p == 6) { bx =  0.22f; by = (p == 4) ? 1.25f : (p == 5 ? 1.02f : 0.82f); }
    else if (p == 7 || p == 8) by = 1.18f;
    else if (p == 10 || p == 11) { bx = -0.11f; by = (p == 10) ? 0.68f : 0.35f; }
    else if (p == 12 || p == 13) { bx =  0.11f; by = (p == 12) ? 0.68f : 0.35f; }
    for (uint32_t i = 0; i < vCnt; i++) {
      int16_t vx, vy, vz, z0; fread(&vx, 2, 1, f); fread(&vy, 2, 1, f); fread(&vz, 2, 1, f); fread(&z0, 2, 1, f);
      verts[i] = {(vx / 1150.0f) + bx, (-vy / 1150.0f) + by, (vz / 1150.0f) + bz};
    }
    struct TIdx { uint16_t n0, v0, n1, v1, n2, v2; };
    std::vector<TIdx> idxs(tCnt); fseek(f, baseM + tOff, SEEK_SET);
    for (uint32_t i = 0; i < tCnt; i++) fread(&idxs[i], 12, 1, f);
    fseek(f, baseM + txOff, SEEK_SET);
    uint32_t fCol = (p == 9) ? 0xFFFBD38D : (p >= 10 ? 0xFF1E2430 : ((charIdx == 0) ? 0xFF2B6CB0 : ((charIdx == 1) ? 0xFFC53030 : 0xFF4F6D4A)));
    for (uint32_t i = 0; i < tCnt; i++) {
      uint8_t u0, v0, cl0, cl1, u1, v1, pg0, pg1, u2, v2, z1, z2;
      fread(&u0, 1, 1, f); fread(&v0, 1, 1, f); fread(&cl0, 1, 1, f); fread(&cl1, 1, 1, f);
      fread(&u1, 1, 1, f); fread(&v1, 1, 1, f); fread(&pg0, 1, 1, f); fread(&pg1, 1, 1, f);
      fread(&u2, 1, 1, f); fread(&v2, 1, 1, f); fread(&z1, 1, 1, f); fread(&z2, 1, 1, f);
      int pageX = (pg0 & 1) * 128, clutRow = (cl1 & 3);
      TIdx ti = idxs[i];
      if (ti.v0 < vCnt && ti.v1 < vCnt && ti.v2 < vCnt)
        outTris.push_back({verts[ti.v0], verts[ti.v1], verts[ti.v2], (float)(u0 + pageX), (float)v0, (float)(u1 + pageX), (float)v1, (float)(u2 + pageX), (float)v2, p, clutRow, fCol});
    }
  }
}

static void loadModels(int charIdx) {
  std::string pDir = findCI(gBasePath, charIdx == 0 ? "Pl0" : "Pl1");
  FILE* f = fopen(findCI(findCI(pDir, "PLD"), charIdx == 0 ? "PL00.PLD" : "PL01.PLD").c_str(), "rb");
  if (f) {
    uint32_t dOff = 0, dCnt = 0; fread(&dOff, 4, 1, f); fread(&dCnt, 4, 1, f);
    if (dOff > 0 && dOff < 2000000) {
      fseek(f, dOff, SEEK_SET);
      uint32_t oA, oS, oM, oT; fread(&oA, 4, 1, f); fread(&oS, 4, 1, f); fread(&oM, 4, 1, f); fread(&oT, 4, 1, f);
      parseTIMCluts(f, oT, gPlayerCluts, gPlayerRawIdx); parseMD1(f, oM, charIdx, gPlayerTris);
    }
    fclose(f);
  }
  std::string emdDir = findCI(pDir, "Emd0");
  FILE* fz = fopen(findCI(emdDir, "EM010.EMD").c_str(), "rb");
  if (fz) {
    uint32_t dOff = 0, dCnt = 0; fread(&dOff, 4, 1, fz); fread(&dCnt, 4, 1, fz);
    if (dOff > 0 && dOff < 2000000) {
      fseek(fz, dOff, SEEK_SET);
      uint32_t o0, o1, o2, oM; fread(&o0, 4, 1, fz); fread(&o1, 4, 1, fz); fread(&o2, 4, 1, fz); fread(&oM, 4, 1, fz);
      parseMD1(fz, oM, 2, gZombieTris);
    }
    fclose(fz);
  }
  FILE* fzt = fopen(findCI(emdDir, "EM010.TIM").c_str(), "rb");
  if (fzt) { parseTIMCluts(fzt, 0, gZombieCluts, gZombieRawIdx); fclose(fzt); }
}
struct RoomCam { float cx, cy, cz, tx, ty, tz, fov; };
static std::vector<RoomCam> gCams;

static void setupStageEnemy(int roomIdx) {
  gPX = 0.0f; gPZ = -3.8f; gPAngle = 0.0f;
  gZX = (roomIdx % 2 == 0) ? 1.4f : -1.4f; gZZ = 1.8f;
  gZombieMaxHP = (roomIdx == 11) ? 14 : (3 + roomIdx / 3);
  gZombieHP = gZombieMaxHP; gZombieDownTimer = 0;
}

static void loadRoomRDT(int charIdx, int roomIdx) {
  gCams.clear();
  std::string rdpDir = findCI(findCI(gBasePath, charIdx == 0 ? "Pl0" : "Pl1"), "RDP");
  char rName[32] = {0}; snprintf(rName, 32, "ROOM10%X0.RDT", roomIdx & 0xF);
  FILE* f = fopen(findCI(rdpDir, rName).c_str(), "rb");
  if (f) {
    uint8_t hdr[64] = {0}; fread(hdr, 1, 64, f);
    int nCam = hdr[1]; uint32_t camOff = *(uint32_t*)(hdr + 36);
    if (nCam > 0 && nCam <= 16 && camOff > 0) {
      fseek(f, camOff, SEEK_SET);
      for (int i = 0; i < nCam; i++) {
        uint8_t cRec[32] = {0};
        if (fread(cRec, 1, 32, f) == 32) {
          uint16_t dist = *(uint16_t*)(cRec + 2);
          int32_t vx = *(int32_t*)(cRec + 4), vy = *(int32_t*)(cRec + 8), vz = *(int32_t*)(cRec + 12);
          int32_t tx = *(int32_t*)(cRec + 16), ty = *(int32_t*)(cRec + 20), tz = *(int32_t*)(cRec + 24);
          gCams.push_back({vx / 1000.0f, -vy / 1000.0f, vz / 1000.0f, tx / 1000.0f, -ty / 1000.0f, tz / 1000.0f, dist > 0 ? (float)(dist >> 1) : 230.0f});
        }
      }
    }
    fclose(f);
  }
  if (gCams.empty()) gCams.push_back({0.0f, 3.0f, -5.2f, 0.0f, 0.9f, 0.0f, 230.0f});
  gCamIdx = 0; gHasBg = loadRoomBg(roomIdx * 6 + gCamIdx); setupStageEnemy(roomIdx);
}

static bool proj3D(float wx, float wy, float wz, float camX, float camY, float camZ, float lookX, float lookY, float lookZ, float fov, int& sx, int& sy, float& zOut) {
  float fx = lookX - camX, fy = lookY - camY, fz = lookZ - camZ;
  float fl = sqrtf(fx*fx + fy*fy + fz*fz); if (fl < 0.001f) fl = 1.0f; fx /= fl; fy /= fl; fz /= fl;
  float rx = fz, rz = -fx; float rl = sqrtf(rx*rx + rz*rz); if (rl < 0.001f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; } rx /= rl; rz /= rl;
  float ux = -rz * fy, uy = rz * fx - rx * fz, uz = rx * fy;
  float dx = wx - camX, dy = wy - camY, dz = wz - camZ;
  zOut = dx * fx + dy * fy + dz * fz; if (zOut < 0.5f) return false;
  sx = 160 + (int)(((dx * rx + dz * rz) * fov) / zOut);
  sy = 120 - (int)(((dx * ux + dy * uy + dz * uz) * fov) / zOut);
  return true;
}

static V3 animVert(V3 v, int partId, float t, bool moving, bool aiming) {
  v.y += sinf(t * 2.0f) * (moving ? 0.045f : 0.015f);
  if (moving) {
    float swing = sinf(t) * 0.16f;
    if (partId == 10 || partId == 11) v.z += swing;
    if (partId == 12 || partId == 13) v.z -= swing;
    if (partId == 1 || partId == 2 || partId == 3) v.z -= swing * 0.8f;
    if ((partId == 4 || partId == 5 || partId == 6) && !aiming) v.z += swing * 0.8f;
  }
  if (aiming && (partId == 4 || partId == 5 || partId == 6)) { v.z += 0.25f; v.y += 0.12f; }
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
  if (!proj3D(w1.x, w1.y, w1.z, camX, camY, camZ, lookX, lookY, lookZ, 235.0f, x1, y1, z1)) return;
  if (!proj3D(w2.x, w2.y, w2.z, camX, camY, camZ, lookX, lookY, lookZ, 235.0f, x2, y2, z2)) return;
  if (!proj3D(w3.x, w3.y, w3.z, camX, camY, camZ, lookX, lookY, lookZ, 235.0f, x3, y3, z3)) return;
  int minX = std::max(0, std::min({x1, x2, x3})), maxX = std::min(319, std::max({x1, x2, x3}));
  int minY = std::max(0, std::min({y1, y2, y3})), maxY = std::min(239, std::max({y1, y2, y3}));
  float area = (float)((x2 - x1) * (y3 - y1) - (y2 - y1) * (x3 - x1));
  if (fabsf(area) < 0.5f) return;
  float zAvg = (z1 + z2 + z3) * 0.333f;
  const std::vector<uint32_t>& pal = cluts[t.clutId & 3];
  for (int y = minY; y <= maxY; y++) {
    for (int x = minX; x <= maxX; x++) {
      float wA = (float)((x2 - x1) * (y - y1) - (y2 - y1) * (x - x1)) / area;
      float wB = (float)((x3 - x2) * (y - y2) - (y3 - y2) * (x - x2)) / area;
      float wC = (float)((x1 - x3) * (y - y3) - (y1 - y3) * (x - x3)) / area;
      if ((wA >= 0 && wB >= 0 && wC >= 0) || (wA <= 0 && wB <= 0 && wC <= 0)) {
        int idx = y * 320 + x;
        if (zAvg < gZBuf[idx]) {
          gZBuf[idx] = zAvg;
          int u = ((int)(wA * t.u0 + wB * t.u1 + wC * t.u2)) & 255;
          int v = ((int)(wA * t.v0 + wB * t.v1 + wC * t.v2)) & 255;
          uint32_t tc = pal[rawIdx[v * 256 + u]];
          px[idx] = ((tc & 0xFF000000u) != 0 && (tc & 0x00FFFFFFu) != 0x00888888u) ? tc : t.fallbackCol;
        }
      }
    }
  }
}
static void drawRadarAndHUD(jint* px) {
  int rx0 = 12, ry0 = 36, rw = 52, rh = 52;
  for (int y = ry0; y < ry0 + rh; y++) for (int x = rx0; x < rx0 + rw; x++) {
    bool b = (x == rx0 || x == rx0 + rw - 1 || y == ry0 || y == ry0 + rh - 1);
    px[y * 320 + x] = b ? 0xFFE53E3E : 0xCC0D1117;
  }
  for (int dx = -4; dx <= 4; dx++) { px[(ry0 + 2) * 320 + rx0 + 26 + dx] = 0xFFECC94B; px[(ry0 + 3) * 320 + rx0 + 26 + dx] = 0xFFECC94B; }
  int pmx = rx0 + 26 + (int)(gPX * 4.0f), pmy = ry0 + 26 - (int)(gPZ * 4.0f);
  for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++)
    if (pmx+dx > rx0 && pmx+dx < rx0+rw-1 && pmy+dy > ry0 && pmy+dy < ry0+rh-1) px[(pmy+dy)*320 + pmx+dx] = 0xFF48BB78;
  if (gZombieDownTimer == 0) {
    int zmx = rx0 + 26 + (int)(gZX * 4.0f), zmy = ry0 + 26 - (int)(gZZ * 4.0f);
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++)
      if (zmx+dx > rx0 && zmx+dx < rx0+rw-1 && zmy+dy > ry0 && zmy+dy < ry0+rh-1) px[(zmy+dy)*320 + zmx+dx] = 0xFFF56565;
  }
  uint32_t hpCol = (gPlayerHP > 60) ? 0xFF38A169 : (gPlayerHP > 25 ? 0xFFD69E2E : 0xFFE53E3E);
  for (int x = 115; x < 115 + (gPlayerHP * 90) / 100; x++) for (int y = 228; y < 233; y++) px[y * 320 + x] = hpCol;
}

extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_GameActivity_NativeInit(JNIEnv* env, jclass, jstring jPath) {
  const char* raw = env->GetStringUTFChars(jPath, nullptr); gBasePath = raw ? raw : ""; if (raw) env->ReleaseStringUTFChars(jPath, raw);
  if (!gTitlePixels) gTitlePixels = (uint32_t*)malloc(320 * 240 * 4);
  if (!gEndPixels) gEndPixels = (uint32_t*)malloc(320 * 240 * 4);
  if (!gClearPixels) gClearPixels = (uint32_t*)malloc(320 * 240 * 4);
  std::string datp = findCI(findCI(gBasePath, "Common"), "DATP");
  if (!datp.empty()) {
    gHasTitle = decodeADT(findCI(datp, "Tit_bg.adt"), gTitlePixels);
    gHasEnd   = decodeADT(findCI(datp, "end00.adt"), gEndPixels);
    gHasClear = decodeADT(findCI(datp, "clear1.adt"), gClearPixels);
  }
  return env->NewStringUTF("RESIDENT EVIL 2 (1998) — v1.0.0");
}

extern "C" JNIEXPORT jstring JNICALL Java_org_libsdl_app_GameActivity_NativeGetStatus(JNIEnv* env, jclass) {
  if (gMode == 0) return env->NewStringUTF("RESIDENT EVIL 2 (1998)");
  if (gMode == 2) return env->NewStringUTF("YOU ARE DEAD — PRESS TITLE");
  if (gMode == 3) {
    char r[128] = {0}; int mins = (gPlayFrames / 60) / 60;
    const char* rank = (mins < 5 && gPlayerHP > 50) ? "S" : (mins < 10 ? "A" : "B");
    snprintf(r, 128, "SCENARIO CLEAR!  RANK: %s  |  KILLS: %d  |  TIME: %02d:%02d", rank, gKills, mins, (gPlayFrames / 60) % 60);
    return env->NewStringUTF(r);
  }
  const char* cond = (gPlayerHP > 60) ? "FINE" : (gPlayerHP > 25 ? "CAUTION" : "DANGER");
  char st[160] = {0};
  if (gShowInv) snprintf(st, 160, "[INVENTORY] %s (%d%%) | AMMO: %d/15 | HERBS: %d (TAP HERB)", cond, gPlayerHP, gAmmo, gHerbs);
  else {
    bool nearDoor = (gPZ > 3.6f && fabsf(gPX) < 2.2f);
    snprintf(st, 160, "STAGE %d/12 • %s • AMMO %d • %s", gRoomNum + 1, cond, gAmmo, nearDoor ? "[DOOR READY!]" : (gRoomNum == 11 ? "BOSS: TYRANT" : "NORTH DOOR"));
  }
  return env->NewStringUTF(st);
}
extern "C" JNIEXPORT jint JNICALL Java_org_libsdl_app_GameActivity_NativeAction(JNIEnv*, jclass, jint cmd, jint arg) {
  if (cmd == 1) {
    gChar = arg; gMode = 1; gRoomNum = 0; gPlayerHP = 100; gAmmo = 15; gHerbs = 3; gKills = 0; gPlayFrames = 0; gShowInv = false;
    loadModels(gChar); loadRoomRDT(gChar, gRoomNum); return 1;
  }
  if (cmd == 2) { gJoyDir = arg; return 0; }
  if (cmd == 3 && arg == 1 && gMode == 1) {
    if (gAmmo <= 0) { gAmmo = 15; return 2; }
    gAmmo--; gMuzzleTimer = 6;
    float dx = gZX - gPX, dz = gZZ - gPZ, dist = sqrtf(dx*dx + dz*dz);
    float toZ = atan2f(dx, dz), diff = fabsf(sinf(toZ - gPAngle));
    if (dist < 6.5f && diff < 0.45f && gZombieDownTimer == 0) {
      gZombieHP--; gZX += sinf(gPAngle) * 0.45f; gZZ += cosf(gPAngle) * 0.45f;
      if (gZombieHP <= 0) {
        gKills++;
        if (gRoomNum == 11) { gMode = 3; gEndTimer = 240; return 4; }
        gZombieDownTimer = 240; gZombieHP = gZombieMaxHP;
      }
    }
    return 1;
  }
  if (cmd == 4) { gMode = 0; gShowInv = false; return 0; }
  if (cmd == 5 && !gCams.empty()) { gCamIdx = (gCamIdx + 1) % (int)gCams.size(); gHasBg = loadRoomBg(gRoomNum * 6 + gCamIdx); return 0; }
  if (cmd == 6 && gMode == 1) {
    if (gRoomNum < 11) { gRoomNum++; loadRoomRDT(gChar, gRoomNum); return 3; }
    else if (gZombieDownTimer > 0) { gMode = 3; gEndTimer = 240; return 4; }
  }
  if (cmd == 7) { gRunning = (arg != 0); return 0; }
  if (cmd == 8 && arg == 1 && gMode == 1) { gShowInv = !gShowInv; return 0; }
  if (cmd == 9 && arg == 1 && gMode == 1) { if (gHerbs > 0 && gPlayerHP < 100) { gHerbs--; gPlayerHP = std::min(100, gPlayerHP + 50); return 5; } }
  return 0;
}

extern "C" JNIEXPORT void JNICALL Java_org_libsdl_app_GameActivity_NativeRender(JNIEnv* env, jclass, jintArray buf) {
  jint* px = env->GetIntArrayElements(buf, nullptr); if (!px) return;
  if (gMode == 0) { if (gHasTitle) memcpy(px, gTitlePixels, 320 * 240 * 4); else for (int i = 0; i < 320 * 240; i++) px[i] = 0xFF120305; }
  else if (gMode == 2) { for (int i = 0; i < 320 * 240; i++) px[i] = 0xFF2A0404; }
  else if (gMode == 3) {
    if (gEndTimer > 0) { gEndTimer--; if (gHasEnd) memcpy(px, gEndPixels, 320 * 240 * 4); else for (int i = 0; i < 320 * 240; i++) px[i] = 0xFF0A0A14; }
    else { if (gHasClear) memcpy(px, gClearPixels, 320 * 240 * 4); else for (int i = 0; i < 320 * 240; i++) px[i] = 0xFF101828; }
  } else {
    gPlayFrames++; std::fill(gZBuf.begin(), gZBuf.end(), 1e9f);
    bool moving = (gJoyDir == 1 || gJoyDir == 2); float spd = gRunning ? 0.14f : 0.07f;
    gAnimT += moving ? (gRunning ? 0.30f : 0.18f) : 0.06f;
    if (gJoyDir == 3) gPAngle -= 0.07f; if (gJoyDir == 4) gPAngle += 0.07f;
    if (gJoyDir == 1) { gPX += sinf(gPAngle) * spd; gPZ += cosf(gPAngle) * spd; }
    if (gJoyDir == 2) { gPX -= sinf(gPAngle) * spd * 0.6f; gPZ -= cosf(gPAngle) * spd * 0.6f; }
    if (gPX < -5.2f) gPX = -5.2f; if (gPX > 5.2f) gPX = 5.2f; if (gPZ < -5.2f) gPZ = -5.2f; if (gPZ > 5.2f) gPZ = 5.2f;
    if (gPZ > 5.05f && fabsf(gPX) < 1.6f && gRoomNum < 11) { gRoomNum++; loadRoomRDT(gChar, gRoomNum); }
    int autoCam = ((int)((gPX + 6.0f) / 3.0f) + (int)((gPZ + 6.0f) / 4.0f)) % (gCams.empty() ? 1 : (int)gCams.size());
    if (!gCams.empty() && autoCam != gCamIdx && moving) { gCamIdx = autoCam; gHasBg = loadRoomBg(gRoomNum * 6 + gCamIdx); }
    if (gHasBg && gBgPx) memcpy(px, gBgPx, 320 * 240 * 4);
    else for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) px[y * 320 + x] = (y < 100) ? 0xFF141824 : 0xFF28262B;
    float camX = sinf(gCamIdx * 1.3f) * 4.4f, camY = 2.5f, camZ = -cosf(gCamIdx * 1.3f) * 4.4f;
    bool zMoving = false; if (gHurtCooldown > 0) gHurtCooldown--;
    if (gZombieDownTimer > 0) gZombieDownTimer--;
    else {
      float zdx = gPX - gZX, zdz = gPZ - gZZ, zd = sqrtf(zdx*zdx + zdz*zdz);
      float zSpd = (gRoomNum == 11) ? 0.032f : 0.022f;
      if (zd > 0.62f) { gZX += (zdx / zd) * zSpd; gZZ += (zdz / zd) * zSpd; zMoving = true; }
      else if (gHurtCooldown == 0) { gPlayerHP -= (gRoomNum == 11 ? 25 : 15); gHurtCooldown = 55; if (gPlayerHP <= 0) { gPlayerHP = 0; gMode = 2; } }
    }
    float zYaw = atan2f(gPX - gZX, gPZ - gZZ), zyOff = (gZombieDownTimer > 0) ? -0.75f : 0.0f, zScale = (gRoomNum == 11) ? 1.32f : 1.0f;
    for (const auto& t : gZombieTris) drawSmoothTri(px, t, gZX, zyOff, gZZ, zYaw, gAnimT * 0.8f, zMoving, true, zScale, camX, camY, camZ, gPX, 0.9f, gPZ, gZombieCluts, gZombieRawIdx);
    for (const auto& t : gPlayerTris) drawSmoothTri(px, t, gPX, 0.0f, gPZ, gPAngle, gAnimT, moving, gMuzzleTimer > 0, 1.0f, camX, camY, camZ, gPX, 0.9f, gPZ, gPlayerCluts, gPlayerRawIdx);
    if (gMuzzleTimer > 0) gMuzzleTimer--;
    drawRadarAndHUD(px);
  }
  env->ReleaseIntArrayElements(buf, px, 0);
}
