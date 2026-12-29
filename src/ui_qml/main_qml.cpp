// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/SingleInstanceGuard.h"
#include "core/SecureBuffer.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QWindow>
#include <cstdio>
#include <cstdlib>

#include "AiCompanion.h"

extern void qml_register_types_Moodboost();
extern void qml_register_types_App_Companion();

namespace {

// Privacy-safe logging: never write user-entered content or file paths to logs.
void privacySafeMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString&)
{
    const char* level = "info";
    switch (type) {
    case QtDebugMsg:
#ifdef NDEBUG
        return;
#else
        level = "debug";
        break;
#endif
    case QtInfoMsg:
        level = "info";
        break;
    case QtWarningMsg:
        level = "warning";
        break;
    case QtCriticalMsg:
        level = "critical";
        break;
    case QtFatalMsg:
        level = "fatal";
        break;
    }

    const char* category = (context.category && context.category[0] != '\0') ? context.category : "moodboost";
    std::fprintf(stderr, "[Moodboost:%s] (%s:%d)\n", level, category, context.line);
    if (type == QtFatalMsg) {
        std::abort();
    }
}

} // namespace

int main(int argc, char* argv[])
{
    moodboost::hardenProcessSecurity();
    qInstallMessageHandler(privacySafeMessageHandler);

#if defined(Q_OS_LINUX)
    // Prefer native Wayland whenever a Wayland compositor is present, with X11 fallback only if needed.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("wayland;xcb"));
    }
#endif

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Moodboost"));
    app.setApplicationDisplayName(QStringLiteral("Moodboost"));
    app.setApplicationVersion(QStringLiteral(MOODBOOST_VERSION));
    app.setOrganizationName(QStringLiteral("Moodboost"));
    app.setDesktopFileName(QStringLiteral("io.moodboost.Moodboost"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/app_logo.png")));

    moodboost::SingleInstanceGuard guard;
    if (!guard.tryAcquireOrNotifyExisting()) {
        return 0;
    }

    // The QML module lives in a shared backing library. Calling its generated
    // registration entry point forces the library (and its embedded Moodboost
    // resources) to load before the engine resolves the Moodboost module.
    ::qml_register_types_App_Companion();
    ::qml_register_types_Moodboost();

    QQmlApplicationEngine engine;
    auto& companion = moodboost::companion::AiCompanion::instance();
    (void)engine.setExternalSingletonInstance(QStringLiteral("App.Companion"),
                                              QStringLiteral("AiCompanion"), &companion);
    engine.loadFromModule(QStringLiteral("Moodboost"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    if (QWindow* window = qobject_cast<QWindow*>(engine.rootObjects().constFirst())) {
        QObject::connect(&guard, &moodboost::SingleInstanceGuard::raiseRequested, window, [window]() {
            QMetaObject::invokeMethod(window, "bringToFront");
        });
    }

    return app.exec();
}
