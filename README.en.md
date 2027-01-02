# Seed Map For Xaero

> [中文](README.md) | **English**

> **Not affiliated with or endorsed by xaero96. Requires Xaero's World Map.**

[![matrix-test](https://github.com/MineYuanlu/SeedMapForXaero/actions/workflows/matrix-test.yml/badge.svg?branch=master)](https://github.com/MineYuanlu/SeedMapForXaero/actions/workflows/matrix-test.yml)
[![release](https://img.shields.io/github/v/release/MineYuanlu/SeedMapForXaero)](https://github.com/MineYuanlu/SeedMapForXaero/releases)
[![mcmod.cn](https://img.shields.io/badge/mcmod.cn-release_page-blue)](https://www.mcmod.cn/class/29438.html)
[![curseforge](https://img.shields.io/curseforge/dt/1774452?logo=curseforge)](https://www.curseforge.com/minecraft/mc-mods/seed-map-for-xaero)

Seed-based biome and structure preview on Xaero's World Map, powered by cubiomes native library.

---

<div align="center">
   <img src="doc/hero.png" width="800" alt="Showcase">
</div>

## Download

- [CurseForge](https://www.curseforge.com/minecraft/mc-mods/seed-map-for-xaero)
- [GitHub Releases](https://github.com/MineYuanlu/SeedMapForXaero/releases)
- [MC百科](https://www.mcmod.cn/class/29438.html) (Chinese community)

## Usage

### What is this?

This mod automatically fills in **unexplored** areas on Xaero's World Map with biome and terrain data generated from the world seed. No more staring at black void at the edge of your map — see predicted biomes, terrain elevation, and lighting as if you'd been there.

### What can you do with it?

- **Quickly locate biomes** — spot deserts, swamps, cherry groves at a glance without wandering blindly
- **Plan exploration routes** — check the terrain before heading out: find mountains, oceans, rivers
- **Efficient seed-based exploration** — seed preview tells you exactly where to go

### Features

- Multi-level zoom biome preview, seamlessly integrated with Xaero's map
- Terrain elevation rendering + lighting shadows (overworld only)
- Auto-detects explored areas — places you've visited keep their real map data, only unexplored gaps get filled
- Three color schemes: Native (default), Vanilla, Legacy — switchable from side panel
- **Structure icons** — 26 structure types, individually toggleable from side panel; variant-bearing structures (e.g. village by plains/desert/zombie) can be toggled per variant
- **Loot preview** — hover a loot-bearing structure icon to preview chest contents (counts and enchantments shown, 12 structure types); 4 display modes (Quick Peek / Detail × single / tiled), left-click to pin then browse and page through multiple chests
- **Settings panel** — SM button on the right side of the map, per-biome/structure/variant toggle, icon size slider, loot preview toggle and display mode cycling
- Seed history (capped at 1000, MRU-ordered)
- Multiplayer support — each server stores its own seed and settings independently
- Client-side only, no server installation required

### How to use

1. Install dependencies: Xaero's World Map, Fabric API
2. Press `M` to open the fullscreen map
3. **Singleplayer**: seed is read automatically, map displays immediately
4. **Multiplayer**: enter the seed in the map's world switching screen
5. Click the **SM** button on the right side to open the **settings panel**:
   - Toggle individual biome types (show/hide specific biomes)
   - Toggle individual structure types (show/hide specific structures)
   - Adjust structure icon size (0.05~2.0x)
   - Toggle loot preview and switch display mode (Quick Peek / Detail × single / tiled)

### Supported versions

| Dependency        | Version                                                       |
| ----------------- | ------------------------------------------------------------- |
| Minecraft         | 1.21.11 / 26.1 / 26.1.1 / 26.1.2 / 26.2 / **26.3**            |
| Xaero's World Map | 1.40.4+ (1.21.11) / 1.40.14+ (26.1.x) / 1.41.0+ (26.2) / 1.46.2+ (26.3) |
| Fabric API        | 0.141.6+ (1.21.11) / 0.155.3+ (26.1.x) / 0.161.0+ (26.2) / 0.166.2+ (26.3) |
| Fabric Loader     | Latest                                                        |
| Java              | **21** (1.21.11) / **25** (26.x, usually bundled with modern launchers) |

**Two published JARs**: all of 26.x shares one universal JAR (no need to pick a version); 1.21.11 has its own legacy JAR. Every combination is launch-tested in CI against its package.

---

## For Developers

### Architecture

Fabric mod that injects into Xaero World Map's rendering pipeline via Mixin, uses the cubiomes native library for fast biome/terrain generation, and renders as overlaid textures on the map.

#### Core Components

- **C Native Layer** (`src/main/c/xsm/apis/render.cpp`) — cubiomes-based biome/structure/terrain generation and lighting, compiled to `libxsmcore.so` (Linux) / `xsmcore.dll` (Windows) / `libxsmcore.dylib` (macOS)
- **Java JNI Bindings** (`src/client/.../nativeapi/`) — hand-written JNI (`XsmNative.java` stub + `Xsm.java` array transport), works on Java 21/25, shared across both MC lines
- **Cache System** (`CellCache` + `StructureCache` + `QueryPointCache`) — multi-level (1, 4, 16, 64, 256) GPU texture cache + structure query cache, async generation
- **Side Panel** (`SeedMapPanel`) — settings panel opened by the SM button, per-biome/structure toggle, icon size slider
- **11 client Mixins** — `SeedMapMixin` (render), `SeedMapCursorMixin` (cursor info), `SeedMapToggleMixin` (toggle), `XsmMainPanelMixin` (side panel), `WorldSwitchMixin` (world switch), `GuiMapSwitchingMixin` (seed input), `StructureOverlayMixin` + `StructureClickMixin` (structure icons/click), `GuiMapVersionDropdownMixin` + `DropDownWidgetTitleMixin` (version picker), `GameRendererAccessorMixin` (render state access)

#### Multi-Version Support (Stonecutter Single Source Tree)

There are two published JARs: a **modern universal** (one JAR for 26.1–26.3, compiled against the oldest supported Xaero 1.40.14, `fabric.mod.json` declares `"minecraft": ">=26.1"`) and a **legacy** one (1.21.11 only, intermediary remap). All version-sensitive MC APIs go through the `client/compat/` facade (modern = reflection, legacy = direct calls, design in `doc/compat-layer.md`). CI launch-tests every supported version (E2E, see `doc/testing.md`).

#### Render Pipeline

1. Injected after Xaero's second draw pass in `GuiMap.extractRenderState`
2. Cell zoom level selected by `userScale` (1, 4, 16, 64, 256)
3. Iterate visible Xaero `LeveledRegion`s within viewport
4. Regions without Xaero data: fill entire cell with seed data
5. Regions with Xaero data: 3-tier decision tree detects exploration, fills only unexplored sub-tiles
6. SuperScale (×4) fallback + SubScale (÷4) overlay strategy

#### Exploration Detection (3-Tier)

For each 16×16 sub-tile:

1. **L1**: leaf `MapRegion` — `hasHadTerrain() == false` confirms unexplored
2. **L2**: `MapTileChunk` — `hasHadTerrain() == false` confirms unexplored
3. **L3**: `RegionTexture.getHeight() != 32767` means explored

`region == null` or `chunk == null` does **not** mean unexplored — must fall through to L3 final check via `getHeight()`.

### Building

#### Prerequisites

- Java 25 (build/dev; the 1.21.11 line is cross-compiled with `--release 21`)
- git submodule (cubiomes)

#### Commands

```bash
git submodule update --init
./gradlew :26.1.2:build :1.21.11:build -x compileNativeWindows   # both variants (JARs + JVM tests)
./gradlew :26.1.2:runClient                       # Launch Minecraft (per node)
```

Optional flags:

| Flag                          | Effect                              |
| ----------------------------- | ----------------------------------- |
| `-PskipNativeBuild`           | Skip native compilation (Java only) |
| `-PskipNativeWindows`         | Skip Windows cross-compilation      |
| `-PndkPath=<ndk>`             | Android NDK path (`compileNativeAndroid`, or `$ANDROID_NDK_HOME`) |

`gradle.local.properties` (gitignored) can be used to persist local property overrides.

#### C Unit Tests

```bash
cmake -S src/main/c -B build-test -DCMAKE_BUILD_TYPE=Release
cmake --build build-test --target xsmtest
./build-test/xsmtest
```

Add `-DDEBUG_TIMINGS=ON` to enable performance timing.

### CI/CD

Seven workflows in `.github/workflows/`:

| Workflow               | Trigger           | Action                                                              |
| ---------------------- | ----------------- | ------------------------------------------------------------------- |
| `pr-check.yml`         | Non-master push / PR | Quick check: C unit tests + JUnit + dual-variant JAR (Linux)      |
| `build.yml`            | Push / PR         | Non-master: Linux build; master/tag: all-platform native + package |
| `build-test-jar.yml`   | workflow_dispatch | Manual universal JAR build (all-platform native + built-in checks), no bump/release |
| `matrix-test.yml`      | Push / manual     | Per-node version matrix (old/new Xaero) + client E2E GameTest         |
| `refresh-versions.yml` | Weekly + manual   | Refresh `versions.json` matrix (commits only on real changes)       |
| `refresh-toolchain.yml`| Weekly + manual   | Refresh CI toolchain versions (fast-forward to master only if all green) |
| `release.yml`          | workflow_dispatch | Version bump + all-platform build + CurseForge + Modrinth + Release |

Modrinth project ID: `UoJSF4vW` · CurseForge project ID: `1774452` ([seed-map-for-xaero](https://www.curseforge.com/minecraft/mc-mods/seed-map-for-xaero))

Build provenance & verification for published artifacts (incl. native binaries): `doc/build-verification.md`. Every release ships a `SHA256SUMS` and SLSA build provenance (`gh attestation verify`).

Three test layers (see `doc/testing.md`): JVM unit tests → native integration → E2E client GameTest.

### Color Schemes

Three built-in color schemes, switchable from the side panel:

- **Native** (default) — C-side native biome color table
- **Vanilla** — Minecraft vanilla colors
- **Legacy** — Legacy color scheme

### Internationalization

UI strings in English and Chinese. `src/main/resources/assets/seed-map-for-xaero/lang/`:

- `en_us.json` — English
- `zh_cn.json` — Chinese

### Tech Stack

| Component         | Description                                                                                                                          |
| ----------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| Minecraft         | 26.1.2 (default, no obfuscation mapping)                                                                       |
| Fabric Loom       | 1.17                                                                                                                                 |
| Fabric API        | 0.153.0+26.1.2 (default)                                                                                                             |
| Xaero's World Map | 1.41.0 (default)                                                                                                                     |
| cubiomes          | Git submodule (C native lib), originally by [Cubitect](https://github.com/Cubitect), maintained by [xpple](https://github.com/xpple) |
| Java              | 25 (build / gradle daemon)                                                                                                          |
| Build Tools       | Gradle + CMake                                                                                                                       |

---

## Acknowledgements

- **[cubiomes](https://github.com/xpple/cubiomes)** — Core biome/structure/terrain generation engine. Thanks to original author [Cubitect](https://github.com/Cubitect) for creating this excellent library, and [xpple](https://github.com/xpple) for continued maintenance and improvements.
- **[Xaero's World Map](https://modrinth.com/mod/xaeros-world-map)** — This mod runs as an add-on for Xaero's World Map. Thanks to xaero96 for developing such a great map mod.
- **[zh.minecraft.wiki](https://zh.minecraft.wiki)** — Provides Minecraft icons and localization. Licensed under [CC BY-NC-SA 3.0](https://creativecommons.org/licenses/by-nc-sa/3.0/).

## License

MIT License © 2026 yuanlu (yuanlu.bid)
