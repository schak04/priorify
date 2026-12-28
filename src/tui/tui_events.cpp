#include <string>
#include <algorithm>
#include <iterator>
#include <vector>
#include <ftxui/component/component.hpp>
#include "settings.h"
#include "task.h"
#include "task_manager.h"
#include "tui_internal.h"

void saveCurrentSettings() {
    Settings settings;
    settings.showDescriptions = showTaskDescriptions;
    settings.showCompletedTasks = showCompletedTasks;
    settings.lowContrastTheme = lowContrastTheme;
    saveSettings(settings);
}

bool handleEvent(ftxui::Event event) {
    if (currentState == ScreenState::DASHBOARD) {
        if (event == ftxui::Event::Character('q') || event == ftxui::Event::Escape) {
            priorify.ExitLoopClosure()();
            return true;
        }
        if (event == ftxui::Event::Character('a')) {
            currentState = ScreenState::ADD_TASK;
            return true;
        }
        if (event == ftxui::Event::Character('e')) {
            if (cachedTasks.empty() || selectedTaskIndex < 0 || selectedTaskIndex >= cachedTasks.size() ||
                !selectedTaskIsVisible()) {
                return true;
            }

            Task taskToBeEdited = cachedTasks[selectedTaskIndex];
            taskNameBuffer = taskToBeEdited.taskName;
            taskDescBuffer = taskToBeEdited.taskDesc;
            dateBuffer = taskToBeEdited.date;
            selectedStatusIndex = taskToBeEdited.completed ? 1 : 0;

            if (taskToBeEdited.priority == 1) selectedPriorityIndex = 0;
            else if (taskToBeEdited.priority == 2) selectedPriorityIndex = 1;
            else if (taskToBeEdited.priority == 3) selectedPriorityIndex = 2;
            else selectedPriorityIndex = 3;

            currentState = ScreenState::EDIT_TASK;
            return true;
        }
        if (event == ftxui::Event::ArrowDown || event == ftxui::Event::Character('j')) {
            const auto taskIndices = dashboardTaskIndices();
            if (!taskIndices.empty()) {
                keepSelectedTaskVisible();
                const auto selected = std::find(taskIndices.begin(), taskIndices.end(), selectedTaskIndex);
                selectedTaskIndex = taskIndices[(std::distance(taskIndices.begin(), selected) + 1) % taskIndices.size()];
            }
            return true;
        }
        if (event == ftxui::Event::ArrowUp || event == ftxui::Event::Character('k')) {
            const auto taskIndices = dashboardTaskIndices();
            if (!taskIndices.empty()) {
                keepSelectedTaskVisible();
                const auto selected = std::find(taskIndices.begin(), taskIndices.end(), selectedTaskIndex);
                const auto position = std::distance(taskIndices.begin(), selected);
                selectedTaskIndex = taskIndices[(position + taskIndices.size() - 1) % taskIndices.size()];
            }
            return true;
        }
        if (event == ftxui::Event::Character('d')) {
            if (!cachedTasks.empty() && selectedTaskIndex >= 0 && selectedTaskIndex < cachedTasks.size() &&
                selectedTaskIsVisible()) {
                currentState = ScreenState::CONFIRM_DELETE;
            }
            return true;
        }
        if (event == ftxui::Event::Character('c')) {
            if (cachedTasks.empty() || selectedTaskIndex < 0 || selectedTaskIndex >= cachedTasks.size() ||
                !selectedTaskIsVisible()) {
                return true;
            }

            Task t = cachedTasks[selectedTaskIndex];
            TaskManager manager;
            manager.toggleCompletionStatus(t);
            refreshTasks();
            keepSelectedTaskVisible();
            return true;
        }
        if (event == ftxui::Event::Character('J')) {
            if (selectedTaskIsVisible() && selectedTaskIndex >= 0 && selectedTaskIndex + 1 < cachedTasks.size() &&
                cachedTasks[selectedTaskIndex + 1].priority == cachedTasks[selectedTaskIndex].priority) {
                TaskManager manager;
                manager.swapTaskPositions(cachedTasks[selectedTaskIndex], cachedTasks[selectedTaskIndex + 1]);
                refreshTasks();
                selectedTaskIndex += 1;
            }
            return true;
        }
        if (event == ftxui::Event::Character('K')) {
            if (selectedTaskIsVisible() && selectedTaskIndex > 0 && selectedTaskIndex < cachedTasks.size() &&
                cachedTasks[selectedTaskIndex - 1].priority == cachedTasks[selectedTaskIndex].priority) {
                TaskManager manager;
                manager.swapTaskPositions(cachedTasks[selectedTaskIndex], cachedTasks[selectedTaskIndex - 1]);
                refreshTasks();
                selectedTaskIndex -= 1;
            }
            return true;
        }
        if (event == ftxui::Event::Character('?')) {
            currentState = ScreenState::ABOUT;
            return true;
        }
        if (event == ftxui::Event::Character(',')) {
            currentState = ScreenState::SETTINGS;
            return true;
        }
        if (event == ftxui::Event::Character('v')) {
            if (showCompletedTasks) {
                return true;
            }
            const auto taskIndices = completedTaskIndices();
            selectedCompletedTaskIndex = taskIndices.empty() ? 0 : taskIndices.front();
            currentState = ScreenState::COMPLETED_TASKS;
            return true;
        }
    }
    else if (currentState == ScreenState::COMPLETED_TASKS) {
        if (event == ftxui::Event::Escape || event == ftxui::Event::Character('v')) {
            currentState = ScreenState::DASHBOARD;
            return true;
        }
        const auto taskIndices = completedTaskIndices();
        if (event == ftxui::Event::ArrowDown || event == ftxui::Event::Character('j')) {
            if (!taskIndices.empty()) {
                const auto selected = std::find(taskIndices.begin(), taskIndices.end(), selectedCompletedTaskIndex);
                const auto position = selected == taskIndices.end() ? 0 : std::distance(taskIndices.begin(), selected);
                selectedCompletedTaskIndex = taskIndices[(position + 1) % taskIndices.size()];
            }
            return true;
        }
        if (event == ftxui::Event::ArrowUp || event == ftxui::Event::Character('k')) {
            if (!taskIndices.empty()) {
                const auto selected = std::find(taskIndices.begin(), taskIndices.end(), selectedCompletedTaskIndex);
                const auto position = selected == taskIndices.end() ? 0 : std::distance(taskIndices.begin(), selected);
                selectedCompletedTaskIndex = taskIndices[(position + taskIndices.size() - 1) % taskIndices.size()];
            }
            return true;
        }
        if (event == ftxui::Event::Character('c') && !taskIndices.empty()) {
            const auto selected = std::find(taskIndices.begin(), taskIndices.end(), selectedCompletedTaskIndex);
            const auto position = selected == taskIndices.end() ? 0 : std::distance(taskIndices.begin(), selected);
            selectedCompletedTaskIndex = taskIndices[position];
            TaskManager manager;
            manager.toggleCompletionStatus(cachedTasks[selectedCompletedTaskIndex]);
            refreshTasks();
            const auto remainingIndices = completedTaskIndices();
            if (remainingIndices.empty()) {
                selectedCompletedTaskIndex = 0;
            } else {
                const auto nextPosition = std::min(static_cast<std::vector<int>::size_type>(position), remainingIndices.size() - 1);
                selectedCompletedTaskIndex = remainingIndices[nextPosition];
            }
            return true;
        }
    }
    else if (currentState == ScreenState::SETTINGS) {
        if (event == ftxui::Event::Escape || event == ftxui::Event::Character(',')) {
            currentState = ScreenState::DASHBOARD;
            return true;
        }
        if (event == ftxui::Event::Character('d')) {
            showTaskDescriptions = !showTaskDescriptions;
            saveCurrentSettings();
            return true;
        }
        if (event == ftxui::Event::Character('c')) {
            showCompletedTasks = !showCompletedTasks;
            keepSelectedTaskVisible();
            saveCurrentSettings();
            return true;
        }
        if (event == ftxui::Event::Character('t')) {
            toggleTheme();
            saveCurrentSettings();
            return true;
        }
        if (event == ftxui::Event::Character('D')) {
            currentState = ScreenState::DANGER_ZONE;
            return true;
        }
    }
    else if (currentState == ScreenState::DANGER_ZONE) {
        if (event == ftxui::Event::Escape || event == ftxui::Event::Character(',')) {
            currentState = ScreenState::SETTINGS;
            return true;
        }
        if (event == ftxui::Event::Character('D')) {
            deleteAllTasksConfirmationInput.clear();
            currentState = ScreenState::DELETE_ALL_TASKS_PHRASE;
            return true;
        }
    }
    else if (currentState == ScreenState::DELETE_ALL_TASKS_PHRASE) {
        if (event == ftxui::Event::Escape) {
            deleteAllTasksConfirmationInput.clear();
            currentState = ScreenState::DANGER_ZONE;
            return true;
        }
        if (event == ftxui::Event::Backspace) {
            if (!deleteAllTasksConfirmationInput.empty()) {
                deleteAllTasksConfirmationInput.pop_back();
            }
            return true;
        }
        if (event == ftxui::Event::Return) {
            if (deleteAllTasksConfirmationInput == deleteAllTasksConfirmationPhrase) {
                currentState = ScreenState::CONFIRM_DELETE_ALL_TASKS;
            }
            return true;
        }
        if (event.is_character() && deleteAllTasksConfirmationInput.size() < deleteAllTasksConfirmationPhrase.size()) {
            deleteAllTasksConfirmationInput += event.character();
            return true;
        }
    }
    else if (currentState == ScreenState::ABOUT) {
        if (event == ftxui::Event::Escape || event == ftxui::Event::Character('q') || event == ftxui::Event::Character('?')) {
            currentState = ScreenState::DASHBOARD;
            return true;
        }
    }
    else if (currentState == ScreenState::CONFIRM_DELETE) {
        if (event == ftxui::Event::Character('y') || event == ftxui::Event::Return) {
            TaskManager manager;
            manager.removeTask(cachedTasks[selectedTaskIndex]);
            refreshTasks();
            if (selectedTaskIndex >= cachedTasks.size() && !cachedTasks.empty()) {
                selectedTaskIndex = cachedTasks.size() - 1;
            }
            keepSelectedTaskVisible();
            currentState = ScreenState::DASHBOARD;
            return true;
        }
        if (event == ftxui::Event::Character('n') || event == ftxui::Event::Escape) {
            currentState = ScreenState::DASHBOARD;
            return true;
        }
    }
    else if (currentState == ScreenState::CONFIRM_DELETE_ALL_TASKS) {
        if (event == ftxui::Event::Character('y')) {
            TaskManager manager;
            manager.deleteAllTasks();
            refreshTasks();
            selectedTaskIndex = 0;
            currentState = ScreenState::DASHBOARD;
            return true;
        }
        if (event == ftxui::Event::Character('n') || event == ftxui::Event::Escape) {
            currentState = ScreenState::DANGER_ZONE;
            return true;
        }
    }
    else if (currentState == ScreenState::ADD_TASK) {
        if (event == ftxui::Event::Escape) {
            resetBuffnFieldnState();
            return true;
        }
        if (event == ftxui::Event::Tab || event == ftxui::Event::ArrowDown) {
            ++activeField;
            return true;
        }
        if (event == ftxui::Event::TabReverse || event == ftxui::Event::ArrowUp) {
            --activeField;
            return true;
        }
        if (activeField == Field::DueDate && event == ftxui::Event::Character(' ')) {
            previousState = currentState;
            currentState = ScreenState::CALENDAR_PICKER;
            return true;
        }
        if (event == ftxui::Event::Return) {
            Task task = parseTaskFromBuffers();
            TaskManager manager;
            manager.addTask(task);
            refreshTasks();
            resetBuffnFieldnState();
            return true;
        }

        handleTypingAndSelection(event);
    }
    else if (currentState == ScreenState::EDIT_TASK) {
        if (event == ftxui::Event::Escape) {
            resetBuffnFieldnState();
            return true;
        }
        if (event == ftxui::Event::Tab || event == ftxui::Event::ArrowDown) {
            ++activeField;
            return true;
        }
        if (event == ftxui::Event::TabReverse || event == ftxui::Event::ArrowUp) {
            --activeField;
            return true;
        }
        if (activeField == Field::DueDate && event == ftxui::Event::Character(' ')) {
            previousState = currentState;
            currentState = ScreenState::CALENDAR_PICKER;
            return true;
        }
        if (event == ftxui::Event::Return) {
            Task task = parseTaskFromBuffers();
            TaskManager manager;
            manager.updateTask(cachedTasks[selectedTaskIndex], task);
            refreshTasks();
            resetBuffnFieldnState();
            return true;
        }

        handleTypingAndSelection(event);
    }
    else if (currentState == ScreenState::CALENDAR_PICKER) {
        if (event == ftxui::Event::Escape) {
            currentState = previousState;
            return true;        
        }

        int daysInMonth = getDaysInMonth(calViewingYear, calViewingMonth);
 
        if (event == ftxui::Event::Character('l') || event == ftxui::Event::ArrowRight) {
            calCursorDay++;
            if (calCursorDay>daysInMonth) calCursorDay = daysInMonth;
            return true;
        }
        if (event == ftxui::Event::Character('h') || event == ftxui::Event::ArrowLeft) {
            if (calCursorDay>1) calCursorDay--;
            else calCursorDay = 1;
            return true;
        }
        if (event == ftxui::Event::Character('j') || event == ftxui::Event::ArrowDown) {
            calCursorDay += 7;
            if (calCursorDay>daysInMonth) calCursorDay = daysInMonth;
            return true;
        }
        if (event == ftxui::Event::Character('k') || event == ftxui::Event::ArrowUp) {
            if (calCursorDay>7) calCursorDay -= 7;
            else calCursorDay = 1;
            return true;
        }

        if (event == ftxui::Event::Character(']')) {
            calViewingMonth++;
            if (calViewingMonth>12) {
                calViewingMonth = 1;
                calViewingYear++;
            }
            int newDays = getDaysInMonth(calViewingYear, calViewingMonth);
            if (calCursorDay>newDays) calCursorDay = newDays;
            return true;
        }
        if (event == ftxui::Event::Character('[')) {
            calViewingMonth--;
            if (calViewingMonth<1) {
                calViewingMonth = 12;
                calViewingYear--;
            }
            int newDays = getDaysInMonth(calViewingYear, calViewingMonth);
            if (calCursorDay>newDays) calCursorDay = newDays;
            return true;
        }

        if (event == ftxui::Event::Return) {
            std::string d = (calCursorDay<10 ? "0" : "") + std::to_string(calCursorDay);
            std::string m = (calViewingMonth<10 ? "0" : "") + std::to_string(calViewingMonth);
            dateBuffer = d + "-" + m + "-" + std::to_string(calViewingYear);
            currentState = previousState;
            return true;
        }
    }

    return false;
}

