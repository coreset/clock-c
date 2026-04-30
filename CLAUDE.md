# CLAUDE.md

This file provides guidance to Claude Code when working in this repository.

## Project Overview

`clock-c` is a GTK-based C application. All contributions must follow the project folder structure defined below. When adding new files, place them in the directory that matches their role; do not introduce parallel structures or top-level files outside this layout without explicit instruction.

## Required Folder Structure

Follow this structure exactly. Header (`.h`) files live next to their corresponding `.c` files unless otherwise noted.

```
clock-c/
├── src/
│   ├── main.c                      # Application entry point
│   ├── app/
│   │   ├── application.c           # GtkApplication setup
│   │   ├── application.h
│   │   ├── config.c                # App configuration
│   │   └── config.h
│   ├── ui/
│   │   ├── windows/
│   │   │   ├── main_window.c       # Main application window
│   │   │   ├── main_window.h
│   │   │   ├── settings_window.c
│   │   │   └── settings_window.h
│   │   ├── widgets/
│   │   │   ├── custom_button.c     # Custom widgets
│   │   │   ├── custom_button.h
│   │   │   ├── list_item.c
│   │   │   └── list_item.h
│   │   └── dialogs/
│   │       ├── error_dialog.c
│   │       ├── error_dialog.h
│   │       ├── confirm_dialog.c
│   │       └── confirm_dialog.h
│   ├── models/
│   │   ├── user.c                  # Data models
│   │   ├── user.h
│   │   ├── post.c
│   │   ├── post.h
│   │   ├── base_model.c            # Common model functionality
│   │   └── base_model.h
│   ├── controllers/
│   │   ├── user_controller.c       # Business logic
│   │   ├── user_controller.h
│   │   ├── post_controller.c
│   │   └── post_controller.h
│   ├── services/
│   │   ├── api/
│   │   │   ├── api_client.c        # HTTP client wrapper
│   │   │   ├── api_client.h
│   │   │   ├── api_service.c       # API endpoints
│   │   │   ├── api_service.h
│   │   │   ├── auth_service.c      # Authentication
│   │   │   └── auth_service.h
│   │   └── database/
│   │       ├── db_manager.c        # Database connection
│   │       ├── db_manager.h
│   │       ├── migrations.c        # DB migrations
│   │       ├── migrations.h
│   │       └── repositories/
│   │           ├── user_repo.c     # Database queries
│   │           ├── user_repo.h
│   │           ├── post_repo.c
│   │           └── post_repo.h
│   ├── utils/
│   │   ├── logger.c                # Logging utility
│   │   ├── logger.h
│   │   ├── json_parser.c           # JSON handling
│   │   ├── json_parser.h
│   │   ├── string_utils.c
│   │   ├── string_utils.h
│   │   ├── error_handler.c
│   │   └── error_handler.h
│   └── core/
│       ├── async_task.c            # Async operations handler
│       ├── async_task.h
│       ├── event_bus.c             # Event system
│       ├── event_bus.h
│       ├── state_manager.c         # Application state
│       └── state_manager.h
├── resources/
│   ├── ui/
│   │   ├── main_window.ui          # Glade/XML UI definitions
│   │   ├── settings_window.ui
│   │   └── menu.ui
│   ├── css/
│   │   └── style.css               # GTK CSS styling
│   ├── icons/
│   │   ├── app-icon.svg
│   │   └── ...
│   └── gresource.xml               # GResource bundle definition
├── include/
│   └── common.h                    # Common headers/defines
├── tests/
│   ├── test_api.c
│   ├── test_database.c
│   ├── test_models.c
│   └── test_utils.c
├── build/                          # Build output (gitignored)
├── data/
│   ├── my-gtk-app.desktop          # Desktop entry file
│   ├── my-gtk-app.appdata.xml      # AppStream metadata
│   └── my-gtk-app.gschema.xml      # GSettings schema
├── docs/
│   ├── API.md
│   └── ARCHITECTURE.md
├── scripts/
│   ├── build.sh
│   └── install.sh
├── meson.build                     # Meson build file
├── meson_options.txt
├── CMakeLists.txt                  # Or CMake (alternative)
├── README.md
├── LICENSE
└── .gitignore
```

## Directory Responsibilities

- `src/main.c` — application entry point only; keep it thin and delegate to `src/app/`.
- `src/app/` — `GtkApplication` lifecycle and app-wide configuration.
- `src/ui/` — all GTK view code, split into `windows/`, `widgets/`, and `dialogs/`. UI logic only; no business rules.
- `src/models/` — plain data structures and model helpers. `base_model.{c,h}` holds shared model functionality.
- `src/controllers/` — business logic that mediates between models, services, and UI. Controllers must not call GTK widgets directly beyond what the UI layer exposes.
- `src/services/api/` — HTTP client, API endpoints, and auth.
- `src/services/database/` — DB connection, migrations, and `repositories/` for query code. All SQL belongs in repositories.
- `src/utils/` — leaf utilities (logging, JSON, strings, error handling). Must not depend on `ui/`, `controllers/`, or `services/`.
- `src/core/` — cross-cutting infrastructure: async tasks, event bus, state manager.
- `resources/` — non-code assets bundled via `gresource.xml`.
- `include/common.h` — shared macros, typedefs, and project-wide defines.
- `tests/` — one `test_*.c` file per major area; mirror the source layout when adding new tests.
- `data/` — desktop integration files (`.desktop`, AppStream, GSettings schema).
- `docs/` — `API.md` and `ARCHITECTURE.md`; add new docs here.
- `scripts/` — shell helpers (`build.sh`, `install.sh`).
- `build/` — build output, gitignored. Never commit.

## Rules for Adding Files

1. Pair every `.c` with its `.h` in the same directory.
2. New UI elements go under `src/ui/{windows,widgets,dialogs}/` based on type.
3. New data entities: add a model in `src/models/`, a controller in `src/controllers/`, and a repository in `src/services/database/repositories/` if persisted.
4. New external integrations go under `src/services/api/`.
5. Generic helpers go in `src/utils/`; cross-cutting infrastructure goes in `src/core/`.
6. Register new bundled resources in `resources/gresource.xml`.
7. Update `meson.build` (and `CMakeLists.txt` if used) when adding source files.
8. Add a corresponding `tests/test_*.c` for new modules.

