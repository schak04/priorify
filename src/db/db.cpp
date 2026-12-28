#include "db.h"
#include "settings.h"
#include <algorithm>
#include <iostream>
#include <filesystem>

sqlite3* db = nullptr;

bool initDB() {
    std::filesystem::create_directories("data");

    int rc = sqlite3_open("data/tasks.db", &db);
    if (rc) {
        std::cerr << "Can't open database: " << sqlite3_errmsg(db) << std::endl;
        return false;
    }

    const char* createTableSQL = R"(
        CREATE TABLE IF NOT EXISTS tasks (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            description TEXT,
            due_date TEXT,
            priority INTEGER,
            completed INTEGER,
            position INTEGER NOT NULL DEFAULT 0
        );
    )";

    char* errMsg = nullptr;
    rc = sqlite3_exec(db, createTableSQL, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }

    const char* createSettingsTableSQL = R"(
        CREATE TABLE IF NOT EXISTS settings (
            id INTEGER PRIMARY KEY CHECK (id = 1),
            show_descriptions INTEGER NOT NULL DEFAULT 1,
            show_completed_tasks INTEGER NOT NULL DEFAULT 0,
            low_contrast_theme INTEGER NOT NULL DEFAULT 0
        );
    )";
    errMsg = nullptr;
    rc = sqlite3_exec(db, createSettingsTableSQL, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }

    errMsg = nullptr;
    rc = sqlite3_exec(db, "INSERT OR IGNORE INTO settings (id) VALUES (1);", nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }

    // migrate older databases that lack the position column (for same-priority reordering)
    bool hasPositionColumn = false;
    sqlite3_stmt* stmt;
    rc = sqlite3_prepare_v2(db, "PRAGMA table_info(tasks);", -1, &stmt, nullptr);
    if (rc == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char* colName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            if (colName && std::string(colName) == "position") {
                hasPositionColumn = true;
                break;
            }
        }
        sqlite3_finalize(stmt);
    }
    if (!hasPositionColumn) {
        rc = sqlite3_exec(db, "ALTER TABLE tasks ADD COLUMN position INTEGER NOT NULL DEFAULT 0;", nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << errMsg << std::endl;
            sqlite3_free(errMsg);
            return false;
        }
        // seed positions by insert order so existing tasks keep their current visible order
        rc = sqlite3_exec(db, "UPDATE tasks SET position = id;", nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << errMsg << std::endl;
            sqlite3_free(errMsg);
            return false;
        }
    }

    return true;
}

bool addTaskToDB(const Task& t) {
    const char* sql = "INSERT INTO tasks (name, description, due_date, priority, completed, position) VALUES (?, ?, ?, ?, ?, (SELECT COALESCE(MAX(position), -1) + 1 FROM tasks WHERE priority = ?));";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db) << std::endl;
        return false;
    }
    sqlite3_bind_text(stmt, 1, t.taskName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, t.taskDesc.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, t.date.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, t.priority);
    sqlite3_bind_int(stmt, 5, t.completed ? 1 : 0);
    sqlite3_bind_int(stmt, 6, t.priority);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Failed to insert task: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return false;
    }
    sqlite3_finalize(stmt);
    return true;
}

std::vector<Task> getAllTasksFromDB() {
    std::vector<Task> tasks;
    const char* sql = "SELECT id, name, description, due_date, priority, completed, position FROM tasks ORDER BY priority ASC, position ASC;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to fetch tasks: " << sqlite3_errmsg(db) << std::endl;
        return tasks;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Task t;
        t.id = sqlite3_column_int(stmt, 0);
        t.taskName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        t.taskDesc = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        t.date = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        t.priority = sqlite3_column_int(stmt, 4);
        t.completed = sqlite3_column_int(stmt, 5);
        t.position = sqlite3_column_int(stmt, 6);
        tasks.push_back(t);
    }
    sqlite3_finalize(stmt);
    return tasks;
}

bool updateTaskInDB(const Task& original, const Task& updated) {
    const char* sql = R"(
        UPDATE tasks
        SET name = ?, description = ?, due_date = ?,
            position = CASE WHEN priority != ? THEN
                                 (SELECT COALESCE(MAX(position), -1) + 1
                                  FROM tasks
                                  WHERE priority = ? AND id != ?)
                            ELSE position
                       END,
            priority = ?, completed = ?
        WHERE id = ?
    )";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare update statement: " << sqlite3_errmsg(db) << std::endl;
        return false;
    }
    sqlite3_bind_text(stmt, 1, updated.taskName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, updated.taskDesc.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, updated.date.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, updated.priority);
    sqlite3_bind_int(stmt, 5, updated.priority);
    sqlite3_bind_int(stmt, 6, original.id);
    sqlite3_bind_int(stmt, 7, updated.priority);
    sqlite3_bind_int(stmt, 8, updated.completed);
    sqlite3_bind_int(stmt, 9, original.id);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Failed to update task in database: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return false;
    }
    sqlite3_finalize(stmt);
    return true;
}

bool toggleCompletionStatusInDB(const Task& t) {
    const char* sql = "UPDATE tasks SET completed = NOT completed WHERE name = ? AND description = ? AND due_date = ? AND priority = ?;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare update statement: " << sqlite3_errmsg(db) << std::endl;
        return false;
    }
    sqlite3_bind_text(stmt, 1, t.taskName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, t.taskDesc.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, t.date.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, t.priority);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Failed to update task: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return false;
    }
    sqlite3_finalize(stmt);
    return true;
}

bool swapTaskPositionsInDB(const Task& a, const Task& b) {
    char* errMsg = nullptr;
    if (sqlite3_exec(db, "BEGIN IMMEDIATE;", nullptr, nullptr, &errMsg) != SQLITE_OK) {
        std::cerr << "Failed to begin transaction: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }

    std::vector<int> taskIds;
    const char* selectSQL = "SELECT id FROM tasks WHERE priority = ? ORDER BY position ASC, id ASC;";
    sqlite3_stmt* selectStmt;
    if (sqlite3_prepare_v2(db, selectSQL, -1, &selectStmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare position lookup: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }
    sqlite3_bind_int(selectStmt, 1, a.priority);
    int rc;
    while ((rc = sqlite3_step(selectStmt)) == SQLITE_ROW) {
        taskIds.push_back(sqlite3_column_int(selectStmt, 0));
    }
    sqlite3_finalize(selectStmt);
    if (rc != SQLITE_DONE) {
        std::cerr << "Failed to read task positions: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }

    auto aPosition = std::find(taskIds.begin(), taskIds.end(), a.id);
    auto bPosition = std::find(taskIds.begin(), taskIds.end(), b.id);
    if (a.priority != b.priority || aPosition == taskIds.end() || bPosition == taskIds.end()) {
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }
    std::iter_swap(aPosition, bPosition);

    const char* updateSQL = "UPDATE tasks SET position = ? WHERE id = ?;";
    sqlite3_stmt* updateStmt;
    if (sqlite3_prepare_v2(db, updateSQL, -1, &updateStmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare position update: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }

    bool success = true;
    for (int i = 0; i < taskIds.size(); i++) {
        sqlite3_bind_int(updateStmt, 1, i);
        sqlite3_bind_int(updateStmt, 2, taskIds[i]);
        if (sqlite3_step(updateStmt) != SQLITE_DONE) {
            std::cerr << "Failed to update task position: " << sqlite3_errmsg(db) << std::endl;
            success = false;
            break;
        }
        sqlite3_reset(updateStmt);
    }
    sqlite3_finalize(updateStmt);

    if (sqlite3_exec(db, success ? "COMMIT;" : "ROLLBACK;", nullptr, nullptr, &errMsg) != SQLITE_OK) {
        std::cerr << "Failed to finish position update: " << errMsg << std::endl;
        success = false;
    }
    if (errMsg) sqlite3_free(errMsg);
    return success;
}

bool deleteTaskFromDB(const Task& t) {
    const char* sql = "DELETE FROM tasks WHERE name = ? AND description = ? AND due_date = ? AND priority = ? AND completed = ?";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare delete statement: " << sqlite3_errmsg(db) << std::endl;
        return false;
    }
    sqlite3_bind_text(stmt, 1, t.taskName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, t.taskDesc.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, t.date.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, t.priority);
    sqlite3_bind_int(stmt, 5, t.completed ? 1 : 0);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Failed to delete task: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return false;
    }
    sqlite3_finalize(stmt);
    return true;
}

bool deleteAllTasksFromDB() {
    const char* sql = "DELETE FROM tasks;";
    char* errMsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errMsg) != SQLITE_OK) {
        std::cerr << "Failed to clear tasks from database: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}

Settings loadSettings() {
    Settings settings;
    const char* sql = "SELECT show_descriptions, show_completed_tasks, low_contrast_theme FROM settings WHERE id = 1;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to load settings: " << sqlite3_errmsg(db) << std::endl;
        return settings;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        settings.showDescriptions = sqlite3_column_int(stmt, 0) != 0;
        settings.showCompletedTasks = sqlite3_column_int(stmt, 1) != 0;
        settings.lowContrastTheme = sqlite3_column_int(stmt, 2) != 0;
    }
    sqlite3_finalize(stmt);
    return settings;
}

void saveSettings(const Settings& settings) {
    const char* sql = R"(
        UPDATE settings
        SET show_descriptions = ?, show_completed_tasks = ?, low_contrast_theme = ?
        WHERE id = 1;
    )";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare settings update: " << sqlite3_errmsg(db) << std::endl;
        return;
    }
    sqlite3_bind_int(stmt, 1, settings.showDescriptions ? 1 : 0);
    sqlite3_bind_int(stmt, 2, settings.showCompletedTasks ? 1 : 0);
    sqlite3_bind_int(stmt, 3, settings.lowContrastTheme ? 1 : 0);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Failed to save settings: " << sqlite3_errmsg(db) << std::endl;
    }
    sqlite3_finalize(stmt);
}

void closeDB() {
    if (db) {
        sqlite3_close(db);
    }
}
