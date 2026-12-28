// SPDX-License-Identifier: GPL-3.0-or-later
#include "content/TasksBridge.h"

#include "core/Types.h"
#include "models/TaskModel.h"
#include "repositories/TaskRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDate>
#include <QModelIndex>

#include <algorithm>

namespace moodboost::qml {

namespace {

QString trTasks(const char* sourceText)
{
    return QCoreApplication::translate("TasksWidget", sourceText);
}

QString trTaskDialog(const char* sourceText)
{
    return QCoreApplication::translate("TaskDialog", sourceText);
}

} // namespace

TasksBridge::TasksBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_focusTaskLabel(defaultFocusLabel())
{
    m_taskModel = new TaskModel(nullptr, this);
    m_proxyModel = new TaskFilterProxyModel(this);
    m_proxyModel->setSourceModel(m_taskModel);
    m_lastReorderAllowed = m_proxyModel->isManualReorderAllowed();

    connect(m_proxyModel, &QAbstractItemModel::modelReset, this, [this]() { onProxyReset(); });
    connect(m_proxyModel, &QAbstractItemModel::layoutChanged, this, [this]() { onProxyLayoutChanged(); });
    connect(m_proxyModel, &QAbstractItemModel::rowsInserted, this, [this]() { onProxyRowsChanged(); });
    connect(m_proxyModel, &QAbstractItemModel::rowsRemoved, this, [this]() { onProxyRowsChanged(); });
    connect(m_proxyModel, &QAbstractItemModel::dataChanged, this, [this]() { onProxyRowsChanged(); });
    connect(m_proxyModel, &TaskFilterProxyModel::manualReorderAllowedChanged, this,
            [this](bool) { updateReorderAllowed(); });

    m_pomodoroTimer.setInterval(1000);
    connect(&m_pomodoroTimer, &QTimer::timeout, this, &TasksBridge::onPomodoroTick);
    updatePomodoroTexts();
    updateReorderAllowed();
}

TasksBridge::~TasksBridge()
{
    m_pomodoroTimer.stop();
}

QString TasksBridge::defaultFocusLabel()
{
    return trTasks("Focus Timer: Select a task below or focus freely");
}

QString TasksBridge::phaseLabel(PomodoroPhase phase)
{
    switch (phase) {
    case PomodoroPhase::Focus:
        return trTasks("Focus");
    case PomodoroPhase::ShortBreak:
        return trTasks("Short Break");
    case PomodoroPhase::LongBreak:
        return trTasks("Long Break");
    }
    return trTasks("Focus");
}

QString TasksBridge::priorityLabel(int priority)
{
    if (priority >= 2) {
        return trTaskDialog("High");
    }
    if (priority == 1) {
        return trTaskDialog("Medium");
    }
    return trTaskDialog("Low");
}

bool TasksBridge::reorderAllowed() const
{
    return m_proxyModel && m_proxyModel->isManualReorderAllowed();
}

int TasksBridge::viewFilter() const
{
    return m_proxyModel ? static_cast<int>(m_proxyModel->viewFilter()) : 0;
}

int TasksBridge::sortMode() const
{
    return m_proxyModel ? static_cast<int>(m_proxyModel->sortMode()) : 0;
}

void TasksBridge::attachServices()
{
    if (!m_app) {
        return;
    }
    TaskRepository* repo = m_app->taskRepository();
    if (m_taskRepo.data() == repo) {
        return;
    }
    if (m_taskRepo) {
        disconnect(m_taskRepo, nullptr, this, nullptr);
    }
    m_taskRepo = repo;
    m_taskModel->setRepository(repo);
    if (repo) {
        connect(repo, &QObject::destroyed, this, [this]() {
            m_taskModel->setRepository(nullptr);
            clearTaskSelection();
            updateReorderAllowed();
            publishTasks();
        });
    }
}

void TasksBridge::publishTasks()
{
    QVariantList next;
    const int rows = m_proxyModel ? m_proxyModel->rowCount() : 0;
    next.reserve(rows);

    bool selectedStillVisible = (m_selectedTaskId <= 0);
    for (int row = 0; row < rows; ++row) {
        const QModelIndex idx = m_proxyModel->index(row, 0);
        const TaskItem task = idx.data(TaskModel::FullTaskRole).value<TaskItem>();
        QVariantMap map;
        map.insert(QStringLiteral("id"), task.id);
        map.insert(QStringLiteral("title"), task.title);
        map.insert(QStringLiteral("notes"), task.notes);
        map.insert(QStringLiteral("hasNotes"), !task.notes.trimmed().isEmpty());
        map.insert(QStringLiteral("dueDate"), task.dueDate);
        map.insert(QStringLiteral("hasDueDate"), !task.dueDate.isEmpty());
        map.insert(QStringLiteral("priority"), task.priority);
        map.insert(QStringLiteral("priorityLabel"), priorityLabel(task.priority));
        map.insert(QStringLiteral("tags"), task.tags);
        map.insert(QStringLiteral("isCompleted"), task.isCompleted);
        next.append(map);
        if (task.id == m_selectedTaskId) {
            selectedStillVisible = true;
        }
    }

    if (!selectedStillVisible) {
        clearTaskSelection();
    }

    if (next == m_tasks) {
        return;
    }
    m_tasks = next;
    emit tasksChanged();
}

void TasksBridge::updateReorderAllowed()
{
    const bool allowed = reorderAllowed();
    if (m_taskModel) {
        m_taskModel->setDragReorderEnabled(allowed);
    }
    if (allowed == m_lastReorderAllowed) {
        return;
    }
    m_lastReorderAllowed = allowed;
    emit reorderAllowedChanged();
}

void TasksBridge::onProxyReset()
{
    clearTaskSelection();
    updateReorderAllowed();
    publishTasks();
}

void TasksBridge::onProxyLayoutChanged()
{
    clearTaskSelection();
    updateReorderAllowed();
    publishTasks();
}

void TasksBridge::onProxyRowsChanged()
{
    updateReorderAllowed();
    publishTasks();
}

void TasksBridge::refreshTasks()
{
    attachServices();
    clearTaskSelection();
    if (m_selectedTaskId <= 0) {
        const QString label = defaultFocusLabel();
        if (label != m_focusTaskLabel) {
            m_focusTaskLabel = label;
            emit selectionChanged();
        }
    }
    updatePomodoroTexts();
    emit pomodoroChanged();
    if (m_taskRepo) {
        m_taskModel->reload();
    } else {
        m_taskModel->clearForLock();
    }
    updateReorderAllowed();
    publishTasks();
}

void TasksBridge::setViewFilter(int filter)
{
    attachServices();
    if (filter < 0 || filter > 3) {
        return;
    }
    if (viewFilter() == filter) {
        return;
    }
    const auto mode = static_cast<TaskFilterProxyModel::ViewFilter>(filter);
    m_proxyModel->setViewFilter(mode);
    clearTaskSelection();
    updateReorderAllowed();
    publishTasks();
    emit viewFilterChanged();
}

void TasksBridge::setSortMode(int mode)
{
    attachServices();
    if (mode < 0 || mode > 3) {
        return;
    }
    if (sortMode() == mode) {
        return;
    }
    const auto sort = static_cast<TaskFilterProxyModel::SortMode>(mode);
    m_proxyModel->setSortMode(sort);
    clearTaskSelection();
    updateReorderAllowed();
    publishTasks();
    emit sortModeChanged();
}

void TasksBridge::setSearchQuery(const QString& query)
{
    attachServices();
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    emit searchQueryChanged();
    m_proxyModel->setSearchQuery(query);
    updateReorderAllowed();
    publishTasks();
}

void TasksBridge::setQuickAddText(const QString& text)
{
    if (m_quickAddText == text) {
        return;
    }
    m_quickAddText = text;
    emit quickAddTextChanged();
}

bool TasksBridge::submitQuickAdd()
{
    attachServices();
    if (!m_taskRepo) {
        return false;
    }
    const QString title = m_quickAddText.trimmed();
    if (title.isEmpty()) {
        return false;
    }

    TaskItem task;
    task.title = title;
    task.priority = static_cast<int>(TaskPriority::Medium);
    task.createdAt = currentUtcMs();
    task.updatedAt = task.createdAt;
    m_taskRepo->insert(task);
    setQuickAddText(QString());
    return true;
}

void TasksBridge::selectTask(qint64 id, const QString& title)
{
    if (id <= 0) {
        clearTaskSelection();
        return;
    }
    if (m_selectedTaskId == id && m_selectedTaskTitle == title) {
        return;
    }
    m_selectedTaskId = id;
    m_selectedTaskTitle = title;
    m_focusTaskLabel = trTasks("Focus on: %1").arg(title);
    emit selectionChanged();
}

void TasksBridge::clearTaskSelection()
{
    if (m_selectedTaskId == 0 && m_selectedTaskTitle.isEmpty()) {
        return;
    }
    m_selectedTaskId = 0;
    m_selectedTaskTitle.clear();
    m_focusTaskLabel = defaultFocusLabel();
    emit selectionChanged();
}

QVariantMap TasksBridge::selectedTask() const
{
    if (m_selectedTaskId <= 0) {
        return {};
    }
    std::optional<TaskItem> task;
    if (m_taskRepo) {
        task = m_taskRepo->findById(m_selectedTaskId);
    }
    if (!task && m_taskModel) {
        task = m_taskModel->taskById(m_selectedTaskId);
    }
    if (!task) {
        return {};
    }
    QVariantMap map;
    map.insert(QStringLiteral("id"), task->id);
    map.insert(QStringLiteral("title"), task->title);
    map.insert(QStringLiteral("notes"), task->notes);
    map.insert(QStringLiteral("dueDate"), task->dueDate);
    map.insert(QStringLiteral("hasDueDate"), !task->dueDate.isEmpty());
    map.insert(QStringLiteral("priority"), task->priority);
    map.insert(QStringLiteral("priorityLabel"), priorityLabel(task->priority));
    map.insert(QStringLiteral("tags"), task->tags);
    map.insert(QStringLiteral("isCompleted"), task->isCompleted);
    return map;
}

QVariantMap TasksBridge::taskForEdit(qint64 id) const
{
    const QString today = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    if (id <= 0) {
        TaskItem fresh;
        fresh.priority = static_cast<int>(TaskPriority::Medium);
        QVariantMap map;
        map.insert(QStringLiteral("id"), fresh.id);
        map.insert(QStringLiteral("title"), fresh.title);
        map.insert(QStringLiteral("notes"), fresh.notes);
        map.insert(QStringLiteral("dueDate"), fresh.dueDate);
        map.insert(QStringLiteral("hasDueDate"), false);
        map.insert(QStringLiteral("priority"), fresh.priority);
        map.insert(QStringLiteral("priorityLabel"), priorityLabel(fresh.priority));
        map.insert(QStringLiteral("tags"), fresh.tags);
        map.insert(QStringLiteral("isCompleted"), fresh.isCompleted);
        map.insert(QStringLiteral("today"), today);
        return map;
    }

    std::optional<TaskItem> task;
    if (m_taskRepo) {
        task = m_taskRepo->findById(id);
    }
    if (!task && m_taskModel) {
        task = m_taskModel->taskById(id);
    }
    if (!task) {
        return {};
    }
    QVariantMap map;
    map.insert(QStringLiteral("id"), task->id);
    map.insert(QStringLiteral("title"), task->title);
    map.insert(QStringLiteral("notes"), task->notes);
    map.insert(QStringLiteral("dueDate"), task->dueDate);
    map.insert(QStringLiteral("hasDueDate"), !task->dueDate.isEmpty());
    map.insert(QStringLiteral("priority"), task->priority);
    map.insert(QStringLiteral("priorityLabel"), priorityLabel(task->priority));
    map.insert(QStringLiteral("tags"), task->tags);
    map.insert(QStringLiteral("isCompleted"), task->isCompleted);
    map.insert(QStringLiteral("today"), today);
    return map;
}

bool TasksBridge::isValidDueDate(const QString& dateText) const
{
    const QString text = dateText.trimmed();
    if (text.size() != 10) {
        return false;
    }
    const QDate date = QDate::fromString(text, QStringLiteral("yyyy-MM-dd"));
    return date.isValid() && date.toString(QStringLiteral("yyyy-MM-dd")) == text;
}

bool TasksBridge::saveEditedTask(qint64 id,
                                 const QString& title,
                                 const QString& notes,
                                 bool hasDueDate,
                                 const QString& dueDate,
                                 int priority,
                                 const QString& tags,
                                 bool completed)
{
    attachServices();
    if (!m_taskRepo) {
        return false;
    }
    const QString cleanTitle = title.trimmed();
    if (cleanTitle.isEmpty()) {
        return false;
    }
    const QString cleanDue = dueDate.trimmed();
    if (hasDueDate && !isValidDueDate(cleanDue)) {
        return false;
    }

    TaskItem task;
    if (id > 0) {
        const auto existing = m_taskRepo->findById(id);
        if (!existing.has_value()) {
            return false;
        }
        task = *existing;
    } else {
        task.priority = static_cast<int>(TaskPriority::Medium);
        task.createdAt = currentUtcMs();
    }

    task.title = cleanTitle;
    task.notes = notes.trimmed();
    task.dueDate = hasDueDate ? cleanDue : QString();
    task.priority = std::clamp(priority, 0, 2);
    task.tags = TaskRepository::normalizeTags(tags);
    task.isCompleted = completed;
    task.updatedAt = currentUtcMs();
    if (task.isCompleted && !task.completedAt.has_value()) {
        task.completedAt = task.updatedAt;
    } else if (!task.isCompleted) {
        task.completedAt.reset();
    }

    if (id > 0) {
        return m_taskRepo->update(task);
    }
    return m_taskRepo->insert(task) > 0;
}

bool TasksBridge::deleteSelectedTask()
{
    attachServices();
    if (!m_taskRepo || m_selectedTaskId <= 0) {
        return false;
    }
    return m_taskRepo->remove(m_selectedTaskId);
}

bool TasksBridge::setTaskCompleted(qint64 id, bool completed)
{
    attachServices();
    if (!m_taskRepo) {
        return false;
    }
    const auto existing = m_taskRepo->findById(id);
    if (!existing.has_value() || existing->isCompleted == completed) {
        return false;
    }
    return m_taskRepo->setCompleted(id, completed);
}

bool TasksBridge::renameTask(qint64 id, const QString& newTitle)
{
    attachServices();
    if (!m_taskRepo) {
        return false;
    }
    const QString title = newTitle.trimmed();
    if (title.isEmpty()) {
        return false;
    }
    const auto existing = m_taskRepo->findById(id);
    if (!existing.has_value() || existing->title == title) {
        return false;
    }
    TaskItem updated = *existing;
    updated.title = title;
    return m_taskRepo->update(updated);
}

bool TasksBridge::moveTask(int fromIndex, int toIndex)
{
    attachServices();
    if (!m_taskRepo || !m_proxyModel || !m_proxyModel->isManualReorderAllowed()) {
        return false;
    }
    const int count = m_taskModel->rowCount();
    if (fromIndex < 0 || fromIndex >= count || toIndex < 0 || toIndex >= count || fromIndex == toIndex) {
        return false;
    }

    QVector<qint64> orderedIds;
    orderedIds.reserve(count);
    for (int row = 0; row < count; ++row) {
        const auto task = m_taskModel->taskAt(row);
        if (!task.has_value()) {
            return false;
        }
        orderedIds.append(task->id);
    }

    const qint64 draggedId = orderedIds.at(fromIndex);
    orderedIds.removeAt(fromIndex);
    orderedIds.insert(std::clamp(toIndex, 0, static_cast<int>(orderedIds.size())), draggedId);
    return m_taskRepo->updateSortOrders(orderedIds);
}

void TasksBridge::togglePomodoro()
{
    m_pomodoroRunning = !m_pomodoroRunning;
    if (m_pomodoroRunning) {
        m_pomodoroTimer.start();
    } else {
        m_pomodoroTimer.stop();
    }
    updatePomodoroTexts();
    emit pomodoroChanged();
}

void TasksBridge::resetPomodoro()
{
    m_pomodoroTimer.stop();
    m_pomodoroRunning = false;
    m_phase = PomodoroPhase::Focus;
    m_remainingSec = 25 * 60;
    m_completedFocusCycles = 0;
    updatePomodoroTexts();
    emit pomodoroChanged();
}

void TasksBridge::onPomodoroTick()
{
    if (m_remainingSec > 0) {
        --m_remainingSec;
    }
    if (m_remainingSec <= 0) {
        m_pomodoroTimer.stop();
        m_pomodoroRunning = false;
        QString message;
        if (m_phase == PomodoroPhase::Focus) {
            ++m_completedFocusCycles;
            if (m_completedFocusCycles % 4 == 0) {
                m_phase = PomodoroPhase::LongBreak;
                m_remainingSec = 15 * 60;
                message = trTasks("4 focus cycles complete! Time for a 15-minute break.");
            } else {
                m_phase = PomodoroPhase::ShortBreak;
                m_remainingSec = 5 * 60;
                message = trTasks("Focus session complete! Time for a 5-minute break.");
            }
        } else {
            m_phase = PomodoroPhase::Focus;
            m_remainingSec = 25 * 60;
            message = trTasks("Break finished! Ready for your next focus session.");
        }
        updatePomodoroTexts();
        emit pomodoroChanged();
        if (m_app) {
            m_app->showBanner(message);
            m_app->showTrayMessage(QCoreApplication::translate("MainWindow", "Moodboost Focus"), message);
        }
        return;
    }
    updatePomodoroTexts();
    emit pomodoroChanged();
}

void TasksBridge::updatePomodoroTexts()
{
    const QString phase = phaseLabel(m_phase);
    const int mins = m_remainingSec / 60;
    const int secs = m_remainingSec % 60;
    m_clockText = trTasks("%1  •  %2:%3   (Cycles: %4)")
                      .arg(phase)
                      .arg(mins, 2, 10, QLatin1Char('0'))
                      .arg(secs, 2, 10, QLatin1Char('0'))
                      .arg(m_completedFocusCycles);
    if (m_pomodoroRunning) {
        m_startButtonText = trTasks("Pause");
    } else {
        m_startButtonText = (m_phase == PomodoroPhase::Focus) ? trTasks("Start Focus")
                                                              : trTasks("Start Break");
    }
}

void TasksBridge::clearForLock()
{
    m_pomodoroTimer.stop();
    m_pomodoroRunning = false;
    m_phase = PomodoroPhase::Focus;
    m_remainingSec = 25 * 60;
    m_completedFocusCycles = 0;
    updatePomodoroTexts();

    clearTaskSelection();

    if (!m_quickAddText.isEmpty()) {
        m_quickAddText.clear();
        emit quickAddTextChanged();
    }
    const bool hadSearch = !m_searchQuery.isEmpty();
    m_searchQuery.clear();
    if (hadSearch) {
        emit searchQueryChanged();
    }

    m_taskModel->clearForLock();
    m_proxyModel->setSearchQuery(QString());
    updateReorderAllowed();
    publishTasks();
    emit pomodoroChanged();
}

} // namespace moodboost::qml
