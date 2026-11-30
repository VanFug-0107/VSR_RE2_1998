cmake_minimum_required(VERSION 3.18.1)
project("vsr_re2")
enable_language(C CXX ASM)

set(CORE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/core")
set(CORE_DIR "${CORE_ROOT}/libpcsxcore")
set(SPU_DIR "${CORE_ROOT}/plugins/dfsound")
set(GPU_DIR "${CORE_ROOT}/plugins/gpulib")
set(CDR_DIR "${CORE_ROOT}/plugins/cdrcimg")
set(FRONTEND_DIR "${CORE_ROOT}/frontend")
set(NEON_DIR "${CORE_ROOT}/plugins/gpu_neon")
set(DYNAREC_DIR "${CORE_ROOT}/libpcsxcore/new_dynarec")
set(DEPS_DIR "${CORE_ROOT}/deps")
set(LIBRETRO_COMMON "${DEPS_DIR}/libretro-common")
set(LCHDR "${DEPS_DIR}/libchdr")
set(LCHDR_LZMA "${LCHDR}/deps/lzma-26.02")
set(LCHDR_ZSTD "${LCHDR}/deps/zstd-1.5.7")

include_directories(
    ${CORE_ROOT}/include ${DEPS_DIR}/crypto ${LIBRETRO_COMMON}/include
    ${LCHDR}/include ${LCHDR_LZMA}/include ${LCHDR_ZSTD}
)

add_definitions(
    -ffast-math -DHAVE_LIBRETRO -DNO_FRONTEND -DANDROID -DREARMED
    -DP_HAVE_MMAP=1 -DP_HAVE_PTHREAD=1 -DP_HAVE_POSIX_MEMALIGN=1
    -DUSE_LIBRETRO_VFS -DHAVE_CHD -DCHDR_SYSTEM_ZLIB -DZ7_LZMA_DEC_OPT
    -DHAVE_ARI64=1 -DHAVE_GPU_NEON=1 -DNDRC_THREAD -DHAVE_RTHREADS
    -DNEON_BUILD -DTEXTURE_CACHE_4BPP -DTEXTURE_CACHE_8BPP -DGPU_NEON -DSIMD_BUILD
    -DUSE_ASYNC_CDROM -DUSE_ASYNC_GPU -DUSE_ASYNC_SPU -DGIT_VERSION="vsr-re2"
)

file(GLOB LCHDR_SRC "${LCHDR}/src/*.c")
file(GLOB ZSTD_COMMON_SRC "${LCHDR_ZSTD}/common/*.c")
file(GLOB ZSTD_DECOMP_SRC "${LCHDR_ZSTD}/decompress/*.c")

set(EMU_SOURCES
    ${CORE_DIR}/cdriso.c ${CORE_DIR}/cdrom.c ${CORE_DIR}/cdrom-async.c
    ${CORE_DIR}/cheat.c ${CORE_DIR}/database.c ${CORE_DIR}/decode_xa.c
    ${CORE_DIR}/mdec.c ${CORE_DIR}/misc.c ${CORE_DIR}/pad.c
    ${CORE_DIR}/plugins.c ${CORE_DIR}/ppf.c ${CORE_DIR}/psxbios.c
    ${CORE_DIR}/psxcommon.c ${CORE_DIR}/psxcounters.c ${CORE_DIR}/psxdma.c
    ${CORE_DIR}/psxevents.c ${CORE_DIR}/psxhw.c ${CORE_DIR}/psxinterpreter.c
    ${CORE_DIR}/psxmem.c ${CORE_DIR}/r3000a.c ${CORE_DIR}/sio.c
    ${CORE_DIR}/spu.c ${CORE_DIR}/gpu.c ${CORE_DIR}/gte.c
    ${CORE_DIR}/gte_nf.c ${CORE_DIR}/gte_divider.c
    ${CORE_DIR}/gte_arm64.S ${CORE_DIR}/gte_nf_arm64.S
    ${SPU_DIR}/dma.c ${SPU_DIR}/freeze.c ${SPU_DIR}/registers.c
    ${SPU_DIR}/spu.c ${SPU_DIR}/out.c ${SPU_DIR}/nullsnd.c
    ${GPU_DIR}/gpu.c ${GPU_DIR}/prim.c ${GPU_DIR}/vout_pl.c ${GPU_DIR}/gpu_async.c
    ${CDR_DIR}/cdrcimg.c
    ${FRONTEND_DIR}/main.c ${FRONTEND_DIR}/plugin.c ${FRONTEND_DIR}/cspace.c
    ${FRONTEND_DIR}/libretro.c ${FRONTEND_DIR}/pcsxr-threads.c
    ${DYNAREC_DIR}/new_dynarec.c ${DYNAREC_DIR}/pcsxmem.c
    ${DYNAREC_DIR}/emu_if.c ${DYNAREC_DIR}/linkage_arm64.S
    ${NEON_DIR}/psx_gpu/psx_gpu_simd.c ${NEON_DIR}/psx_gpu_if.c
    ${LIBRETRO_COMMON}/compat/compat_posix_string.c
    ${LIBRETRO_COMMON}/compat/fopen_utf8.c
    ${LIBRETRO_COMMON}/compat/compat_strl.c
    ${LIBRETRO_COMMON}/encodings/encoding_utf.c
    ${LIBRETRO_COMMON}/file/file_path.c
    ${LIBRETRO_COMMON}/file/file_path_io.c
    ${LIBRETRO_COMMON}/file/retro_dirent.c
    ${LIBRETRO_COMMON}/streams/file_stream.c
    ${LIBRETRO_COMMON}/streams/file_stream_transforms.c
    ${LIBRETRO_COMMON}/string/stdstring.c
    ${LIBRETRO_COMMON}/string/rstrtod.c
    ${LIBRETRO_COMMON}/time/rtime.c
    ${LIBRETRO_COMMON}/vfs/vfs_implementation.c
    ${LIBRETRO_COMMON}/features/features_cpu.c
    ${LCHDR_SRC} ${LCHDR_LZMA}/src/LzmaDec.c ${LCHDR_LZMA}/Asm/arm64/LzmaDecOpt.S
    ${ZSTD_COMMON_SRC} ${ZSTD_DECOMP_SRC}
)

add_library(retro SHARED ${EMU_SOURCES})
target_link_libraries(retro z log android)

add_library(main SHARED re2_native.cpp)
target_link_libraries(main log android dl)
