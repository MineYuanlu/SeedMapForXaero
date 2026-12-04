# client — mixins & render pipeline

## compat — 跨版本兼容层（强约束）

`compat/`（CompatTextures / CompatGui / CompatPose / CompatNoise）收编全部版本敏感 MC API。
**`com.mojang.blaze3d.{textures,systems,pipeline}`、`renderpearl.*`、`levelgen.synth.*` 只允许在
compat/ 内 import**（pr-check grep 强制）——强类型调用点的二进制描述符含类型 FQN，MC 一搬家
universal jar 就在其它版本上 NoSuchMethod/FieldError，且编译期不可见。新缝 → compat 门面加
反射封装，业务代码只调门面。MC 跨版本迁移的公有字段/访问器（如 26.2 的 `Minecraft.screen`
→ `Gui.screen()`）同样只允许经 compat 读取。设计与缝清单见 `doc/compat-layer.md`。

## 11 client mixins

| Mixin                   | Targets                              | Role                                            |
| ----------------------- | ------------------------------------ | ----------------------------------------------- |
| `SeedMapMixin`          | `GuiMap.extractRenderState` + `init` | Main tile overlay render after Xaero's 2nd draw |
| `SeedMapCursorMixin`    | `GuiMap.extractRenderState`          | Replace coords/biome text for unexplored areas  |
| `SeedMapToggleMixin`    | `GuiMap.init`                        | "S" toggle button, state from config            |
| `XsmMainPanelMixin`     | `GuiMap.init`                        | Settings panel button + mouse routing           |
| `WorldSwitchMixin`      | `MapProcessor.checkForWorldUpdate`   | Detect world change → reload config + datapack structures (see datapack/AGENTS.md) |
| `GuiMapSwitchingMixin`  | `GuiMapSwitching.init`               | Seed input UI on world-switching panel          |
| `GuiMapVersionDropdownMixin` | `GuiMap.mouseClicked/mouseScrolled` | Route clicks/wheel to `VersionDropdown` (world MC version picker) |
| `GameRendererAccessorMixin` | `GameRenderer` (@Accessor)       | Read `gameRenderState`/`mainCamera` for render pipeline (field renamed across 26.x, see accessor) |
| `StructureOverlayMixin` | `GuiMap.extractRenderState`          | Structure icon overlay + hover tooltip          |
| `StructureClickMixin`   | `GuiMap.mouseClicked` + `mapClicked` | Right-click structure icon → combined Xaero menu + appended (waypoint / highlight) |
| `DropDownWidgetTitleMixin` | `DropDownWidget.drawSlot` (XaeroLib) | Title rows in right-click menu use `selectedBackground` grey via `@ModifyArg` on `fill(IIIII)V` |

`BiomeColorSchemeMixin` was removed — color scheme switching is now handled through the `SeedMapPanel` side panel.

## Config persistence

- JSON v2: `server_config.json` + `structure_settings.json` + `marks/` region shards (see configs/AGENTS.md); legacy `.sm4x` auto-migrates on load
- Save cadence: world switch = `save()` (rotate=true, lifecycle checkpoint); in-session ops & 60s periodic flush (`XaeroSeedMapClient` END_CLIENT_TICK) = `flush()` (rotate=false) — rotation contract in configs/core/AGENTS.md
- **断线清理线程契约**（issue #38）：`ClientPlayConnectionEvents.DISCONNECT` 在 Netty 线程触发（`Connection.channelInactive`），任何触碰 GL 资源的清理（如 `CellCache.clear()` 关 GPU 纹理）必须回客户端线程执行——MC 的 `GlStateManager._deleteTexture` 首行就有 `RenderSystem.assertOnRenderThread()`，非渲染线程抛 `IllegalStateException` 且被 netty 管线静默吞掉，导致清理中途夭折（缓存残留 + 纹理泄漏）。实现上不用 `client.execute`（断线流程里 `Minecraft.disconnect` → `dropAllTasks` 会清空 pendingRunnables，排队任务可能被丢弃），而是 DISCONNECT 置 volatile 标志、由 END_CLIENT_TICK 在渲染线程消费

## Rendering flow

1. `GuiMap.extractRenderState` HEAD → `tickWorldInfo`: resolve seed/dim, call `Xsm.setWorld(seed, dim)` + `CacheHelper.setWorld` (clears all caches on change), apply biome disabled bitset, `CacheHelper.tick()`
2. Seed map tiles rendered after Xaero's 2nd draw via `renderSeedMapTiles` (injected at `INVOKE ordinal=1`)
3. `curScale` from `userScale`: ≥0.5→1, ≥0.125→4, ≥0.03125→16, ≥0.0078125→64, else 256 (overworld) / 64
4. `CellCache.beginFrame(cameraX, cameraZ)` each frame (camera → scheduler priority; reset upload quota)
5. Iterate visible `LeveledRegion`s; each cell: `CellCache.getOrRequest` → GPU texture or async gen via `GenScheduler` (priority: coarse scale > near camera > prefetch last)
6. For regions with Xaero textures: 3-tier exploration detection + scanline merge
7. SuperScale fallback walks up ×4 levels (multi-level); SubScale (÷4) overlay when cur-scale not ready
8. `xsm$prefetchAround`: direct super layer of viewport(+half-viewport ring) + curScale ring outside viewport (gated by `PerfConfig.prefetchEnabled()`)
9. After `rendererProvider.draw`: `CellCache.endFrame()` closes evicted GPU textures
10. Structure overlay icons rendered after default framebuffer bind (from `StructureCache.REGIONS`, async via `CacheHelper.worker()`); STRONGHOLD enabled → also draw exact positions from `StructureCache.strongholds()` (`StrongholdCache`, ring-batched background)
11. Debug HUD drawn at screen top center — gated by `PerfConfig.debugOverlay()` (perf_config.json; 2Hz snapshot, shows tiles/s, avg ms, generation queue, cache usage, frame ms)

## Exploration (3-tier)

For each 16×16 sub-tile:

1. **L1**: leaf `MapRegion` — `hasHadTerrain()` false → unexplored
2. **L2**: `MapTileChunk` within region — `hasHadTerrain()` false → unexplored
3. **L3**: `RegionTexture.getHeight()` — `!= 32767` means explored

`region == null` / `chunk == null` are **not** unexplored — always fall through to L3.
