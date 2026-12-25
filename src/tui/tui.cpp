#include <ftxui/component/component.hpp>
#include "tui.h"
#include "task_manager.h"
#include "tui_internal.h"

void runTUI() {
    refreshTasks();
    auto display = ftxui::Renderer(makeTUI);
    display = ftxui::CatchEvent(display, handleEvent);

    priorify.Loop(display);
}
