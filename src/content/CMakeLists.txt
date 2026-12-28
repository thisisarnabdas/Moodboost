# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core Gui Network)

add_library(mb_content STATIC
    services/ArchiveService.h
    services/ArchiveService.cpp
)
add_library(Moodboost::Content ALIAS mb_content)
set_target_properties(mb_content PROPERTIES POSITION_INDEPENDENT_CODE ON)
moodboost_harden_target(mb_content)
target_include_directories(mb_content PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
# mb_data is PRIVATE: ArchiveService.h includes no mb_data header
# (models/ContentResultsModel.h is only used in the .cpp).
target_link_libraries(mb_content
    PUBLIC
        mb_foundation
        Qt6::Core
        Qt6::Gui
        Qt6::Network
    PRIVATE
        mb_data
)
