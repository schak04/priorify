#include <string>
#include <vector>
#include <utility>
#include <ftxui/dom/elements.hpp>
#include "tui_internal.h"

ftxui::Element drawLogo() {
    return ftxui::vbox({
        ftxui::text("█▀█ █▀█ █ █▀█ █▀█ █ █▀▀ █▄█") | ftxui::center | ftxui::color(COL_CYAN),
        ftxui::text("█▀▀ █▀▄ █ █▄█ █▀▄ █ █▀   █ ") | ftxui::center | ftxui::color(COL_YELLOW)
    }) | ftxui::bold;
}

ftxui::Element drawDashboard() {
    ftxui::Elements taskElements;
    ftxui::Elements keyHints;
    const auto taskIndices = dashboardTaskIndices();

    if (taskIndices.empty()) {
        const std::string message = cachedTasks.empty()
            ? "No tasks found. Press 'a' to add one!"
            : "No tasks to show. Change the settings to see completed tasks.";
        taskElements.push_back(ftxui::text(message) | ftxui::center | ftxui::dim);
    } else {
        for (int i : taskIndices) {
            const auto& task = cachedTasks[i];
            ftxui::Color priorityColor = COL_GRAY; // priority 0
            if (task.priority == 1) priorityColor = COL_RED;
            else if (task.priority == 2) priorityColor = COL_YELLOW;
            else if (task.priority == 3) priorityColor = COL_GREEN;

            std::string taskNameDescDisplay = " " + task.taskName;
            if (showTaskDescriptions && !task.taskDesc.empty()) {
                taskNameDescDisplay += " (" + task.taskDesc + ")";
            }
            auto element = ftxui::hbox({
                ftxui::text("  ") | ftxui::color(priorityColor) | ftxui::bgcolor(priorityColor), // priority colour tag
                ftxui::paragraph(taskNameDescDisplay) | ftxui::bold | ftxui::flex,
                ftxui::filler(),
                ftxui::text(" " + task.date + " ") | ftxui::color(COL_CYAN),
                ftxui::text(task.completed ? "[DONE]" : "[TODO]") 
                    | ftxui::color(task.completed ? COL_GREEN : COL_YELLOW)
            });

            if (selectedTaskIndex == i) {
                element = element | ftxui::focus | ftxui::inverted;
            }

            taskElements.push_back(element | ftxui::borderRounded);
        }
    }

    keyHints = {
        keyHint("a", "Add"),
        keyHint("e", "Edit"),
        keyHint("d", "Delete"),
        keyHint("c", showCompletedTasks ? "Toggle completion status" : "Mark Complete")
    };
    if (!showCompletedTasks) {
        keyHints.push_back(keyHint("v", "View Completed Tasks"));
    }
    keyHints.push_back(keyHint("J/K", "Reposition within priority"));
    keyHints.push_back(keyHint("q/Esc", "Quit"));
    keyHints.push_back(ftxui::filler());
    keyHints.push_back(keyHint(",", "Settings"));
    keyHints.push_back(keyHint("?", "About"));
    keyHints.push_back(ftxui::text("v2.0.0 ") | ftxui::color(COL_CYAN) | ftxui::bold);

    return ftxui::vbox({
        drawLogo(),
        ftxui::separator(),
        ftxui::vbox(std::move(taskElements)) | ftxui::vscroll_indicator | ftxui::frame | ftxui::flex,
        ftxui::separator(),
        ftxui::hbox(std::move(keyHints))
    }) | ftxui::borderRounded;
}

// to draw task creation + editing forms
ftxui::Element drawTaskDetailsForm(const std::string& formTitle) {
    auto focusOnField = [&](Field field, const std::string& label, const std::string& buffer) {
        if (activeField == field) {
            return ftxui::hbox({
                ftxui::text(" > " + label + ": ") | ftxui::color(COL_CYAN) | ftxui::bold,
                ftxui::text(buffer) | ftxui::color(COL_YELLOW) | ftxui::inverted,
                ftxui::text(" ")
            }) | ftxui::borderRounded;
        } else {
            return ftxui::hbox({
                ftxui::text("   " + label + ": "),
                ftxui::text(buffer),
                ftxui::text(" ")
            }) | ftxui::borderRounded;
        }
    };
    auto drawPills = [&](Field field, const std::string& label, const std::vector<std::string>& options, int selectedIndex) {
        ftxui::Elements pills;
        pills.push_back(ftxui::text(activeField == field ? " > " + label + ": " : "   " + label + ": ") 
                        | (activeField == field ? ftxui::color(COL_CYAN) | ftxui::bold : ftxui::nothing));
        for (int i=0; i<options.size(); i++) {
            ftxui::Element optionText = ftxui::text("  " + options[i] + "  ");
            if (i == selectedIndex) {
                if (field == Field::Priority) {
                    if (i == 0) optionText |= ftxui::bgcolor(COL_RED);
                    else if (i == 1) optionText |= ftxui::bgcolor(COL_YELLOW);
                    else if (i == 2) optionText |= ftxui::bgcolor(COL_GREEN);
                    else optionText |= ftxui::bgcolor(COL_GRAY);
                } else if (field == Field::Status) {
                    if (i == 0) optionText |= ftxui::bgcolor(COL_YELLOW);
                    else optionText |= ftxui::bgcolor(COL_GREEN);
                }
                optionText |= ftxui::color(COL_BLACK) | ftxui::bold;
            } else {
                optionText |= ftxui::dim;
            }
            pills.push_back(optionText);
            pills.push_back(ftxui::text(" "));
        }
        return ftxui::hbox(std::move(pills)) | ftxui::borderRounded;
    };

    return ftxui::vbox({
        ftxui::text(formTitle) | ftxui::bold | ftxui::center,
        ftxui::separator(),
        ftxui::filler(),
        focusOnField(Field::Name,        "Name           ", taskNameBuffer),
        focusOnField(Field::Description, "Description    ", taskDescBuffer),
        focusOnField(Field::DueDate,     "Due Date       ", dateBuffer),
        drawPills(Field::Status,         "Status         ", statusOptions, selectedStatusIndex),
        drawPills(Field::Priority,       "Priority       ", priorityOptions, selectedPriorityIndex),
        ftxui::filler(),
        ftxui::separator(),
        ftxui::vbox({
            ftxui::hbox({
                keyHint("TAB/Up/Down", "Switch Field"),
                keyHint("Left/Right", "Change Options"),
                keyHint("Spacebar (on Due Date)", "Pick Date from Calendar")
            }) | ftxui::center,
            ftxui::hbox({
                keyHint("Enter", "Save"),
                keyHint("Esc", "Cancel")
            }) | ftxui::center
        })
    }) | ftxui::borderRounded;
}

ftxui::Element drawConfirmDelete() {
    return ftxui::vbox({
        ftxui::text(" ! WARNING ! ") | ftxui::bold | ftxui::center | ftxui::color(COL_RED),
        ftxui::separator(),
        ftxui::filler(),
        ftxui::text("Are you sure you want to delete this task?") | ftxui::center,
        ftxui::text("\"" + cachedTasks[selectedTaskIndex].taskName + "\"") | ftxui::bold | ftxui::center | ftxui::color(COL_YELLOW),
        ftxui::filler(),
        ftxui::separator(),
        ftxui::hbox({
            keyHint("y/Enter", "Yes, delete it"),
            keyHint("n/Esc", "No, cancel")
        }) | ftxui::center,
    }) | ftxui::borderRounded | ftxui::center;
}

ftxui::Element drawConfirmDeleteAllTasks() {
    return ftxui::vbox({
        ftxui::text(" !!! DANGER ZONE !!! ") | ftxui::bold | ftxui::center | ftxui::color(COL_RED),
        ftxui::separator(),
        ftxui::filler(),
        ftxui::text("This will permanently REMOVE ALL TASKS.") | ftxui::center,
        ftxui::text("This action CANNOT be undone.") | ftxui::center | ftxui::color(COL_RED),
        ftxui::filler(),
        ftxui::separator(),
        ftxui::hbox({
            keyHint("y", "Yes, NUKE"),
            keyHint("n/Esc", "No, abort")
        }) | ftxui::center,
    }) | ftxui::borderRounded | ftxui::center;
}

ftxui::Element drawCalendarPicker() {
    if (!calInitialised) initCalendar();

    int daysInMonth = getDaysInMonth(calViewingYear, calViewingMonth);
    int startingWeekday = getStartingWeekday(calViewingYear, calViewingMonth);

    std::vector<ftxui::Elements> calRows;

    auto headerCell = [](const char* t) {return ftxui::text(t) | ftxui::bold | ftxui::color(COL_YELLOW) | ftxui::center | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 6);};
    calRows.push_back({headerCell("Su"), headerCell("Mo"), headerCell("Tu"), headerCell("We"), headerCell("Th"), headerCell("Fr"), headerCell("Sa")});    

    ftxui::Elements currentRow;
    for (int i=0; i<startingWeekday; i++) {
        currentRow.push_back(ftxui::text("  ") | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 6));
    }
    for (unsigned day=1; day<=daysInMonth; day++) {
        std::string dayStr = std::to_string(day);
        if (dayStr.length()==1) dayStr = " "+dayStr;
        auto dayText = ftxui::text(dayStr) | ftxui::center | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 6);
        if (day==calCursorDay) dayText |= ftxui::inverted;
        currentRow.push_back(dayText);
        if (currentRow.size()==7) {
            calRows.push_back(currentRow);
            currentRow.clear(); 
        }
    }
    if (!currentRow.empty()) {
        while (currentRow.size()<7) {
            currentRow.push_back(ftxui::text(" "));
        }
    }
    calRows.push_back(currentRow);

    auto calendar = ftxui::gridbox(calRows) | ftxui::center;

    static const char* const monthNames[] = {"January", "February", "March", "April", "May",
                                             "June", "July", "August", "September", "October",
                                             "November", "December"};
    std::string monthNameAndYear = std::string(monthNames[calViewingMonth-1]) + " " + std::to_string(calViewingYear);

    auto hints = ftxui::vbox({
        ftxui::hbox({
            keyHint("  ]/[", "Change Month"),
            keyHint("h/j/k/l/arrows", "Move Day Cursor")
        }) | ftxui::center,
        ftxui::hbox({
            keyHint("  Enter", "Select Date"),
            keyHint("Esc", "Cancel")
        }) | ftxui::center
    });

    return ftxui::vbox({
        ftxui::text(monthNameAndYear) | ftxui::bold | ftxui::center | ftxui::color(COL_CYAN),
        ftxui::separator(),
        ftxui::filler(),
        calendar,
        ftxui::filler(),
        ftxui::separator(),
        hints
    }) | ftxui::borderRounded | ftxui::center;
}

ftxui::Element drawAboutScreen() {
    return ftxui::vbox({
        drawLogo(),
        ftxui::separator(),
        ftxui::filler(),
        ftxui::text("A minimalist, terminal-based task manager made for absolute focus.") | ftxui::center | ftxui::bold,
        ftxui::text("This project is intended to help users manage and prioritise their tasks") | ftxui::center,
        ftxui::text("with zero distractions.") | ftxui::center,
        ftxui::text(""),
        ftxui::text("Designed for people who enjoy keyboard-driven, distraction-free tools.") | ftxui::center | ftxui::color(COL_YELLOW),
        ftxui::text(""),
        ftxui::text("I created this to make my own task tracking easier, as") | ftxui::center,
        ftxui::text("I spend a lot of time in the terminal and really enjoy") | ftxui::center,
        ftxui::text("TUI apps. I hope others find it useful too.") | ftxui::center,
        ftxui::text(""),
        ftxui::text("- Saptaparno Chakraborty") | ftxui::center | ftxui::bold | ftxui::color(COL_CYAN),
        ftxui::text("GitHub/GitLab username: schak04") | ftxui::center | ftxui::dim,
        ftxui::filler(),
        ftxui::separator(),
        ftxui::hbox({
            keyHint("Esc/?", "Return to Dashboard")
        }) | ftxui::center
    }) | ftxui::borderRounded;
}

ftxui::Element drawSettingsScreen() {
    return ftxui::vbox({
        ftxui::text("SETTINGS") | ftxui::bold | ftxui::center,
        ftxui::separator(),
        ftxui::filler(),
        ftxui::hbox({
            ftxui::text("Show task descriptions on dashboard: ") | ftxui::bold,
            ftxui::text(showTaskDescriptions ? "On" : "Off") | ftxui::color(COL_CYAN)
        }) | ftxui::center,
        ftxui::hbox({
            ftxui::text("Show completed tasks: ") | ftxui::bold,
            ftxui::text(showCompletedTasks ? "On" : "Off") | ftxui::color(COL_CYAN)
        }) | ftxui::center,
        ftxui::hbox({
            ftxui::text("Theme: ") | ftxui::bold,
            ftxui::text(lowContrastTheme ? "Low contrast" : "High contrast") | ftxui::color(COL_CYAN)
        }) | ftxui::center,
        ftxui::filler(),
        ftxui::separator(),
        ftxui::hbox({
            keyHint("d", "Toggle Descriptions"),
            keyHint("c", "Toggle Completed Tasks"),
            keyHint("t", "Toggle Theme"),
            keyHint("D", "Open Danger Zone"),
            keyHint("Esc/,", "Return to Dashboard")
        }) | ftxui::center
    }) | ftxui::borderRounded;
}

ftxui::Element drawDangerZoneScreen() {
    return ftxui::vbox({
        ftxui::text("DANGER ZONE") | ftxui::center | ftxui::dim,
        ftxui::separator(),
        ftxui::filler(),
        ftxui::text("Delete all tasks") | ftxui::center | ftxui::color(COL_RED),
        ftxui::filler(),
        ftxui::separator(),
        ftxui::hbox({
            keyHint("D", "Delete all tasks"),
            keyHint("Esc/,", "Return to Settings")
        }) | ftxui::center
    }) | ftxui::borderRounded;
}

ftxui::Element drawDeleteAllTasksPhraseScreen() {
    return ftxui::vbox({
        ftxui::text("CONFIRM DELETE ALL TASKS") | ftxui::center,
        ftxui::separator(),
        ftxui::filler(),
        ftxui::paragraph("Type this exact phrase and then press Enter, if you really want them all gone. If not, press Esc to go back:"),
        ftxui::paragraph(deleteAllTasksConfirmationPhrase) | ftxui::color(COL_YELLOW),
        ftxui::text(deleteAllTasksConfirmationInput) | ftxui::inverted,
        ftxui::filler(),
        ftxui::separator(),
        ftxui::hbox({
            keyHint("Enter", "Continue"),
            keyHint("Esc", "Cancel")
        }) | ftxui::center
    }) | ftxui::borderRounded;
}

ftxui::Element drawCompletedTasksScreen() {
    ftxui::Elements taskElements;
    const auto taskIndices = completedTaskIndices();

    if (taskIndices.empty()) {
        taskElements.push_back(ftxui::text("No completed tasks.") | ftxui::center | ftxui::dim);
    } else {
        for (int i : taskIndices) {
            const auto& task = cachedTasks[i];
            std::string taskNameAndDescription = " " + task.taskName;
            if (!task.taskDesc.empty()) {
                taskNameAndDescription += " (" + task.taskDesc + ")";
            }
            auto element = ftxui::hbox({
                ftxui::paragraph(taskNameAndDescription) | ftxui::bold | ftxui::flex,
                ftxui::filler(),
                ftxui::text(" " + task.date + " ") | ftxui::color(COL_CYAN),
                ftxui::text("[DONE]") | ftxui::color(COL_GREEN)
            });

            if (selectedCompletedTaskIndex == i) {
                element = element | ftxui::focus | ftxui::inverted;
            }

            taskElements.push_back(element | ftxui::borderRounded);
        }
    }

    return ftxui::vbox({
        ftxui::text("COMPLETED TASKS") | ftxui::bold | ftxui::center,
        ftxui::separator(),
        ftxui::vbox(std::move(taskElements)) | ftxui::vscroll_indicator | ftxui::frame | ftxui::flex,
        ftxui::separator(),
        ftxui::hbox({
            keyHint("c", "Mark Incomplete"),
            keyHint("j/k/Arrows", "Select Task"),
            keyHint("Esc/v", "Return to Dashboard")
        }) | ftxui::center
    }) | ftxui::borderRounded;
}

ftxui::Element makeTUI() {
    ftxui::Element screen;
    if (currentState == ScreenState::DASHBOARD) {
        screen = drawDashboard();
    } else if (currentState == ScreenState::ADD_TASK) {
        screen = drawTaskDetailsForm("ADD NEW TASK");
    } else if (currentState == ScreenState::EDIT_TASK) {
        screen = drawTaskDetailsForm("EDIT TASK");
    } else if (currentState == ScreenState::CONFIRM_DELETE) {
        screen = drawConfirmDelete();
    } else if (currentState == ScreenState::CONFIRM_DELETE_ALL_TASKS) {
        screen = drawConfirmDeleteAllTasks();
    } else if (currentState == ScreenState::DELETE_ALL_TASKS_PHRASE) {
        screen = drawDeleteAllTasksPhraseScreen();
    } else if (currentState == ScreenState::CALENDAR_PICKER) {
        screen = drawCalendarPicker();
    } else if (currentState == ScreenState::ABOUT) {
        screen = drawAboutScreen();
    } else if (currentState == ScreenState::SETTINGS) {
        screen = drawSettingsScreen();
    } else if (currentState == ScreenState::DANGER_ZONE) {
        screen = drawDangerZoneScreen();
    } else if (currentState == ScreenState::COMPLETED_TASKS) {
        screen = drawCompletedTasksScreen();
    } else {
        screen = ftxui::text("How'd you even get here?") | ftxui::center;
    }
    return screen | ftxui::color(COL_WHITE) | ftxui::bgcolor(COL_BACKGROUND);
}

