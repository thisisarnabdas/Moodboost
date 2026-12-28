# SPDX-License-Identifier: GPL-3.0-or-later
# Third-party native dependencies.
include_guard(GLOBAL)

include(FetchContent)

# 1. OpenSSL 3 (AES-GCM, AES-KW, PBKDF2, CSPRNG for cjose).
# Required on every platform, including macOS, because cjose links it directly.
find_package(OpenSSL 3.0 REQUIRED)

# 2. Jansson 2.14 (MIT) — vendored, static, required internally by cjose.
# Written and maintained independently at https://github.com/akheron/jansson.
set(JANSSON_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(JANSSON_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(JANSSON_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JANSSON_WITHOUT_TESTS ON CACHE BOOL "" FORCE)
set(JANSSON_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/jansson EXCLUDE_FROM_ALL)
target_include_directories(jansson PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third_party/jansson/src>
    $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/third_party/jansson/include>
)
add_library(Jansson::Jansson ALIAS jansson)

# 3. cjose 1.0.0 development snapshot pinned to commit
#    e9938d0989335aa81bb4aec07dae7fc3e97a6e43 (MIT, vendored, static).
#    PBES2-HS512+A256KW and JWE JSON serialization come from this upstream
#    implementation; Moodboost only supplies the header/payload policy.
set(Jansson_VERSION "2.14" CACHE STRING "" FORCE)
set(CJOSE_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(CJOSE_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(CJOSE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CJOSE_ENABLE_RSA1_5 OFF CACHE BOOL "" FORCE)
set(CJOSE_ENABLE_ML_DSA OFF CACHE BOOL "" FORCE)
# PBES2 policy compiled into cjose as well as validated by VaultService:
# never produce below 300k, default 600k, never accept below 300k or above 1M.
set(CJOSE_JWE_PBES2_MIN_ITERATIONS 300000 CACHE STRING "" FORCE)
set(CJOSE_JWE_PBES2_MIN_ACCEPTED_ITERATIONS 300000 CACHE STRING "" FORCE)
set(CJOSE_JWE_PBES2_DEFAULT_ITERATIONS 600000 CACHE STRING "" FORCE)
set(CJOSE_JWE_PBES2_MAX_ITERATIONS 1000000 CACHE STRING "" FORCE)
set(MOODBOOST_BUNDLED_CJOSE ON)
add_subdirectory(third_party/cjose EXCLUDE_FROM_ALL)

# Third-party targets never inherit first-party experiments: no AUTOMOC/AUTORCC
# scanning (qt_standard_project_setup enables both globally), no unity, no LTO
# bitcode for third-party code (link time + RAM), regardless of the opt-ins.
foreach(_mb_third_party IN ITEMS
        jansson cjose_objects cjose_static)
    if(TARGET ${_mb_third_party})
        set_target_properties(${_mb_third_party} PROPERTIES
            # Static third-party libs are linked into shared QML modules
            # (e.g. libcompanion_qml_module.so); without PIC the Linux
            # link fails with R_X86_64_PC32 relocation errors.
            POSITION_INDEPENDENT_CODE ON
            AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
            UNITY_BUILD OFF
            INTERPROCEDURAL_OPTIMIZATION OFF
            INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF
            INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO OFF)
        # Sections only so unused third-party code dead-strips at final link.
        moodboost_apply_dead_strip(${_mb_third_party})
    endif()
endforeach()

# 4. MNN 3.6.2 (Apache-2.0) — CPU-only static LLM runtime for companion_core.
# Pinned to the 3.6.2 tag archive (commit
# 7e3c6fb5225d3ccf22807ee641332669df34650d); URL_HASH is the SHA-256 of that
# tarball. The model itself is downloaded at runtime, never bundled.
# No GPU/NPU backends, OpenCV, diffusion, audio, converter, demos,
# benchmarks, tests or HTTP resource fetching: text-only inference on CPU.
# MNN compiles its own translation units as C++11 with -fno-exceptions /
# -fno-rtti inside its directory scope; first-party targets stay C++23.
foreach(_mb_mnn_on IN ITEMS
        MNN_BUILD_LLM MNN_LOW_MEMORY MNN_SUPPORT_TRANSFORMER_FUSE)
    set(${_mb_mnn_on} ON CACHE BOOL "" FORCE)
endforeach()
foreach(_mb_mnn_off IN ITEMS
        MNN_BUILD_SHARED_LIBS MNN_SEP_BUILD
        MNN_OPENCL MNN_VULKAN MNN_OPENGL MNN_METAL MNN_CUDA
        MNN_COREML MNN_NNAPI MNN_QNN MNN_NPU MNN_TENSORRT
        MNN_BUILD_OPENCV MNN_BUILD_DIFFUSION MNN_BUILD_AUDIO
        MNN_BUILD_LLM_OMNI MNN_BUILD_CONVERTER MNN_BUILD_PROTOBUFFER
        MNN_BUILD_DEMO MNN_BUILD_BENCHMARK MNN_BUILD_TEST MNN_BUILD_TOOLS
        MNN_BUILD_TRAIN MNN_BUILD_QUANTOOLS MNN_EVALUATION
        MNN_JNI MNN_WITH_PLUGIN MNN_BUILD_CODEGEN
        MNN_LLM_BUILD_DEMO MNN_LLM_BUILD_TEST BUILD_MLS
        LLM_SUPPORT_HTTP_RESOURCE)
    set(${_mb_mnn_off} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(
    mnn
    URL https://github.com/alibaba/MNN/archive/refs/tags/3.6.2.tar.gz
    URL_HASH SHA256=3470ee82104c3c2b570ef581030e29956bb38f972c5f6cef51805ba8f41a40e5
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(mnn)
if(NOT TARGET MNN)
    message(FATAL_ERROR "MNN 3.6.2 FetchContent did not provide the MNN target")
endif()
# Include directories companion_core needs (PRIVATE; see
# ai_companion/CMakeLists.txt). MNN headers must not leak into public
# Moodboost headers: only CompanionEngine.cpp includes them.
set(MOODBOOST_MNN_INCLUDE_DIRS
    "${mnn_SOURCE_DIR}/include"
    "${mnn_SOURCE_DIR}/transformers/llm/engine/include")
# MNN's llm engine CMake always defines the apply_template demo executable,
# even with MNN_LLM_BUILD_DEMO=OFF; keep it out of the default build.
if(TARGET apply_template)
    set_target_properties(apply_template PROPERTIES EXCLUDE_FROM_ALL ON)
endif()
foreach(_mb_third_party IN ITEMS
        MNN llm MNNCore MNNCV MNNMath MNNTransform MNNUtils MNNCPU
        MNN_Express MNN_BF16 MNN_Arm82 apply_template
        MNNX8664 MNNSSE MNNAVX MNNAVXFMA MNNAVX512 MNNAVX512_VNNI
        MNNARM32 MNNARM64 MNNRVV MNNSpacemitIme2 MNNSpacemitIme2Runtime)
    if(TARGET ${_mb_third_party})
        set_target_properties(${_mb_third_party} PROPERTIES
            # See above: static libs linked into shared QML modules need PIC.
            POSITION_INDEPENDENT_CODE ON
            AUTOMOC OFF AUTOUIC OFF AUTORCC OFF
            UNITY_BUILD OFF
            INTERPROCEDURAL_OPTIMIZATION OFF
            INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF
            INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO OFF)
        # Sections only so unused third-party code dead-strips at final link.
        moodboost_apply_dead_strip(${_mb_third_party})
    endif()
endforeach()
