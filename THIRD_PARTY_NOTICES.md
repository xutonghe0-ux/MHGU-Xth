# 第三方来源与许可

原有文件内的版权行、SPDX 和随包许可均保留。下面是导航表，不能代替具体许可证正文。

| 来源 | 用途 | 许可及说明 |
| --- | --- | --- |
| MHGURecomp、LAS Recomp、Forge | 运行时、翻译器、覆盖界面等基础 | 原有 MIT 声明见 src/android/app/src/main/assets/licenses |
| Native 0.1.6 及以前的实际取用部分 | 安卓兼容基础 | 按实际 MIT 来源保留，不宣称覆盖后续受限版本 |
| 本地 Relink 0.3.8 的实际取用部分 | 安卓与运行时改进 | 保留对应版本 MIT 声明，不将当前上游新许可倒用于所有旧文件 |
| NovemLaurant / MHGU-CraftWheel | 轮盘、道具及猎猫相关逻辑来源 | 按维护者报告的作者许可使用并署名。游戏提取图集已替换，不声称该作者许可覆盖 CAPCOM 素材 |
| Bawts / MHGU-Mod | 弓箭大修瞄准参考与实现来源 | 按维护者报告的作者许可使用并署名。原始许可记录由维护者保留 |
| Eden、lsfg-vk | LSFG 移植与大厅相关来源 | GPL-3.0-or-later。具体见 src/third_party/lsfg 与各文件声明，组合发行遵守 GPL |
| SDL3 | 安卓窗口、输入与音频 | zlib，源码归档位于 src/third_party/sdl3 |
| shaderc、glslang、SPIRV | 着色器编译 | 各自 Apache/BSD 等许可，原文在固定源码归档内，提取校验见 deps/SOURCE-ARCHIVES.json |
| Dear ImGui、cimgui、volk、VMA | UI 与 Vulkan | 保留各目录或头文件中的 MIT 声明 |
| libadrenotools、linkernsbypass | 玩家自选驱动集成 | 保留各子目录 LICENSE |
| ENet、zstd、whisper.cpp | 网络、压缩、语音运行库 | 保留各目录 LICENSE/COPYING，无语音模型随包 |
| FFmpeg | 本地影片解码 | LGPL-2.1-or-later，独立共享库及源码构建配置，见 deps/build_ffmpeg.sh |
| JetBrains Maple Mono | 字体 | SIL OFL 1.1，见 src/native/fonts/OFL.txt |
| OkHttp、Okio、Kotlin、JetBrains annotations | 安卓网络与基础库 | Apache-2.0 等，固定依赖版本记录在 app/build.gradle 和 scripts/package.py |

Lossless.dll 属于玩家另行获得的专有文件，仓库不包含它，也不授予其许可。游戏程序、资源与商标不属于本项目的 GPL 授权范围。

历史随包声明保留了某些已移除组件的文本，以保存来源信息。是否实际进入本公开版构建，应以当前 CMake、Gradle、打包脚本和源码清单为准。
