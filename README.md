# Seed Map For Xaero

> [English](README.en.md) | **中文**

> **与 xaero96 无关，亦未获其认可。需要 Xaero's World Map。**

[![matrix-test](https://github.com/MineYuanlu/SeedMapForXaero/actions/workflows/matrix-test.yml/badge.svg?branch=master)](https://github.com/MineYuanlu/SeedMapForXaero/actions/workflows/matrix-test.yml)
[![release](https://img.shields.io/github/v/release/MineYuanlu/SeedMapForXaero)](https://github.com/MineYuanlu/SeedMapForXaero/releases)
[![mcmod.cn](https://img.shields.io/badge/mcmod.cn-发布页-blue)](https://www.mcmod.cn/class/29438.html)
[![curseforge](https://img.shields.io/curseforge/dt/1774452?logo=curseforge)](https://www.curseforge.com/minecraft/mc-mods/seed-map-for-xaero)

在 Xaero's World Map 上显示基于种子的生物群系和结构预览，由 cubiomes 原生库驱动。

---

<div align="center">
   <img src="doc/hero.png" width="800" alt="展示图">
</div>

## 下载

- [CurseForge](https://www.curseforge.com/minecraft/mc-mods/seed-map-for-xaero)
- [GitHub Releases](https://github.com/MineYuanlu/SeedMapForXaero/releases)
- [MC百科](https://www.mcmod.cn/class/29438.html)

## 使用方法

### 这是什么？

本模组会自动用世界种子生成的生物群系和地形数据，填充 Xaero 地图上**尚未探索**的区域。你不再需要对着地图边缘的黑色虚空发呆——而是看到预测的生物群系、地形高度和光照，仿佛你亲自去过那里。

### 能做什么？

- **快速定位生物群系** — 一眼看到沙漠、沼泽、樱花林在哪里，不用盲目乱跑
- **规划探索路线** — 出门前先看看地形，找到山脉、海洋、河流
- **配合种子高效探索** — 基于种子的预览让你知道该往哪走

### 功能一览

- 与 Xaero 地图无缝集成的多级缩放生物群系预览
- 地形高度渲染 + 光照阴影（仅主世界）
- 自动识别已探索区域——你探索过的部分保留真实地图数据，只填充未探索的缺口
- 三种配色方案：Native（默认）、Vanilla（原版风格）、Legacy（旧风格），可在侧面板切换
- **结构图标显示** — 26 种结构类型，可在侧面板逐类开关；有变种的结构可再细分单独开关（如村庄按平原/沙漠/僵尸等）
- **战利品预览** — 悬停带战利品的结构图标即可预览箱子内物品（显示数量与附魔，支持 12 种结构）；提供速览/详情 × 单容器/平铺四种显示模式，左键固定后可移入浏览并翻页查看多口箱子
- **设置面板** — 地图右侧 SM 按钮，支持按生物群系/结构类型/结构变种单独开关、图标大小滑条、战利品预览开关与显示模式切换
- 种子历史记录（最多 1000 条）
- 多人模式支持——每个服务器独立存储种子和设置
- 纯客户端模组，服务端无需安装

### 操作说明

1. 安装依赖：Xaero's World Map、Fabric API
2. 按 `M` 打开大地图
3. **单机游戏**：种子自动读取，地图直接显示
4. **多人游戏**：在地图的切换世界界面输入种子
5. 点击右侧的 **SM** 按钮打开**设置面板**，可：
   - 按生物群系类型逐类开关（显示/隐藏特定群系）
   - 按结构类型逐类开关（显示/隐藏特定结构）
   - 调节结构图标大小（0.05~2.0 倍）
   - 开关战利品预览并切换显示模式（速览/详情 × 单容器/平铺）

### 支持版本

| 依赖              | 版本                                                  |
| ----------------- | ----------------------------------------------------- |
| Minecraft         | 1.21.11 / 26.1 / 26.1.1 / 26.1.2 / 26.2 / **26.3**    |
| Xaero's World Map | 1.40.4+（1.21.11）/ 1.40.14+（26.1.x）/ 1.41.0+（26.2）/ 1.46.2+（26.3） |
| Fabric API        | 0.141.6+（1.21.11）/ 0.155.3+（26.1.x）/ 0.161.0+（26.2）/ 0.166.2+（26.3） |
| Fabric Loader     | 最新                                                  |
| Java              | **21**（1.21.11）/ **25**（26.x，现代启动器一般已内置） |

**两个发布 JAR**：26.x 共用一个 universal JAR（下载时无需挑版本）；1.21.11 是独立的 legacy JAR。所有版本组合均在 CI 上用对应安装包真实启动验证过。

---

## 开发者

### 架构

Fabric 模组，通过 Mixin 注入 Xaero World Map 的渲染管线，利用 cubiomes 原生库快速生成生物群系和地形高度数据，并以叠加纹理方式渲染到地图上。

#### 核心组件

- **C 原生层** (`src/main/c/xsm/apis/render.cpp`) — 基于 cubiomes 的生物群系/结构/地形生成与光照，编译为 `libxsmcore.so`（Linux）/ `xsmcore.dll`（Windows）/ `libxsmcore.dylib`（macOS）
- **Java JNI 绑定** (`src/client/.../nativeapi/`) — 手写 JNI（`XsmNative.java` stub + `Xsm.java` 数组传输），Java 21/25 通吃，双 MC 线共用
- **缓存系统** (`CellCache` + `StructureCache` + `QueryPointCache`) — 多级缩放（1, 4, 16, 64, 256）的 GPU 纹理缓存 + 结构查询缓存，异步生成
- **侧面板** (`SeedMapPanel`) — SM 按钮打开的设置面板，支持逐生物群系/结构类型开关、图标大小滑条
- **11 个客户端 Mixin** — `SeedMapMixin`（渲染）、`SeedMapCursorMixin`（光标信息）、`SeedMapToggleMixin`（开关）、`XsmMainPanelMixin`（侧面板）、`WorldSwitchMixin`（世界切换）、`GuiMapSwitchingMixin`（种子输入）、`StructureOverlayMixin` + `StructureClickMixin`（结构图标/点击）、`GuiMapVersionDropdownMixin` + `DropDownWidgetTitleMixin`（版本选择器）、`GameRendererAccessorMixin`（渲染状态访问）

#### 多版本支持（Stonecutter 单源码树）

发布产物为两个 JAR：**modern universal**（26.1–26.3 共用一个，以本线最老 Xaero 1.40.14 编译，`fabric.mod.json` 声明 `"minecraft": ">=26.1"`）与 **legacy**（1.21.11 专属，intermediary remap）。版本敏感的 MC API 全部经 `client/compat/` 门面封装（modern = 反射，legacy = 直调，设计见 `doc/compat-layer.md`），由 CI 在全部支持版本上真实启动验证（E2E，见 `doc/testing.md`）。

#### 渲染流程

1. 在 Xaero 的 `GuiMap.extractRenderState` 第二次 draw 后注入
2. 根据 `userScale` 选择 cell 缩放层级（1, 4, 16, 64, 256）
3. 遍历视口内可见的 Xaero `LeveledRegion`
4. 对无 Xaero 数据的区域：直接全 cell 填充种子数据
5. 对有 Xaero 数据的区域：三级决策树检测探索状态，仅填缝未探索子块
6. SuperScale（×4）降级 + SubScale（÷4）叠加策略

#### 探索检测（三级决策树）

对每个 16×16 子块依次判断：

1. **L1**: 叶子级 `MapRegion` — `hasHadTerrain() == false` 确认未探索
2. **L2**: `MapTileChunk` — `hasHadTerrain() == false` 确认未探索
3. **L3**: `RegionTexture.getHeight() != 32767` 表示已探索

`region == null` 或 `chunk == null` 不代表未探索，必须降级到 L3 通过 `getHeight()` 终审。

### 构建

#### 前置要求

- Java 25（构建/开发用；1.21.11 线以 `--release 21` 交叉编译）
- git submodule（cubiomes）

#### 命令

```bash
git submodule update --init
./gradlew :26.1.2:build :1.21.11:build -x compileNativeWindows   # 双变体构建（JAR + JVM 测试）
./gradlew :26.1.2:runClient                       # 启动 Minecraft（按节点）
```

可选参数：

| 参数                          | 作用                    |
| ----------------------------- | ----------------------- |
| `-PskipNativeBuild`           | 跳过原生编译（仅 Java） |
| `-PskipNativeWindows`         | 跳过 Windows 交叉编译   |
| `-PndkPath=<ndk>`             | Android NDK 路径（`compileNativeAndroid`，或 `$ANDROID_NDK_HOME`） |

`gradle.local.properties`（gitignored）可用于持久化本地属性覆盖。

#### C 单元测试

```bash
cmake -S src/main/c -B build-test -DCMAKE_BUILD_TYPE=Release
cmake --build build-test --target xsmtest
./build-test/xsmtest
```

加 `-DDEBUG_TIMINGS=ON` 开启性能计时。

### CI/CD

`.github/workflows/` 下七个 workflow：

| 工作流                 | 触发方式          | 行为                                                        |
| ---------------------- | ----------------- | ----------------------------------------------------------- |
| `pr-check.yml`         | 非 master 推送 / PR | 快速检查：C 单测 + JUnit + 双变体 JAR（Linux）              |
| `build.yml`            | 推送 / PR         | 非 master：Linux 构建；master/tag：全平台原生编译 + 打包    |
| `build-test-jar.yml`   | workflow_dispatch | 手动构建 universal JAR（全平台 native + 内置校验），不 bump/不发版 |
| `matrix-test.yml`      | 推送 / 手动       | 每节点 × 新旧 Xaero 的版本矩阵 + 客户端 E2E GameTest          |
| `refresh-versions.yml` | 每周一 + 手动     | 刷新 `versions.json` 版本矩阵（有变更才提交）               |
| `refresh-toolchain.yml`| 每周二 + 手动     | 刷新 CI 工具链版本（全绿才快进推 master）                   |
| `release.yml`          | workflow_dispatch | 版本提升 + 全平台编译 + CurseForge + Modrinth + Release     |

Modrinth project ID: `UoJSF4vW` · CurseForge project ID: `1774452`（[seed-map-for-xaero](https://www.curseforge.com/minecraft/mc-mods/seed-map-for-xaero)）

发布产物（含 native 二进制）的来源证明与验证方法见 `doc/build-verification.md`：每个 Release 附 `SHA256SUMS` 与 SLSA 构建来源证明（`gh attestation verify` 可验）。

测试三层（详见 `doc/testing.md`）：JVM 单测 → native 集成 → E2E 客户端 GameTest。

### 配色方案

内置三种配色方案，可通过侧面板设置切换：

- **Native**（默认） — C 侧原生生物群系颜色表
- **Vanilla** — Minecraft 原版颜色
- **Legacy** — 旧风格配色

### 国际化

界面文本支持中英文。`src/main/resources/assets/seed-map-for-xaero/lang/`：

- `en_us.json` — 英文
- `zh_cn.json` — 中文

### 技术栈

| 组件              | 说明                                                                                                            |
| ----------------- | --------------------------------------------------------------------------------------------------------------- |
| Minecraft         | 26.1.2（默认，无混淆映射）                                                                                       |
| Fabric Loom       | 1.17                                                                                                            |
| Fabric API        | 0.153.0+26.1.2（默认）                                                                                          |
| Xaero's World Map | 1.41.0（默认）                                                                                                  |
| cubiomes          | Git submodule（C 原生库），[Cubitect](https://github.com/Cubitect) 原作，[xpple](https://github.com/xpple) 维护 |
| Java              | 25（构建 / gradle daemon）                                                                                      |
| 构建工具          | Gradle + CMake                                                                                                  |

---

## 致谢

- **[cubiomes](https://github.com/xpple/cubiomes)** — 核心生物群系/结构/地形生成引擎。感谢原作者 [Cubitect](https://github.com/Cubitect) 创建这一出色的库，以及 [xpple](https://github.com/xpple) 的持续维护与增强。
- **[Xaero's World Map](https://modrinth.com/mod/xaeros-world-map)** — 本模组作为其附属运行。感谢 xaero96 开发了极佳的地图模组。
- **[zh.minecraft.wiki](https://zh.minecraft.wiki)** — 提供了 Minecraft 图标与本地化翻译。采用 [CC BY-NC-SA 3.0](https://creativecommons.org/licenses/by-nc-sa/3.0/) 协议授权。

## 许可证

MIT License © 2026 yuanlu (yuanlu.bid)
