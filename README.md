# Notes

A fast, private, system-native desktop note-taking application built with **Qt 6 (C++20 + QML)**.

Notes is designed around three core ideas:
1. **Plain-Text Markdown Source of Truth** — Every note is stored as a clean, human-readable `.md` file inside your own local folder ("Vault"). No proprietary database lock-in, no cloud, and zero telemetry.
2. **WYSIWYG Block Editor** — Edit headings, rich inline text, lists, checklists, quotes, code blocks, editable tables, images, typographical Drop Caps, and inline Task Boards without raw Markdown clutter.
3. **Simple & Familiar** — Clean 3-pane desktop layout, native menu bar, floating formatting footbar, universal drag-and-drop, and optional local Git version history presented in plain language.

---

## Features

- **Native Qt 6 C++ & QML** — Fast startup, virtualized block canvas (`ListView`), and automatic Light/Dark system theme adaptation.
- **Plain-Text Markdown + Clean Extensions**:
  - YAML frontmatter for `title`, `tags`, `pinned`, `created`, and `updated`.
  - Standard CommonMark/GFM via `md4c` (including pipe tables, checklists, strikethrough, and `<u>` underline).
  - Readable fenced ` ```taskboard ` blocks and unobtrusive HTML directives (`<!-- dropcap -->`, `<!-- image: width=... align=... -->`).
- **Rich Interactive Blocks**:
  - **Drop Cap**: Custom C++ `QQuickPaintedItem` (`QTextLayout`) that wraps lines 1–3 beside a 3-line serif Drop Cap and flows full width underneath.
  - **Effortless Images**: Paste from clipboard (`Ctrl+V`), drag-and-drop from your file manager, or pick a file — stored in a hidden `<vault>/assets/` folder with SHA-256 deduplication, edge drag-resize handles, captions, and double-click lightbox. Also supports reading embedded Base64 images and exporting a note as self-contained Markdown.
  - **Task Board**: Horizontal Kanban columns with inline card creation, checkboxes, priority badges (`!high`/`!medium`/`!low`), `#tags`, due dates, and drag-and-drop card reordering.
  - **Editable Tables**: Add/remove rows and columns inline with full undo/redo.
- **Universal Drag-and-Drop**:
  - Drag blocks via the `⋮⋮` gutter handle (supports `Shift+Click` multi-block selection and edge auto-scrolling).
  - Drag checklist items straight into a Task Board or drag Task Board cards out onto the canvas.
  - Drop image or `.md` files from your OS file manager onto any slot.
  - Drag notes onto folders/tags and drag folders to re-nest hierarchies.
- **Folders, Nested Tags & Instant Search**:
  - Real nested directories on disk + nested `#parent/child` tags.
  - Local SQLite FTS5 cache (`<vault>/.notes/index.sqlite`) for instant full-text search and `Ctrl+K` Quick Switcher.
- **Optional Local Git Version History**:
  - Opt-in per vault in **Settings** (`Ctrl+,`). Automatically manages `.gitignore`, saves local snapshots, shows readable diffs, and supports one-click restore or save-as-copy.

---

## Requirements

- **Qt 6.5+** (tested with Qt 6.12.1): `Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `QuickLayouts`, `QuickDialogs2`, `QuickEffects`, `Sql`, `Concurrent`, `Widgets`, `Test`
- **CMake** >= 3.22 & **Ninja** (or Make)
- **C++20** compiler (`g++` or `clang++`)
- **md4c** (`pkg-config` module `md4c`)
- **SQLite3** (via Qt SQL driver)
- **git** CLI (optional, for Version History)

---

## Build & Run

```bash
cmake --preset debug
cmake --build --preset debug
./build/notes
```

### Run Automated Tests

```bash
ctest --preset debug
```

### Install Locally (Binary, `.desktop`, and SVG Icon)

```bash
cmake --preset release
cmake --build --preset release
cmake --install build-release --prefix ~/.local
```

---

## Keyboard Shortcuts

| Shortcut | Action |
|---|---|
| `Ctrl+N` | New note |
| `Ctrl+O` | Open Vault folder |
| `Ctrl+K` | Quick Switcher & command palette |
| `Ctrl+S` | Save immediately |
| `Ctrl+Shift+S` | Save Version History checkpoint |
| `Ctrl+Shift+M` | Toggle Raw Markdown source view |
| `Ctrl+\` / `F11` | Toggle Sidebar |
| `Ctrl+,` | Open Settings |
| `Ctrl+B` / `Ctrl+I` / `Ctrl+U` | Bold / Italic / Underline |
| `Ctrl+K` (with selection) | Insert/edit link |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo |
| `/` | Open block inserter menu |
| `Alt+Up` / `Alt+Down` | Move active block up / down |
