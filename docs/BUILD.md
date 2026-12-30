# 构建公开版

## 工具

- Rust 与 `armv7a-none-eabi` 目标（`rustup target add armv7a-none-eabi`）。可用 XTH_CARGO 指定 Cargo。
- Python 3.13 或更新版本。
- Android SDK Platform 35、Build Tools 35.0.0、JDK 17。
- Android NDK r26d、CMake 3.22 或更新版本、Ninja。
- 从源码构建 FFmpeg 时使用 Linux，或能运行其 configure 与 GNU make 的适配环境。deps/build_ffmpeg.sh 的预置主机为 Linux/macOS，Windows 原生流程可使用预先在 Linux 构建的同架构依赖。

设置 ANDROID_HOME、ANDROID_NDK_HOME、JAVA_HOME。可用 CMAKE、NINJA 指定工具完整路径，ANDROID_BUILD_TOOLS 指定 Build Tools 目录。XTH_DEPS 可指定依赖输出目录，默认是 deps/out/arm64-v8a。

## 原生依赖

1. 在仓库根目录运行 `python scripts/prepare_deps.py`，验证 SHA256 后解压随仓库提供的 SDL3、shaderc、glslang、SPIRV 和 Opus 源码归档。
2. 设置 Android SDK/NDK 环境后运行 `bash deps/build_deps.sh arm64-v8a all`。shaderc 使用同目录中固定版本的 glslang、SPIRV-Headers 和 SPIRV-Tools。
3. 将 FFmpeg 9.0.2 官方源码解压到 deps/src/ffmpeg-9.0.2，或通过 XTH_FFMPEG_SOURCE 指定其源码目录，运行 `bash deps/build_ffmpeg.sh`。来源和 LGPL 文本保留在 src/android/app/src/main/assets/licenses/FFmpeg.txt。此脚本只启用 MOV、H.264、AAC 和文件协议，并生成可替换的 libmhguffmpeg.so。
4. `python scripts/build_native.py` 构建运行时并将本次输出及动态依赖放到 jniLibs。它不会复制历史 APK、历史原生主库或游戏库。

随仓库源码中直接构建的 whisper.cpp、libadrenotools、ENet、zstd、ImGui、volk 和 LSFG 无需另外下载预编译包。

## APK

运行 `python scripts/package.py`。脚本从 Maven Central 解析明确版本的 Java 库，使用 SDK 工具编译和打包，默认生成未签名 APK。

也可在 src/android 中使用 Gradle 8.12 构建，先完成原生构建，再运行 `./gradlew assembleRelease`。Gradle Java 依赖版本记录在 app/build.gradle 中。

如需签名，设置 XTH_KEYSTORE、XTH_KEY_ALIAS、XTH_STORE_PASSWORD、XTH_KEY_PASSWORD，然后运行 package.py。私钥及口令不在仓库内，脚本让 apksigner 从环境读取口令。自行签名的 APK 不能覆盖安装由不同证书签名的应用，切勿为更新而随意卸载导致应用私有数据丢失。

## 安装与游戏资料

构建 APK 后由使用者自行安装，选择自己的兼容游戏目录。仓库不提供安装遥控、设备自动部署或游戏库下载步骤。修改运行时需要保持与玩家自有游戏库的接口兼容。游戏文件与 Lossless.dll 不可放进公开构建输出。

## 已验证范围

公开版原生运行时已在 Windows/NDK r26d 下编译，安卓 Java、DEX 和 APK 流程单独验证。本次原生依赖沿用本机既有 SDL3、shaderc、FFmpeg 产物，没有把这些预编译产物上传源码仓库。全新机器从全部依赖源码重建、Linux FFmpeg 脚本和 Gradle 在线依赖下载没有在本次环境完整实测，不能承诺字节一致复现。历史 tests/legacy 还可能依赖当时的工作目录，不能把其全部视为可直接从干净检出运行的测试。
