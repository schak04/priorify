#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include <vector>
#include "task.h"
#include "db.h"

class TaskManager {
public:
    void addTask(const Task& task);
    void updateTask(const Task& og, const Task& edited);
    void toggleCompletionStatus(const Task& t);
    void swapTaskPositions(const Task& a, const Task& b);
    void removeTask(const Task& t);
    void deleteAllTasks();
    std::vector<Task> getTasks();
};

#endif
