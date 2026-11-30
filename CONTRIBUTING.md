# Contributing to Novelist

Bug reports, fixes, and ideas are welcome. This page covers how to build the project, how the code is organized, and what a good pull request looks like.

## Reporting a bug

Open an issue and fill in the template. The most useful details are the Novelist version (Help, About Novelist), your operating system (on Linux the distribution and whether the session runs X11 or Wayland, on Windows the Windows version), and the steps that trigger the problem. For export problems, say which format and which program opened the file.

If a bug loses or changes text, stop writing in that project and copy its folder first. A project is an ordinary folder of files, so a copy is a complete backup.

## Building and testing

Install the build requirements for your distribution (see Installation in the [README](README.md), or run `scripts/install-deps.sh --with-tests`), then:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

All suites must pass before a pull request is merged. The suites run on Qt's offscreen platform, so they need no display. The drag and drop test needs Xvfb and xdotool, and CMake leaves it out when either is missing, and on Windows. The GitHub Actions workflows run the same commands.

On Windows, the build uses Visual Studio 2022 and Qt for MSVC. The README section "Building for Windows" lists the commands, and `.github/workflows/windows.yml` runs them. Write code that works on both systems: build paths with `QDir` and `QFileInfo`, keep file names to letters, digits, and the characters Windows allows, and put anything specific to one system behind `Q_OS_WIN` or CMake's `WIN32`. The Windows spell checker is in `src/spellbackend_windows.cpp`.

## Code layout

The source layout table in the README lists what each file does. In short:

- `src/project.*`, `src/markdownio.*`, `src/search.*`, `src/diff.*`, and `src/exporter.*` have no dependency on the main window and carry most of the logic. Test them in `tests/test_core.cpp`, `test_search.cpp`, and `test_diff.cpp`.
- `src/mainwindow.*` ties the panels together. Test behavior that spans panels in `tests/test_gui.cpp`, which drives the real window and its dialogs.
- Everything except `main()` is in the static library `novelist_core`, so tests link against the same code as the program.

## Guidelines

- Add a test with every fix or feature. A fix without a test that fails on the old code is easy to undo by accident.
- Keep a project folder readable. Do not add hidden state to scene files, and never rewrite a file that did not change.
- Write user-visible text with `tr()`.
- Comment on the reason for a piece of code when the reason is not obvious. Delete a comment that restates the next line.
- Start new source files with the two-line header used in the existing files (`SPDX-License-Identifier: GPL-3.0-or-later` and the copyright line).
- Match the surrounding style: four spaces, braces on their own line for functions and on the same line for control flow, and Qt naming.

## License

By submitting a contribution you agree to license it under the GNU General Public License, version 3 or (at your option) any later version, the same license as the rest of the project.
