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
static float gPX = 0.0f, gPZ = 0.0f, gPAngle = 0.0f, gAnimT = 0.0f;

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
  std::string bp = findCI(findCI(findCI(gBasePath, "Common"), "bin"), "Roomcut.bin");
  FILE* f = fopen(bp.c_str(), "rb"); if (!f) return false;
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  uint32_t foff = 0; if (fread(&foff, 4, 1, f) != 1 || foff < 8) { fclose(f); return false; }
  int n = (int)(foff / 4), id = idx % n;
  fseek(f, id * 4, SEEK_SET);
  uint32_t o1 = 0, o2 = (uint32_t)sz; fread(&o1, 4, 1, f);
  if (id + 1 < n) fread(&o2, 4, 1, f);
  if (o2 <= o1 || o2 > (uint32_t)sz) { fclose(f); return false; }
  std::string tmp = "/sdcard/Download/.vsr_bg.adt";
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


struct V3 { float x, y, z; };
struct TriTex { V3 a, b, c; float u0, v0, u1, v1, u2, v2; uint32_t col; };
static std::vector<TriTex> gPlayerTris;
static std::vector<TriTex> gZombieTris;
static std::vector<uint32_t> gPlayerTex(256 * 256, 0xFF2B6CB0);
static std::vector<uint32_t> gZombieTex(256 * 256, 0xFF4F6D4A);
static std::vector<float> gZBuf(320 * 240, 1e9f);
static float gZX = 1.8f, gZZ = 2.2f;
static int gZombieHP = 4, gZombieDownTimer = 0;

static void parseTIM(FILE* f, uint32_t off, std::vector<uint32_t>& outTex) {
  if (off == 0) return;
  fseek(f, off, SEEK_SET);
  uint32_t magic = 0, flags = 0;
  if (fread(&magic, 4, 1, f) != 1 || magic != 0x10) return;
  fread(&flags, 4, 1, f);
  int bpp = flags & 3;
  std::vector<uint32_t> clut(256, 0xFF888888);
  if (flags & 8) {
    uint32_t cLen = 0; fread(&cLen, 4, 1, f);
    uint16_t cx, cy, cw, ch; fread(&cx, 2, 1, f); fread(&cy, 2, 1, f); fread(&cw, 2, 1, f); fread(&ch, 2, 1, f);
    int nCol = cw * ch;
    for (int i = 0; i < nCol && i < 256; i++) {
      uint16_t p = 0; fread(&p, 2, 1, f);
      uint32_t r = ((p & 0x1F) * 255) / 31, g = (((p >> 5) & 0x1F) * 255) / 31, b = (((p >> 10) & 0x1F) * 255) / 31;
      clut.at(i) = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
  }
  uint32_t pLen = 0; fread(&pLen, 4, 1, f);
  uint16_t px, py, pw, ph; fread(&px, 2, 1, f); fread(&py, 2, 1, f); fread(&pw, 2, 1, f); fread(&ph, 2, 1, f);
  int bytes = (int)pLen - 12;
  if (bytes <= 0 || bytes > 262144) return;
  std::vector<uint8_t> raw(bytes); fread(raw.data(), 1, bytes, f);
  if (bpp == 1) {
    int w = pw * 2;
    for (int y = 0; y < ph && y < 256; y++) for (int x = 0; x < w && x < 256; x++) {
      int idx = y * w + x;
      if (idx < bytes) outTex.at(y * 256 + x) = clut.at(raw.at(idx));
    }
  } else if (bpp == 0) {
    int w = pw * 4;
    for (int y = 0; y < ph && y < 256; y++) for (int x = 0; x < w && x < 256; x++) {
      int bi = (y * w + x) / 2;
      if (bi < bytes) { uint8_t nib = ((x & 1) == 0) ? (raw.at(bi) & 0xF) : (raw.at(bi) >> 4); outTex.at(y * 256 + x) = clut.at(nib); }
    }
  }
}

static void parseMD1(FILE* f, uint32_t offMesh, int charIdx, std::vector<TriTex>& outTris) {
  outTris.clear();
  if (offMesh == 0) return;
  fseek(f, offMesh, SEEK_SET);
  uint32_t secLen = 0, unk = 0, numObj = 0;
  fread(&secLen, 4, 1, f); fread(&unk, 4, 1, f); fread(&numObj, 4, 1, f);
  uint32_t baseM = offMesh + 12;
  int maxP = (numObj > 15) ? 15 : (int)numObj;
  for (int p = 0; p < maxP; p++) {
    fseek(f, baseM + p * 56, SEEK_SET);
    uint32_t vOff, vCnt, nOff, nCnt, tOff, tCnt, txOff;
    fread(&vOff, 4, 1, f); fread(&vCnt, 4, 1, f); fread(&nOff, 4, 1, f); fread(&nCnt, 4, 1, f);
    fread(&tOff, 4, 1, f); fread(&tCnt, 4, 1, f); fread(&txOff, 4, 1, f);
    if (vCnt == 0 || vCnt > 600 || tCnt == 0 || tCnt > 600) continue;
    std::vector<V3> verts(vCnt);
    fseek(f, baseM + vOff, SEEK_SET);
    float pyOff = (p == 0) ? 1.05f : (p == 9 ? 1.52f : (p < 9 ? 1.02f : 0.42f));
    float pxOff = (p == 1 || p == 2 || p == 3) ? -0.22f : ((p == 4 || p == 5 || p == 6) ? 0.22f : ((p == 10 || p == 11) ? -0.12f : ((p == 12 || p == 13) ? 0.12f : 0.0f)));
    for (uint32_t i = 0; i < vCnt; i++) {
      int16_t vx, vy, vz, z0; fread(&vx, 2, 1, f); fread(&vy, 2, 1, f); fread(&vz, 2, 1, f); fread(&z0, 2, 1, f);
      verts.at(i) = {(vx / 1150.0f) + pxOff, (-vy / 1150.0f) + pyOff, vz / 1150.0f};
    }
    struct TIdx { uint16_t n0, v0, n1, v1, n2, v2; };
    std::vector<TIdx> idxs(tCnt);
    fseek(f, baseM + tOff, SEEK_SET);
    for (uint32_t i = 0; i < tCnt; i++) fread(&idxs.at(i), 12, 1, f);
    fseek(f, baseM + txOff, SEEK_SET);
    uint32_t fCol = (p == 9) ? 0xFFFBD38D : (p >= 10 ? 0xFF1E2430 : ((charIdx == 0) ? 0xFF2B6CB0 : ((charIdx == 1) ? 0xFFC53030 : 0xFF4F6D4A)));
    for (uint32_t i = 0; i < tCnt; i++) {
      uint8_t u0, v0, cl0, cl1, u1, v1, pg0, pg1, u2, v2, z1, z2;
      fread(&u0, 1, 1, f); fread(&v0, 1, 1, f); fread(&cl0, 1, 1, f); fread(&cl1, 1, 1, f);
      fread(&u1, 1, 1, f); fread(&v1, 1, 1, f); fread(&pg0, 1, 1, f); fread(&pg1, 1, 1, f);
      fread(&u2, 1, 1, f); fread(&v2, 1, 1, f); fread(&z1, 1, 1, f); fread(&z2, 1, 1, f);
      int pageX = (pg0 & 1) * 128;
      TIdx ti = idxs.at(i);
      if (ti.v0 < vCnt && ti.v1 < vCnt && ti.v2 < vCnt)
        outTris.push_back({verts.at(ti.v0), verts.at(ti.v1), verts.at(ti.v2), (float)(u0 + pageX), (float)v0, (float)(u1 + pageX), (float)v1, (float)(u2 + pageX), (float)v2, fCol});
    }
  }
}

static void loadModels(int charIdx) {
  std::string pDir = findCI(gBasePath, charIdx == 0 ? "Pl0" : "Pl1");
  std::string pldFile = findCI(findCI(pDir, "PLD"), charIdx == 0 ? "PL00.PLD" : "PL01.PLD");
  FILE* f = fopen(pldFile.c_str(), "rb");
  if (f) {
    uint32_t dOff = 0, dCnt = 0; fread(&dOff, 4, 1, f); fread(&dCnt, 4, 1, f);
    if (dOff > 0 && dOff < 2000000) {
      fseek(f, dOff, SEEK_SET);
      uint32_t oA, oS, oM, oT; fread(&oA, 4, 1, f); fread(&oS, 4, 1, f); fread(&oM, 4, 1, f); fread(&oT, 4, 1, f);
      parseTIM(f, oT, gPlayerTex);
      parseMD1(f, oM, charIdx, gPlayerTris);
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
  if (fzt) { parseTIM(fzt, 0, gZombieTex); fclose(fzt); }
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

static void drawTexturedTri(jint* px, const TriTex& t, float ox, float oy, float oz, float yaw, float camX, float camY, float camZ, float lookX, float lookY, float lookZ, const std::vector<uint32_t>& tex) {
  float cs = cosf(yaw), sn = sinf(yaw);
  V3 w1 = {t.a.x * cs + t.a.z * sn + ox, t.a.y + oy, -t.a.x * sn + t.a.z * cs + oz};
  V3 w2 = {t.b.x * cs + t.b.z * sn + ox, t.b.y + oy, -t.b.x * sn + t.b.z * cs + oz};
  V3 w3 = {t.c.x * cs + t.c.z * sn + ox, t.c.y + oy, -t.c.x * sn + t.c.z * cs + oz};
  int x1, y1, x2, y2, x3, y3; float z1, z2, z3;
  if (!proj3D(w1.x, w1.y, w1.z, camX, camY, camZ, lookX, lookY, lookZ, 230.0f, x1, y1, z1)) return;
  if (!proj3D(w2.x, w2.y, w2.z, camX, camY, camZ, lookX, lookY, lookZ, 230.0f, x2, y2, z2)) return;
  if (!proj3D(w3.x, w3.y, w3.z, camX, camY, camZ, lookX, lookY, lookZ, 230.0f, x3, y3, z3)) return;
  int minX = x1 < x2 ? (x1 < x3 ? x1 : x3) : (x2 < x3 ? x2 : x3);
  int maxX = x1 > x2 ? (x1 > x3 ? x1 : x3) : (x2 > x3 ? x2 : x3);
  int minY = y1 < y2 ? (y1 < y3 ? y1 : y3) : (y2 < y3 ? y2 : y3);
  int maxY = y1 > y2 ? (y1 > y3 ? y1 : y3) : (y2 > y3 ? y2 : y3);
  if (minX < 0) minX = 0; if (maxX >= 320) maxX = 319; if (minY < 0) minY = 0; if (maxY >= 240) maxY = 239;
  float area = (float)((x2 - x1) * (y3 - y1) - (y2 - y1) * (x3 - x1));
  if (fabsf(area) < 0.5f) return;
  float zAvg = (z1 + z2 + z3) * 0.333f;
  for (int y = minY; y <= maxY; y++) {
    for (int x = minX; x <= maxX; x++) {
      float wA = (float)((x2 - x1) * (y - y1) - (y2 - y1) * (x - x1)) / area;
      float wB = (float)((x3 - x2) * (y - y2) - (y3 - y2) * (x - x2)) / area;
      float wC = (float)((x1 - x3) * (y - y3) - (y1 - y3) * (x - x3)) / area;
      if ((wA >= 0 && wB >= 0 && wC >= 0) || (wA <= 0 && wB <= 0 && wC <= 0)) {
        int idx = y * 320 + x;
        if (zAvg < gZBuf.at(idx)) {
          gZBuf.at(idx) = zAvg;
          int u = ((int)(wA * t.u2 + wB * t.u0 + wC * t.u1)) & 255;
          int v = ((int)(wA * t.v2 + wB * t.v0 + wC * t.v1)) & 255;
          uint32_t tc = tex.at(v * 256 + u);
          uint32_t c = ((tc & 0x00FFFFFF) != 0 && (tc & 0x00FFFFFF) != 0x00888888) ? tc : t.col; *(px + idx) = (idx & 1) ? c : (((c & 0xFEFEFE) >> 1) | 0xFF000000u);
        }
      }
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
  if (cmd == 1) { gChar = arg; gMode = 1; gRoomNum = 0; gPX = 0.0f; gPZ = 0.0f; gPAngle = 0.0f; loadModels(gChar); loadRoomRDT(gChar, gRoomNum); gZX = 1.8f; gZZ = 2.4f; gZombieHP = 4; gZombieDownTimer = 0; }
  else if (cmd == 2) gJoyDir = arg; else if (cmd == 3) {
    if (arg == 1) {
      gMuzzleTimer = 6;
      float dx = gZX - gPX, dz = gZZ - gPZ;
      float dist = sqrtf(dx*dx + dz*dz);
      if (dist < 6.0f && gZombieDownTimer == 0) {
        gZombieHP--; gZX += sinf(gPAngle) * 0.45f; gZZ += cosf(gPAngle) * 0.45f;
        if (gZombieHP <= 0) { gZombieDownTimer = 180; gZombieHP = 4; }
      }
    }
  } else if (cmd == 4) gMode = 0;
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
    bool mv = (gJoyDir == 1 || gJoyDir == 2); gAnimT += mv ? 0.25f : 0.06f; float bob = sinf(gAnimT) * (mv ? 0.045f : 0.015f); float spd = gRunning ? 0.14f : 0.07f;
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
    std::fill(gZBuf.begin(), gZBuf.end(), 1e9f);
    if (gZombieDownTimer > 0) gZombieDownTimer--;
    else {
      float zdx = gPX - gZX, zdz = gPZ - gZZ, zd = sqrtf(zdx*zdx + zdz*zdz);
      if (zd > 0.65f) { gZX += (zdx / zd) * 0.022f; gZZ += (zdz / zd) * 0.022f; }
    }
    float zYaw = atan2f(gPX - gZX, gPZ - gZZ);
    float zyOff = (gZombieDownTimer > 0) ? -0.75f : 0.0f;
    if (!gZombieTris.empty()) {
      for (const auto& t : gZombieTris) drawTexturedTri(px, t, gZX, zyOff, gZZ, zYaw, camX, camY, camZ, gPX, 0.9f, gPZ, gZombieTex);
    } else {
      drawBox3D(px, gZX, 0.75f + zyOff, gZZ, 0.28f, 0.75f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFF4F6D4A);
    }
    if (!gPlayerTris.empty()) {
      for (const auto& t : gPlayerTris) drawTexturedTri(px, t, gPX, bob, gPZ, gPAngle, camX, camY, camZ, gPX, 0.9f, gPZ, gPlayerTex);
    } else {
      uint32_t suit = (gChar == 0) ? 0xFF2B6CB0 : 0xFFC53030;
      drawBox3D(px, gPX, 0.85f, gPZ, 0.28f, 0.75f, camX, camY, camZ, gPX, 0.8f, gPZ, suit);
    }
    if (gMuzzleTimer > 0) {
      gMuzzleTimer--;
      float gx = gPX + sinf(gPAngle) * 0.65f, gz = gPZ + cosf(gPAngle) * 0.65f;
      drawBox3D(px, gx, 1.05f, gz, 0.14f, 0.14f, camX, camY, camZ, gPX, 0.8f, gPZ, 0xFFFFE040);
    }

    int rx0 = 14, ry0 = 36, rw = 52, rh = 52;
    for (int ry = ry0; ry < ry0 + rh; ry++) for (int rx = rx0; rx < rx0 + rw; rx++)
      *(px + ry * 320 + rx) = (rx == rx0 || rx == rx0 + rw - 1 || ry == ry0 || ry == ry0 + rh - 1) ? 0xFFE53E3E : 0xCC0D1117;
    int pmx = rx0 + 26 + (int)(gPX * 4.0f), pmy = ry0 + 26 - (int)(gPZ * 4.0f);
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++)
      if (pmx+dx > rx0 && pmx+dx < rx0+rw-1 && pmy+dy > ry0 && pmy+dy < ry0+rh-1) *(px + (pmy+dy)*320 + pmx+dx) = 0xFF48BB78;
    int zmx = rx0 + 26 + (int)(gZX * 4.0f), zmy = ry0 + 26 - (int)(gZZ * 4.0f);
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
      if (zmx+dx > rx0 && zmx+dx < rx0+rw-1 && zmy+dy > ry0 && zmy+dy < ry0+rh-1) *(px + (zmy+dy)*320 + zmx+dx) = 0xFFF56565;
  }
  env->ReleaseIntArrayElements(buf, px, 0);
}
