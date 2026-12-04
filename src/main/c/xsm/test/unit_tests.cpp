#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <memory>
#include <vector>

#include "../../cubiomes/finders.h"
#include "../../cubiomes/terrainnoise.h"
#include "../../cubiomes/util.h"
#include "../apis/render.h"

namespace {

struct Img {
  uint8_t* d = nullptr;
  int w = 64, h = 64;
  bool ok = false;
  Img() {
    d = (uint8_t*)malloc(w * h * 4);  // genCellImg 输出 RGBA 4B/px
    ok = d != nullptr;
  }
  ~Img() { free(d); }
  Img(const Img&) = delete;
  Img& operator=(const Img&) = delete;
  uint8_t* data() { return d; }
};

// MC 版本来自环境变量 XSM_TEST_MC_VERSION (矩阵化测试用), 默认 26.1
const char* testMcVersion() {
  const char* v = std::getenv("XSM_TEST_MC_VERSION");
  return (v != nullptr && v[0] != '\0') ? v : "26.1";
}

// 当前测试版本的 cubiomes MCVersion 枚举
static MCVersion testMcEnum() {
  const int32_t mc = xsmGetMCVersion(testMcVersion());
  REQUIRE_MESSAGE(mc > MC_UNDEF, "unknown MC version for test: ", testMcVersion());
  return (MCVersion)mc;
}

static void setupOrFail() {
  REQUIRE(setBiomeColorTableNative());
  REQUIRE_MESSAGE(setGameVersion(testMcVersion()),
                  "setGameVersion(", testMcVersion(), ") failed — unsupported MC version");
  REQUIRE(setWorld(0, 0));
}

static void checkGen(Img& img, int scale, int worldX, int worldZ) {
  REQUIRE(img.ok);
  auto code = genCellImg(scale, worldX, worldZ, 64, img.data(), true);
  REQUIRE_MESSAGE(code == 0, "genCellImg(", scale, ", ", worldX, ", ", worldZ,
                  ") = ", code);
  // sanity: not all-zero (只累加 RGB; alpha 恒 0xFF, 计入会掩盖全零 RGB)
  uint32_t sum = 0;
  for (int i = 0; i < 64 * 64; i++)
    sum += img.d[i * 4] + img.d[i * 4 + 1] + img.d[i * 4 + 2];
  REQUIRE_MESSAGE(sum != 0, "genCellImg(", scale, ", ", worldX, ", ", worldZ,
                  ") all-zero");
}

} // namespace

TEST_CASE("setup + smoke") {
  setupOrFail();
  Img img;
  checkGen(img, 4, 0, 0);
}

TEST_CASE("queryPoint") {
  setupOrFail();
  char name[32];
  int32_t h;
  for (int wx : {0, -1, 1000, -1000}) {
    for (int wz : {0, -1, 500, -500}) {
      auto code = queryPoint(wx, wz, name, sizeof(name), &h);
      INFO("queryPoint(", wx, ", ", wz, ")");
      CHECK(code == 0);
    }
  }
}

TEST_CASE("genCellImg scale=4 (per-pixel height)") {
  setupOrFail();
  Img img;
  std::mt19937 rng(123);
  std::uniform_int_distribution<int> dist(-1000000, 1000000);
  for (int i = 0; i < 20; i++) {
    int wx = dist(rng);
    int wz = dist(rng);
    checkGen(img, 4, wx, wz);
  }
}

TEST_CASE("queryRegionStructuresGrid") {
  setupOrFail();
  setWorld(0, 0);

  // 无排除, 不崩溃即可
  int8_t found[16];
  int32_t bx[16], bz[16];
  queryRegionStructuresGrid(25, 0, 0, 4, 4, 0, 0, 0, 0, found, bx, bz, nullptr);

  // 超出边界的 region 应返回 0; type=1, rect [999999,1000000), 无排除
  int8_t found2[1];
  int32_t bx2[1], bz2[1];
  uint32_t n = queryRegionStructuresGrid(1, 999999, 999999, 1000000, 1000000, 0, 0, 0, 0, found2, bx2, bz2, nullptr);
  CHECK(n == 0);

  // 完全被排除: include=[0,5)×[0,5), exclude=[0,5)×[0,5) → n=0
  int8_t found3[1];
  int32_t bx3[1], bz3[1];
  n = queryRegionStructuresGrid(25, 0, 0, 5, 5, 0, 0, 5, 5, found3, bx3, bz3, nullptr);
  CHECK(n == 0);
}

TEST_CASE("queryRegionStructuresGrid dim filter") {
  setupOrFail();

  // RUINED_PORTAL (主世界) 与 RUINED_PORTAL_N (下界) 同 salt 同 region 大小,
  // 仅维度不同; 错误维度下必须整类返回 0, 否则坐标重叠显示
  const int N = 8;
  std::vector<int8_t> found((size_t)N * N);
  std::vector<int32_t> bx((size_t)N * N), bz((size_t)N * N), vr((size_t)N * N);

  // 主世界: 只查 Ruined_Portal, Ruined_Portal_N 必须为空
  setWorld(0, 0);
  uint32_t n = queryRegionStructuresGrid(Ruined_Portal_N, 0, 0, N, N,
                                         0, 0, 0, 0, found.data(), bx.data(), bz.data(), vr.data());
  CHECK(n == 0);

  // 下界: 只查 Ruined_Portal_N, Ruined_Portal 必须为空
  setWorld(0, -1);
  n = queryRegionStructuresGrid(Ruined_Portal, 0, 0, N, N,
                                0, 0, 0, 0, found.data(), bx.data(), bz.data(), vr.data());
  CHECK(n == 0);

  // 同类: 主世界不出现下界/末地结构; 下界不出现末地结构
  setWorld(0, 0);
  n = queryRegionStructuresGrid(Fortress, 0, 0, N, N,
                                0, 0, 0, 0, found.data(), bx.data(), bz.data(), vr.data());
  CHECK(n == 0);
  n = queryRegionStructuresGrid(End_City, 0, 0, N, N,
                                0, 0, 0, 0, found.data(), bx.data(), bz.data(), vr.data());
  CHECK(n == 0);

  setWorld(0, -1);
  n = queryRegionStructuresGrid(End_City, 0, 0, N, N,
                                0, 0, 0, 0, found.data(), bx.data(), bz.data(), vr.data());
  CHECK(n == 0);

  // 正确维度必须能找到 (有命中, 而非被误过滤)
  setWorld(0, 0);
  n = queryRegionStructuresGrid(Ruined_Portal, 0, 0, N, N,
                                0, 0, 0, 0, found.data(), bx.data(), bz.data(), vr.data());
  CHECK_MESSAGE(n > 0, "Ruined_Portal in overworld should be found, got ", n);
  setWorld(0, -1);
  n = queryRegionStructuresGrid(Ruined_Portal_N, 0, 0, N, N,
                                0, 0, 0, 0, found.data(), bx.data(), bz.data(), vr.data());
  CHECK_MESSAGE(n > 0, "Ruined_Portal_N in nether should be found, got ", n);
}

TEST_CASE("querySparseStructures") {
  setupOrFail();

  // 稀疏类型 (regionSize=1) 的 id
  static const int sparseOverworld[] = {Treasure, Mineshaft, Desert_Well, Geode};
  const int N = 64;  // [0,64)×[0,64) = 4096 区块

  auto fullViaGrid = [&](int type, std::vector<int64_t>& out) {
    std::vector<int8_t> found((size_t)N * N);
    std::vector<int32_t> bx((size_t)N * N), bz((size_t)N * N);
    queryRegionStructuresGrid(type, 0, 0, N, N, 0, 0, 0, 0, found.data(), bx.data(), bz.data(), nullptr);
    for (int x = 0; x < N; x++)
      for (int z = 0; z < N; z++) {
        int idx = x * N + z;
        if (found[idx])
          out.push_back(((int64_t)bx[idx] << 32) | (bz[idx] & 0xFFFFFFFFL));
      }
  };

  for (int type : sparseOverworld) {
    // 1. 与 grid 全量一致
    std::vector<int64_t> expect;
    fullViaGrid(type, expect);
    std::vector<int64_t> got;
    int32_t xb[65536], zb[65536];
    int64_t next = -1;
    do {
      int64_t s = next;
      uint32_t n = querySparseStructures(type, 0, 0, N, N, 0, 0, 0, 0, s, 65536, xb, zb, nullptr, &next);
      for (uint32_t i = 0; i < n; i++)
        got.push_back(((int64_t)xb[i] << 32) | (zb[i] & 0xFFFFFFFFL));
      if (next >= 0)
        CHECK(n == 65536);
    } while (next >= 0);
    CHECK_MESSAGE(got.size() == expect.size(), "type ", type, ": sparse=", got.size(),
                  " grid=", expect.size());
    for (size_t i = 0; i < expect.size(); i++)
      CHECK(got[i] == expect[i]);

    // 2. cap 拆分续传: 每次 cap=1, 逐条续传, 不重不漏
    std::vector<int64_t> got2;
    int64_t next2 = -1;
    do {
      int64_t s = next2;
      int32_t x1b, z1b;
      uint32_t n = querySparseStructures(type, 0, 0, N, N, 0, 0, 0, 0, s, 1, &x1b, &z1b, nullptr, &next2);
      REQUIRE(n <= 1);
      if (n == 1)
        got2.push_back(((int64_t)x1b << 32) | (z1b & 0xFFFFFFFFL));
      if (next2 >= 0)
        REQUIRE(n == 1);
    } while (next2 >= 0);
    CHECK_MESSAGE(got2.size() == expect.size(), "type ", type, ": split=", got2.size());
    for (size_t i = 0; i < expect.size(); i++)
      CHECK(got2[i] == expect[i]);
  }

  // 3. 排除矩形: 排除全部 → 0
  int32_t xb[8], zb[8];
  int64_t next;
  uint32_t n = querySparseStructures(Mineshaft, 0, 0, 8, 8, 0, 0, 8, 8, -1, 8, xb, zb, nullptr, &next);
  CHECK(n == 0);
  CHECK(next == -1);

  // 4. 负坐标: 与 grid 一致
  {
    std::vector<int64_t> expect, got;
    const int R = 32;
    const size_t total = (size_t)(2 * R) * (2 * R);  // 64x64 = 4096
    std::vector<int8_t> found(total);
    std::vector<int32_t> bxg(total), bzg(total);
    queryRegionStructuresGrid(Mineshaft, -R, -R, R, R, 0, 0, 0, 0, found.data(), bxg.data(), bzg.data(), nullptr);
    for (int x = -R; x < R; x++)
      for (int z = -R; z < R; z++) {
        int idx = (x + R) * 2 * R + (z + R);
        if (found[idx])
          expect.push_back(((int64_t)bxg[idx] << 32) | (bzg[idx] & 0xFFFFFFFFL));
      }
    int64_t next3 = -1;
    int32_t xa[4096], za[4096];
    do {
      int64_t s = next3;
      uint32_t m = querySparseStructures(Mineshaft, -R, -R, R, R, 0, 0, 0, 0, s, 4096, xa, za, nullptr, &next3);
      for (uint32_t i = 0; i < m; i++)
        got.push_back(((int64_t)xa[i] << 32) | (za[i] & 0xFFFFFFFFL));
    } while (next3 >= 0);
    CHECK(got.size() == expect.size());
    for (size_t i = 0; i < expect.size(); i++)
      CHECK(got[i] == expect[i]);
  }

  // 5. End 类型: 仅 End 维度可查; 1.18+ End_Island 仅在小岛群系 (small_end_islands)
  //    区块命中 (真实浮岛只在其中生成, 其余群系标记为虚假)
  int32_t xe[4096], ze[4096];
  setWorld(0, 1);  // DIM_END
  n = querySparseStructures(End_Island, 0, 0, 64, 64, 0, 0, 0, 0, -1, 4096, xe, ze, nullptr, &next);
  CHECK_MESSAGE(n > 0, "End_Island in End dim should be found, got ", n);
  Generator eg;
  setupGenerator(&eg, testMcEnum(), 0);
  applySeed(&eg, DIM_END, 0);
  for (uint32_t i = 0; i < n; i++)
    CHECK_MESSAGE(getBiomeAt(&eg, 16, xe[i] >> 4, 0, ze[i] >> 4) == small_end_islands,
                  "End_Island hit at (", xe[i], ", ", ze[i],
                  ") not in small_end_islands biome");
  n = querySparseStructures(End_Gateway, 0, 0, 64, 64, 0, 0, 0, 0, -1, 4096, xe, ze, nullptr, &next);
  CHECK(next == -1);  // 单轮即可扫完(命中远小于 cap)
  // 错误维度: End_Island 在主世界 → 0
  setWorld(0, 0);  // DIM_OVERWORLD
  n = querySparseStructures(End_Island, 0, 0, 64, 64, 0, 0, 0, 0, -1, 4096, xe, ze, nullptr, &next);
  CHECK(n == 0);
  CHECK(next == -1);

  // 6. 续传 + 排除矩形组合: cap=1 逐条续传, 排除 [8,24)×[8,24), 与 grid 去排除一致
  {
    const int R = 32;
    const size_t total = (size_t)R * R;
    std::vector<int8_t> found(total);
    std::vector<int32_t> bxg(total), bzg(total);
    queryRegionStructuresGrid(Mineshaft, 0, 0, R, R, 0, 0, 0, 0, found.data(), bxg.data(), bzg.data(), nullptr);
    std::vector<int64_t> expect, got;
    for (int x = 0; x < R; x++)
      for (int z = 0; z < R; z++) {
        if (x >= 8 && x < 24 && z >= 8 && z < 24)
          continue;
        int idx = x * R + z;
        if (found[idx])
          expect.push_back(((int64_t)bxg[idx] << 32) | (bzg[idx] & 0xFFFFFFFFL));
      }
    int64_t next4 = -1;
    do {
      int64_t s = next4;
      int32_t xa2, za2;
      uint32_t m = querySparseStructures(Mineshaft, 0, 0, R, R, 8, 8, 24, 24, s, 1, &xa2, &za2, nullptr, &next4);
      REQUIRE(m <= 1);
      if (m == 1)
        got.push_back(((int64_t)xa2 << 32) | (za2 & 0xFFFFFFFFL));
      if (next4 >= 0)
        REQUIRE(m == 1);
    } while (next4 >= 0);
    CHECK_MESSAGE(got.size() == expect.size(), "excl+resume: ", got.size(), " vs ", expect.size());
    for (size_t i = 0; i < expect.size(); i++)
      CHECK(got[i] == expect[i]);
  }
}

TEST_CASE("queryStrongholdsRange") {
  setupOrFail();

  int32_t x[128], z[128];
  uint32_t n = queryStrongholdsRange(0, 128, x, z);
  REQUIRE_MESSAGE(n == 128, "queryStrongholdsRange(0,128) = ", n);

  // 确定性: 两次调用结果一致
  int32_t x2[128], z2[128];
  REQUIRE(queryStrongholdsRange(0, 128, x2, z2) == 128);
  for (uint32_t i = 0; i < 128; i++) {
    CHECK(x2[i] == x[i]);
    CHECK(z2[i] == z[i]);
  }

  // 区间拆分一致性: [0,64) + [64,128) == [0,128)
  int32_t x0[64], z0[64], x1[64], z1[64];
  REQUIRE(queryStrongholdsRange(0, 64, x0, z0) == 64);
  REQUIRE(queryStrongholdsRange(64, 128, x1, z1) == 64);
  for (int i = 0; i < 64; i++) {
    CHECK(x0[i] == x[i]);
    CHECK(z0[i] == z[i]);
    CHECK(x1[i] == x[i + 64]);
    CHECK(z1[i] == z[i + 64]);
  }

  // 范围 sanity: 全部在 ~27km 内 (最外环 ~24km)
  for (uint32_t i = 0; i < 128; i++) {
    int64_t dx = x[i], dz = z[i];
    CHECK_MESSAGE(dx * dx + dz * dz < 27000LL * 27000LL,
                  "stronghold ", i, " out of range: (", x[i], ", ", z[i], ")");
  }
}

TEST_CASE("querySpawn") {
  setupOrFail();

  int32_t x = 0, z = 0;
  REQUIRE_MESSAGE(querySpawn(&x, &z) == 1, "querySpawn failed");

  // 确定性: 两次调用结果一致
  int32_t x2 = 0, z2 = 0;
  REQUIRE(querySpawn(&x2, &z2) == 1);
  CHECK(x2 == x);
  CHECK(z2 == z);

  // 与直接 cubiomes getSpawn 结果一致
  Generator g;
  setupGenerator(&g, testMcEnum(), 0);
  applySeed(&g, DIM_OVERWORLD, 0);
  Pos sp = getSpawn(&g);
  CHECK(sp.x == x);
  CHECK(sp.z == z);

  // 非主世界返回 0
  setWorld(0, -1);
  int32_t nx = 0, nz = 0;
  CHECK(querySpawn(&nx, &nz) == 0);
  setWorld(0, 0);
}

TEST_CASE("genCellImg scale=1 (generateRegion)") {
  setupOrFail();
  Img img;
  // coordinates that create non-square chunk regions (chunkW != chunkH)
  // these triggered a cubiomes buffer-overflow bug
  int badZ[] = {1, -1, 2, -2, 15, 16, 17, -15, -16, -17};
  for (int z : badZ) {
    checkGen(img, 1, 0, z);
    checkGen(img, 1, z, 0);
  }
  // random
  std::mt19937 rng(42);
  std::uniform_int_distribution<int> dist(-500000, 500000);
  for (int i = 0; i < 50; i++) {
    int wx = dist(rng);
    int wz = dist(rng);
    checkGen(img, 1, wx, wz);
  }
}

namespace {

/// 全量查询 region 矩形 [rx0,rx1)×[rz0,rz1), 返回 (x,z,variant) 命中列表
struct Hit {
  int32_t x, z, v;
};
std::vector<Hit> queryHits(int type, int rx0, int rz0, int rx1, int rz1) {
  const size_t total = (size_t)(rx1 - rx0) * (rz1 - rz0);
  std::vector<int8_t> found(total);
  std::vector<int32_t> bx(total), bz(total), vr(total);
  queryRegionStructuresGrid(type, rx0, rz0, rx1, rz1, 0, 0, 0, 0,
                            found.data(), bx.data(), bz.data(), vr.data());
  std::vector<Hit> out;
  for (int x = rx0; x < rx1; x++)
    for (int z = rz0; z < rz1; z++) {
      size_t idx = (size_t)(x - rx0) * (rz1 - rz0) + (z - rz0);
      if (found[idx])
        out.push_back({bx[idx], bz[idx], vr[idx]});
    }
  return out;
}

} // namespace

TEST_CASE("structure variants") {
  setupOrFail();
  setWorld(0, 0);

  // 1. 末地城船判定 (seed 0, 末地; 位置为实测确定值)
  setWorld(0, 1);
  {
    auto hits = queryHits(End_City, 0, 0, 40, 40);
    bool hasShip = false, hasNoShip = false;
    for (auto& h : hits) {
      bool okBits = (h.v & ~XSM_VAR_END_CITY_SHIP) == 0;
      CHECK_MESSAGE(okBits, "End_City bad variant bits: ", h.v);
      if (h.x == 80 && h.z == 3280)
        CHECK_MESSAGE(h.v == XSM_VAR_END_CITY_SHIP,
                      "expected ship at (80,3280), got ", h.v);
      if (h.x == 64 && h.z == 2304)
        CHECK_MESSAGE(h.v == 0, "expected no-ship at (64,2304), got ", h.v);
      if (h.v) hasShip = true;
      else hasNoShip = true;
    }
    bool bothShipVariants = hasShip && hasNoShip;
    CHECK_MESSAGE(bothShipVariants, "range should contain both ship variants");
  }

  // 2. 村庄类型 + 僵尸村 (seed 0, 主世界; 位置为实测确定值)
  setWorld(0, 0);
  {
    auto hits = queryHits(Village, 0, 0, 50, 50);
    std::vector<int> typeSeen(5, 0);
    bool seenZombie = false;
    for (auto& h : hits) {
      int type = h.v & XSM_VAR_VILLAGE_TYPE_MASK;
      bool okType = type >= 0 && type <= 4;
      CHECK_MESSAGE(okType, "bad village type in ", h.v);
      bool okBits = (h.v & ~(XSM_VAR_VILLAGE_TYPE_MASK | XSM_VAR_VILLAGE_ZOMBIE)) == 0;
      CHECK_MESSAGE(okBits, "bad village bits: ", h.v);
      if (h.v & XSM_VAR_VILLAGE_ZOMBIE)
        seenZombie = true;
      typeSeen[type]++;
    }
    for (int t = 0; t < 5; t++)
      CHECK_MESSAGE(typeSeen[t] > 0, "village type ", t, " not found");
    CHECK_MESSAGE(seenZombie, "no zombie village in range");
    // 确定性: 实测确定的 (x,z)->variant
    for (auto& h : hits) {
      if (h.x == 272 && h.z == 944) CHECK(h.v == 0);
      if (h.x == 3408 && h.z == 21856) CHECK(h.v == 1);
      if (h.x == 608 && h.z == 720) CHECK(h.v == 2);
      if (h.x == 16 && h.z == 2976) CHECK(h.v == 3);
      if (h.x == 128 && h.z == 19968) CHECK(h.v == 4);
      if (h.x == 7216 && h.z == 4032) CHECK(h.v == 8);
    }
  }

  // 3. 堡垒 4 类型 (seed 0, 下界)
  setWorld(0, -1);
  {
    auto hits = queryHits(Bastion, 0, 0, 50, 50);
    bool seen[4] = {false, false, false, false};
    for (auto& h : hits) {
      bool okBits = (h.v & ~XSM_VAR_BASTION_TYPE_MASK) == 0;
      CHECK_MESSAGE(okBits, "bad bastion bits: ", h.v);
      seen[h.v] = true;
    }
    for (int t = 0; t < 4; t++)
      CHECK_MESSAGE(seen[t], "bastion type ", t, " not found");
  }

  // 4. 其余变种类型: 范围内应出现非零变种
  setWorld(0, 0);
  {
    static const struct { int id; const char* name; int wantBit; } types[] = {
        {Igloo, "Igloo", XSM_VAR_IGLOO_BASEMENT},
        {Shipwreck, "Shipwreck", XSM_VAR_SHIPWRECK_BEACHED},
        {Ruined_Portal, "Ruined_Portal", XSM_VAR_PORTAL_GIANT},
        {Trial_Chambers, "Trial_Chambers", XSM_VAR_TRIAL_CHAMBERS_MASK},
    };
    for (auto& t : types) {
      auto hits = queryHits(t.id, 0, 0, 50, 50);
      bool seen = false;
      for (auto& h : hits) {
        if (t.id == Trial_Chambers) {
          bool okBits = (h.v & ~XSM_VAR_TRIAL_CHAMBERS_MASK) == 0;
          CHECK_MESSAGE(okBits, "bad trial chamber bits: ", h.v);
          if (h.v != 0) seen = true;
        } else {
          // 单码类型 (Igloo/Shipwreck/Ruined_Portal): 只能是 0 或 wantBit
          bool okBits = (h.v & ~t.wantBit) == 0;
          CHECK_MESSAGE(okBits, "bad ", t.name, " variant bits: ", h.v);
          if (h.v == t.wantBit) seen = true;
        }
      }
      CHECK_MESSAGE(seen, t.name, " nonzero variant not found");
    }
  }

  // 5. 稀疏查询 (Geode) 变种: 与 grid 全量一致
  {
    auto gridHits = queryHits(Geode, 0, 0, 64, 64);
    std::vector<int64_t> gv, sv;
    for (auto& h : gridHits)
      gv.push_back((int64_t)h.v);
    int64_t next = -1;
    int32_t xb[4096], zb[4096], vr[4096];
    do {
      int64_t s = next;
      uint32_t n = querySparseStructures(Geode, 0, 0, 64, 64, 0, 0, 0, 0, s,
                                         4096, xb, zb, vr, &next);
      for (uint32_t i = 0; i < n; i++)
        sv.push_back(vr[i]);
    } while (next >= 0);
    CHECK(sv.size() == gv.size());
    bool seenCracked = false;
    for (size_t i = 0; i < sv.size() && i < gv.size(); i++) {
      CHECK(sv[i] == gv[i]);
      if (sv[i]) seenCracked = true;
    }
    CHECK_MESSAGE(seenCracked, "no cracked geode found");
  }

  // 6. 确定性: 相同查询两次结果一致
  setWorld(0, 1);
  {
    auto a = queryHits(End_City, 0, 0, 40, 40);
    auto b = queryHits(End_City, 0, 0, 40, 40);
    CHECK(a.size() == b.size());
    for (size_t i = 0; i < a.size() && i < b.size(); i++) {
      CHECK(a[i].x == b[i].x);
      CHECK(a[i].z == b[i].z);
      CHECK(a[i].v == b[i].v);
    }
  }
}

TEST_CASE("shipwreck beached variant must match biome") {
  setupOrFail();
  // 搁浅与否由锚点群系决定: 非海洋 → beached, 海洋 → 普通。
  // 回归: 旧实现用模板序号 start<11 判搁浅, 约 55% 海洋沉船被误标。
  // 此处独立建一份 TerrainNoise, 复刻 xsmStructureBiome 的 1.18+ 采样
  // (getBiomeAt g,0, chunkX*4+2, 319>>2, chunkZ*4+2) 逐点核对。
  if (testMcEnum() <= MC_1_17)
    return;  // pre-1.18 走 entry 层采样路径, 测试不复刻 (见 render.cpp)

  TerrainNoise tn{};  // 零初始化 (与 render.cpp 一致, 指针/spline 状态依赖零值)
  setupTerrainNoise(&tn, testMcEnum(), 0);
  initTerrainNoise(&tn, 0, 0);

  auto hits = queryHits(Shipwreck, 0, 0, 64, 64);
  REQUIRE_MESSAGE(hits.size() > 0, "no shipwreck found in region range");
  int beachedCount = 0, oceanCount = 0;
  for (auto& h : hits) {
    const int biomeID = getBiomeAt(&tn.g, 0, (h.x >> 4) * 4 + 2, 319 >> 2,
                                   (h.z >> 4) * 4 + 2);
    const bool beached = biomeID >= 0 && !isOceanic(biomeID);
    CHECK_MESSAGE((h.v == XSM_VAR_SHIPWRECK_BEACHED) == beached,
                  "shipwreck at (", h.x, ",", h.z, ") variant=", h.v,
                  " but biome=", biomeID);
    if (beached)
      beachedCount++;
    else
      oceanCount++;
  }
  CHECK_MESSAGE(beachedCount > 0, "no beached shipwreck seen (sampling broken?)");
  CHECK_MESSAGE(oceanCount > 0, "no ocean shipwreck seen");
}

TEST_CASE("xsmQueryStructureLoot: desert pyramid deterministic loot") {
  setupOrFail();
  setWorld(0, 0);

  // 找一个沙漠神殿生成点 (64×64 region 网格)
  static const uint32_t GRID = 64 * 64;
  std::vector<int8_t> found(GRID);
  std::vector<int32_t> bx(GRID), bz(GRID);
  uint32_t n = queryRegionStructuresGrid(Desert_Pyramid, 0, 0, 64, 64,
                                         0, 0, 0, 0, found.data(), bx.data(), bz.data(), nullptr);
  REQUIRE_MESSAGE(n > 0, "no desert pyramid found in region range");

  int32_t px = -1, pz = -1;
  for (uint32_t i = 0; i < GRID; i++) {
    if (found[i]) {
      px = bx[i];
      pz = bz[i];
      break;
    }
  }
  REQUIRE_MESSAGE(px != -1, "no desert pyramid hit");

  std::vector<int32_t> a, b;
  int32_t writtenA = 0, chestA = 0, writtenB = 0, chestB = 0;
  int32_t cap = 4096;
  std::vector<char> names(64 * 16), tables(64 * 16);

  a.resize(cap);
  int32_t rc = xsmQueryStructureLoot(Desert_Pyramid, px, pz, cap, a.data(),
                                     &writtenA, &chestA, names.data(), tables.data());
  REQUIRE_MESSAGE(rc == 0, "xsmQueryStructureLoot rc = ", rc);
  CHECK_MESSAGE(chestA == 4, "desert pyramid should have 4 chests, got ", chestA);
  CHECK_MESSAGE(writtenA > 0, "loot buffer empty");
  CHECK_MESSAGE(names[0] != '\0', "piece name should be written");
  CHECK_MESSAGE(tables[0] != '\0', "loot table should be written");
  // cubiomes 新版战利品表名带容器前缀（chests/…），C API 原样透出，
  // 由 Java 显示层剥离前缀（ChestLootWidget）。
  CHECK_MESSAGE(strcmp(tables.data(), "chests/desert_pyramid") == 0,
                "loot table should be chests/desert_pyramid, got ", tables.data());

  b.resize(cap);
  rc = xsmQueryStructureLoot(Desert_Pyramid, px, pz, cap, b.data(),
                             &writtenB, &chestB, names.data(), tables.data());
  REQUIRE(rc == 0);
  CHECK(chestB == chestA);
  CHECK(writtenB == writtenA);
  CHECK(a == b);  // 确定性

  // 解析第一口箱子: 头部 [x, z, seedLo, seedHi, itemCount]
  CHECK(writtenA >= 5);
  CHECK(a[4] >= 0);
  if (a[4] > 0) {
    // 第一件物品: [globalItemId, count, enchantmentCount, ...]
    CHECK(a[5] > 0);
  }

  // 无效结构返回 -2
  int32_t writtenX = 0, chestX = 0;
  rc = xsmQueryStructureLoot(Swamp_Hut, px, pz, cap, a.data(), &writtenX, &chestX,
                             names.data(), tables.data());
  CHECK_MESSAGE(rc == -2, "unsupported structure should return -2, got ", rc);
}

TEST_CASE("xsmItemName/xsmEnchantmentName") {
  setupOrFail();
  char buf[64];
  CHECK_MESSAGE(xsmItemName(0, buf, sizeof(buf)), "xsmItemName(0) failed");
  INFO("item 0 = ", buf);
  CHECK_MESSAGE(xsmEnchantmentName(1, buf, sizeof(buf)), "xsmEnchantmentName(1) failed");
  INFO("enchant 1 = ", buf);
}

// ===== 数据包自定义结构 (路线 A) =====

namespace {

// 单 region 查询: queryRegionStructuresGrid(type, rx..rx+1, rz..rz+1)
struct SingleHit {
  int8_t found;
  int32_t bx, bz, variant;
  SingleHit(int type, int32_t rx, int32_t rz)
      : found(0), bx(0), bz(0), variant(0) {
    queryRegionStructuresGrid(type, rx, rz, rx + 1, rz + 1, 0, 0, 0, 0,
                              &found, &bx, &bz, &variant);
  }
};

// 独立参考: 按 vanilla 规格手抄的加权掷骰 (WorldgenRandom.setLargeFeatureSeed
// + WeightedRandom), 与实现互为对拍
static int refPickStructure(int64_t weights[], int n, uint64_t worldSeed,
                            int32_t chunkX, int32_t chunkZ) {
  uint64_t rng;
  setSeed(&rng, worldSeed);
  const uint64_t a = nextLong(&rng);
  const uint64_t b = nextLong(&rng);
  setSeed(&rng, (uint64_t)((int64_t)chunkX * (int64_t)a) ^
                (uint64_t)((int64_t)chunkZ * (int64_t)b) ^ worldSeed);
  int64_t total = 0;
  for (int i = 0; i < n; i++) total += weights[i];
  int64_t w = nextInt(&rng, (int)total);
  for (int i = 0; i < n; i++) {
    w -= weights[i];
    if (w < 0) return i;
  }
  return n - 1;
}

}  // namespace

TEST_CASE("xsmSetCustomStructures: validation") {
  setupOrFail();
  const int32_t oneSet[9] = {10387312, 34, 8, 0, 0, 0, 1, 1065353216, 0};
  const int32_t oneEnt[2] = {100, 1};
  CHECK(xsmSetCustomStructures(oneSet, 1, oneEnt, 1));
  CHECK(xsmSetCustomStructures(nullptr, 0, nullptr, 0));  // 清除

  CHECK(!xsmSetCustomStructures(nullptr, -1, nullptr, 0));       // nSets < 0
  CHECK(!xsmSetCustomStructures(oneSet, 1, nullptr, 0));         // entries NULL

  const int32_t idLow[2] = {99, 1}, idHigh[2] = {1000, 1}, w0[2] = {100, 0};
  CHECK(!xsmSetCustomStructures(oneSet, 1, idLow, 1));           // id < 100
  CHECK(!xsmSetCustomStructures(oneSet, 1, idHigh, 1));          // id >= 1000
  CHECK(!xsmSetCustomStructures(oneSet, 1, w0, 1));              // weight < 1

  const int32_t sepEq[9] = {0, 4, 4, 0, 0, 0, 1, 1065353216, 0};
  const int32_t noSpace[9] = {0, 0, 0, 0, 0, 0, 1, 1065353216, 0};
  const int32_t badDim[9] = {0, 4, 2, 0, 7, 0, 1, 1065353216, 0};
  const int32_t badSpread[9] = {0, 4, 2, 5, 0, 0, 1, 1065353216, 0};
  CHECK(!xsmSetCustomStructures(sepEq, 1, oneEnt, 1));           // sep >= spacing
  CHECK(!xsmSetCustomStructures(noSpace, 1, oneEnt, 1));         // spacing < 1
  CHECK(!xsmSetCustomStructures(badDim, 1, oneEnt, 1));          // dim 非法
  CHECK(!xsmSetCustomStructures(badSpread, 1, oneEnt, 1));       // spread 非法

  // 分组不连续: 第二组 first 应为 1
  const int32_t gapSets[18] = {0, 4, 2, 0, 0, 0, 1, 1065353216, 0, 0, 6, 3, 0, 0, 0, 1, 1065353216, 0};
  const int32_t twoEnt[4] = {100, 1, 101, 1};
  CHECK(!xsmSetCustomStructures(gapSets, 2, twoEnt, 2));
  // 条目未全部被分组覆盖
  const int32_t halfSets[9] = {0, 4, 2, 0, 0, 0, 1, 1065353216, 0};
  CHECK(!xsmSetCustomStructures(halfSets, 1, twoEnt, 2));
  // id 重复
  const int32_t dupEnt[4] = {100, 1, 100, 2};
  const int32_t okTwo[18] = {0, 4, 2, 0, 0, 0, 2, 1065353216, 0, 0, 6, 3, 0, 0, 2, 1, 1065353216, 0};
  const int32_t threeEnt[6] = {100, 1, 101, 1, 102, 1};
  CHECK(!xsmSetCustomStructures(okTwo, 2, dupEnt, 2));

  // 合法两组
  CHECK(xsmSetCustomStructures(okTwo, 2, threeEnt, 3));
  CHECK(xsmSetCustomStructures(nullptr, 0, nullptr, 0));  // 收尾清除
}

TEST_CASE("custom grid == cubiomes getFeaturePos (linear)") {
  setupOrFail();
  // 以当前版本 Village 实际配置构造等价自定义集 (salt/spacing/separation)
  StructureConfig vc;
  REQUIRE(getStructureConfig(Village, testMcEnum(), &vc));
  const int32_t sets[9] = {vc.salt, vc.regionSize,
                           (int32_t)vc.regionSize - vc.chunkRange, 0,
                           vc.dim, 0, 1, 1065353216, 0};
  const int32_t ent[2] = {100, 1};
  REQUIRE(xsmSetCustomStructures(sets, 1, ent, 1));

  const uint64_t seed = 0x123456789ABCDEFULL;
  REQUIRE(setWorld(seed, 0));

  int mismatches = 0, hits = 0;
  for (int rx = -5; rx <= 5; rx++) {
    for (int rz = -5; rz <= 5; rz++) {
      const Pos ref = getFeaturePos(vc, seed, rx, rz);
      const SingleHit h(100, rx, rz);
      CHECK_MESSAGE(h.found == 1, "region ", rx, ",", rz, " not found");
      if (h.found) {
        hits++;
        if (h.bx != ref.x || h.bz != ref.z) mismatches++;
      }
    }
  }
  CHECK(hits == 121);
  CHECK(mismatches == 0);
  xsmSetCustomStructures(nullptr, 0, nullptr, 0);
}

TEST_CASE("custom grid == cubiomes getLargeStructurePos (triangular)") {
  setupOrFail();
  StructureConfig mc;
  REQUIRE(getStructureConfig(Monument, testMcEnum(), &mc));
  const int32_t sets[9] = {mc.salt, mc.regionSize,
                           (int32_t)mc.regionSize - mc.chunkRange, 1,
                           mc.dim, 0, 1, 1065353216, 0};
  const int32_t ent[2] = {100, 1};
  REQUIRE(xsmSetCustomStructures(sets, 1, ent, 1));

  const uint64_t seed = 0xDEADBEEFCAFEULL;
  REQUIRE(setWorld(seed, 0));

  int mismatches = 0, hits = 0;
  for (int rx = -4; rx <= 4; rx++) {
    for (int rz = -4; rz <= 4; rz++) {
      const Pos ref = getLargeStructurePos(mc, seed, rx, rz);
      const SingleHit h(100, rx, rz);
      CHECK_MESSAGE(h.found == 1, "region ", rx, ",", rz, " not found");
      if (h.found) {
        hits++;
        if (h.bx != ref.x || h.bz != ref.z) mismatches++;
      }
    }
  }
  CHECK(hits == 81);
  CHECK(mismatches == 0);
  xsmSetCustomStructures(nullptr, 0, nullptr, 0);
}

TEST_CASE("custom multi-entry selection") {
  setupOrFail();
  // 3 结构等权集合 (salt=2358902, spacing=27, separation=15 — Terralith regular 同款参数)
  const int32_t sets[9] = {2358902, 27, 15, 0, 0, 0, 3, 1065353216, 0};
  const int32_t ent[6] = {100, 1, 101, 1, 102, 1};
  REQUIRE(xsmSetCustomStructures(sets, 1, ent, 1 * 3));

  const uint64_t seed = 424242;
  REQUIRE(setWorld(seed, 0));

  // 1. 每个位置恰有一个赢家: 各 id 的 found 之和 == region 数
  // 2. 命中位置与掷骰参考一致 (chunk 对齐 refPickStructure)
  int count[3] = {0, 0, 0};
  for (int rx = -10; rx < 10; rx++) {
    for (int rz = -10; rz < 10; rz++) {
      int foundSum = 0;
      int64_t weights[3] = {1, 1, 1};
      for (int e = 0; e < 3; e++) {
        const SingleHit h(100 + e, rx, rz);
        foundSum += h.found;
        if (h.found) {
          count[e]++;
          // 独立参考: 手抄 vanilla 掷骰
          const int pick = refPickStructure(weights, 3, seed, h.bx >> 4,
                                            h.bz >> 4);
          CHECK_MESSAGE(pick == e, "selection mismatch at region ", rx, ",",
                        rz, " impl=", e, " ref=", pick);
        }
      }
      CHECK_MESSAGE(foundSum == 1, "region ", rx, ",", rz,
                    " should have exactly 1 winner, got ", foundSum);
    }
  }
  // 等权 -> 分布大致均匀 (400 regions, ~133 each; 宽松边界)
  for (int e = 0; e < 3; e++)
    CHECK_MESSAGE(count[e] > 80, "entry ", e, " picked only ", count[e],
                  " times");

  // 3. 确定性: 同 region 重复查询结果一致
  const SingleHit a(100, 3, 3);
  const SingleHit b(100, 3, 3);
  CHECK(a.found == b.found);
  CHECK(a.bx == b.bx);
  CHECK(a.bz == b.bz);

  // 4. xsmGetStructureConfig 自定义支持
  int32_t salt, rs, cr, dim;
  float rarity;
  CHECK(xsmGetStructureConfig(101, &salt, &rs, &cr, &dim, &rarity));
  CHECK(salt == 2358902);
  CHECK(rs == 27);
  CHECK(cr == 12);  // spacing - separation
  CHECK(dim == 0);

  // 5. 未注入的 id: 查询返回 0, config 失败
  int8_t f9 = 0; int32_t x9 = 0, z9 = 0;
  CHECK(queryRegionStructuresGrid(999, 0, 0, 1, 1, 0, 0, 0, 0,
                                  &f9, &x9, &z9, nullptr) == 0);
  CHECK(!xsmGetStructureConfig(999, &salt, &rs, &cr, &dim, &rarity));
  xsmSetCustomStructures(nullptr, 0, nullptr, 0);
}

TEST_CASE("custom structures: dim filter + clear") {
  setupOrFail();
  // 下界集合, 主世界查询应返回 0
  const int32_t sets[9] = {12345, 20, 8, 0, DIM_NETHER, 0, 1, 1065353216, 0};
  const int32_t ent[2] = {100, 1};
  int8_t found[4];
  int32_t bx[4], bz[4];
  REQUIRE(xsmSetCustomStructures(sets, 1, ent, 1));
  const uint64_t seed = 777;
  REQUIRE(setWorld(seed, 0));  // 主世界
  uint32_t n = queryRegionStructuresGrid(100, 0, 0, 2, 2, 0, 0, 0, 0,
                                         found, bx, bz, nullptr);
  CHECK(n == 0);

  // 下界查询命中
  REQUIRE(setWorld(seed, DIM_NETHER));
  n = queryRegionStructuresGrid(100, 0, 0, 2, 2, 0, 0, 0, 0,
                                found, bx, bz, nullptr);
  CHECK(n == 4);

  // 清除后查询返回 0
  REQUIRE(xsmSetCustomStructures(nullptr, 0, nullptr, 0));
  REQUIRE(setWorld(seed, DIM_NETHER));
  n = queryRegionStructuresGrid(100, 0, 0, 2, 2, 0, 0, 0, 0,
                                found, bx, bz, nullptr);
  CHECK(n == 0);
}

TEST_CASE("xsmSetCustomStructures: frequency/method validation") {
  setupOrFail();
  const int32_t ent[2] = {100, 1};
  const int32_t ok[9] = {0, 4, 2, 0, 0, 0, 1, 1065353216, 0};
  CHECK(xsmSetCustomStructures(ok, 1, ent, 1));
  CHECK(xsmSetCustomStructures(nullptr, 0, nullptr, 0));

  // frequency <= 0 / > 1 / NaN 位型拒绝
  const int32_t fZero[9] = {0, 4, 2, 0, 0, 0, 1, 0, 0};
  const int32_t fNeg[9] = {0, 4, 2, 0, 0, 0, 1, (int32_t)0xBF800000u, 0};  // -1.0f
  const int32_t fBig[9] = {0, 4, 2, 0, 0, 0, 1, 0x3FC00000, 0};  // 1.5f
  const int32_t fNaN[9] = {0, 4, 2, 0, 0, 0, 1, 0x7FC00000, 0};
  CHECK(!xsmSetCustomStructures(fZero, 1, ent, 1));
  CHECK(!xsmSetCustomStructures(fNeg, 1, ent, 1));
  CHECK(!xsmSetCustomStructures(fBig, 1, ent, 1));
  CHECK(!xsmSetCustomStructures(fNaN, 1, ent, 1));

  // freqMethod 越界拒绝 (0..3 合法)
  const int32_t m4[9] = {0, 4, 2, 0, 0, 0, 1, 1065353216, 4};
  const int32_t mNeg[9] = {0, 4, 2, 0, 0, 0, 1, 1065353216, -1};
  CHECK(!xsmSetCustomStructures(m4, 1, ent, 1));
  CHECK(!xsmSetCustomStructures(mNeg, 1, ent, 1));
}

TEST_CASE("custom grid: frequency gate wiring (legacy_type_3)") {
  setupOrFail();
  // freq=0.25, legacy_type_3: bound=(int)(1/0.25)=4, 期望命中 = (v ^ seed) 流
  // setSeed → skipNextN(1) → nextInt(4)==0 (与 gate 同公式, 验证接线/坐标正确)
  const float freq = 0.25f;
  const int32_t freqBits = 0x3E800000;  // 0.25f
  const int32_t salt = 593751784, spacing = 1, separation = 0;
  const int32_t sets[9] = {salt, spacing, separation, 0, 0, 0, 1, freqBits, 3};
  const int32_t ent[2] = {100, 1};
  REQUIRE(xsmSetCustomStructures(sets, 1, ent, 1));
  const uint64_t seed = 0x123456789ABCDEFULL;
  REQUIRE(setWorld(seed, 0));

  // 独立复算 6x6 区域内每个 chunk 的期望
  int mismatch = 0, hits = 0;
  for (int32_t x = 0; x < 48; x++) {
    for (int32_t z = 0; z < 48; z++) {
      int8_t f[1];
      int32_t bx[1], bz[1];
      uint32_t n = queryRegionStructuresGrid(100, x, z, x + 1, z + 1, 0, 0, 0, 0,
                                             f, bx, bz, nullptr);
      // 期望: spacing=1, sep=0 → 候选 chunk 即 (x, z); 门用候选 chunk 坐标
      uint64_t rng;
      const int32_t v = (x >> 4) ^ ((z >> 4) << 4);
      setSeed(&rng, (uint64_t)(int64_t)v ^ seed);
      skipNextN(&rng, 1);
      const bool expectPass = nextInt(&rng, 4) == 0;
      CHECK(n == (expectPass ? 1u : 0u));
      if (n != (expectPass ? 1u : 0u)) mismatch++;
      if (n) {
        hits++;
        CHECK(bx[0] == x * 16);
        CHECK(bz[0] == z * 16);
      }
    }
  }
  CHECK(mismatch == 0);
  CHECK(hits > 0);   // 0.25 频率下 36 chunk 必有命中
  xsmSetCustomStructures(nullptr, 0, nullptr, 0);
}

TEST_CASE("custom grid: frequency gate x multi-entry selection") {
  setupOrFail();
  // 3 等权条目 + freq=0.25 legacy_type_3 + spacing=1/sep=0 (候选 chunk = region 格坐标)
  // 验证: gate 与加权掷骰 RNG 相互独立 — gate 过的 region 恰 1 赢家且与 refPickStructure
  // 一致; gate 不过的 region 全部 id 均无命中
  const float freq = 0.25f;
  const int32_t freqBits = 0x3E800000;
  const int32_t sets[9] = {593751784, 1, 0, 0, 0, 0, 3, freqBits, 3};
  const int32_t ent[6] = {100, 1, 101, 1, 102, 1};
  REQUIRE(xsmSetCustomStructures(sets, 1, ent, 3));
  const uint64_t seed = 0xDEADBEEFCAFEULL;
  REQUIRE(setWorld(seed, 0));

  int hits = 0, picked[3] = {0, 0, 0};
  for (int32_t x = 0; x < 32; x++) {
    for (int32_t z = 0; z < 32; z++) {
      // 独立复算 gate (同 wiring 测试公式)
      uint64_t rng;
      const int32_t v = (x >> 4) ^ ((z >> 4) << 4);
      setSeed(&rng, (uint64_t)(int64_t)v ^ seed);
      skipNextN(&rng, 1);
      const bool expectPass = nextInt(&rng, 4) == 0;

      int foundSum = 0;
      for (int e = 0; e < 3; e++) {
        const SingleHit h(100 + e, x, z);
        foundSum += h.found;
        if (h.found) {
          picked[e]++;
          const int64_t weights[3] = {1, 1, 1};
          const int pick = refPickStructure((int64_t *)weights, 3, seed, x, z);
          CHECK_MESSAGE(pick == e, "winner mismatch at ", x, ",", z,
                        " impl=", e, " ref=", pick);
          CHECK(h.bx == x * 16);
          CHECK(h.bz == z * 16);
        }
      }
      if (expectPass) {
        CHECK_MESSAGE(foundSum == 1, "gate-pass region ", x, ",", z,
                      " should have exactly 1 winner, got ", foundSum);
        if (foundSum == 1) hits++;
      } else {
        CHECK_MESSAGE(foundSum == 0, "gate-fail region ", x, ",", z,
                      " must have no hit, got ", foundSum);
      }
    }
  }
  CHECK(hits > 0);
  // gate 通过的 chunk 内掷骰 3 选 1, 全 3 条目都应出现过 (宽松)
  CHECK(picked[0] > 0);
  CHECK(picked[1] > 0);
  CHECK(picked[2] > 0);
  xsmSetCustomStructures(nullptr, 0, nullptr, 0);
}

TEST_CASE("custom structures: end dim filter") {
  setupOrFail();
  const int32_t sets[9] = {777001, 20, 8, 0, DIM_END, 0, 1, 1065353216, 0};
  const int32_t ent[2] = {100, 1};
  REQUIRE(xsmSetCustomStructures(sets, 1, ent, 1));
  const uint64_t seed = 4242;
  int8_t found[4];
  int32_t bx[4], bz[4];

  // 主世界 / 下界查询: 0
  REQUIRE(setWorld(seed, DIM_OVERWORLD));
  CHECK(queryRegionStructuresGrid(100, 0, 0, 2, 2, 0, 0, 0, 0,
                                  found, bx, bz, nullptr) == 0);
  REQUIRE(setWorld(seed, DIM_NETHER));
  CHECK(queryRegionStructuresGrid(100, 0, 0, 2, 2, 0, 0, 0, 0,
                                  found, bx, bz, nullptr) == 0);

  // End 查询命中
  REQUIRE(setWorld(seed, DIM_END));
  CHECK(queryRegionStructuresGrid(100, 0, 0, 2, 2, 0, 0, 0, 0,
                                  found, bx, bz, nullptr) == 4);
  xsmSetCustomStructures(nullptr, 0, nullptr, 0);
}
