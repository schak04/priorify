#include <string>
#include <cctype>
#include <algorithm>
#include <vector>
#include <chrono>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include "task.h"
#include "task_manager.h"
#include "tui_internal.h"

/*
---------- Custom Colours ----------
(to ensure terminal emulators using some theme
still render the original colours of the app)
*/

ftxui::Color COL_CYAN    = ftxui::Color::RGB(86, 210, 227);
ftxui::Color COL_YELLOW  = ftxui::Color::RGB(250, 189, 47);
ftxui::Color COL_RED     = ftxui::Color::RGB(234, 74, 74);
ftxui::Color COL_GREEN   = ftxui::Color::RGB(100, 200, 100);
ftxui::Color COL_GRAY    = ftxui::Color::RGB(100, 100, 100);
ftxui::Color COL_BLACK   = ftxui::Color::RGB(30, 30, 30);
ftxui::Color COL_WHITE   = ftxui::Color::RGB(255, 255, 255);
ftxui::Color COL_BACKGROUND = ftxui::Color::RGB(0, 0, 0);
bool lowContrastTheme = false;
bool showTaskDescriptions = true;
bool showCompletedTasks = false;
int selectedCompletedTaskIndex = 0;

void toggleTheme() {
    lowContrastTheme = !lowContrastTheme;
    if (lowContrastTheme) {
        COL_BLACK = ftxui::Color::RGB(43, 42, 39);
        COL_WHITE = ftxui::Color::RGB(198, 193, 181);
        COL_BACKGROUND = ftxui::Color::RGB(38, 38, 36);
    } else {
        COL_BLACK = ftxui::Color::RGB(30, 30, 30);
        COL_WHITE = ftxui::Color::RGB(255, 255, 255);
        COL_BACKGROUND = ftxui::Color::RGB(0, 0, 0);
    }
}

/*
---------- Global State ----------
*/

ftxui::ScreenInteractive priorify = ftxui::ScreenInteractive::Fullscreen();

ScreenState currentState = ScreenState::DASHBOARD;
ScreenState previousState = ScreenState::DASHBOARD;

// input buffers for task creation + editing
std::string taskNameBuffer = "";
std::string taskDescBuffer = "";
std::string dateBuffer = "";
std::string deleteAllTasksConfirmationInput = "";
const std::string deleteAllTasksConfirmationPhrase = "Yes, NUKE all of it. I am aware of what I am doing right now. I really want all of the current tasks gone.";
// status and priority states
extern const std::vector<std::string> statusOptions = {"TODO", "DONE"};
int selectedStatusIndex = 0;
extern const std::vector<std::string> priorityOptions = {"High", "Medium", "Low", "None"};
int selectedPriorityIndex = 3;
// due date -> calendar states
// month/day are stored as unsigned to match std::chrono::month/day's underlying value type
int calViewingYear = 2026;
unsigned calViewingMonth = 1;
unsigned calCursorDay = 1;
bool calInitialised = false;

// state updates
std::vector<Task> cachedTasks;
void refreshTasks() {
    TaskManager manager;
    cachedTasks = manager.getTasks();
}

int selectedTaskIndex = 0;

std::vector<int> dashboardTaskIndices() {
    std::vector<int> indices;
    for (int i = 0; i < cachedTasks.size(); i++) {
        if (showCompletedTasks || !cachedTasks[i].completed) {
            indices.push_back(i);
        }
    }
    return indices;
}

std::vector<int> completedTaskIndices() {
    std::vector<int> indices;
    for (int i = 0; i < cachedTasks.size(); i++) {
        if (cachedTasks[i].completed) {
            indices.push_back(i);
        }
    }
    return indices;
}

bool selectedTaskIsVisible() {
    const auto indices = dashboardTaskIndices();
    return std::find(indices.begin(), indices.end(), selectedTaskIndex) != indices.end();
}

void keepSelectedTaskVisible() {
    const auto indices = dashboardTaskIndices();
    if (indices.empty()) {
        selectedTaskIndex = 0;
    } else if (std::find(indices.begin(), indices.end(), selectedTaskIndex) == indices.end()) {
        selectedTaskIndex = indices.front();
    }
}

Field activeField = Field::Name;

Field& operator++(Field& field) {
    field = static_cast<Field>(
        (static_cast<int>(field) + 1) % static_cast<int>(Field::Count)
    );
    return field;
}
Field& operator--(Field& field) {
    field = static_cast<Field>(
        (static_cast<int>(field) + static_cast<int>(Field::Count) - 1) % static_cast<int>(Field::Count)
    );
    return field;
}

// Postfix overloads kept for future use. Not going to need these anytime soon though.
// Field operator++(Field& field, int) {
//     Field old = field;
//     ++field;
//     return old;
// }
// Field operator--(Field& field, int) {
//     Field old = field;
//     --field;
//     return old;
// }

/*
---------- Helper Functions ----------
*/

ftxui::Element keyHint(const std::string& key, const std::string& purpose) {
    return ftxui::hbox({
        ftxui::text(" " + key + ": ") | ftxui::bold | ftxui::color(COL_YELLOW),
        ftxui::text(purpose + "  ") | ftxui::dim
    });
}

// strings to lowercase
std::string to_lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

// reset input buffers + active field + current screen state
void resetBuffnFieldnState() {
    taskNameBuffer = "";
    taskDescBuffer = "";
    dateBuffer = "";
    selectedStatusIndex = 0;
    selectedPriorityIndex = 3;
    activeField = Field::Name;
    currentState = ScreenState::DASHBOARD;
    keepSelectedTaskVisible();
}

bool handleTypingAndSelection(ftxui::Event& event) {
    if (activeField == Field::Status) {
        if (event == ftxui::Event::ArrowLeft || event == ftxui::Event::Character('h') ||
            event == ftxui::Event::ArrowRight || event == ftxui::Event::Character('l')) {
            selectedStatusIndex = (selectedStatusIndex + 1) % 2;
            return true;
        }
        return false;
    }

    if (activeField == Field::Priority) {
        if (event == ftxui::Event::ArrowLeft || event == ftxui::Event::Character('h')) {
            selectedPriorityIndex = (selectedPriorityIndex + 3) % 4;
            return true;
        }
        if (event == ftxui::Event::ArrowRight || event == ftxui::Event::Character('l')) {
            selectedPriorityIndex = (selectedPriorityIndex + 1) % 4;
            return true;
        }
        return false;
    }

    std::string& currentBuffer =
        (activeField == Field::Name) ? taskNameBuffer :
        (activeField == Field::Description) ? taskDescBuffer :
        dateBuffer;

    if (event == ftxui::Event::Backspace) {
        if (!currentBuffer.empty()) currentBuffer.pop_back();
        return true;
    }
    if (event.is_character()) {
        currentBuffer += event.character();
        return true;
    }

    return false;
}

Task parseTaskFromBuffers() {
    Task task = {};
    task.taskName = taskNameBuffer;
    task.taskDesc = taskDescBuffer;
    task.date = dateBuffer;
    task.completed = (selectedStatusIndex == 1);
    
    if (selectedPriorityIndex == 0) task.priority = 1;
    else if (selectedPriorityIndex == 1) task.priority = 2;
    else if (selectedPriorityIndex == 2) task.priority = 3;
    else task.priority = 0;
    
    return task;
}

void initCalendar() {
    // figure out today
    // now -> a std::chrono::time_point representing the current point in time. for future ref: https://en.cppreference.com/cpp/chrono/system_clock/now
    const auto now = std::chrono::system_clock::now(); 

    // calendar representation (cuz now is a time_point, not a calendar date) -> need to store data in yyyy-mm-dd format. for future ref: https://en.cppreference.com/cpp/chrono/year_month_day
    // round down now to day precision (example: 2026-05-29 18:52:11 -> 2026-05-29 00:00:00) because std::chrono::year_month_day cannot directly understand a high precision time_point with hours/mins/secs/nanosecs. It expects a sys_days. (sys_days -> time_point truncated to whole days). Note: sys_days is also basically days elapsed since Unix epoch.
    std::chrono::year_month_day today{std::chrono::floor<std::chrono::days>(now)};

    calViewingYear = static_cast<int>(today.year());
    calViewingMonth = static_cast<unsigned>(today.month());
    calCursorDay = static_cast<unsigned>(today.day());
    calInitialised = true;
}

// these two are needed by drawCalendarPicker()
int getDaysInMonth(int year, unsigned month) {
    std::chrono::year_month ym{std::chrono::year(year), std::chrono::month(month)}; // represent the given month/year as a calendar month
    std::chrono::year_month_day_last ymdl{ym/std::chrono::last}; // get the "last day of this month" (calendar rep)
    return static_cast<unsigned>(ymdl.day());
}
int getStartingWeekday(int year, unsigned month) { // 0 for Sunday, 1 for Monday, ..., 6 for Saturday
    std::chrono::year_month_day firstOfMonth{std::chrono::year(year), std::chrono::month(month), std::chrono::day(1)};
    std::chrono::sys_days firstSysDays = firstOfMonth; // (time_point) because weekday works with sys_days
    std::chrono::weekday firstWeekday{firstSysDays};
    // convert weekday into a number
    return firstWeekday.c_encoding();
}

