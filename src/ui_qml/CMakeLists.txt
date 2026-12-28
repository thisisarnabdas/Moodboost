# SPDX-License-Identifier: GPL-3.0-or-later
# Qt Quick application module (URI Moodboost) and the single shipped executable.
find_package(Qt6 6.12.0 REQUIRED COMPONENTS
    Core
    Gui
    Svg
    Network
    Multimedia
    Concurrent
    Qml
    Quick
    QuickControls2
    QuickLayouts
    QuickDialogs2
    LabsPlatform
)

set(MOODBOOST_QML_SOURCES
    core/Theme.h
    core/Theme.cpp
    core/AppIcon.h
    core/AppIcon.cpp
    core/PassphraseField.h
    core/PassphraseField.cpp
    core/MainBridge.h
    core/MainBridge.cpp

    auth/SplashBridge.h
    auth/SplashBridge.cpp
    auth/WelcomeBridge.h
    auth/WelcomeBridge.cpp
    auth/VaultSetupBridge.h
    auth/VaultSetupBridge.cpp
    auth/UnlockBridge.h
    auth/UnlockBridge.cpp

    wellness/HomeBridge.h
    wellness/HomeBridge.cpp
    wellness/SuggestionListModel.h
    wellness/SuggestionListModel.cpp
    wellness/MoodJournalBridge.h
    wellness/MoodJournalBridge.cpp
    wellness/AnalyticsBridge.h
    wellness/AnalyticsBridge.cpp
    wellness/SupportBridge.h
    wellness/SupportBridge.cpp

    content/LibraryBridge.h
    content/LibraryBridge.cpp
    content/PlayerBridge.h
    content/PlayerBridge.cpp
    content/TasksBridge.h
    content/TasksBridge.cpp

    social/CompanionBridge.h
    social/CompanionBridge.cpp
    social/TorChatBridge.h
    social/TorChatBridge.cpp
    social/ProfileBridge.h
    social/ProfileBridge.cpp
    social/FeedbackBridge.h
    social/FeedbackBridge.cpp

    games/GamesBridge.h
    games/GamesBridge.cpp
    games/SnakeGameBridge.h
    games/SnakeGameBridge.cpp
    games/TicTacToeBridge.h
    games/TicTacToeBridge.cpp
    games/MemoryMatchBridge.h
    games/MemoryMatchBridge.cpp
    games/Game2048Bridge.h
    games/Game2048Bridge.cpp
    games/MinesweeperBridge.h
    games/MinesweeperBridge.cpp
    games/TetrisBridge.h
    games/TetrisBridge.cpp
    games/GratitudeBridge.h
    games/GratitudeBridge.cpp
    games/BreathingBridge.h
    games/BreathingBridge.cpp
    games/GameAudio.cpp
)

set(_moodboost_qml_root "${CMAKE_SOURCE_DIR}/qml")
set(MOODBOOST_QML_FILES
    "${_moodboost_qml_root}/Main.qml"

    "${_moodboost_qml_root}/core/AboutDialog.qml"
    "${_moodboost_qml_root}/core/AppButton.qml"
    "${_moodboost_qml_root}/core/AppCard.qml"
    "${_moodboost_qml_root}/core/AppCheckBox.qml"
    "${_moodboost_qml_root}/core/AppComboBox.qml"
    "${_moodboost_qml_root}/core/AppDialog.qml"
    "${_moodboost_qml_root}/core/AppMenu.qml"
    "${_moodboost_qml_root}/core/AppProgressBar.qml"
    "${_moodboost_qml_root}/core/AppSlider.qml"
    "${_moodboost_qml_root}/core/AppTextArea.qml"
    "${_moodboost_qml_root}/core/AppTextField.qml"
    "${_moodboost_qml_root}/core/BackupExportDialog.qml"
    "${_moodboost_qml_root}/core/BackupImportDialog.qml"
    "${_moodboost_qml_root}/core/EmptyState.qml"
    "${_moodboost_qml_root}/core/MessageDialog.qml"
    "${_moodboost_qml_root}/core/NavItem.qml"
    "${_moodboost_qml_root}/core/PageScroll.qml"
    "${_moodboost_qml_root}/core/SectionListView.qml"

    "${_moodboost_qml_root}/auth/SplashPage.qml"
    "${_moodboost_qml_root}/auth/WelcomePage.qml"
    "${_moodboost_qml_root}/auth/VaultSetupPage.qml"
    "${_moodboost_qml_root}/auth/UnlockPage.qml"

    "${_moodboost_qml_root}/wellness/HomePage.qml"
    "${_moodboost_qml_root}/wellness/MoodJournalPage.qml"
    "${_moodboost_qml_root}/wellness/AnalyticsPage.qml"
    "${_moodboost_qml_root}/wellness/MoodPieChart.qml"
    "${_moodboost_qml_root}/wellness/MoodTrendChart.qml"
    "${_moodboost_qml_root}/wellness/SupportDialog.qml"

    "${_moodboost_qml_root}/content/ConfirmDialog.qml"
    "${_moodboost_qml_root}/content/LibraryItemDialog.qml"
    "${_moodboost_qml_root}/content/LibraryPage.qml"
    "${_moodboost_qml_root}/content/PlayerView.qml"
    "${_moodboost_qml_root}/content/TasksPage.qml"
    "${_moodboost_qml_root}/content/TaskEditDialog.qml"

    "${_moodboost_qml_root}/social/CompanionPage.qml"
    "${_moodboost_qml_root}/social/TorChatPage.qml"
    "${_moodboost_qml_root}/social/ProfilePage.qml"
    "${_moodboost_qml_root}/social/FeedbackDialog.qml"

    "${_moodboost_qml_root}/games/GamesPage.qml"
    "${_moodboost_qml_root}/games/ToolCard.qml"
    "${_moodboost_qml_root}/games/SnakeGame.qml"
    "${_moodboost_qml_root}/games/TicTacToeGame.qml"
    "${_moodboost_qml_root}/games/MemoryMatchGame.qml"
    "${_moodboost_qml_root}/games/Game2048.qml"
    "${_moodboost_qml_root}/games/MinesweeperGame.qml"
    "${_moodboost_qml_root}/games/TetrisGame.qml"
    "${_moodboost_qml_root}/games/GratitudeJournal.qml"
    "${_moodboost_qml_root}/games/BreathingExercise.qml"

    ${CHATGUARD_QML_FILES}
)

qt_add_library(moodboost_qml_module SHARED)
add_library(Moodboost::QmlModule ALIAS moodboost_qml_module)
moodboost_alias_qml_files(${MOODBOOST_QML_FILES})

qt_add_qml_module(moodboost_qml_module
    URI Moodboost
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/Moodboost"
    QML_FILES ${MOODBOOST_QML_FILES}
    SOURCES ${MOODBOOST_QML_SOURCES} ${CHATGUARD_QML_SOURCES}
)

set_source_files_properties("${CMAKE_SOURCE_DIR}/qtquickcontrols2.conf"
    PROPERTIES QT_RESOURCE_ALIAS "qtquickcontrols2.conf")
qt_add_resources(moodboost_qml_module "moodboost_qml_controls"
    PREFIX "/"
    FILES "${CMAKE_SOURCE_DIR}/qtquickcontrols2.conf"
)

# QML fonts/icons/sounds are embedded in the module that displays them.
target_sources(moodboost_qml_module PRIVATE
    $<TARGET_OBJECTS:mb_resources_qml_fonts>
    $<TARGET_OBJECTS:mb_resources_qml_icons>
    $<TARGET_OBJECTS:mb_resources_qml_sounds>
)

# Bridge headers are exported relative to src/ui_qml for tst_qml and the exe;
# the subdirectories are on the private include path for generated registration.
target_include_directories(moodboost_qml_module
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/core"
        "${CMAKE_CURRENT_SOURCE_DIR}/auth"
        "${CMAKE_CURRENT_SOURCE_DIR}/wellness"
        "${CMAKE_CURRENT_SOURCE_DIR}/content"
        "${CMAKE_CURRENT_SOURCE_DIR}/social"
        "${CMAKE_CURRENT_SOURCE_DIR}/games"
        "${CMAKE_SOURCE_DIR}/moderation/qml"
)

# PUBLIC only what bridge headers include: core/Types.h (foundation),
# core/VaultService.h+SecureBuffer.h (vault), services/Tor*.h (tor),
# ai/SafetyFilter.h (ai_helpers), games/logic/*.h (games_logic),
# qml/ChatModerator.h (chatguard_qml), QtQml/qqmlregistration.h +
# QQuickPaintedItem (Qml/Quick), QMediaPlayer (Multimedia).
# mb_data/mb_wellness/mb_content are forward-declared in MainBridge.h and
# used only in .cpp files, so they are PRIVATE (still linked into the
# shared module; consumers link them directly if they include them).
target_link_libraries(moodboost_qml_module
    PUBLIC
        mb_foundation
        mb_vault
        mb_tor
        mb_ai_helpers
        mb_games_logic
        chatguard_qml
        companion_qml_module
        Qt6::Qml
        Qt6::Quick
        Qt6::Multimedia
    PRIVATE
        mb_data
        mb_wellness
        mb_content
        chatguard_moderation
        Qt6::QuickControls2
        Qt6::QuickLayouts
        Qt6::QuickDialogs2
        Qt6::Svg
        Qt6::Network
        Qt6::Concurrent
        Qt6::LabsPlatform
)
moodboost_harden_target(moodboost_qml_module)
set_target_properties(moodboost_qml_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")

# The single shipped executable.
qt_add_executable(moodboost
    WIN32
    MACOSX_BUNDLE
    main_qml.cpp
)
if(WIN32)
    target_sources(moodboost PRIVATE "${CMAKE_SOURCE_DIR}/resources/app_icon.rc")
endif()
target_link_libraries(moodboost PRIVATE
    moodboost_qml_module
    companion_qml_module
    mb_app_support
    Qt6::Qml
    Qt6::Quick
    Qt6::LabsPlatform
)
moodboost_harden_target(moodboost)
set_target_properties(moodboost PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")

qt_add_translations(
    TARGETS moodboost companion_qml_module
    SOURCE_TARGETS
        mb_foundation mb_vault mb_data mb_wellness mb_content mb_tor mb_ai_helpers
        mb_games_logic moodboost_qml_module companion_qml_module
    TS_FILES
        "${CMAKE_SOURCE_DIR}/translations/moodboost_en.ts"
        "${CMAKE_SOURCE_DIR}/translations/moodboost_es.ts"
        "${CMAKE_SOURCE_DIR}/translations/moodboost_bn.ts"
    RESOURCE_PREFIX "/i18n"
    QM_OUTPUT_DIRECTORY qml_translations
    LUPDATE_TARGET update_translations_qml
    LRELEASE_TARGET release_translations_qml
)
