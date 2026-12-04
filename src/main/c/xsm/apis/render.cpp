#include "render.h"

#include <stdlib.h>
#include <string.h>

#if DEBUG_TIMINGS
#include <atomic>
#include <chrono>
#endif
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../utils/mutex.h"

#include "../../cubiomes/generator.h"
#include "../../cubiomes/terrainnoise.h"
#include "../../cubiomes/util.h"
#include "../../cubiomes/finders.h"
#include "../../cubiomes/biomenoise.h"
#include "../../cubiomes/features/end_city.h"
extern "C" {
#include "../../cubiomes/loot/items.h"
#include "../../cubiomes/loot/loot_table_context.h"
#include "../../cubiomes/loot/loot_tables.h"
#include "../../cubiomes/loot/loot_functions.h"
}

namespace {
static const std::unordered_map<std::string, MCVersion> mcVersionMap = {
    {"b1.7", MC_B1_7},       {"b1.7.2", MC_B1_7},   {"b1.7.3", MC_B1_7},
    {"b1.8", MC_B1_8},       {"b1.8.1", MC_B1_8},   {"1.0", MC_1_0},
    {"1.1", MC_1_1},         {"1.2", MC_1_2_5},     {"1.2.1", MC_1_2_5},
    {"1.2.2", MC_1_2_5},     {"1.2.3", MC_1_2_5},   {"1.2.4", MC_1_2_5},
    {"1.2.5", MC_1_2_5},     {"1.3", MC_1_3_2},     {"1.3.1", MC_1_3_2},
    {"1.3.2", MC_1_3_2},     {"1.4", MC_1_4_7},     {"1.4.2", MC_1_4_7},
    {"1.4.4", MC_1_4_7},     {"1.4.5", MC_1_4_7},   {"1.4.6", MC_1_4_7},
    {"1.4.7", MC_1_4_7},     {"1.5", MC_1_5_2},     {"1.5.1", MC_1_5_2},
    {"1.5.2", MC_1_5_2},     {"1.6", MC_1_6_4},     {"1.6.1", MC_1_6_4},
    {"1.6.2", MC_1_6_4},     {"1.6.4", MC_1_6_4},   {"1.7", MC_1_7_10},
    {"1.7.2", MC_1_7_10},    {"1.7.3", MC_1_7_10},  {"1.7.4", MC_1_7_10},
    {"1.7.5", MC_1_7_10},    {"1.7.6", MC_1_7_10},  {"1.7.7", MC_1_7_10},
    {"1.7.8", MC_1_7_10},    {"1.7.9", MC_1_7_10},  {"1.7.10", MC_1_7_10},
    {"1.8", MC_1_8_9},       {"1.8.1", MC_1_8_9},   {"1.8.2", MC_1_8_9},
    {"1.8.3", MC_1_8_9},     {"1.8.4", MC_1_8_9},   {"1.8.5", MC_1_8_9},
    {"1.8.6", MC_1_8_9},     {"1.8.7", MC_1_8_9},   {"1.8.8", MC_1_8_9},
    {"1.8.9", MC_1_8_9},     {"1.9", MC_1_9_4},     {"1.9.1", MC_1_9_4},
    {"1.9.2", MC_1_9_4},     {"1.9.3", MC_1_9_4},   {"1.9.4", MC_1_9_4},
    {"1.10", MC_1_10_2},     {"1.10.1", MC_1_10_2}, {"1.10.2", MC_1_10_2},
    {"1.11", MC_1_11_2},     {"1.11.1", MC_1_11_2}, {"1.11.2", MC_1_11_2},
    {"1.12", MC_1_12_2},     {"1.12.1", MC_1_12_2}, {"1.12.2", MC_1_12_2},
    {"1.13", MC_1_13_2},     {"1.13.1", MC_1_13_2}, {"1.13.2", MC_1_13_2},
    {"1.14", MC_1_14_4},     {"1.14.1", MC_1_14_4}, {"1.14.2", MC_1_14_4},
    {"1.14.3", MC_1_14_4},   {"1.14.4", MC_1_14_4}, {"1.15", MC_1_15_2},
    {"1.15.1", MC_1_15_2},   {"1.15.2", MC_1_15_2}, {"1.16", MC_1_16_1},
    {"1.16.1", MC_1_16_1},   {"1.16.2", MC_1_16_1}, {"1.16.3", MC_1_16_1},
    {"1.16.4", MC_1_16_1},   {"1.16.5", MC_1_16_5}, {"1.17", MC_1_17_1},
    {"1.17.1", MC_1_17_1},   {"1.18", MC_1_18_2},   {"1.18.1", MC_1_18_2},
    {"1.18.2", MC_1_18_2},   {"1.19", MC_1_19_2},   {"1.19.1", MC_1_19_2},
    {"1.19.2", MC_1_19_2},   {"1.19.3", MC_1_19_2}, {"1.19.4", MC_1_19_4},
    {"1.20", MC_1_20_6},     {"1.20.1", MC_1_20_6}, {"1.20.2", MC_1_20_6},
    {"1.20.3", MC_1_20_6},   {"1.20.4", MC_1_20_6}, {"1.20.5", MC_1_20_6},
    {"1.20.6", MC_1_20_6},   {"1.21", MC_1_21_1},   {"1.21.1", MC_1_21_1},
    {"1.21.2", MC_1_21_1},   {"1.21.3", MC_1_21_3}, {"1.21.4", MC_1_21_4},
    {"1.21.5", MC_1_21_5},   {"1.21.6", MC_1_21_5}, {"1.21.7", MC_1_21_5},
    {"1.21.8", MC_1_21_5},   {"1.21.9", MC_1_21_9}, {"1.21.10", MC_1_21_9},
    {"1.21.11", MC_1_21_11}, {"26.1", MC_26_1},     {"26.1.1", MC_26_1},
    {"26.1.2", MC_26_1},     {"26.2", MC_26_2},     {"26.3", MC_26_3}};

    static constexpr const size_t MAX_BIOMES = 256;

xsm::mutex setting_mtx;

/// 生物群系颜色表
/// key为BiomeID，value为颜色值(RGB)
unsigned char biomeColorTable[MAX_BIOMES][3];
bool bct_set = false;  ///< 是否已经设置生物群系颜色表

bool biomeColorDisabled[MAX_BIOMES]={};
unsigned char biomeColorTableMask[MAX_BIOMES][3];

/// 生成器实例（TerrainNoise 内嵌 Generator g 作为第一成员，&tn.g 即为 Generator*）
TerrainNoise tn{};
/// 末地表面噪声（isViableEndCityTerrain 的必需前置，见 setWorld）
SurfaceNoise endSn{};
bool gen_setGameVersion = false;  ///< 是否已经设置游戏版本
bool gen_setWorld = false;        ///< 是否已经设置世界信息

// ===== 数据包自定义结构 (见 render.h XSM_CUSTOM_STRUCT_*) =====

/// int32 位型 ↔ float 位型 (注入契约以 int 数组承载 float frequency)
static inline float bitCastFloat(int32_t bits) {
  float f;
  static_assert(sizeof(f) == sizeof(bits), "float/int32 size mismatch");
  memcpy(&f, &bits, sizeof(f));
  return f;
}

/// 一个 structure_set (random_spread)
struct CustomSetInfo {
  int32_t salt;
  int32_t spacing;       ///< 网格周期 (= StructureConfig.regionSize)
  int32_t separation;
  int32_t spread;        ///< 0=linear 1=triangular
  int32_t dim;           ///< cubiomes 维度约定: 0=主世界 -1=下界 1=末地
  int32_t first;         ///< entries 起始索引
  int32_t count;         ///< entries 数量
  float frequency;       ///< frequency&lt;1 时启用频率门 (vanilla frequency 字段)
  int32_t freqMethod;    ///< FrequencyReductionMethod 序数: 0=default 1=legacy_type_1 2=legacy_type_2 3=legacy_type_3
  int64_t totalWeight;
};

/// vanilla StructurePlacement.applyAdditionalChunkRestrictions (frequency < 1):
/// 语义按 MC 26.x 字节码锁定 —— shouldGenerate(seed, salt, x, z, frequency)。
/// @param x/z 候选 chunk 坐标 (网格掷出的那个 chunk)
static inline bool customFrequencyPass(uint64_t seed, int32_t salt, int32_t x,
                                       int32_t z, float freq, int32_t method) {
  uint64_t rng;
  switch (method) {
    case 0:  // DEFAULT: setLargeFeatureWithSalt(seed, salt, x, z); nextFloat < freq
      // 注意 vanilla 26.x 实参顺序: salt 落在乘 341873128712 槽、z 落在纯加数槽
      setSeed(&rng, (uint64_t)(int64_t)salt * 341873128712ULL +
                        (uint64_t)(int64_t)x * 132897987541ULL +
                        seed + (uint64_t)(int64_t)z);
      return nextFloat(&rng) < freq;
    case 1: {  // LEGACY_TYPE_1: setLargeFeatureSeed(seed, x, z); nextDouble < freq
      setSeed(&rng, seed);
      const uint64_t a = nextLong(&rng);
      const uint64_t b = nextLong(&rng);
      setSeed(&rng, (uint64_t)(int64_t)x * a ^ (uint64_t)(int64_t)z * b ^ seed);
      return nextDouble(&rng) < (double)freq;
    }
    case 2:  // LEGACY_TYPE_2: setLargeFeatureWithSalt(seed, x, z, 10387320); nextFloat < freq
      setSeed(&rng, (uint64_t)(int64_t)x * 341873128712ULL +
                        (uint64_t)(int64_t)z * 132897987541ULL +
                        seed + 10387320u);
      return nextFloat(&rng) < freq;
    default: {  // LEGACY_TYPE_3 (pillager_outpost 式): setSeed((int)((x>>4) ^ ((z>>4)<<4)) ^ seed);
                // 丢弃一次 nextInt(); nextInt((int)(1/freq)) == 0
      const int32_t v = (x >> 4) ^ ((z >> 4) << 4);
      setSeed(&rng, (uint64_t)(int64_t)v ^ seed);
      skipNextN(&rng, 1);
      // Java (int)(1.0f/freq) 截断 + 溢出饱和语义 (freq 极小时 1/f 可能超 int 范围)
      const float inv = 1.0f / freq;
      const int bound = (inv >= 1.0f && inv < 2147483648.0f) ? (int)inv : INT32_MAX;
      return nextInt(&rng, bound) == 0;
    }
  }
}
/// structure_set 中的一个被选结构
struct CustomEntryInfo {
  int32_t id;
  int32_t weight;
  int32_t setIdx;
};
/// 已注入的自定义结构表 (不可变, 由 xsmSetCustomStructures 整体替换)
struct CustomStructTable {
  std::vector<CustomSetInfo> sets;
  std::vector<CustomEntryInfo> entries;
  /// id - XSM_CUSTOM_STRUCT_MIN_ID -> entry 索引 (-1 = 无)
  std::vector<int32_t> idToEntry;
};
/// 当前表; 写由 setting_mtx 保护, 读侧在查询入口持锁拷贝 shared_ptr
std::shared_ptr<const CustomStructTable> customTable;

/// random_spread 偏移 (vanilla RandomSpreadStructurePlacement.evaluateSpread)
static inline int customEvaluateSpread(uint64_t* rng, int maxOffset,
                                       int spread) {
  if (spread == 0) return nextInt(rng, maxOffset);
  // triangular: (nextInt(n) + nextInt(n)) / 2, 非负除 2 == 右移
  return (nextInt(rng, maxOffset) + nextInt(rng, maxOffset)) >> 1;
}

/// 复刻 vanilla WeightedRandom: walk 条目直到权重预算变负
/// @return 命中的 entries 下标 (相对 set->first)
static inline int customPickEntry(const CustomSetInfo* set,
                                  const std::vector<CustomEntryInfo>& entries,
                                  int weightIndex) {
  int i = 0;
  for (; i < set->count; i++) {
    weightIndex -= entries[set->first + i].weight;
    if (weightIndex < 0) break;
  }
  return i < set->count ? i : set->count - 1;
}

#if DEBUG_TIMINGS
/// gen 时间统计 (毫秒累计, 见 XSM_TIME_ADD)
std::atomic<uint64_t> timing_check{0};
std::atomic<uint64_t> timing_alloc{0};
std::atomic<uint64_t> timing_genbiomes{0};
std::atomic<uint64_t> timing_toimage{0};
#endif

// ===== Terrain Lighting Tuning Knobs (adjust then rebuild) =====
static const float XSM_SHADE_FACTOR     = 0.50f;   // 坡度影响强度
static const float XSM_MIN_LIGHT        = 0.60f;   // 最低亮度 multiplier
static const float XSM_MAX_LIGHT        = 1.40f;   // 最高亮度 multiplier
static const float XSM_DEPTH_MIN        = 0.85f;   // y=0 处的深度暗化系数
static const float XSM_AQUA_RED_GREEN   = 0.85f;   // 水下红/绿衰减
static const float XSM_AQUA_BLUE        = 0.90f;   // 水下蓝衰减

// ===== Structure variant helpers (见 render.h XSM_VAR_*) =====

/// 采样结构生成点所在群系 (镜像 cubiomes isViableStructurePos 对应分支)
/// @param structureType 仅 Village 或 Shipwreck
/// @return biomeID; -1 = 采样失败/无需采样
static int xsmStructureBiome(Generator* g, int structureType,
                             int blockX, int blockZ) {
  const int chunkX = blockX >> 4, chunkZ = blockZ >> 4;
  if (structureType == Village && g->mc <= MC_1_9)
    return -1;  // getVariant 对 <=1.9 恒返回 0, 无需群系
  if (g->mc >= MC_1_18) {
    if (structureType == Village) {
      // 1.18+ 村庄类型逐类探测 (cubiomes isViableStructurePos Village 分支)
      const int vv[] = {plains, desert, savanna, taiga, snowy_tundra};
      for (size_t i = 0; i < sizeof(vv) / sizeof(vv[0]); i++) {
        StructureVariant sv;
        getVariant(&sv, Village, g->mc, g->seed, blockX, blockZ, vv[i]);
        const int sampleX = (chunkX * 32 + 2 * sv.x + sv.sx - 1) / 2 >> 2;
        const int sampleZ = (chunkZ * 32 + 2 * sv.z + sv.sz - 1) / 2 >> 2;
        const int id = getBiomeAt(g, 0, sampleX, 319 >> 2, sampleZ);
        if (id == vv[i] || (id == meadow && vv[i] == plains))
          return vv[i];
      }
      return -1;
    }
    return getBiomeAt(g, 0, chunkX * 4 + 2, 319 >> 2, chunkZ * 4 + 2);
  }
  // <= 1.17: 切换 entry 层采样 (镜像 cubiomes; 与 isViableStructurePos 一致)
  Layer* const savedEntry = g->entry;
  int sampleX, sampleZ, id;
  const int post189 = g->mc > MC_1_8_9;
  if (structureType == Village) {
    if (g->mc == MC_1_15) {
      g->entry = &g->ls.layers[L_VORONOI_1];
      sampleX = chunkX * 16 + 9;
      sampleZ = chunkZ * 16 + 9;
    } else {
      g->entry = &g->ls.layers[L_RIVER_MIX_4];
      sampleX = chunkX * 4 + 2;
      sampleZ = chunkZ * 4 + 2;
    }
    id = getBiomeAt(g, 0, sampleX, 0, sampleZ);
  } else {  // Shipwreck (L_feature 分支)
    if (g->mc <= MC_1_15) {
      g->entry = &g->ls.layers[L_VORONOI_1];
      sampleX = chunkX * 16 + 8 + post189;
      sampleZ = chunkZ * 16 + 8 + post189;
    } else {
      g->entry = &g->ls.layers[L_RIVER_MIX_4];
      sampleX = chunkX * 4 + 2;
      sampleZ = chunkZ * 4 + 2;
    }
    id = getBiomeAt(g, 0, sampleX, 319 >> 2, sampleZ);
  }
  g->entry = savedEntry;
  return id;
}

/// 1.18+ 末地浮岛仅在 small_end_islands 群系的区块生成 (镜像 cubiomes
/// mapEndIslandHeight / isEndChunkEmpty 的语义, 即末地小岛装饰地物只在该群系
/// 运行); ≤1.17 末地只有单一 the_end 群系, 无群系约束。
static bool xsmEndIslandViable(const Generator* g, int32_t blockX,
                               int32_t blockZ) {
  if (g->mc <= MC_1_17) return true;
  return getBiomeAt(g, 16, blockX >> 4, 0, blockZ >> 4) == small_end_islands;
}

/// 计算单个结构的变种码 (见 render.h XSM_VAR_*); 无变种/不支持返回 0
static int32_t xsmComputeVariant(int32_t structureType, int32_t blockX,
                                 int32_t blockZ) {
  if (structureType == End_City) {
    // getVariant 不支持 End_City; 完整重放 piece 生成, 检查是否含末地船
    thread_local std::vector<Piece> pieces;
    pieces.assign(END_CITY_PIECES_MAX, Piece{});
    const int n = getEndCityPieces(pieces.data(), tn.g.seed, blockX >> 4,
                                   blockZ >> 4);
    for (int i = 0; i < n; i++) {
      if (pieces[i].type == END_SHIP)
        return XSM_VAR_END_CITY_SHIP;
    }
    return 0;
  }
  int biomeID = -1;
  if (structureType == Village || structureType == Shipwreck)
    biomeID = xsmStructureBiome(&tn.g, structureType, blockX, blockZ);
  StructureVariant sv;
  if (!getVariant(&sv, structureType, tn.g.mc, tn.g.seed, blockX, blockZ,
                  biomeID))
    return 0;
  switch (structureType) {
  case Village: {
    int type;
    switch (sv.biome) {
    case desert: type = 1; break;
    case savanna: type = 2; break;
    case taiga: type = 3; break;
    case snowy_tundra: type = 4; break;
    default: type = 0; break;  // plains / meadow->plains
    }
    return type | (sv.abandoned ? XSM_VAR_VILLAGE_ZOMBIE : 0);
  }
  case Bastion:
    return sv.start & XSM_VAR_BASTION_TYPE_MASK;
  case Igloo:
    return sv.basement ? XSM_VAR_IGLOO_BASEMENT : 0;
  case Shipwreck:
    // 搁浅与否由群系决定 (cubiomes getVariant: 非海洋 nextInt(11), 海洋 nextInt(20)),
    // 模板序号 start 不携带该信息——用 start 判会误标约 55% 海洋沉船
    return (biomeID >= 0 && !isOceanic(biomeID)) ? XSM_VAR_SHIPWRECK_BEACHED : 0;
  case Ruined_Portal:
  case Ruined_Portal_N:
    // 只保留 普通(0)/巨型(1); 地下/空穴等位折叠进普通, 不单独区分
    return sv.giant ? XSM_VAR_PORTAL_GIANT : 0;
  case Geode:
    return sv.cracked ? XSM_VAR_GEODE_CRACKED : 0;
  case Trial_Chambers:
    return sv.start & XSM_VAR_TRIAL_CHAMBERS_MASK;
  default:
    return 0;
  }
}
}  // namespace


/// @brief 从 biomeColorTable 根据 biomeColorDisabled 掩码写入
/// biomeColorTableMask
void updateMaskedBiomeColorTable(void) {
  for (int i = 0; i < MAX_BIOMES; i++) {
    for (int j = 0; j < 3; j++) {
      if (biomeColorDisabled[i]) {
        biomeColorTableMask[i][j] = 0;  // 0x000000
      } else {
        biomeColorTableMask[i][j] = biomeColorTable[i][j];
      }
    }
  }
}

bool setBiomeColorTable(uint32_t* colors, uint32_t size) {
  std::lock_guard<xsm::mutex> lock(setting_mtx);
  if (colors == NULL && size != 0) return false;
  if (size > MAX_BIOMES) return false;

  memset(biomeColorTable, 0, MAX_BIOMES * 3);

  for (uint32_t i = 0; i < size; i++) {
    auto id = colors[i * 2];
    auto hex = colors[i * 2 + 1];
    if (id >= MAX_BIOMES) return false;  // 防越界写全局表
    biomeColorTable[id][0] = (hex >> 16) & 0xff;
    biomeColorTable[id][1] = (hex >> 8) & 0xff;
    biomeColorTable[id][2] = (hex >> 0) & 0xff;
  }
  updateMaskedBiomeColorTable();
  bct_set = true;
  return true;
}


bool setBiomeColorTableNative(void) {
  std::lock_guard<xsm::mutex> lock(setting_mtx);
  initBiomeColors(biomeColorTable);
  updateMaskedBiomeColorTable();
  bct_set = true;
  return true;
}


bool setGameVersion(const char* version) {
  std::lock_guard<xsm::mutex> lock(setting_mtx);
  const auto v = mcVersionMap.find(std::string(version));
  if (v == mcVersionMap.end()) return false;
  // 本项目 UI 只暴露 26.x；cubiomes 虽已支持 pre-1.18 地形，但本模块的
  // getSurfaceHeight/queryPoint 依赖 1.18+ 的 BiomeNoise，故仍以 1.18 为下限。
  if (v->second < MC_1_18) return false;
  memset(&tn.ss, 0, sizeof(tn.ss));
  setupTerrainNoise(&tn, v->second, 0);
  gen_setWorld = false;
  gen_setGameVersion = true;
  return true;
}


int32_t xsmGetMCVersion(const char* version) {
  const auto v = mcVersionMap.find(std::string(version));
  if (v == mcVersionMap.end()) return MC_UNDEF;
  return (int32_t)v->second;
}


bool setWorld(uint64_t seed, int dim) {
  std::lock_guard<xsm::mutex> lock(setting_mtx);
  if (!gen_setGameVersion) return false;
  // TerrainNoise 的 Overworld 结构（SplineStack/因子 spline 指针）与末地
  // SurfaceNoise 在 union 里共用内存：切到末地/下界会覆写 ss，切回主世界若
  // 不重建 spline 就会用垃圾数据采样（cubiomes #41，实测 SIGSEGV）。
  // 因此每次 setWorld 都重跑 setupTerrainNoise（Java 侧已去重，开销可忽略）。
  memset(&tn.ss, 0, sizeof(tn.ss));
  setupTerrainNoise(&tn, tn.g.mc, 0);
  initTerrainNoise(&tn, seed, dim);
  initSurfaceNoise(&endSn, DIM_END, seed);
  gen_setWorld = true;
  return true;
}

XSM_API bool setBiomeDisabled(const uint8_t* const bitset, uint32_t size) {
  std::lock_guard<xsm::mutex> lock(setting_mtx);
  for (uint32_t i = 0; i <MAX_BIOMES; i++) {
    const uint32_t idx = i / 8;
    const bool bit = idx < size ? bitset[idx] & (1 << (i % 8)) : 0;
    biomeColorDisabled[i] = bit;
  }
  if (bct_set) updateMaskedBiomeColorTable();
  return true;
}


bool xsmSetCustomStructures(const int32_t* sets, int32_t nSets,
                            const int32_t* entries, int32_t nEntries) {
  std::lock_guard<xsm::mutex> lock(setting_mtx);
  if (nSets < 0 || nEntries < 0) return false;
  if (nSets == 0) {
    customTable.reset();
    return true;
  }
  if (sets == NULL || entries == NULL) return false;
  if (nEntries == 0) return false;

  auto table = std::make_shared<CustomStructTable>();
  table->sets.resize(nSets);
  table->entries.resize(nEntries);
  table->idToEntry.assign(
      XSM_CUSTOM_STRUCT_MAX_ID - XSM_CUSTOM_STRUCT_MIN_ID, -1);

  int32_t expectFirst = 0;
  for (int32_t s = 0; s < nSets; s++) {
    const int32_t* in = sets + (size_t)s * 9;
    CustomSetInfo& out = table->sets[s];
    out.salt = in[0];
    out.spacing = in[1];
    out.separation = in[2];
    out.spread = in[3];
    out.dim = in[4];
    out.first = in[5];
    out.count = in[6];
    out.frequency = bitCastFloat(in[7]);
    out.freqMethod = in[8];
    // 分组必须按顺序连续覆盖 entries
    if (out.first != expectFirst) return false;
    if (out.count < 1 || out.first + out.count > nEntries) return false;
    expectFirst += out.count;
    if (out.spacing < 1) return false;
    if (out.separation < 0 || out.separation >= out.spacing) return false;
    if (out.spread != 0 && out.spread != 1) return false;
    if (out.dim != DIM_OVERWORLD && out.dim != DIM_NETHER && out.dim != DIM_END)
      return false;
    if (!(out.frequency > 0.0f) || out.frequency > 1.0f) return false;
    if (out.freqMethod < 0 || out.freqMethod > 3) return false;
    out.totalWeight = 0;
    for (int32_t e = 0; e < out.count; e++) {
      const CustomEntryInfo ent = {entries[(size_t)(out.first + e) * 2],
                                   entries[(size_t)(out.first + e) * 2 + 1], s};
      if (ent.id < XSM_CUSTOM_STRUCT_MIN_ID ||
          ent.id >= XSM_CUSTOM_STRUCT_MAX_ID)
        return false;
      if (ent.weight < 1) return false;
      if (table->idToEntry[ent.id - XSM_CUSTOM_STRUCT_MIN_ID] >= 0)
        return false;  // id 必须全局唯一
      if (out.totalWeight > INT32_MAX - ent.weight) return false;
      out.totalWeight += ent.weight;
      table->idToEntry[ent.id - XSM_CUSTOM_STRUCT_MIN_ID] = out.first + e;
      table->entries[out.first + e] = ent;
    }
  }
  if (expectFirst != nEntries) return false;  // 所有条目必须归属某个集合

  customTable = std::move(table);
  return true;
}


static constexpr const uint32_t PIXEL_PER_TILE = 64;

/// 获取 worldX/worldZ 处的真实地表高度（方块单位），仅适用于 26.1+ (1.18+)。
static float getSurfaceHeight(const Generator* g, int32_t worldX, int32_t worldZ) {
  if (g->dim == DIM_NETHER) return 127.0f;
  if (g->dim == DIM_END)    return 63.0f;
  int64_t np[6];
  sampleBiomeNoise(&g->bn, np, worldX >> 2, 0, worldZ >> 2, NULL, 0);
  return (float)(np[NP_DEPTH] / 76.0);
}

/// heights 数组步长（带 padding 后的宽度）
static constexpr const uint32_t HSTRIDE = PIXEL_PER_TILE + 2;  // 66

/// @param pixels  [w*h*3] RGB 字节，就地修改
/// @param heights [(w+2)*(h+2)] 带 1 像素 padding 的逐像素高度场（方块单位）
/// @param biomes  [w*h] 群系 ID
/// @param blocksPerPixel 每像素代表的方块数（= scale），用于归一化 Sobel 梯度
/// @param seaLevel 海平面 Y（通常 63）
static void applyTerrainLighting(unsigned char* pixels,
    const float* heights, const int* biomes,
    int w, int h, float blocksPerPixel, float seaLevel) {
  for (int pz = 0; pz < h; pz++) {
    for (int px = 0; px < w; px++) {
      // 带 padding 的索引：中心 64×64 映射到 heights 中 (1..64)×(1..64)
      int hi = (pz + 1) * (int)HSTRIDE + (px + 1);
      float h = heights[hi];

      // ---- Stage 1: Sobel 坡面着色（从 padding 读取邻居，无 clamp）----
      float hL = heights[hi - 1];
      float hR = heights[hi + 1];
      float hT = heights[hi - (int)HSTRIDE];
      float hB = heights[hi + (int)HSTRIDE];

      // 归一化到每方块坡度，跨 scale 一致
      float dx = (hR - hL) * 0.5f / blocksPerPixel;
      float dz = (hB - hT) * 0.5f / blocksPerPixel;

      float cos = (1.0f + dz) / (sqrtf(1.0f + dx*dx + dz*dz) * 1.41421356f);
      float light = 1.0f + (cos - 0.70710678f) * XSM_SHADE_FACTOR * 2.0f;
      if (light < XSM_MIN_LIGHT) light = XSM_MIN_LIGHT;
      if (light > XSM_MAX_LIGHT) light = XSM_MAX_LIGHT;

      // ---- Apply Sobel ----
      int poff = (pz * w + px) * 3;
      float r = (float)pixels[poff]     * light;
      float g = (float)pixels[poff + 1] * light;
      float b = (float)pixels[poff + 2] * light;

      // ---- Stage 2: 水下染色 ----
      if (h < seaLevel || isOceanic(biomes[pz * w + px])) {
        r *= XSM_AQUA_RED_GREEN;
        g *= XSM_AQUA_RED_GREEN;
        b *= XSM_AQUA_BLUE;
      }

      // ---- Stage 3: 深度暗化 ----
      float t = h / 128.0f;
      if (t > 1.0f) t = 1.0f;
      float depthMul = XSM_DEPTH_MIN + t * (1.0f - XSM_DEPTH_MIN);
      r *= depthMul;
      g *= depthMul;
      b *= depthMul;

      // ---- 钳位写回 ----
      pixels[poff]     = (unsigned char)(r > 255.0f ? 255 : (r < 0 ? 0 : r + 0.5f));
      pixels[poff + 1] = (unsigned char)(g > 255.0f ? 255 : (g < 0 ? 0 : g + 0.5f));
      pixels[poff + 2] = (unsigned char)(b > 255.0f ? 255 : (b < 0 ? 0 : b + 0.5f));
    }
  }
}

/// 从 4 方块网格双线性插值生成带 padding 的高度图（scale=1 专用，避免网格）。
static void fillHeightsInterp(float* heights, const Generator* g,
    int worldX, int worldZ) {
  static constexpr int MARGIN_BLOCKS = 8;  // 覆盖 padding 后的全范围
  int worldMinX = worldX - MARGIN_BLOCKS;
  int worldMinZ = worldZ - MARGIN_BLOCKS;
  int worldMaxX = worldX + PIXEL_PER_TILE + MARGIN_BLOCKS;
  int worldMaxZ = worldZ + PIXEL_PER_TILE + MARGIN_BLOCKS;

  int bcMinX = worldMinX >> 2;
  int bcMinZ = worldMinZ >> 2;
  int bcMaxX = (worldMaxX + 3) >> 2;
  int bcMaxZ = (worldMaxZ + 3) >> 2;
  int cw = bcMaxX - bcMinX + 1;
  int ch = bcMaxZ - bcMinZ + 1;

  float coarse[22 * 22];  // 最大 cw/ch=22，见注释
  for (int cz = 0; cz < ch; cz++)
    for (int cx = 0; cx < cw; cx++)
      coarse[cz * cw + cx] = getSurfaceHeight(g, (bcMinX + cx) * 4 + 2, (bcMinZ + cz) * 4 + 2);

  for (int pz = 0; pz < (int)HSTRIDE; pz++) {
    for (int px = 0; px < (int)HSTRIDE; px++) {
      float wx = (float)(worldX - 1) + (float)px + 0.5f;  // padding 偏移
      float wz = (float)(worldZ - 1) + (float)pz + 0.5f;

      float bcx = wx / 4.0f - (float)bcMinX;
      float bcz = wz / 4.0f - (float)bcMinZ;

      int ix0 = (int)bcx;  if (ix0 < 0) ix0 = 0;
      int iz0 = (int)bcz;  if (iz0 < 0) iz0 = 0;
      int ix1 = ix0 + 1;   if (ix1 >= cw) ix1 = cw - 1;
      int iz1 = iz0 + 1;   if (iz1 >= ch) iz1 = ch - 1;

      float fx = bcx - (float)ix0;
      float fz = bcz - (float)iz0;

      heights[pz * HSTRIDE + px] =
          (1-fx)*(1-fz) * coarse[iz0*cw+ix0]
        +     fx *(1-fz) * coarse[iz0*cw+ix1]
        + (1-fx)*    fz  * coarse[iz1*cw+ix0]
        +     fx *    fz  * coarse[iz1*cw+ix1];
    }
  }
}

uint32_t genCellImg(uint32_t scale, int32_t worldX, int32_t worldZ, uint32_t absY,
             unsigned char* data, bool light) {
  XSM_TIME_POINT(t1);
  if (!gen_setWorld) return -1;
  switch (scale) {
    case 1: case 4: case 16: case 64: break;
    case 256: if (tn.g.dim != DIM_OVERWORLD) return -4; break;
    default: return -2;
  }

  XSM_TIME_POINT(t2);
  auto cacheSize =
      getMinCacheSize(&tn.g, scale, PIXEL_PER_TILE, 1, PIXEL_PER_TILE);
  if (cacheSize == 0) return -3;
  auto cache = std::make_unique<int[]>(cacheSize);

  XSM_TIME_POINT(t3);
  genBiomes(&tn.g, cache.get(),
            {(int)scale, worldX / (int)scale, worldZ / (int)scale,
             PIXEL_PER_TILE, PIXEL_PER_TILE, (int)absY, 1});

  XSM_TIME_POINT(t4);
  // RGB 中间缓冲: biomesToImage/applyTerrainLighting 输出 3B/px
  unsigned char rgb[PIXEL_PER_TILE * PIXEL_PER_TILE * 3];
  biomesToImage(rgb, biomeColorTableMask, cache.get(), PIXEL_PER_TILE,
                PIXEL_PER_TILE, 1, 1);

  XSM_TIME_POINT(t5);

  if (light && tn.g.dim == DIM_OVERWORLD) {
    float heights[HSTRIDE * HSTRIDE];
    if ((int)scale < 4) {
      fillHeightsInterp(heights, &tn.g, worldX, worldZ);
    } else {
      float hscale = (float)scale;
      for (int pz = 0; pz < (int)HSTRIDE; pz++)
        for (int px = 0; px < (int)HSTRIDE; px++) {
          int wx = worldX + (int)((float)(px - 1) * hscale) + (int)(hscale * 0.5f);
          int wz = worldZ + (int)((float)(pz - 1) * hscale) + (int)(hscale * 0.5f);
          heights[pz * HSTRIDE + px] = floorf(getSurfaceHeight(&tn.g, wx, wz));
        }
    }
    applyTerrainLighting(rgb, heights, cache.get(),
                         PIXEL_PER_TILE, PIXEL_PER_TILE,
                         (float)scale, 63.0f);
  }

  // RGBA 扩展: 输出 4B/px，Java 侧按 LE int32 读出即 ABGR
  // （与 NativeImage.setPixelABGR 内存布局一致，Java 可整块 bulk copy）
  constexpr int NPIX = PIXEL_PER_TILE * PIXEL_PER_TILE;
  for (int i = 0; i < NPIX; i++) {
    data[i * 4] = rgb[i * 3];
    data[i * 4 + 1] = rgb[i * 3 + 1];
    data[i * 4 + 2] = rgb[i * 3 + 2];
    data[i * 4 + 3] = 0xFF;
  }

  XSM_TIME_ADD(timing_check, t1, t2);
  XSM_TIME_ADD(timing_alloc, t2, t3);
  XSM_TIME_ADD(timing_genbiomes, t3, t4);
  XSM_TIME_ADD(timing_toimage, t4, t5);

  return 0;
}

#if DEBUG_TIMINGS
void getGenTimings(uint64_t out[4]) {
  out[0] = timing_check.load(std::memory_order_relaxed);
  out[1] = timing_alloc.load(std::memory_order_relaxed);
  out[2] = timing_genbiomes.load(std::memory_order_relaxed);
  out[3] = timing_toimage.load(std::memory_order_relaxed);
}

void resetGenTimings() {
  timing_check.store(0, std::memory_order_relaxed);
  timing_alloc.store(0, std::memory_order_relaxed);
  timing_genbiomes.store(0, std::memory_order_relaxed);
  timing_toimage.store(0, std::memory_order_relaxed);
}

#endif

uint32_t queryPoint(int32_t worldX, int32_t worldZ,
                     char* biomeName, uint32_t biomeNameLen,
                     int32_t* height) {
  if (!gen_setWorld) return -1;
  if (biomeNameLen < 1) return -2;

  int id;

  if (tn.g.mc >= MC_1_18 && tn.g.dim == DIM_OVERWORLD) {
    int64_t np[6];
    id = sampleBiomeNoise(&tn.g.bn, np, worldX >> 2, 0, worldZ >> 2,
                          NULL, 0);
    *height = (int32_t)(np[NP_DEPTH] / 76.0f);
  }
  else {
    id = getBiomeAt(&tn.g, 1, worldX, 63, worldZ);

    if (tn.g.dim == DIM_NETHER)
      *height = 127;
    else if (tn.g.dim == DIM_END)
      *height = getEndSurfaceHeight(tn.g.mc, tn.g.seed,
                                    worldX, worldZ);
    else if (tn.g.mc < MC_1_18)
    {
      double d, s;
      getBiomeDepthAndScale(id, &d, &s, NULL);
      *height = (int32_t)(64.0 + d * 4.0 * s);
    }
    else
      *height = 63;
  }

  const char* name = id >= 0 ? biome2str(tn.g.mc, id) : NULL;
  if (!name) {
    strncpy(biomeName, "unknown", biomeNameLen - 1);
    biomeName[biomeNameLen - 1] = '\0';
    *height = 0;
    return -3;
  }

  strncpy(biomeName, name, biomeNameLen - 1);
  biomeName[biomeNameLen - 1] = '\0';
  return 0;
}

uint32_t queryExactChunkHeight(int32_t chunkX, int32_t chunkZ,
                                int32_t* heightsOut) {
  if (!gen_setWorld) return -1;
  if (tn.g.mc < MC_1_18 || tn.g.dim != DIM_OVERWORLD) return -2;

  // 噪声列参数（cubiomes >= 26.4 线）：colYMin/colYMax 是 1:8 垂直单元索引，
  // 0..48 覆盖 y=-64..319 的完整列（cellHeight=8，worldMinY=-64）。
  generateRegion(&tn, chunkX, chunkZ, 1, 1, NULL, 0, 48, heightsOut, 1);
  // 新 ys 语义 = 首个空气方块的世界 Y（旧版为区块内 0-based 且 +1），
  // 减 1 回到地表方块 Y，保持 Java 侧既有语义。
  for (int i = 0; i < 256; i++) {
    heightsOut[i] -= 1;
  }
  return 0;
}

int32_t xsmGetStructureConfig(
    int32_t structureType,
    int32_t* outSalt, int32_t* outRegionSize,
    int32_t* outChunkRange, int32_t* outDim, float* outRarity)
{
    // 数据包自定义结构: regionSize=spacing, chunkRange=spacing-separation
    // (=maxOffset, 与 cubiomes 语义一致), rarity=0 (恒网格路径)
    if (structureType >= XSM_CUSTOM_STRUCT_MIN_ID &&
        structureType < XSM_CUSTOM_STRUCT_MAX_ID) {
        std::lock_guard<xsm::mutex> lock(setting_mtx);
        if (!customTable) return 0;
        const int32_t e = customTable->idToEntry
            [structureType - XSM_CUSTOM_STRUCT_MIN_ID];
        if (e < 0) return 0;
        const CustomSetInfo& s = customTable->sets[customTable->entries[e].setIdx];
        *outSalt       = s.salt;
        *outRegionSize = s.spacing;
        *outChunkRange = s.spacing - s.separation;
        *outDim        = s.dim;
        *outRarity     = 0.0f;
        return 1;
    }
    StructureConfig sconf;
    if (!getStructureConfig(structureType, tn.g.mc, &sconf))
        return 0;
    *outSalt       = sconf.salt;
    *outRegionSize = sconf.regionSize;
    *outChunkRange = sconf.chunkRange;
    *outDim        = sconf.dim;
    *outRarity     = sconf.rarity;
    return 1;
}

int32_t xsmGetStructFEATURE_NUM(void){
  return FEATURE_NUM;
}

uint32_t queryRegionStructuresGrid(int32_t structureType, int32_t rx0,
                                   int32_t rz0, int32_t rx1, int32_t rz1,
                                   int32_t rx2, int32_t rz2, int32_t rx3,
                                   int32_t rz3, int8_t* outFound,
                                   int32_t* outBlockX, int32_t* outBlockZ,
                                   int32_t* outVariant) {
  if (!gen_setWorld) return 0;
  // 数据包自定义结构走独立算法 (random_spread + 加权掷骰, 无 biome 校验)
  if (structureType >= XSM_CUSTOM_STRUCT_MIN_ID &&
      structureType < XSM_CUSTOM_STRUCT_MAX_ID) {
    std::shared_ptr<const CustomStructTable> table;
    {
      std::lock_guard<xsm::mutex> lock(setting_mtx);
      table = customTable;
    }
    if (!table) return 0;
    const int32_t e = table->idToEntry
        [structureType - XSM_CUSTOM_STRUCT_MIN_ID];
    if (e < 0) return 0;
    const CustomEntryInfo& ent = table->entries[e];
    const CustomSetInfo& s = table->sets[ent.setIdx];
    if (s.dim != tn.g.dim) return 0;

    uint32_t index = 0;
    uint32_t cnt = 0;
    for (int32_t x = rx0; x < rx1; x++) {
      const bool inX = rx2 <= x && x < rx3;
      for (int32_t z = rz0; z < rz1; z++) {
        const bool inZ = rz2 <= z && z < rz3;
        if (inX && inZ) continue;
        const auto idx = index++;

        // 1. random_spread 网格: region -> 候选 chunk
        //    (vanilla getPotentialStructureChunk / cubiomes getFeaturePos)
        uint64_t rng;
        const int maxOffset = s.spacing - s.separation;
        setSeed(&rng, tn.g.seed +
            (uint64_t)(int64_t)x * 341873128712ULL +
            (uint64_t)(int64_t)z * 132897987541ULL +
            (uint64_t)(int64_t)s.salt);
        const int chunkX = x * s.spacing +
                           customEvaluateSpread(&rng, maxOffset, s.spread);
        const int chunkZ = z * s.spacing +
                           customEvaluateSpread(&rng, maxOffset, s.spread);

        // 2. frequency < 1: vanilla StructurePlacement.applyAdditionalChunkRestrictions
        //    (独立 RNG, 与网格/加权掷骰互不干扰; exclusion_zone 在 Java 侧已跳过)
        if (s.frequency < 1.0f &&
            !customFrequencyPass(tn.g.seed, s.salt, chunkX, chunkZ, s.frequency,
                                 s.freqMethod)) {
          outFound[idx] = 0;
          if (outVariant) outVariant[idx] = 0;
          continue;
        }

        // 3. 多结构集合: setLargeFeatureSeed 加权掷骰取首选
        //    (vanilla WeightedRandom; 单结构集合无掷骰)
        if (s.count > 1) {
          uint64_t sel;
          setSeed(&sel, tn.g.seed);
          const uint64_t a = nextLong(&sel);
          const uint64_t b = nextLong(&sel);
          setSeed(&sel, (uint64_t)(int64_t)chunkX * a ^
                        (uint64_t)(int64_t)chunkZ * b ^ tn.g.seed);
          const int pick = customPickEntry(
              &s, table->entries,
              nextInt(&sel, (int)s.totalWeight));
          if (table->entries[s.first + pick].id != structureType) {
            outFound[idx] = 0;
            if (outVariant) outVariant[idx] = 0;
            continue;
          }
        }

        // 4. 不做 biome tag 校验 (已知假阳性, 见 doc/datapack.md)
        outFound[idx] = 1;
        outBlockX[idx] = chunkX << 4;
        outBlockZ[idx] = chunkZ << 4;
        if (outVariant) outVariant[idx] = 0;
        ++cnt;
      }
    }
    return cnt;
  }

  {
    StructureConfig sconf;
    if (!getStructureConfig(structureType, tn.g.mc, &sconf)) return 0;
    if (sconf.dim != tn.g.dim) return 0;
  }


  uint32_t index = 0;
  uint32_t cnt = 0;
  for (int32_t x = rx0; x < rx1; x++) {
    const bool inX = rx2 <= x && x < rx3;
    for (int32_t z = rz0; z < rz1; z++) {
      const bool inZ = rz2 <= z && z < rz3;
      if (inX && inZ) continue;

      const auto idx = index++;

      Pos pos;
      if (!getStructurePos(structureType, tn.g.mc, tn.g.seed, x, z, &pos)) {
        outFound[idx] = 0;
        if (outVariant) outVariant[idx] = 0;
        continue;
      }
      if (!isViableStructurePos(structureType, &tn.g, pos.x, pos.z, 0)) {
        outFound[idx] = 0;
        if (outVariant) outVariant[idx] = 0;
        continue;
      }
      if (structureType == End_City && tn.g.dim == DIM_END &&
          !isViableEndCityTerrain(&tn.g, &endSn, pos.x, pos.z)) {
        outFound[idx] = 0;
        if (outVariant) outVariant[idx] = 0;
        continue;
      }
      outFound[idx] = 1;
      outBlockX[idx] = pos.x;
      outBlockZ[idx] = pos.z;
      if (outVariant)
        outVariant[idx] = xsmComputeVariant(structureType, pos.x, pos.z);
      ++cnt;
    }
  }
  return cnt;
}

uint32_t queryStrongholdsRange(int32_t from, int32_t to,
                               int32_t* outBlockX, int32_t* outBlockZ) {
  if (!gen_setWorld || tn.g.dim != DIM_OVERWORLD) return 0;
  if (to <= from || !outBlockX || !outBlockZ) return 0;

  const bool canSkip = tn.g.mc > MC_1_19_2;
  StrongholdIter sh;
  initFirstStronghold(&sh, tn.g.mc, tn.g.seed & MASK48);
  uint32_t n = 0;
  for (int k = 0; k < to; k++) {
    const bool want = (k >= from);
    const Generator* gk = (canSkip && !want) ? NULL : &tn.g;
    int rem = nextStronghold(&sh, gk);
    if (rem < 0) break;
    if (want) {
      outBlockX[n] = sh.pos.x;
      outBlockZ[n] = sh.pos.z;
      n++;
    }
    if (rem == 0) break;
  }
  return n;
}

int32_t querySpawn(int32_t* outBlockX, int32_t* outBlockZ) {
  if (!gen_setWorld || tn.g.dim != DIM_OVERWORLD) return 0;
  if (!outBlockX || !outBlockZ) return 0;

  Pos spawn = getSpawn(&tn.g);
  *outBlockX = spawn.x;
  *outBlockZ = spawn.z;
  return 1;
}


uint32_t querySparseStructures(int32_t structureType,
                               int32_t rx0, int32_t rz0,
                               int32_t rx1, int32_t rz1,
                               int32_t ex0, int32_t ez0,
                               int32_t ex1, int32_t ez1,
                               int64_t start, int32_t cap,
                               int32_t* outBlockX, int32_t* outBlockZ,
                               int32_t* outVariant,
                               int64_t* outNext) {
  if (outNext) *outNext = -1;
  if (!gen_setWorld || cap <= 0 || !outBlockX || !outBlockZ || !outNext) return 0;
  if (rx1 <= rx0 || rz1 <= rz0) return 0;

  StructureConfig sconf;
  if (!getStructureConfig(structureType, tn.g.mc, &sconf)) return 0;
  // 维度过滤: 结构只在其所属维度查询
  // (错误维度下 isViableStructurePos 会打印 stderr, 且位置无意义)
  if (sconf.dim != tn.g.dim) return 0;
  // End_Island 在 cubiomes 中 isViableStructurePos 恒返回 0 (无群系约束语义),
  // 但 1.18+ 末地浮岛只在 small_end_islands 群系的区块生成, 此处自行按群系过滤
  // (见 xsmEndIslandViable), 否则大岛区域 (midlands/highlands/barrens) 的
  // 标记全部是虚假的
  const bool bypassViability = (structureType == End_Island);

  uint32_t n = 0;
  int64_t lin = 0;
  for (int32_t x = rx0; x < rx1; x++) {
    const bool inX = ex0 <= x && x < ex1;
    for (int32_t z = rz0; z < rz1; z++, lin++) {
      if (lin < start) continue;
      if (inX && ez0 <= z && z < ez1) continue;

      Pos pos;
      if (!getStructurePos(structureType, tn.g.mc, tn.g.seed, x, z, &pos)) continue;
      if (!bypassViability && !isViableStructurePos(structureType, &tn.g, pos.x, pos.z, 0)) continue;
      if (bypassViability && !xsmEndIslandViable(&tn.g, pos.x, pos.z)) continue;

      if (n >= (uint32_t)cap) {
        *outNext = lin;
        return n;
      }
      outBlockX[n] = pos.x;
      outBlockZ[n] = pos.z;
      if (outVariant)
        outVariant[n] = xsmComputeVariant(structureType, pos.x, pos.z);
      n++;
    }
  }
  return n;
}

bool xsmBiome2str(int32_t biomeId, char* out, uint32_t outLen) {
  if (!gen_setGameVersion) return false;
  const char* const name = biome2str(tn.g.mc, biomeId);
  if (!name) return false;
  strncpy(out, name, outLen - 1);
  return true;
}

// ===== 结构战利品 (复刻 SeedMapper showLoot 管线) =====

/// 战利品支持的 cubiomes 结构类型集合 (与 SeedMapper LOOT_SUPPORTED_STRUCTURES 一致)
static bool xsmLootSupported(int32_t structureType) {
  switch (structureType) {
    case Treasure:
    case Desert_Pyramid:
    case End_City:
    case Igloo:
    case Jungle_Pyramid:
    case Ruined_Portal:
    case Ruined_Portal_N:
    case Fortress:
    case Bastion:
    case Outpost:
    case Shipwreck:
    case Stronghold:
      return true;
    default:
      return false;
  }
}

/// 写入一个 int32; 越界返回 false
static bool xsmPushInt(std::vector<int32_t>& out, int32_t cap, int32_t v) {
  if ((int32_t)out.size() >= cap) return false;
  out.push_back(v);
  return true;
}

int32_t xsmQueryStructureLoot(int32_t structureType, int32_t blockX, int32_t blockZ,
                              int32_t outCap, int32_t* outData,
                              int32_t* outWritten, int32_t* outChestCount,
                              char* outPieceNames, char* outLootTables) {
  if (outWritten) *outWritten = 0;
  if (outChestCount) *outChestCount = 0;
  if (!gen_setGameVersion || !gen_setWorld) return -1;
  if (!outData || !outWritten || !outChestCount) return -3;
  if (!xsmLootSupported(structureType)) return -2;

  static const int NAME_SLOT = 64;

  const int mc = tn.g.mc;
  const uint64_t seed = tn.g.seed;

  // 结构生成点所在群系 (用于 getVariant/getStructureSaltConfig 的变体与盐配置)
  int biome = getBiomeAt(&tn.g, 4, blockX >> 2, 80, blockZ >> 2);

  StructureVariant sv;
  getVariant(&sv, structureType, mc, seed, blockX, blockZ, biome);
  if (sv.biome != -1) biome = sv.biome;

  StructureSaltConfig ssconf;
  if (getStructureSaltConfig(structureType, mc, biome, &ssconf) == 0) return -2;

  // 结构 piece 缓冲区: 要塞/末地城可能超过 421 个 piece
  static const int MAX_PIECES = 1024;
  std::vector<Piece> pieces(MAX_PIECES);
  const int numPieces =
      getStructurePieces(pieces.data(), MAX_PIECES, structureType, ssconf, &sv,
                         mc, seed, blockX, blockZ);
  if (numPieces <= 0) return -2;

  std::vector<int32_t> out;
  out.reserve(outCap);
  int chestCount = 0;

  for (int pieceIdx = 0; pieceIdx < numPieces; pieceIdx++) {
    const Piece& piece = pieces[pieceIdx];
    if (piece.chestCount <= 0) continue;

    for (int chestIdx = 0; chestIdx < piece.chestCount; chestIdx++) {
      const char* lootTable = piece.lootTables[chestIdx];
      if (lootTable == NULL) continue;

      LootTableContext* context = NULL;
      if (!init_loot_table_name(&context, lootTable, mc)) continue;

      set_loot_seed(context, piece.lootSeeds[chestIdx]);
      generate_loot(context);

      const Pos chestPos = piece.chestPoses[chestIdx];
      const int itemCount = context->generated_item_count;
      // 布局: [chestX, chestZ, lootSeedLo, lootSeedHi, itemCount]
      // 然后 itemCount 个物品: [globalItemId, count, enchantmentCount, (id, level)×ench]
      if (!xsmPushInt(out, outCap, chestPos.x) ||
          !xsmPushInt(out, outCap, chestPos.z) ||
          !xsmPushInt(out, outCap, (int32_t)(piece.lootSeeds[chestIdx] & 0xFFFFFFFFULL)) ||
          !xsmPushInt(out, outCap, (int32_t)(piece.lootSeeds[chestIdx] >> 32)) ||
          !xsmPushInt(out, outCap, itemCount)) {
        return -3;
      }

      for (int i = 0; i < itemCount; i++) {
        const ItemStack& item = context->generated_items[i];
        const int globalId = get_global_item_id(context, item.item);
        if (globalId == ITEM_UNKNOWN) continue;
        if (!xsmPushInt(out, outCap, globalId) ||
            !xsmPushInt(out, outCap, item.count) ||
            !xsmPushInt(out, outCap, item.enchantment_count)) {
          return -3;
        }
        for (int e = 0; e < item.enchantment_count; e++) {
          const EnchantInstance& ench = item.enchantments[e];
          if (!xsmPushInt(out, outCap, ench.enchantment) ||
              !xsmPushInt(out, outCap, ench.level)) {
            return -3;
          }
        }
      }

      // piece/loot-table 名称写入独立字符串槽位 (每箱固定 64 字节)
      if (outPieceNames && outLootTables) {
        strncpy(outPieceNames + (size_t)chestCount * NAME_SLOT,
                piece.name ? piece.name : "", NAME_SLOT - 1);
        strncpy(outLootTables + (size_t)chestCount * NAME_SLOT,
                lootTable, NAME_SLOT - 1);
      }

      chestCount++;
    }
  }

  *outWritten = (int32_t)out.size();
  *outChestCount = chestCount;
  memcpy(outData, out.data(), (size_t)out.size() * sizeof(int32_t));
  return 0;
}

bool xsmItemName(int32_t globalItemId, char* out, uint32_t outLen) {
  if (!gen_setGameVersion || !out || outLen == 0) return false;
  const char* const name = global_id2item_name(globalItemId, tn.g.mc);
  if (name == NULL) return false;
  strncpy(out, name, outLen - 1);
  out[outLen - 1] = '\0';
  return true;
}

bool xsmEnchantmentName(int32_t enchantmentId, char* out, uint32_t outLen) {
  if (enchantmentId < 0 || !out || outLen == 0) return false;
  const char* const name = get_enchantment_name((Enchantment)enchantmentId);
  if (name == NULL) return false;
  strncpy(out, name, outLen - 1);
  out[outLen - 1] = '\0';
  return true;
}