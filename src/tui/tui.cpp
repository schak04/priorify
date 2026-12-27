#include <ftxui/component/component.hpp>
#include "settings.h"
#include "tui.h"
#include "task_manager.h"
#include "tui_internal.h"

void runTUI() {
    const Settings settings = loadSettings();
    showTaskDescriptions = settings.showDescriptions;
    showCompletedTasks = settings.showCompletedTasks;
    if (settings.lowContrastTheme) {
        toggleTheme();
    }
    refreshTasks();
    keepSelectedTaskVisible();
    auto display = ftxui::Renderer(makeTUI);
    display = ftxui::CatchEvent(display, handleEvent);

    priorify.Loop(display);
}
