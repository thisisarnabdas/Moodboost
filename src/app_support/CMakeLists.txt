# SPDX-License-Identifier: GPL-3.0-or-later
include(MoodboostFeature)

mb_add_feature_module(mb_app_support
    ALIAS Moodboost::AppSupport
    QT_COMPONENTS Core Network
    SOURCES
        app/SingleInstanceGuard.h
        app/SingleInstanceGuard.cpp
    # No mb_foundation: SingleInstanceGuard uses no foundation header/symbol.
    PUBLIC_LIBRARIES
        Qt6::Core
        Qt6::Network
)
