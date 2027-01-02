# Seed Map For Xaero — AGENTS.md

## Build & Run

**多版本构建（Stonecutter 单源码树）**：`versions/<MC 版本>/` 每目录一个节点
（`:1.21.11` legacy 线 + `:26.1`/`:26.1.1`/`:26.1.2`/`:26.2`/`:26.3` modern 线），
共享根 `src/`。活跃节点 = `vcsVersion`（26.1.2）直接编译源码树；其余节点经
`stonecutterGenerate` 处理到 `versions/<节点>/build/generated`。

```bash
git submodule update --init                        # cubiomes submodule
python3 tools/check_switch_normalized.py           # 检查工作树 26.1.2 规范态（提交前）
./gradlew :26.1.2:build :1.21.11:build -x compileNativeWindows   # 双变体构建
./gradlew :26.1.2:runClient                        # launch Minecraft (per node)
./gradlew :26.1.2:modJar :1.21.11:modJar           # 发布产物别名（jar / remapJar）
```

**Java 25 required**（gradle daemon）；legacy 节点 `--release 21` 由 JDK25 javac 交叉编译。

**C 编译器需 GCC ≥ 11 / clang ≥ 11**（cubiomes 用 C23 形参名）；`compileNative` 会自动在
`gcc-14`/`gcc-13`/`clang-21`/`clang` 中挑第一个可用的（可用 `CC=` 覆盖）。老发行版默认
`cc` 可能是 GCC 9，直接 `cmake` 手动配置时需显式 `-DCMAKE_C_COMPILER=gcc-14`。

⚠ stonecutter replacements 是**双向**的（条件假侧应用反向替换）——改
`stonecutter.gradle.kts` 前先全库 grep 验证正反两向目标串唯一性，并同步
`tools/check_switch_normalized.py` 的 `TOKEN_RULES`；共享树必须保持 26.1.2
规范化状态（pr-check 有静态守卫）。

⚠ **不要用 switch 任务往返**（`stonecutterSwitchToX` / "Set active project to X"）：
它们只改 controller 的 `active` 行 + 把 `versions/<节点>/build/generated` 拷回
src/，而 vcs 节点（26.1.2）的 generate 是**原样拷贝** —— 切走后"切回来"不会
修复树，反而会留下替换词污染（实测 2026-11）。构建/测试任意节点都不需要切换；
若临时切到其他版本语境编辑（IDE 补全），编辑完必须 `git checkout -- .` 还原，
恢复方式只有 git（详见 `tools/check_switch_normalized.py` 模块注释）。

Benchmark: add `-DDEBUG_TIMINGS=ON` to cmake configure.

Skip native entirely: `-PskipNativeBuild`. Skip Windows only: `-PskipNativeWindows`.
Local overrides via `gradle.local.properties` (gitignored, same key format).
依赖版本（fabricApi/Xaero 线）真值源 = `versions.json`（节点行）；`-P` 可覆盖。

## Testing

三层测试（详见 `doc/testing.md`）：JVM 单测 → native 集成 → E2E 客户端 GameTest。

```bash
./gradlew :26.1.2:build :1.21.11:build -x compileNativeWindows   # JVM 单测 + native 集成（按节点）
cmake -S src/main/c -B build-test -DCMAKE_BUILD_TYPE=Release
cmake --build build-test --target xsmtest && ./build-test/xsmtest   # C 单测
./gradlew :26.1.2:runProductionClientGameTest -PskipNativeWindows=true      # E2E（真实启动 MC）
./gradlew :26.1.2:runProductionClientGameTestUniversal -PskipNativeWindows=true \
  -PuniversalJar="$(find versions/26.1.2/build/libs -name 'seed-map-for-xaero-*.jar' ! -name '*-sources.jar' | head -1)"
# legacy E2E: :1.21.11:runProductionClientGameTestUniversal + versions/1.21.11/build/libs 下 jar
# （复用预构建发布 jar；排除 -sources.jar，其 fabric.mod.json 是未展开的 ${version} 模板）
```

**双发布 jar**（`X.Y.Z+mc26.x` / `X.Y.Z+mc1.21.11`，后缀 = versions.json 行 `artifactVersion`）：
- **modern universal**（`:26.1.2`）：`"minecraft": ">=26.1"` 通吃 26.1–26.3，编译目标 = 本线最老 Xaero（versions.json 行 `xaeroOldest`），搬家 API 经 compat/ 反射缝适配
- **legacy**（`:1.21.11`）：`">=1.21.11 <1.22"`，mojmap→intermediary remap，compat 直调

CI (`matrix-test.yml`)：`test` = 每节点 × oldest/newest Xaero 编译+JUnit（源码兼容预警），
`build-universal` = 双 jar artifact，`universal-e2e` = 按行 artifact 字段选 jar 在全部
MC × newest Xaero 上跑。未来破坏性 MC 变更由 E2E 随 versions.json 增长暴露；
**新增支持版本 = 建 `versions/<MC>/` 节点目录 + settings.gradle 注册**（resolver
按节点目录过滤行）。CI 所有 gradle 调用经 `tools/gradle_retry.sh` 包装：仅对
瞬时网络类失败（429 限流/连接错误，特征匹配）重试，真编译错误立即退出。

版本参数：依赖版本（fabricApi/Xaero 线/minimap）真值源 = `versions.json`，build.gradle 按 `fabricApiVersion`/`xaeroMapLine`/`xaeroMinimapVersion` 等 camelCase key 读取并支持 CI `-P` 覆盖（缺省取 versions.json 行）；Xaero 端点用**节点作用域** key `-PxaeroMapVersion.<节点>=<版本>`（`-P` 是 build 全局属性，会波及所有节点，禁用全局 `xaeroMapVersion`——曾毒化兄弟节点致矩阵全挂）。
CI 矩阵 + E2E 定义在 `.github/workflows/matrix-test.yml`。

### CI 触发矩阵（单人开发流程，GitHub Flow）

开发流程（GitHub Flow，无 develop）：feature 分支（`dev/xxx`、`fix/xxx`）从 master 拉出，**PR → master 跑完整门禁**（`gate` + `build-gate` required checks 全绿 + 分支基于最新 master 才能合，管理员可绕过）；master 推送再次全量确认；tag 触发的 build 供发版引用。PR 描述写 `fixes #<issue>`，合入 master 时自动关闭 issue。

| 触发 | `pr-check.yml` | `matrix-test.yml` | `build.yml` |
| ---- | -------------- | ----------------- | ----------- |
| `dev/xxx`、`fix/xxx` 推送 | ✅ 快速检查（C 单测 + JUnit + JAR） | — | — |
| PR → master | —（跳过，避免与全量重复） | ✅ 版本矩阵 + E2E（聚合 `gate`） | ✅ 全平台 native + 打包（聚合 `build-gate`） |
| master 推送 | — | ✅ 版本矩阵 + E2E（聚合 `gate`） | ✅ 全平台 native + 打包（聚合 `build-gate`） |
| tag `v*` 推送 | — | — | ✅ 全平台 native + 打包 |
| PR → 非 master 分支 | ✅ 快速检查 | — | — |
| 手动 | — | ✅ | build-test-jar / release |

master 的 branch protection：required checks 为固定名聚合 job `gate`（matrix-test.yml）+ `build-gate`（build.yml）——动态矩阵 job 名含版本号（如 `test (26.1 / 1.41.0)`）会随 versions.json 增长而变，reusable workflow 调用的 check 名是 `调用job / 被调job` 格式，都不宜直接作 required check；另要求分支基于最新 master（up-to-date）。

手动触发支持在任意分支/提交跑全量门禁：`matrix-test.yml` / `build.yml` / `build-test-jar.yml` 均有可选 `ref` input（分支/tag/SHA，默认 = dispatch 时选的 ref）：

```bash
gh workflow run matrix-test.yml --ref dev/xxx          # 版本矩阵 + E2E
gh workflow run build.yml --ref dev/xxx                # 全平台 native + 打包
gh workflow run build.yml --ref dev/xxx -f ref=<SHA>   # 任意提交（-f ref 优先于 --ref）
```

### CI 工具链固定（toolchain-versions.json）

`.github/toolchain-versions.json` 记录"最后一次验证通过"的 CI 工具链版本（**固定包语义，非 pin**，无 pin/解钉状态）：Windows msys2 编译链各包精确版本 + Android NDK 版本。`reusable-native-build.yml` 每次构建按记录精确安装（msys2 为 setup-msys2 装好依赖后 `pacman -U` 覆盖；NDK 为按记录下载）。`refresh-toolchain.yml` 每周二用 `tools/resolve_toolchain.py` 算出最新候选，在 `ci/toolchain-bump` 分支跑完整门禁（build + matrix-test），全绿才快进推 master，失败则红字退出（邮件通知）、JSON 维持不变。快进直推用 repo secret `ADMIN_TOKEN`（**classic PAT**，`ghp_`，repo scope）：required status checks 无 per-actor bypass（classic branch protection 的 enforce_admins=false 对 status checks 实际不生效，GH006 实证），故保护已迁移到 **ruleset `master-branch-protection`**（required checks gate/build-gate + strict + 禁删分支，bypass = Repository admin/Always）。凭证实证：**PAT（ghp_/github_pat_）推送同样享受 bypass**（本地空 commit 双向验证）；早前"PAT 被拒"的结论是 extraheader 架空污染样本所致的误判。两个 refresh workflow 的 checkout 必须 `persist-credentials: false`：否则 checkout 写入的 http.extraheader（内嵌 GITHUB_TOKEN）覆盖 push URL 凭证，实际以 github-actions[bot] 推送必被拒。PAT 过期/失效症状 = GH006/GH013 红字（refresh 已带报错增强），refresh-versions.yml 同依赖。未入 JSON 的项（刻意维持浮动）：Linux apt（ubuntu-24.04 内稳定）、JDK 25（major 属支持矩阵决策）、macOS brew cmake（无轻量快照手段，低风险）。macOS/Windows runner label 已钉死（macos-15 / windows-2025）。

## Native build pipeline

Single **universal JAR** bundles all native libs in one `native/native.tar.xz`; `Xsm.loadNativeLibrary` 按 `os.name` × `os.arch` × Android 解压当前平台条目到 `<tmpdir>/xsm-native/<mod版本>-<os>-<arch>/` 后 `System.load`。归档内布局：

```
native/linux/x86_64/libxsmcore.so    glibc（桌面/服务器，Linux x64）
native/linux/aarch64/libxsmcore.so   glibc（树莓派/ARM 云等）
native/android/arm64/libxsmcore.so   bionic/NDK —— FCL/Pojav 真机（★关键）
native/android/x86_64/libxsmcore.so  bionic/NDK（FCL 模拟器/罕见 x86 Android）
native/macos/universal/libxsmcore.dylib   universal，arm64+x86_64 一个文件
native/windows/x86_64/xsmcore.dll
```

- Release 产物统一 `-s` 链接 strip（CMakeLists）
- xz 解压库 `org.tukaani:xz` 经 `include` 嵌套进 `META-INF/jars/`（Fabric loader 加入 classpath），编译期 `implementation`；打包用 buildscript 同一库（`packNativeTarXz`）。

- **Android ≠ Linux-aarch64**：FCL/Pojav 的 JVM 链接 bionic（无版本化 SONAME），glibc 交叉编译的 `.so` 加载不了。必须用 Android NDK（`compileNativeAndroid`，需 `-PndkPath=<ndk>` 或 `ANDROID_NDK_HOME`）。FCL 用 `checkElfIsAndroid()`（DT_NEEDED 无 `libc.so.6`）判断。
- macOS universal：`compileNative` 在 mac 上自动加 `-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64`，一个 dylib 覆盖 Intel + Apple Silicon。
- Linux aarch64：CI 用原生 arm64 runner 构建；本地可用 `compileNativeLinuxArm`（`aarch64-linux-gnu-gcc` 交叉，glibc，见 `linux-arm-toolchain.cmake`）。
- native 传输层 = **JNI-only**（手写 `XsmNative.java` stub + `xsm/apis/jni.cpp` 导出层），
  全 MC 线共用；新增 C API 同步改三处：`all.h` + `XsmNative.java` + `jni.cpp`。
- `clean` deletes `src/main/c/build*`（native 产物目录全节点共享）。
- Windows cross-compile: `compileNativeWindows` via MinGW (`mingw-toolchain.cmake`).
- CI 编译 job 各自产出 `src/main/c/build/<target>/`，汇总进 JAR。全平台 native 矩阵（5 个 compile job）统一在 `reusable-native-build.yml`；下载 natives + 打包 universal JAR 统一在 `reusable-package.yml`（含 JAR 内置校验）。`build.yml`（master/tag push + PR → master）、`release.yml`、`build-test-jar.yml` 均通过 `uses:` 调用这两个可复用 workflow；feature 分支/PR 的快速检查在 `pr-check.yml`。

## Release

`workflow_dispatch` in `.github/workflows/release.yml` with patch/minor/major choice. **Tag-only**（无 bump commit，不触碰受保护的 master）：按最新可达 `v*` tag 计算 bump，在 master HEAD 打 tag 并推送，然后 builds native matrix, publishes to CurseForge first (projectId `1774452`, secret `CURSEFORGE_TOKEN`; failure blocks Modrinth + GitHub Release), then Modrinth (projectId `UoJSF4vW`), creates GitHub Release.

CurseForge 发布用 `.github/scripts/publish_curseforge.py`，按 `versions.json` 的 `artifact` 家族分两次上传双 JAR（modern `+mc26.x` 覆盖 26.x 行 + Java 25；legacy `+mc1.21.11` 覆盖 1.21.11 + Java 21），并附带 Environment 组的 `Client`（CF 强制要求，缺失报 1021）与 Fabric；displayName 为 `vX.Y.Z (mc26.x)` / `vX.Y.Z (mc1.21.11)`。CF 的数字 `gameVersions` ID 实时从 Upload API（`/api/game/version-types`、`/api/game/versions`）解析：同名条目按 type 过滤未知/Addons 并优先精确类型——无需维护 ID 映射表。离线测试：`CF_FIXTURE_DIR=<dir>`（含 `version-types.json` / `game-versions.json`）+ `--dry-run`。

版本号单一事实源是 git tag，由 `build.gradle` 顶部算法确定性计算：HEAD == tag 且干净 → `X.Y.Z`；否则 → `X.Y.Z+<n>.<hash>[.dirty]`（dirty 含 untracked）。CI 各 job checkout 需 `fetch-depth: 0` + `fetch-tags: true`；`-Pmod_version=...` 可手动覆盖（调试/复现 release 构建）。

`build-test-jar.yml`（workflow_dispatch）：手动产一个 universal JAR 供人工测试，无 bump/tag/发布（调用 `reusable-native-build` + `reusable-package`）。`ref` input 指定分支/tag/SHA（默认 = dispatch 时选的 ref，与 matrix-test/build 一致），`runTests` 开关打包时的 C 单测。产物含内置校验：打包后逐项断言 JAR 内含全平台 6 个 native 文件。

## Architecture

### Source layout

Folder-scoped docs (see the `AGENTS.md` in each tree — loaded automatically when reading files there):

```
src/client/java/bid/yuanlu/seedmap4xaero/
├── client/            # mixin + render pipeline (client/AGENTS.md)
│   ├── configs/       # AGENTS.md: config persistence (JSON v2) & multiplayer; perf/ = 全局性能配置
│   ├── command/       # AGENTS.md: /sm4x 客户端命令（种子历史 list/remove）
│   ├── nativeapi/     # Xsm.java (System.load + 数组传输), XsmNative.java (手写 JNI stub, 提交)
│   ├── cache/         # AGENTS.md: LRU 瓦片缓存/调度器/预生成, sparse structures, strongholds, tile coords
│   ├── compat/        # 跨版本兼容层: 版本敏感 MC API 唯一允许的 import 点 (doc/compat-layer.md)
│   ├── mixin/         # mixins — table in client/AGENTS.md
│   ├── render/        # BiomeColorTable + 3 providers (Native/Vanilla/Legacy)
│   ├── structure/     # AGENTS.md: 结构运行时 — StructureType + 图标/交互/访问检测
│   ├── biome/         # BiomeType (sprite index, loaded from biomes.ini)
│   ├── gui/           # AGENTS.md: SeedMapPanel 协调器 + PanelSection 三区块 (Biome/Struct/Perf) + BatchActionRow + VersionDropdown + XsmIconButton
│   └── accessor/      # SeedMapToggleAccessor interface
└── utils/             # BitSetView (immutable BitSet wrapper)
src/client/resources/assets/seed-map-for-xaero/textures/icons/   # biomes.png, structures.png, structures_plain.png, biomes.ini, structures.ini
src/main/
├── java/…/XaeroSeedMap.java   # ModInitializer + Identifier id() helper
├── resources/          # fabric.mod.json + mixins json + lang/ + icon.png
└── c/                # cubiomes submodule + xsm/ (AGENTS.md: C API & gotchas)
src/gametest/         # E2E client gametest (see doc/testing.md)
src/test/             # JUnit 单测 + native 集成测试 (see doc/testing.md)
src-modern/           # modern 线专属源码（compat 反射版 CompatGui/CompatTextures）
src-legacy/           # legacy 线专属源码（compat 直调版，loom remap 替代反射）
versions/             # stonecutter 节点（每 MC 版本一个目录，gradle.properties 仅 loader/minecraft_dep）
stonecutter.gradle.kts  # controller：活跃版本 + 双向 replacements（机械改名）
tools/                # resolve_versions.py, gen_biomes_icon.py, gen_structures_icon.py, generate_lib_src.py, check_compat_imports.sh (版本敏感 import guardrail，pr-check 强制执行)
```

### Cross-cutting rules

- All UI strings go through i18n (`Component.translatable` / `I18n.get`) — add both `en_us.json` and `zh_cn.json`
- LSP maybe shows false errors when edit java files — only `./gradlew build` is authoritative
- Config persistence is **JSON v2** (`server_config.json` / `structure_settings.json` / `global/perf_config.json` / `marks/` regional shards); legacy binary `.sm4x` auto-migrates on load, then renames to `*.legacy`. Load fallback chain: `.json` → `.json.old` → `.sm4x` (migrate) → `.sm4x.old` → fresh (details in `configs/AGENTS.md`)
- 性能设计（内存模型/调度/prefetch 论证/磁盘缓存规范）见 `doc/perf.md`

## Dependencies

| Dependency      | Source                                                 |
| --------------- | ------------------------------------------------------ |
| Xaero World Map | `xaero.map:xaeroworldmap-fabric-<MC线>:<版本>`，真值源 = `versions.json` 行（每节点编译目标 = 行内 `xaeroOldest`，26.1.2 行当前 = 1.40.14） |
| cubiomes        | `src/main/c/cubiomes/` git submodule → `libxsmcore.so` |
| stonecutter     | Gradle plugin 0.10（多版本单源码树）+ loom-back-compat 0.4.3 |

### Dependencies src

- `refs/lib_src/xaeroworldmap` Xaero World Map source code (decompiled)
- `refs/lib_src/xaerolib` XaeroLib source code (decompiled)
