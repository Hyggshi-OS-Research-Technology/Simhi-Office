# Simhi Office

Simhi Office is an **offline-first** desktop office suite platform written in C++23 and Qt 6, with a focus on Debian/Linux. No account or Internet connection is required to use it. This repository is licensed under the MIT License.

## Status: Foundation MVP 0.1

This is **not yet** a complete office suite and is not yet fully compatible with Microsoft Office. Currently included apps:

- **Office Hub:** create documents, open files, and track up to 10 recent documents (paths stored locally via `QSettings`).
- **Simhi Word:** interface modeled after the familiar Microsoft Word layout: blue title bar with Quick Access (Save, Undo, Redo) and a "Tell me what you want to do…" box (Alt+Q, search and run commands by name); ribbon with a File tab (opens the file menu) and 7 tabs—Home, Insert, Layout, References, Mailings, Review, View—each organized into labeled groups with large/small buttons and dropdown menus (color pickers, table size grid, style gallery); a contextual "Table Layout" tab that appears only when the cursor is inside a table; fixed top ruler; true paginated editor view like Word's Print Layout mode (each page separated by a gray gap, top/bottom margins applied per page, page breaks respected, headers/footers and page numbers rendered directly on each page); frameless window with a custom title bar (drag to move, double-click to maximize, resize at edges); dark mode covering the entire ribbon, icons, menus, and dialogs; click an image to show the "Picture Format" tab: rotate left/right/custom angle, flip horizontal/vertical, resize, reset size, fit to width, crop, grayscale, invert colors, delete, and drag the four corner handles to scale; status bar with "Page N / M" based on cursor position, word count, language, and a 50–200% zoom slider (true visual zoom without altering pagination). On-screen pagination and PDF/print export share the same text engine but measure at different resolutions, so very long documents may differ by 1 page.
  - *Formatting:* font, size, color, bold/italic/underline/strikethrough, superscript/subscript, highlight, change case (preserving formatting), clear formatting, format painter, alignment, lists, indentation, line spacing, paragraph spacing; style gallery: Normal, Heading 1–3, Title, Subtitle, Quote.
  - *Insert:* tables (add/delete rows & columns, merge/split cells, header row), images, links, page break, horizontal rule, date, symbols.
  - *Layout:* paper size (A3/A4/A5/Letter/Legal), orientation, margins (with presets), headers/footers, page numbering—saved inside `.simhiword` files and used for PDF/print export.
  - *References:* table of contents (page numbers computed using the exact PDF paginator, updatable), auto-numbered figure/table captions, navigation pane by heading.
  - *Mailings:* mail merge from CSV using `{{Field Name}}` placeholders, one page per record.
  - *Review:* find/replace (case-sensitive, whole word, regular expressions), statistics (pages, words, characters, paragraphs, sentences, reading time), word count goal, selection word count.
  - *View:* zoom, dark mode, formatting marks, read mode, focus mode (F11/Esc).
  - *File:* open/save `.simhiword`, TXT, Markdown, HTML (UTF-8); export PDF, HTML (with embedded images), Markdown, ODT; print; create from templates (Report, Letter, Resume, Meeting Minutes). Saving as TXT/Markdown strips formatting and displays a warning.
- **Simhi Excel:** cell editing and UTF-8 CSV open/save, supporting commas, quotes, and newlines inside fields. Cell data is plain text with **no formula evaluation**. New sheets default to 100 rows × 26 columns; imported files are capped at 1,000 rows × 256 columns. CSV does not store formatting.
- **Simhi PowerPoint:** multi-slide text outline editor with add/delete slide support and `.simhislides` (JSON) saving. No layouts, slideshow mode, or graphical objects yet.
- Prompts before closing or overwriting a document with unsaved changes; writes files using `QSaveFile` to avoid corrupting existing files if a write fails.

**Not yet supported: DOCX, XLSX, PPTX, ODF, SQLite, charts, animations, autosave, or recovery.** Do not rename internal file extensions to Office formats. OOXML compatibility and round-trip fidelity are major goals, but require dedicated engines, test suites, and library decisions before compatibility can be claimed.

## Build on Debian 12+

Requires a C++23-capable compiler, CMake ≥ 3.21, Ninja, and Qt ≥ 6.4 (Core, Gui, Widgets, PrintSupport, and Test). Example:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev dpkg-dev file
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/simhi-office
```

Disable tests if Qt Test is not needed: `-DBUILD_TESTING=OFF`. Build a DEB package on Debian with `cmake --build build --target package`; CPack uses `dpkg-shlibdeps` to determine runtime dependencies. Install the generated package with `sudo apt install ./build/simhi-office-*.deb`. The GitHub Actions workflow also builds and tests inside a Debian 12 container and uploads the DEB package to the run artifacts. Be sure to test the package on the target system before releasing.

## AppImage (Linux x86_64)

GitHub Actions builds an AppImage in a Debian 12 container and uploads the `simhi-office-appimage-x86_64` artifact. Download and extract the artifact, then run:

```sh
chmod +x Simhi-Office-x86_64.AppImage
./Simhi-Office-x86_64.AppImage
```

This build targets Linux x86_64 systems with glibc from Debian 12 or newer; older distributions are not guaranteed to work. Some systems require FUSE 2 to run AppImages; if FUSE is unavailable, run with `./Simhi-Office-x86_64.AppImage --appimage-extract-and-run`. The package is built with linuxdeploy and the Qt plugin downloaded from GitHub; no network access is needed to run the app.

## Project Structure

- `Core/`: shared CSV and file I/O utilities.
- `Shared/`: editor window base, document lifecycle, and safe saving.
- `OfficeHub/`: launcher and recent documents list.
- `SimhiWord/`, `SimhiExcel/`, `SimhiPowerPoint/`: the editors.
- `Resources/`: desktop entry and application icon.
- `Tests/`: core tests; `CMakeLists.txt` configures the build, tests, and DEB packaging.

## Roadmap

1. Finalize the shared document model, SQLite metadata storage, and malformed-file handling tests.
2. Integrate ZIP/XML libraries and build OOXML readers/writers with compatibility and round-trip tests; do not claim full preservation of layouts, fonts, formulas, charts, or effects until verified.
3. Expand Word (tables/images), spreadsheet (formulas/charts), presentation (layouts/objects), and then ODF support.
4. Add autosave/recovery, templates, settings/themes, and Debian packaging tests. Cloud/AI features remain optional with no network requirement.

Simhi Word references the feature scope of [WordCraft](https://github.com/storytold/wordcraft), without using any WordCraft source code; the two projects use different engines and file formats. This is not a complete clone: DOCX, track changes, comments, footnotes, multi-column layouts, text wrapping around images, spelling/grammar checking, macros, and line-exact Word-compatible pagination are not yet implemented (pagination uses Qt's text engine: no widow/orphan control, keep-with-next, or tables splitting across pages). The table of contents is a snapshot at insertion time (use "Update Table of Contents" after editing). Headers/footers are a single shared line of text across all pages (configured via the Insert tab rather than edited directly on the page). Dark mode only changes the editor canvas background; text with explicit colors retains its color. Internal HTML uses the subset supported by Qt and does not guarantee full preservation of all rich text pasted from other applications. Images are embedded inside `.simhiword` files, limited to 40 million pixels per image and 100 MB per document. Version 1 `.simhiword` files remain readable; version 2 files cannot be opened in older builds of Simhi Office. Page setup is stored under the optional `page` key and ignored by older versions. Internal file formats are still experimental and long-term stability is not yet guaranteed. Please keep backups of important documents.
