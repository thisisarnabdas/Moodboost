# SPDX-License-Identifier: GPL-3.0-or-later
# Compiler policy shared by every first-party target.
include_guard(GLOBAL)

function(moodboost_require_clang)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR
            "Moodboost requires Clang (found ${CMAKE_CXX_COMPILER_ID}: ${CMAKE_CXX_COMPILER}). "
            "GCC, MSVC and other compilers are not supported; configure with a Clang preset.")
    endif()
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        add_link_options(/fuse-ld=lld)
    else()
        add_link_options(-fuse-ld=lld)
    endif()
    # Remember lld is in use: --icf=safe below is lld-only (GNU ld rejects
    # it), and stand-alone subprojects that never call this function must
    # not get it.
    set_property(GLOBAL PROPERTY MOODBOOST_USING_LLD ON)
    set(CMAKE_CXX_STANDARD 23 PARENT_SCOPE)
    set(CMAKE_CXX_STANDARD_REQUIRED ON PARENT_SCOPE)
    set(CMAKE_CXX_EXTENSIONS OFF PARENT_SCOPE)
endfunction()

# Dead-strip policy (binary size, behavior-identical): put every function and
# data object in its own section in optimized configs so the linker can drop
# unreferenced ones from executables/shared libraries. Static/object targets
# only get the compile flags; the drop happens at the final link that
# consumes them. Debug is excluded so dev links/backtraces stay untouched.
# No -O override here: the config default stands (Release = -O3, which the
# crypto/moderation/AI-runtime code wants; see slice C measurements).
# No -fno-exceptions/-fno-rtti for first-party code: Qt and ONNX throw, and catch
# matching needs typeinfo. No -march=native / fast-math anywhere.
function(moodboost_apply_dead_strip target)
    if(MSVC)
        # clang-cl: function-level linking + separate data sections, then
        # let lld-link discard unreferenced COMDATs and fold identical ones.
        target_compile_options(${target} PRIVATE
            "$<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:/Gy>"
            "$<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:/Gw>"
        )
    else()
        target_compile_options(${target} PRIVATE
            "$<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:-ffunction-sections>"
            "$<$<AND:$<COMPILE_LANGUAGE:C,CXX>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:-fdata-sections>"
        )
    endif()
    get_target_property(_mb_type ${target} TYPE)
    if(_mb_type STREQUAL "EXECUTABLE"
            OR _mb_type STREQUAL "SHARED_LIBRARY"
            OR _mb_type STREQUAL "MODULE_LIBRARY")
        if(MSVC)
            target_link_options(${target} PRIVATE
                "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:/OPT:REF>"
                "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:/OPT:ICF>"
            )
        elseif(APPLE)
            target_link_options(${target} PRIVATE
                "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-Wl,-dead_strip>"
            )
        else()
            # ELF and MinGW/COFF. --gc-sections works with GNU ld and lld;
            # --icf=safe is lld-only and only folds functions whose address
            # is never taken, so pointer identity is kept.
            target_link_options(${target} PRIVATE
                "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-Wl,--gc-sections>"
            )
            get_property(_mb_using_lld GLOBAL PROPERTY MOODBOOST_USING_LLD)
            if(_mb_using_lld)
                target_link_options(${target} PRIVATE
                    "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-Wl,--icf=safe>"
                )
            endif()
        endif()
    endif()
endfunction()

# Size policy for first-party targets: dead-strip + hidden visibility.
# chatguard/companion harden functions call this too (their targets are not
# created through moodboost_harden_target), so keep it self-contained.
function(moodboost_apply_size_policy target)
    if(NOT WIN32)
        # Hidden visibility on ELF/Mach-O aligns the shared-library export
        # surface with Windows, where only Q_DECL_EXPORT/Q_QMLTYPE_EXPORT
        # symbols already leave the DLLs (bridges used cross-library are
        # exported; the rest are reached through QML/metaobjects). This
        # shrinks the dynamic symbol table and avoids PLT interposition.
        # Not applied to third-party targets (MNN/cjose/jansson), whose
        # exception typeinfo and backend entry points stay as upstream set.
        set_target_properties(${target} PROPERTIES
            C_VISIBILITY_PRESET hidden
            CXX_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN ON
        )
    endif()
    moodboost_apply_dead_strip(${target})
endfunction()

function(moodboost_harden_target target)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    moodboost_apply_size_policy(${target})
    target_compile_definitions(${target} PUBLIC QT_DISABLE_DEPRECATED_UP_TO=0x060C00)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            "$<$<COMPILE_LANGUAGE:CXX>:/we4996>"
        )
    else()
        target_compile_options(${target} PRIVATE
            "$<$<COMPILE_LANGUAGE:CXX>:-Werror=deprecated-declarations>"
        )
    endif()
    if(MOODBOOST_LINK_POOL_DEPTH GREATER 0)
        set_target_properties(${target} PROPERTIES JOB_POOL_LINK moodboost_link)
    endif()
    # Per-target PCH (no REUSE_FROM: targets carry different PUBLIC compile
    # definitions, so a shared PCH would be invalid for most consumers).
    if(MOODBOOST_ENABLE_PCH)
        get_target_property(_mb_type ${target} TYPE)
        if(NOT _mb_type STREQUAL "OBJECT_LIBRARY")
            target_precompile_headers(${target} PRIVATE
                <QObject>
                <QString>
                <QVector>
            )
        endif()
    endif()
endfunction()
