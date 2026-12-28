#pragma once

#include <string>
#include <vector>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include "task.h"

extern ftxui::Color COL_CYAN;
extern ftxui::Color COL_YELLOW;
extern ftxui::Color COL_RED;
extern ftxui::Color COL_GREEN;
extern ftxui::Color COL_GRAY;
extern ftxui::Color COL_BLACK;
extern ftxui::Color COL_WHITE;
extern ftxui::Color COL_BACKGROUND;
extern bool lowContrastTheme;
extern bool showTaskDescriptions;
extern bool showCompletedTasks;
extern int selectedCompletedTaskIndex;

extern ftxui::ScreenInteractive priorify;

enum class ScreenState {
    DASHBOARD,
    ADD_TASK,
    CONFIRM_DELETE,
    CONFIRM_DELETE_ALL_TASKS,
    DELETE_ALL_TASKS_PHRASE,
    EDIT_TASK,
    CALENDAR_PICKER,
    ABOUT,
    SETTINGS,
    DANGER_ZONE,
    COMPLETED_TASKS
};

extern ScreenState currentState;
extern ScreenState previousState;
extern std::string taskNameBuffer;
extern std::string taskDescBuffer;
extern std::string dateBuffer;
extern std::string deleteAllTasksConfirmationInput;
extern const std::string deleteAllTasksConfirmationPhrase;
extern const std::vector<std::string> statusOptions;
extern int selectedStatusIndex;
extern const std::vector<std::string> priorityOptions;
extern int selectedPriorityIndex;
extern int calViewingYear;
extern unsigned calViewingMonth;
extern unsigned calCursorDay;
extern bool calInitialised;
extern std::vector<Task> cachedTasks;

enum class Field {
    Name,
    Description,
    DueDate,
    Status,
    Priority,
    Count
};

extern int selectedTaskIndex;
extern Field activeField;

Field& operator++(Field& field);
Field& operator--(Field& field);
void refreshTasks();
ftxui::Element keyHint(const std::string& key, const std::string& purpose);
void resetBuffnFieldnState();
bool handleTypingAndSelection(ftxui::Event& event);
Task parseTaskFromBuffers();
void initCalendar();
int getDaysInMonth(int year, unsigned month);
int getStartingWeekday(int year, unsigned month);
ftxui::Element makeTUI();
bool handleEvent(ftxui::Event event);
void toggleTheme();
std::vector<int> dashboardTaskIndices();
bool selectedTaskIsVisible();
void keepSelectedTaskVisible();
std::vector<int> completedTaskIndices();
