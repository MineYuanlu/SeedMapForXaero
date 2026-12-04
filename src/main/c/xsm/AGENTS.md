# xsm — C core (cubiomes wrapper)

- `./apis/` — C API surface for Java JNI（`XsmNative.java` 手写 stub ↔ `jni.cpp` 导出层；全 MC 线共用）
- `./pretools/` — dev tooling (tool.cpp — biome id→name dump)
- `./sandbox/` — dev test sandbox
- `./test/` — unit tests (unit_tests.cpp, target `xsmtest`)
- `./utils/` — shared C utilities
- `../jni/` — vendored JNI headers（GPLv2+Classpath exception，仅 jni.cpp 使用）

## API gotchas

- `genCellImg` C output is 64×64 **RGBA** (4 bytes/pixel, LE int32 = ABGR); Java converts to ABGR `int[]`
- `queryPoint` height uses `NP_DEPTH / 76.0` — not surface Y. Use `queryExactChunkHeight` for exact heights
- Terrain lighting: Overworld only (C-side hardcoded)
- MC version string map in `render.cpp` (header `mcVersionMap` table) must be updated for new MC releases; sync the UI picker list in Java `Xsm.SUPPORTED_VERSIONS` (descending, one entry per worldgen family of each supported release line — main line is the latest 26.x, older lines added as version back-porting lands; `mcVersionMap` contains older strings but pre-1.18 cannot initialize TerrainNoise, so `setGameVersion`/`setWorld` fail there; treat 1.18+ as the real C floor)
- `setWorld` 每次都 `memset(&tn.ss)` + `setupTerrainNoise` 再 `initTerrainNoise`：`TerrainNoise` 里 Overworld 的 `SplineStack` 与末地 `SurfaceNoise` 共用 union 内存，切维度会互相覆写（cubiomes #41 崩溃）；不要"优化"成只在版本变化时 setup
- `queryExactChunkHeight`：cubiomes 新版 `generateRegion` 需 `colYMin/colYMax`（1:8 垂直单元，Overworld 取 0/48），`ys` 语义 = 首个空气方块世界 Y（比旧版 +1，故调用处 `-1` 还原地表方块 Y）
- `Xsm.setBiomeColorTable` must be called before any gen — C-side defaults to black image
- `queryRegionStructuresGrid`: dim filter (sconf.dim != current dim → return 0); needed because same-salt sibling types (Ruined_Portal/Ruined_Portal_N) both pass `isViableStructurePos` in the wrong dim → overlapping positions
- `querySparseStructures`: dim filter (wrong-dim `isViableStructurePos` prints stderr + meaningless positions); `End_Island` skips `isViableStructurePos` (cubiomes always returns 0 — "no constraint") but 1.18+ requires the chunk biome to be `small_end_islands` (real floating islands only generate there, per cubiomes `mapEndIslandHeight`/`isEndChunkEmpty`); cap → `*outNext` linear index, `-1` = scan complete
- `queryStrongholdsRange`: replays RNG chain from index 0 (positions are sequential — cannot jump-skip); `mc > 1.19.2` passes `NULL` generator to skip biome search for out-of-range indices; overworld only; returns count of positions in `[from, to)`
- `xsmSetCustomStructures` (datapack route A): injects custom structure sets — sets stride 9 `[salt, spacing, separation, spread(0=linear/1=triangular), dim, firstEntry, entryCount, frequency(float bit pattern, 0x3F800000=1.0), freqMethod(0=default/1=legacy_type_1/2=legacy_type_2/3=legacy_type_3)]`, entries stride 2 `[id, weight]` **grouped in JSON order** (weighted dice walk depends on it). `queryRegionStructuresGrid`/`xsmGetStructureConfig` branch on ids in `[XSM_CUSTOM_STRUCT_MIN_ID(100), XSM_CUSTOM_STRUCT_MAX_ID(1000))`; custom grid = `getFeaturePos`/`getLargeStructurePos` math + `frequency<1` gate (vanilla `applyAdditionalChunkRestrictions`, semantics byte-locked from MC 26.x bytecode via `customFrequencyPass`) + `setLargeFeatureSeed` weighted first-pick, **no biome check** (known false positives). Table is mutex-guarded shared_ptr, replaced wholesale; callers must `invalidateAll()` after re-injection
- New C API functions need three synced edits: `all.h`（或对应头文件）+ `XsmNative.java`（JNI stub 声明）+ `jni.cpp`（JNI 导出包装；方法名含 `_` 时按 JNI 规则编码为 `_1`）
- Benchmark with `-DDEBUG_TIMINGS=ON`; tests via `./build-test/xsmtest`
