# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core Network)

add_library(mb_ai_helpers STATIC
    ai/EnglishGate.h
    ai/EnglishGate.cpp
    ai/SafetyFilter.h
    ai/SafetyFilter.cpp
    ai/PromptBuilder.h
    ai/PromptBuilder.cpp
    ai/ModelManager.h
    ai/ModelManager.cpp
    ai/AIService.h
    ai/AIService.cpp
)
add_library(Moodboost::AiHelpers ALIAS mb_ai_helpers)
set_target_properties(mb_ai_helpers PROPERTIES POSITION_INDEPENDENT_CODE ON)
moodboost_harden_target(mb_ai_helpers)
target_include_directories(mb_ai_helpers PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mb_ai_helpers
    PUBLIC
        mb_foundation
        Qt6::Core
        Qt6::Network
    PRIVATE
        companion_core
)

# English gate assets (dictionary + CGM1 model) embedded as
# :/ai_helpers/english_dictionary.txt and :/ai_helpers/english_gate.bin.
# OBJECT library + INTERFACE target objects, mirroring chatguard_resources
# in moderation/CMakeLists.txt, so static-archive linking never strips
# the qrc registration. The CGM1 loader is vendored in EnglishGate.cpp
# instead of linking chatguard_moderation (same layer 3 in
# tools/check_architecture.py, so legal, but it would pull the whole
# moderation library and its Stage 1 resource into every consumer).
# Regenerate the assets with tools/train_english_gate.py.
add_library(english_gate_resources OBJECT)
set_target_properties(english_gate_resources PROPERTIES
    POSITION_INDEPENDENT_CODE ON AUTOMOC OFF)
moodboost_harden_target(english_gate_resources)
target_link_libraries(english_gate_resources PRIVATE Qt6::Core)
qt_add_resources(english_gate_resources "english_gate_assets"
    PREFIX "/ai_helpers"
    BASE "assets"
    OPTIONS --threshold 10
    FILES
        assets/english_gate.bin
        assets/english_dictionary.txt
)
target_sources(mb_ai_helpers INTERFACE $<TARGET_OBJECTS:english_gate_resources>)
