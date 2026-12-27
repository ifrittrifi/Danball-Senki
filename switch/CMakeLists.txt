cmake_minimum_required(VERSION 3.20)
project(danball_senki C CXX)

# MESABO2_ROOT: folder repo MesaBO2-Switch. MESA_SDK: keluaran tools/fetch-sdk.sh miliknya.
include(${MESABO2_ROOT}/cmake/MesaBO2Switch.cmake)

get_filename_component(ROOT ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(P ${ROOT}/third_party/psprecomp)
file(GLOB GENERATED ${ROOT}/generated/*.c ${ROOT}/generated/ovl/*.c)
include(${CMAKE_CURRENT_LIST_DIR}/apply_hooks.cmake)
apply_hooks(GENERATED ${ROOT}/tools/hooks.txt ${CMAKE_CURRENT_BINARY_DIR}/hooked)
include(${CMAKE_CURRENT_LIST_DIR}/cheat_patches.cmake)
apply_cheats(GENERATED ${CMAKE_CURRENT_BINARY_DIR}/hooked)

add_executable(Danball-Senki
    main.c vk_present.c audio.c video.c psmf.c sharpen.c unlock.c ukur.c crash.c prof.c ${ROOT}/game/rpool.c ${ROOT}/game/hooks.c
    ${P}/src/cpu.c ${P}/src/mem.c ${P}/src/dispatch.c ${P}/src/ovl.c ${P}/src/interp.c ${P}/src/ctors.c ${P}/src/render.c ${P}/src/render_vk.c ${P}/src/ge_xform.c ${P}/src/vfpu.c
    ${P}/src/hle/hle.c ${P}/src/hle/sysmem.c ${P}/src/hle/threadman.c ${P}/src/hle/display.c
    ${P}/src/hle/ge.c ${P}/src/hle/ge_cek.c ${P}/src/hle/ge_kerja.c ${P}/src/hle/sascore.c ${P}/src/hle/iofilemgr.c ${P}/src/hle/misc.c
    ${GENERATED})
set_target_properties(Danball-Senki PROPERTIES C_STANDARD 11 C_EXTENSIONS ON LINKER_LANGUAGE CXX)
target_include_directories(Danball-Senki PRIVATE ${ROOT}/game ${P}/include ${ROOT}/generated ${ROOT}/generated/ovl)
target_compile_definitions(Danball-Senki PRIVATE __SWITCH__ _GNU_SOURCE PSP_MEM_FAST)
# -foptimize-sibling-calls: lompatan antar fungsi hasil terjemahan tidak boleh menumpuk stack.
# -O2 untuk semua, termasuk kode game hasil terjemahan; yang paling berat -O3 (di bawah).
target_compile_options(Danball-Senki PRIVATE -O2 -g0 -w -ffp-contract=off -fno-strict-aliasing -fwrapv
    -foptimize-sibling-calls -fno-var-tracking "SHELL:-include ${CMAKE_CURRENT_LIST_DIR}/nx_compat.h")
# Cutscene: dekoder H.264 dan ATRAC3+ dari FFmpeg (paket switch-ffmpeg).
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED libavcodec libavutil)
target_include_directories(Danball-Senki PRIVATE ${FFMPEG_STATIC_INCLUDE_DIRS})
target_link_directories(Danball-Senki PRIVATE ${FFMPEG_STATIC_LIBRARY_DIRS})
target_link_libraries(Danball-Senki PRIVATE MesaBO2::Runtime ${FFMPEG_STATIC_LIBRARIES})
# Pelacak crash (crash.c): abort() ikut dicatat; frame pointer dipakai untuk jejak panggilan.
target_link_options(Danball-Senki PRIVATE -Wl,--wrap=abort)
target_compile_options(Danball-Senki PRIVATE -fno-omit-frame-pointer)

nx_generate_nacp(dsw.nacp NAME "Danball Senki W" AUTHOR "homebrew" VERSION "0.1")
nx_create_nro(Danball-Senki NACP dsw.nacp ICON ${CMAKE_CURRENT_LIST_DIR}/icon.jpg)

# Penggambar berjalan per piksel di CPU: -O3 (~3x lebih cepat daripada -O1).
set_source_files_properties(${P}/src/render.c ${P}/src/ge_xform.c PROPERTIES COMPILE_OPTIONS -O3)
set_source_files_properties(video.c psmf.c sharpen.c unlock.c PROPERTIES COMPILE_OPTIONS -O3)
# Daftar gambar, Vulkan, matematika 3D (VFPU), dan pencampur suara.
set_source_files_properties(${P}/src/render_vk.c ${P}/src/hle/ge.c ${P}/src/vfpu.c ${P}/src/hle/sascore.c PROPERTIES COMPILE_OPTIONS -O3)
