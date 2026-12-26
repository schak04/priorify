# Database Design

Priorify stores data in `data/tasks.db`, an SQLite database.

## Tables

### `tasks`

| Column        | Type    | Constraints / default      |
| ------------- | ------- | -------------------------- |
| `id`          | INTEGER | Primary key, autoincrement |
| `name`        | TEXT    | Not null                   |
| `description` | TEXT    |                            |
| `due_date`    | TEXT    |                            |
| `priority`    | INTEGER |                            |
| `completed`   | INTEGER |                            |
| `position`    | INTEGER | Not null, defaults to 0    |

### `settings`

| Column                 | Type    | Constraints / default     |
| ---------------------- | ------- | ------------------------- |
| `id`                   | INTEGER | Primary key, must equal 1 |
| `show_descriptions`    | INTEGER | Not null, defaults to 1   |
| `show_completed_tasks` | INTEGER | Not null, defaults to 1   |
| `low_contrast_theme`   | INTEGER | Not null, defaults to 0   |

The tables are independent and have no foreign key relationship.

Initialisation adds the task position column to older task tables and seeds positions from task IDs.
