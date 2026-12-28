// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class TaskFilterProxyModel;
class TaskModel;
class TaskRepository;
}

namespace moodboost::qml {

class MainBridge;

/// Backs TasksPage and TaskEditDialog: task CRUD, filtering/sorting, manual
/// drag reordering and the 25/5/15 minute Pomodoro focus timer.
class MOODBOOST_QML_API TasksBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY tasksChanged)
    Q_PROPERTY(bool reorderAllowed READ reorderAllowed NOTIFY reorderAllowedChanged)
    Q_PROPERTY(int viewFilter READ viewFilter NOTIFY viewFilterChanged)
    Q_PROPERTY(int sortMode READ sortMode NOTIFY sortModeChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(QString quickAddText READ quickAddText WRITE setQuickAddText NOTIFY quickAddTextChanged)
    Q_PROPERTY(qint64 selectedTaskId READ selectedTaskId NOTIFY selectionChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(QString focusTaskLabel READ focusTaskLabel NOTIFY selectionChanged)
    Q_PROPERTY(QString clockText READ clockText NOTIFY pomodoroChanged)
    Q_PROPERTY(QString startButtonText READ startButtonText NOTIFY pomodoroChanged)
    Q_PROPERTY(bool pomodoroRunning READ pomodoroRunning NOTIFY pomodoroChanged)

public:
    explicit TasksBridge(MainBridge* app, QObject* parent = nullptr);
    ~TasksBridge() override;

    QVariantList tasks() const { return m_tasks; }
    bool reorderAllowed() const;
    int viewFilter() const;
    int sortMode() const;
    QString searchQuery() const { return m_searchQuery; }
    QString quickAddText() const { return m_quickAddText; }
    qint64 selectedTaskId() const { return m_selectedTaskId; }
    bool hasSelection() const { return m_selectedTaskId > 0; }
    QString focusTaskLabel() const { return m_focusTaskLabel; }
    QString clockText() const { return m_clockText; }
    QString startButtonText() const { return m_startButtonText; }
    bool pomodoroRunning() const { return m_pomodoroRunning; }

    Q_INVOKABLE void refreshTasks();
    Q_INVOKABLE void setViewFilter(int filter);
    Q_INVOKABLE void setSortMode(int mode);
    Q_INVOKABLE void setSearchQuery(const QString& query);
    Q_INVOKABLE void setQuickAddText(const QString& text);
    Q_INVOKABLE bool submitQuickAdd();
    Q_INVOKABLE void selectTask(qint64 id, const QString& title);
    Q_INVOKABLE void clearTaskSelection();
    Q_INVOKABLE QVariantMap taskForEdit(qint64 id) const;
    Q_INVOKABLE QVariantMap selectedTask() const;
    Q_INVOKABLE bool isValidDueDate(const QString& dateText) const;
    Q_INVOKABLE bool saveEditedTask(qint64 id,
                                    const QString& title,
                                    const QString& notes,
                                    bool hasDueDate,
                                    const QString& dueDate,
                                    int priority,
                                    const QString& tags,
                                    bool completed);
    Q_INVOKABLE bool deleteSelectedTask();
    Q_INVOKABLE bool setTaskCompleted(qint64 id, bool completed);
    Q_INVOKABLE bool renameTask(qint64 id, const QString& newTitle);
    Q_INVOKABLE bool moveTask(int fromIndex, int toIndex);
    Q_INVOKABLE void togglePomodoro();
    Q_INVOKABLE void resetPomodoro();
    Q_INVOKABLE void clearForLock();

signals:
    void tasksChanged();
    void reorderAllowedChanged();
    void viewFilterChanged();
    void sortModeChanged();
    void searchQueryChanged();
    void quickAddTextChanged();
    void selectionChanged();
    void pomodoroChanged();

private:
    enum class PomodoroPhase { Focus, ShortBreak, LongBreak };

    void attachServices();
    void publishTasks();
    void updateReorderAllowed();
    void onProxyReset();
    void onProxyLayoutChanged();
    void onProxyRowsChanged();
    void updatePomodoroTexts();
    void onPomodoroTick();

    static QString defaultFocusLabel();
    static QString phaseLabel(PomodoroPhase phase);
    static QString priorityLabel(int priority);

    MainBridge* m_app = nullptr;
    QPointer<TaskRepository> m_taskRepo;
    TaskModel* m_taskModel = nullptr;
    TaskFilterProxyModel* m_proxyModel = nullptr;

    QVariantList m_tasks;
    QString m_searchQuery;
    QString m_quickAddText;
    qint64 m_selectedTaskId = 0;
    QString m_selectedTaskTitle;
    QString m_focusTaskLabel;
    bool m_lastReorderAllowed = true;

    QTimer m_pomodoroTimer;
    PomodoroPhase m_phase = PomodoroPhase::Focus;
    int m_remainingSec = 25 * 60;
    int m_completedFocusCycles = 0;
    bool m_pomodoroRunning = false;
    QString m_clockText;
    QString m_startButtonText;
};

} // namespace moodboost::qml
