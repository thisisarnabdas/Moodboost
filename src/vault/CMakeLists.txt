# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core Concurrent)

add_library(mb_vault STATIC
    core/SecureBuffer.h
    core/SecureBuffer.cpp
    core/CryptoUtils.h
    core/CryptoUtils.cpp
    core/JweVault.h
    core/JweVault.cpp
    core/VaultStore.h
    core/VaultStore.cpp
    core/VaultService.h
    core/VaultService.cpp
)
add_library(Moodboost::Vault ALIAS mb_vault)
set_target_properties(mb_vault PROPERTIES POSITION_INDEPENDENT_CODE ON)
moodboost_harden_target(mb_vault)
target_include_directories(mb_vault PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mb_vault
    PUBLIC
        mb_foundation
        Qt6::Core
    PRIVATE
        Qt6::Concurrent
        cjose::cjose
        OpenSSL::Crypto
)
