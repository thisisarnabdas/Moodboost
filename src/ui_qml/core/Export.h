// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QtCore/qglobal.h>

// Q_DECL_EXPORT on ELF can map to protected visibility on distributions whose
// Qt is built with QT_USE_PROTECTED_VISIBILITY (for example Arch Linux). Using
// Q_DECL_IMPORT for consumers keeps their references default-visibility so
// lld can link the executable and test binaries against the QML module.
#if defined(moodboost_qml_module_EXPORTS)
#define MOODBOOST_QML_API Q_DECL_EXPORT
#else
#define MOODBOOST_QML_API Q_DECL_IMPORT
#endif
