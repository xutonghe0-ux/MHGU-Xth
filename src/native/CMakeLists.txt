# MHGU Recomp para Android: el runtime (libmain.so, lo que carga SDLActivity) y el código del juego recompilado
# (libmhgugame.so, generado desde el dump propio con `make gen`), equivalente al Makefile del port.
#
#   cmake -DMHGU_SRC=<MHGURecomp> -DDEPS=<deps/out/<abi>> -DGAMELIB_ID=... -DSHADER_ID=... -DMHGU_VERSION=...
cmake_minimum_required(VERSION 3.22)
project(mhgu-xth_android C CXX ASM)

option(MHGU_VK_DIAGNOSTIC "Collect a short Vulkan performance sample on Android startup" OFF)

set(S ${MHGU_SRC})
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

if(ANDROID_ABI STREQUAL "arm64-v8a")
  # ARMv8.2: LSE atomics (the guest's exclusives are compare-and-swap), fp16, dotprod; any phone since ~2018
  set(GENARCH -march=armv8.2-a)
else()
  set(GENARCH "")
endif()

# ---------------------------------------------------------------- runtime (libmain.so)
file(GLOB RT_SRC ${S}/runtime/*.c ${S}/runtime/hle/*.c ${S}/runtime/services/*.c ${S}/runtime/net/*.c
                 ${S}/runtime/nvn/vulkan/*.c)
file(GLOB RM_LUA_SOURCES ${S}/third_party/lua/src/*.c)
list(FILTER RM_LUA_SOURCES EXCLUDE REGEX "/(lua|luac)[.]c$")
list(APPEND RT_SRC ${RM_LUA_SOURCES})
include_directories(${S}/third_party/lua/src)

# Drop Baidu-sync conflict copies (filenames carry a Chinese "冲突文件" + timestamp suffix; cmd.exe can't compile GBK paths)
list(FILTER RT_SRC EXCLUDE REGEX "Administrator_20261109020619")
list(APPEND RT_SRC
  ${S}/runtime/nvn/objects.c ${S}/runtime/nvn/cmdbuf.c ${S}/runtime/nvn/frame_report.c ${S}/runtime/nvn/nvn_args.c ${S}/runtime/nvn/tegra.c
  ${S}/runtime/nvn/formats.c ${S}/runtime/nvn/backend_null.c ${S}/runtime/nvn/astc.c ${S}/runtime/nvn/bcn.c ${S}/runtime/nvn/maxwell/translate.c
  ${S}/runtime/platform/android.c ${S}/runtime/platform/android_gpu.c ${S}/runtime/platform/android_perf.c
  ${S}/third_party/lsfg/lsfg_chain.c ${S}/third_party/lsfg/lsfg_dll.c
  ${S}/third_party/volk/volk.c
  ${S}/updater/sha256.c)



set(IMGUI ${S}/third_party/cimgui)
set(IMGUI_SRC ${IMGUI}/cimgui.cpp ${IMGUI}/imgui/imgui.cpp ${IMGUI}/imgui/imgui_draw.cpp ${IMGUI}/imgui/imgui_tables.cpp
              ${IMGUI}/imgui/imgui_widgets.cpp ${IMGUI}/imgui/imgui_demo.cpp ${IMGUI}/imgui/backends/imgui_impl_vulkan.cpp)

# ENet (yuzu/eden room socket): C sources, native BSD sockets only; win32.c/compress.c unused on Android.
set(ENET ${S}/third_party/enet-recomp)
set(ENET_SRC ${ENET}/compress.c ${ENET}/callbacks.c ${ENET}/host.c ${ENET}/list.c ${ENET}/packet.c ${ENET}/peer.c
             ${ENET}/protocol.c ${ENET}/unix.c)

# ZSTD (eden ProxyPacket payload compression): single-thread static lib, common+compress+decompress only.
set(ZSTD ${S}/third_party/zstd-1.5.6/lib)
set(ZSTD_SRC
  ${ZSTD}/common/entropy_common.c ${ZSTD}/common/error_private.c ${ZSTD}/common/fse_decompress.c
  ${ZSTD}/common/pool.c ${ZSTD}/common/threading.c ${ZSTD}/common/xxhash.c ${ZSTD}/common/zstd_common.c
  ${ZSTD}/compress/fse_compress.c ${ZSTD}/compress/hist.c ${ZSTD}/compress/huf_compress.c
  ${ZSTD}/compress/zstd_compress.c ${ZSTD}/compress/zstd_compress_literals.c ${ZSTD}/compress/zstd_compress_sequences.c
  ${ZSTD}/compress/zstd_compress_superblock.c ${ZSTD}/compress/zstd_double_fast.c ${ZSTD}/compress/zstd_fast.c
  ${ZSTD}/compress/zstd_lazy.c ${ZSTD}/compress/zstd_ldm.c ${ZSTD}/compress/zstd_opt.c
  ${ZSTD}/decompress/huf_decompress.c ${ZSTD}/decompress/zstd_decompress.c ${ZSTD}/decompress/zstd_decompress_block.c
  ${ZSTD}/decompress/zstd_ddict.c)

# Offline in-game speech recognition. The quantized Chinese model is bundled as an Android asset.
set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(BUILD_SHARED_LIBS OFF)
set(WHISPER_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_CURL OFF CACHE BOOL "" FORCE)
set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
set(GGML_OPENMP OFF CACHE BOOL "" FORCE)
set(GGML_VULKAN OFF CACHE BOOL "" FORCE)
set(GGML_CUDA OFF CACHE BOOL "" FORCE)
set(GGML_METAL OFF CACHE BOOL "" FORCE)
set(GGML_OPENCL OFF CACHE BOOL "" FORCE)
set(GGML_BLAS OFF CACHE BOOL "" FORCE)
add_subdirectory(${S}/third_party/whisper.cpp ${CMAKE_CURRENT_BINARY_DIR}/whisper.cpp EXCLUDE_FROM_ALL)


# The UI font, built into the library (JetBrains Maple Mono: Latin + CJK + the controller glyphs), so
# the phone needs no font file next to the game data.
set(FONT ${S}/native/fonts/JetBrainsMapleMono-Regular.ttf)
set(FONT_OBJ ${CMAKE_CURRENT_BINARY_DIR}/jetbrains_font.o)
if(ANDROID_ABI STREQUAL "arm64-v8a")
  set(FONT_OBJ_FMT elf64-littleaarch64)
  set(FONT_OBJ_ARCH aarch64)
else()
  set(FONT_OBJ_FMT elf64-x86-64)
  set(FONT_OBJ_ARCH x86-64)
endif()
configure_file(${FONT} ${CMAKE_CURRENT_BINARY_DIR}/font.ttf COPYONLY)
add_custom_command(OUTPUT ${FONT_OBJ}
  COMMAND ${CMAKE_OBJCOPY} -I binary -O ${FONT_OBJ_FMT} -B ${FONT_OBJ_ARCH} font.ttf ${FONT_OBJ}
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  DEPENDS ${FONT}
  COMMENT "Embedding the UI font")
add_custom_target(font_obj DEPENDS ${FONT_OBJ})

file(GLOB RYUSRV ${S}/runtime/net/ryusrv/*.cpp)
set_source_files_properties(${RYUSRV} PROPERTIES COMPILE_OPTIONS "-std=c++20" INCLUDE_DIRECTORIES "${S}/runtime/net/ryusrv/shim;${S}/runtime/net/ryusrv")
set(WAMR_ROOT_DIR ${S}/third_party/wamr)
set(WAMR_BUILD_PLATFORM android)
set(WAMR_BUILD_TARGET AARCH64)
set(WAMR_BUILD_INTERP 1)
set(WAMR_BUILD_FAST_INTERP 1)
set(WAMR_BUILD_FAST_JIT 0)
set(WAMR_BUILD_AOT 1)
set(WAMR_BUILD_LIBC_WASI 0)
set(WAMR_BUILD_LIBC_BUILTIN 0)
set(WAMR_DISABLE_HW_BOUND_CHECK 1)
set(WAMR_DISABLE_STACK_HW_BOUND_CHECK 1)
include(${WAMR_ROOT_DIR}/build-scripts/runtime_lib.cmake)
add_library(xth_wamr STATIC ${WAMR_RUNTIME_LIB_SOURCE})
set_target_properties(xth_wamr PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(xth_wamr PRIVATE APP_THREAD_STACK_SIZE_DEFAULT=1048576 APP_THREAD_STACK_SIZE_MIN=24576)
set_source_files_properties(${S}/runtime/runtime_mod_wasm.c PROPERTIES COMPILE_DEFINITIONS RM_USE_WAMR=1)
set(GU_IMAGE "${CMAKE_BINARY_DIR}/../gu/armv7a-none-eabi/release/relink-gu")
set_source_files_properties(${S}/runtime/gu_content.c PROPERTIES COMPILE_DEFINITIONS "GU_IMAGE=\"${GU_IMAGE}\""
  OBJECT_DEPENDS "${GU_IMAGE}")
add_library(main SHARED ${RYUSRV} ${RT_SRC} ${S}/runtime/hle/offline_asr.cpp ${S}/runtime/overlay.cpp ${S}/runtime/settings_panel.cpp ${S}/runtime/touch.cpp
                        ${S}/runtime/encyclopedia_ui.cpp ${S}/runtime/binding_view.cpp ${S}/runtime/perfstats.cpp ${IMGUI_SRC} ${S}/runtime/nvn/vulkan/vma.cpp  ${ENET_SRC} ${ZSTD_SRC})

set(LIB_INC ${DEPS}/sdl3/include ${DEPS}/shaderc/include
            ${DEPS}/ffmpeg/include)
target_include_directories(main PRIVATE ${S}/runtime ${S}/third_party/vk_mem_alloc ${IMGUI} ${IMGUI}/imgui
                            ${ENET}/include ${ZSTD} ${S}/third_party/whisper.cpp/include ${LIB_INC})
target_compile_definitions(main PRIVATE GAMELIB_ID="${GAMELIB_ID}" SHADER_ID="${SHADER_ID}" MHGU_VERSION="${MHGU_VERSION}"
                            CIMGUI_NO_EXPORT
                           HAS_FCNTL=1 HAS_POLL=1 HAS_GETADDRINFO=1 HAS_GETNAMEINFO=1
                           HAS_INET_PTON=1 HAS_INET_NTOP=1 HAS_MSGHDR_FLAGS=1 HAS_SOCKLEN_T=1 HAS_OFFSETOF=1)
if(MHGU_VK_DIAGNOSTIC)
  target_compile_definitions(main PRIVATE MHGU_VK_DIAGNOSTIC=1)
endif()
target_compile_options(main PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2 -g -fno-strict-aliasing -Wall -Wno-unused-function
                       -Wno-unused-variable -Wno-unused-but-set-variable> -ffile-prefix-map=${S}=mhgu)
if(MHGU_DEV)  # (test builds: files/env.txt, files/control.txt; a public build reads neither)
  target_compile_definitions(main PRIVATE MHGU_DEV=1)
endif()
# Dear ImGui: as the Makefile's IMGUIFLAGS
set_source_files_properties(${IMGUI_SRC} ${S}/runtime/overlay.cpp ${S}/runtime/settings_panel.cpp ${S}/runtime/touch.cpp
  ${S}/runtime/perfstats.cpp PROPERTIES
  COMPILE_OPTIONS "-O2;-fvisibility=hidden;-w")
set_source_files_properties(${S}/runtime/nvn/vulkan/textures.c PROPERTIES COMPILE_OPTIONS "-O3")
set_source_files_properties(${ENET_SRC} PROPERTIES COMPILE_OPTIONS "-O2;-w")
set_source_files_properties(${ZSTD_SRC} PROPERTIES COMPILE_OPTIONS "-O2;-w")
set_source_files_properties(${S}/runtime/nvn/vulkan/vma.cpp PROPERTIES COMPILE_OPTIONS "-O2;-w")

add_library(SDL3 SHARED IMPORTED)
set_target_properties(SDL3 PROPERTIES IMPORTED_LOCATION ${DEPS}/sdl3/lib/libSDL3.so)
# FFmpeg: reuse the shipped libmhguffmpeg.so (ffmpeg 9.0.2) instead of rebuilding the static ffmpeg libs locally.
add_library(mhguffmpeg SHARED IMPORTED)
set_target_properties(mhguffmpeg PROPERTIES IMPORTED_LOCATION ${DEPS}/ffmpeg/lib/libmhguffmpeg.so)
# (the vk* of everything in it are volk's pointers, filled by runtime/platform/android_gpu.c: the system's driver, or the
# player's own through libadrenotools)
set(ADRENOTOOLS_GEN OFF)
add_subdirectory(${S}/third_party/libadrenotools adrenotools)
foreach(HOOK_TARGET hook_impl main_hook file_redirect_hook gsl_alloc_hook)
  target_link_options(${HOOK_TARGET} PRIVATE -Wl,-z,max-page-size=16384)
endforeach()
target_compile_definitions(main PRIVATE VK_NO_PROTOTYPES VK_USE_PLATFORM_ANDROID_KHR VMA_STATIC_VULKAN_FUNCTIONS=1
                           VMA_DYNAMIC_VULKAN_FUNCTIONS=0)
target_include_directories(main PRIVATE ${S}/third_party/volk)
target_compile_options(main PRIVATE "$<$<COMPILE_LANGUAGE:C,CXX>:SHELL:-include ${S}/third_party/volk/volk.h>")
add_dependencies(main font_obj)
# Three independent transports; Opus and Rust support the Relink mode.
target_link_libraries(main PRIVATE xth_wamr ${FONT_OBJ} SDL3 mhguffmpeg adrenotools whisper
  ${DEPS}/shaderc/lib/libshaderc_combined.a android log dl m z)
# The game code library binds the runtime's functions (rt_dispatch, the NEON helpers...) by name: all exported.
# The static libraries stay inside.
target_link_options(main PRIVATE -Wl,--exclude-libs,ALL -Wl,--export-dynamic -Wl,-z,nostart-stop-gc)

# ---------------------------------------------------------------- game code (libmhgugame.so)
if(EXISTS ${GEN}/main)
  file(GLOB GEN_SRC ${GEN}/main/*.c ${GEN}/sdk/*.c)
  add_library(mhgugame SHARED ${GEN_SRC} ${S}/tools/gamelib_entry.c)
  target_include_directories(mhgugame PRIVATE ${S}/runtime)
  # Match the game code compile flags; GAMELIB_ID is shared through the Android asset.
  target_compile_options(mhgugame PRIVATE -O2 -fno-strict-aliasing -ffp-contract=off -fno-math-errno -Wno-return-type
    -Wno-unused-label -Wno-parentheses-equality -Wno-unused-value -fvisibility=hidden ${GENARCH} -w
    -fno-stack-protector -U_FORTIFY_SOURCE -g0 -fno-plt)  # (the NDK adds stack checks and debug info: not for this code)
  set_property(SOURCE ${S}/tools/gamelib_entry.c APPEND PROPERTY COMPILE_DEFINITIONS GAMELIB_ID="${GAMELIB_ID}")
  target_link_libraries(mhgugame PRIVATE main)
  # the recompiled code jumps far: no range limits from the linker's thunks matter, but keep sections apart
  target_link_options(mhgugame PRIVATE -Wl,-z,max-page-size=16384)
endif()
target_link_options(main PRIVATE -Wl,-z,max-page-size=16384)


option(MHGU_GP_DIAGNOSTIC "Bounded observation-only GP trace" OFF)
if(MHGU_GP_DIAGNOSTIC)
  target_compile_definitions(main PRIVATE MHGU_GP_DIAGNOSTIC=1)
endif()
