# Novelist

[![CI](https://github.com/FrostclawPlays/novelist/actions/workflows/ci.yml/badge.svg)](https://github.com/FrostclawPlays/novelist/actions/workflows/ci.yml)
[![Windows](https://github.com/FrostclawPlays/novelist/actions/workflows/windows.yml/badge.svg)](https://github.com/FrostclawPlays/novelist/actions/workflows/windows.yml)
[![License: GPL v3 or later](https://img.shields.io/badge/license-GPL--3.0--or--later-blue.svg)](LICENSE)
![Qt 6.4+](https://img.shields.io/badge/Qt-6.4%2B-41cd52.svg)
![Platform: Linux and Windows](https://img.shields.io/badge/platform-Linux%20%7C%20Windows-lightgrey.svg)

A native application for writing novels on Linux and Windows, built with Qt 6 and C++17. Novelist keeps a book as a folder of plain Markdown files and gives you a manuscript tree of chapters and scenes, a codex for characters and places, find and replace, spell checking, scene snapshots, and export to EPUB, PDF, DOCX, ODT, HTML, and Markdown.

![The Novelist main window with the manuscript tree, the editor, and the codex](docs/screenshots/main-window.png)

*The screenshots in this document show a sample project in Qt's Fusion style. The application follows the style and colors of your desktop.*

## Contents

- [Why Novelist](#why-novelist)
- [Features](#features)
- [Installation](#installation)
  - [Windows](#windows)
  - [Linux quick start](#linux-quick-start)
  - [Requirements](#requirements)
  - [Supported distributions](#supported-distributions)
  - [Debian, Ubuntu, Linux Mint, and Pop!_OS](#debian-ubuntu-linux-mint-and-pop_os)
  - [Fedora](#fedora)
  - [Arch Linux, Manjaro, and EndeavourOS](#arch-linux-manjaro-and-endeavouros)
  - [openSUSE](#opensuse)
  - [Alpine, Void, Gentoo, NixOS, and others](#alpine-void-gentoo-nixos-and-others)
  - [Building](#building)
  - [Installing and uninstalling](#installing-and-uninstalling)
  - [Dictionaries and languages](#dictionaries-and-languages)
  - [Packaging notes](#packaging-notes)
  - [Troubleshooting](#troubleshooting)
- [Building for Windows](#building-for-windows)
- [Tests](#tests)
- [Using Novelist](#using-novelist)
  - [Find and replace](#find-and-replace)
  - [Spell checking](#spell-checking)
  - [Snapshots](#snapshots)
  - [Export formatting](#export-formatting)
  - [Project format](#project-format)
  - [Markdown handling](#markdown-handling)
- [Source layout](#source-layout)
- [Contributing](#contributing)
- [Status and limits](#status-and-limits)
- [License](#license)

## Why Novelist

A novel is a long document with a structure: parts, chapters, scenes, and the notes that keep them consistent. General word processors handle the text and leave the structure to you. Novelist treats the scene as the unit of writing and builds the rest around it.

- **Your manuscript is a folder of text files.** Each scene is one Markdown file, and one small JSON file records the titles and the order. The files open in any editor, work with git and ordinary backups, and stay readable if Novelist is ever unavailable. There is no database and no proprietary container.
- **Everything stays on your computer.** The program has no account, no cloud sync, no telemetry, and no update check. It uses no network code at all.
- **It is a native desktop program.** It is written in C++ with Qt Widgets, follows the desktop theme, and runs on Linux (X11 and Wayland) and on Windows 10 and 11.
- **Exports share one book style.** EPUB, PDF, DOCX, ODT, and HTML are generated from the same typography settings, so a chapter looks like the same book in each format.
- **Revision tools sit next to the text.** Snapshots keep earlier versions of a scene and show the word-level difference from the current text. A manuscript-wide Replace All takes a snapshot of every scene it changes.

Novelist is a writing tool and does not set type for print. It has no collaboration, cloud sync, writing goals, or cover image for EPUB (see [Status and limits](#status-and-limits)).

## Features

### Writing

- A distraction-free editor with a centered text column, bold and italic, a font and size of your choice, and typewriter scrolling that keeps the current line in the middle of the window.
- Focus mode (F11) hides everything except the text. Esc leaves it.
- Autosave runs five seconds after a change.

### Organizing

- The manuscript is a tree of chapters and scenes. Reorder items by dragging them or with Alt+Up and Alt+Down.
- Each scene and chapter shows its word count, and the status bar shows the total.
- A scene can carry a synopsis, which appears as a tooltip in the tree.
- The codex holds entries for characters, places, and notes, each with a name and a free-form description.
- Deleting a scene, chapter, or codex entry moves its files into the project's `.trash` folder.

### Revising

Find and replace works in the open scene or across the whole manuscript, with options for case, whole words, and regular expressions. A results list shows every match with its context.

![Find All in the manuscript, with the results listed at the bottom](docs/screenshots/find.png)

Spell checking underlines unknown words as you type. It offers suggestions, keeps a dictionary of names and invented words for each project, and uses a dictionary chosen from the project's language.

![Misspelled words underlined in the editor](docs/screenshots/spelling.png)

Snapshots keep a copy of a scene. Compare shows what was removed and added since the snapshot, and Restore brings the old text back as a single undoable edit.

![The Snapshots panel next to the editor](docs/screenshots/snapshots.png)

![The comparison window with removed text struck through and added text underlined](docs/screenshots/compare.png)

### Exporting

File, Export Manuscript (Ctrl+E) writes EPUB, PDF, DOCX, ODT, HTML, or Markdown. All formats share one book style: a serif face with 1.5 line spacing, indented paragraphs, a title page, each chapter on a new page, and `* * *` for scene breaks. The PDF and DOCX files have page numbers. See [Export formatting](#export-formatting) for the details and the limits of each format.

## Installation

On Windows, download the installer. On Linux, Novelist is built from source. The Linux build needs Qt 6.4 or newer, CMake, and a C++17 compiler. Spell checking additionally uses Enchant and a dictionary, and both are optional.

### Windows

Novelist runs on 64-bit Windows 10 (version 1809 or later) and Windows 11.

1. Open the [Releases page](https://github.com/FrostclawPlays/novelist/releases) and download `Novelist-<version>-windows-x64-setup.exe`. If the release has no Windows files yet, use the [build workflow](#building-for-windows) to produce them.
2. Run the installer. It installs for your user account without administrator rights. The first page of the wizard offers an installation for all users, which asks for administrator rights.
3. Start Novelist from the Start menu. The installer can also add a desktop shortcut.

Windows SmartScreen may show "Windows protected your PC" because the installer is not code-signed. Choose More info, then Run anyway. To check the download first, compare its SHA-256 hash with `SHA256SUMS.txt` from the same release (`Get-FileHash <file>` in PowerShell).

Instead of the installer, `Novelist-<version>-windows-x64.zip` holds the same program. Unpack it anywhere and run `novelist.exe`. The zip needs no installation, and the settings still go to the registry of your user account, as with the installed program.

To uninstall, use Settings, Apps, Installed apps, or the uninstaller in the install folder. Project folders and the settings (the registry key `HKEY_CURRENT_USER\Software\Novelist`) stay in place.

Spell checking on Windows uses the spell checker of Windows, so no dictionaries are installed with Novelist. Windows offers the languages that are added under Settings, Time & language, Language & region. Tools, Spelling Language lists them. Add the language of your book there if it is missing.

Project folders are named after the title, with letters and digits only. A title such as "Con" or "Nul" becomes `novel-con` or `novel-nul`, because Windows reserves those names. Projects move between Linux and Windows unchanged.

### Linux quick start

On Debian, Ubuntu, Fedora, Arch, openSUSE, Alpine, and Void, a script installs the build requirements with the package manager of the running system:

```
git clone https://github.com/FrostclawPlays/novelist.git
cd novelist
./scripts/install-deps.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
sudo cmake --install build
novelist
```

If you do not have git, download the source archive from the GitHub page (Code, Download ZIP), unpack it, and start at the second line.

The script reads `/etc/os-release`, shows the commands it is about to run, and asks for confirmation. It accepts these options:

| Option | Effect |
| --- | --- |
| `--print` | Show the commands without running them |
| `--yes` | Skip the confirmation prompts |
| `--with-tests` | Also install Xvfb and xdotool for the drag and drop test (Debian family, Fedora, Arch, openSUSE) |
| `--no-spell` | Skip Enchant and the dictionary |
| `--no-dictionary` | Install Enchant without a dictionary |
| `--dictionary NAME` | Install this dictionary package instead of the English one |

After it has installed the packages, the script checks that the Qt and CMake versions are recent enough. The sections below list the same commands for each distribution if you prefer to run them yourself. If your distribution is not listed, use the [requirements table](#requirements).

### Requirements

| Component | Minimum | Purpose | pkg-config or CMake name |
| --- | --- | --- | --- |
| Qt 6 Widgets, with development files | 6.4 | The user interface (required) | `Qt6Widgets` |
| CMake | 3.21 | Build system (required) | |
| C++17 compiler and `make` | GCC or Clang with C++17 | Build (required) | |
| Qt 6 Test | 6.4 | The test suites (optional) | `Qt6Test` |
| Enchant 2, with development files | 2.0 | Spell checking (optional) | `enchant-2` |
| pkg-config | any | Finds Enchant (needed only with Enchant) | |
| A dictionary Enchant can use, such as Hunspell's | | Spell checking at run time | |
| Xvfb and xdotool | | The drag and drop test (optional) | |
| Ninja | any | A faster build tool (optional, add `-G Ninja`) | |

Qt 6.4 is the oldest version in the test matrix. The project has been built with Qt 6.4.2 and Qt 6.11.2.

### Supported distributions

| Distribution | Release | Status |
| --- | --- | --- |
| Fedora | 44 (KDE Plasma, Wayland, Qt 6.11) | Built and used day to day by the author. The current Fedora release is also built and tested in a CI container |
| Ubuntu | 24.04 LTS (Qt 6.4.2, GCC 13, CMake 3.28) | Built from a clean checkout. All test suites pass with and without Enchant |
| Debian | 12 and newer (Qt 6.4.2 in Debian 12) | Built and tested in a CI container, without spell checking |
| Linux Mint, Pop!_OS, and other Ubuntu derivatives | Releases based on Ubuntu 24.04 or newer | Same packages as Ubuntu |
| Arch Linux, Manjaro, EndeavourOS | Rolling | Arch Linux built and tested in a CI container |
| openSUSE | Tumbleweed | Built and tested in a CI container |
| Alpine, Void | Current | Package names checked against the distribution repositories, except the Void dictionary package |
| Gentoo | Current | Package names checked in the Gentoo package index |

Releases that ship Qt older than 6.4 cannot build Novelist. That excludes Ubuntu 22.04 and older (Qt 6.2), Linux Mint 21 (based on Ubuntu 22.04), and Debian 11. The GitHub Actions workflow in `.github/workflows/ci.yml` builds and tests the project on Ubuntu 24.04 and in Debian 12, Fedora, Arch Linux, and openSUSE Tumbleweed containers for every push. Each job installs its dependencies with `scripts/install-deps.sh` and runs the test suites.

For Alpine, Void, and Gentoo, "package names checked" means each name was looked up in the distribution's package index. Nothing has been built there. If a name has changed on your release, the [requirements table](#requirements) lists what each package has to provide.

### Debian, Ubuntu, Linux Mint, and Pop!_OS

Debian 12 or newer, Ubuntu 24.04 or newer, Linux Mint 22 or newer, or another distribution based on one of these.

```
sudo apt update
sudo apt install build-essential cmake pkg-config qt6-base-dev libenchant-2-dev
sudo apt install hunspell-en-us
```

`libenchant-2-dev` is in the `universe` component on Ubuntu. If apt cannot find it, run `sudo add-apt-repository universe` and update again. To build without spell checking, leave out `libenchant-2-dev` and the dictionary.

`qt6-base-dev` includes the Widgets and Test modules. For the drag and drop test, add `xvfb xdotool`. A native Wayland session also needs `qt6-wayland`, which desktop installations usually include already.

Then follow [Building](#building).

### Fedora

Current Fedora releases. Nobara and other Fedora derivatives use the same packages.

```
sudo dnf install gcc-c++ make cmake pkgconf-pkg-config qt6-qtbase-devel enchant2-devel
sudo dnf install hunspell-en
```

For the drag and drop test, add `xorg-x11-server-Xvfb xdotool`. On Wayland, `qt6-qtwayland` provides the native plugin and is part of the standard KDE and GNOME installations.

Then follow [Building](#building).

### Arch Linux, Manjaro, and EndeavourOS

Update the system before installing packages, because Arch does not support installing against an outdated package database:

```
sudo pacman -Syu
sudo pacman -S --needed base-devel cmake pkgconf qt6-base enchant hunspell
sudo pacman -S --needed hunspell-en_us
```

`qt6-base` includes the development files. Enchant needs a provider module, and `hunspell` supplies the one that reads Hunspell dictionaries. For the drag and drop test, add `xorg-server-xvfb xdotool`. For native Wayland, add `qt6-wayland`.

Then follow [Building](#building).

### openSUSE

Tumbleweed. openSUSE splits Qt into one development package per module, so the commands ask for the CMake and pkg-config names that the packages provide and let zypper pick the packages:

```
sudo zypper install gcc-c++ make cmake pkg-config 'cmake(Qt6Widgets)' 'cmake(Qt6Test)' 'pkgconfig(enchant-2)'
sudo zypper install myspell-en_US
```

Leap releases are not listed in the support table. Check that your release provides CMake 3.21 and Qt 6.4 or newer. For the drag and drop test, add `xorg-x11-server-Xvfb xdotool`.

Then follow [Building](#building).

### Alpine, Void, Gentoo, NixOS, and others

**Alpine** (run as root or with `doas`):

```
apk add build-base cmake pkgconf qt6-qtbase-dev enchant2-dev
apk add hunspell-en-us
```

**Void:**

```
sudo xbps-install -S base-devel cmake pkg-config qt6-base-devel enchant2-devel enchant2-hunspell
sudo xbps-install -S hunspell-en_US
```

`xbps-query -Rs hunspell` lists the dictionary packages if the name differs on your system.

**Gentoo:**

```
sudo emerge --ask --noreplace dev-build/cmake dev-qt/qtbase:6 app-text/enchant:2 app-dicts/myspell-en
```

**NixOS:** there is no Nix expression for Novelist yet. A shell with the build tools is a starting point, and the generic steps in [Building](#building) apply inside it:

```
nix-shell -p cmake gnumake pkg-config qt6.qtbase enchant hunspellDicts.en_US
```

**Any other distribution:** install the packages in the [requirements table](#requirements) and follow [Building](#building). The package that provides `Qt6Widgets` must come with its CMake files. On most distributions those are in the `-dev` or `-devel` package.

### Building

From the top of the source tree:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

To run the program without installing it:

```
./build/novelist
```

Build options:

| Option | Effect |
| --- | --- |
| `-G Ninja` | Use Ninja instead of Make, if it is installed |
| `-DCMAKE_BUILD_TYPE=Debug` | A build with debug information for development |
| `-DCMAKE_INSTALL_PREFIX=/usr` | Install under `/usr` instead of the default `/usr/local` |
| `-DNOVELIST_ENABLE_SPELLCHECK=OFF` | Build without spell checking even when Enchant is present |
| `-DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/gcc_64` | Use a Qt installation outside the system directories, such as one from the Qt online installer |

Without Enchant, CMake prints a message, the program builds and runs, and the spelling entries in the Tools menu are disabled.

### Installing and uninstalling

System-wide, under `/usr/local`:

```
sudo cmake --install build
```

This installs the program as `bin/novelist`, the desktop entry as `share/applications/novelist.desktop`, and the license and this README in `share/doc/novelist`. Most distributions search `/usr/local/share` for desktop entries, so the launcher then appears in the application menu. If it does not, configure with `-DCMAKE_INSTALL_PREFIX=/usr` before building, or log out and back in.

For your own account only:

```
cmake --install build --prefix ~/.local
```

Make sure `~/.local/bin` is in your `PATH`, because the desktop entry starts the program by name. If the launcher does not appear, run `update-desktop-database ~/.local/share/applications` or log out and back in.

To uninstall, run the same kind of command with the list that CMake wrote during the install:

```
sudo xargs rm -v < build/install_manifest.txt
```

Use `xargs rm -v < build/install_manifest.txt` without `sudo` for an install under your home directory. The command removes the files and leaves empty directories behind. Project folders are never touched by an install or an uninstall.

### Dictionaries and languages

This section is about Linux. On Windows the dictionaries come from Windows (see [Windows](#windows)).

Spell checking needs a dictionary for the language of the project. Enchant finds Hunspell, Aspell, and other dictionaries that are installed on the system. The project language is set in File, Project Properties, and Tools, Spelling Language lists the dictionaries that are available.

| Language | Debian, Ubuntu | Fedora | Arch | openSUSE |
| --- | --- | --- | --- | --- |
| English, United States | `hunspell-en-us` | `hunspell-en` | `hunspell-en_us` | `myspell-en_US` |
| English, United Kingdom | `hunspell-en-gb` | `hunspell-en` | `hunspell-en_gb` | `myspell-en_GB` |
| German | `hunspell-de-de` | `hunspell-de` | `hunspell-de` | `myspell-de_DE` |

For other languages, search the package manager. Examples are `apt search hunspell-`, `dnf search hunspell`, `pacman -Ss hunspell`, and `zypper search myspell`. The install script installs the English dictionary by default, and `--dictionary NAME` replaces it with another package.

### Packaging notes

For distribution packagers:

- Configure with `-DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release`. The install step honors `DESTDIR`.
- Runtime dependencies are Qt 6 Widgets and, when built with spell checking, the Enchant 2 library. Recommend a Hunspell dictionary package.
- `-DNOVELIST_ENABLE_SPELLCHECK=OFF` makes the Enchant dependency explicit.
- The license is GPL-3.0-or-later. Qt is used under the LGPL version 3 and Enchant under the LGPL version 2.1 or later, both through dynamic linking.

### Troubleshooting

**CMake reports `Could NOT find Qt6` or a missing `Qt6Widgets`.** The Qt 6 development package is not installed, or its version is older than 6.4. Install the package listed for your distribution. For a Qt in a custom location, pass `-DCMAKE_PREFIX_PATH` as shown in [Building](#building). Delete the `build` folder before the next attempt, so that CMake forgets the failed search.

**CMake prints `Enchant 2 not found`.** The program builds without spell checking. Install the Enchant development package (`libenchant-2-dev`, `enchant2-devel`, `enchant`) and configure again in a fresh `build` folder.

**Everything is underlined, or Tools, Spelling Language is empty.** No dictionary is installed for the project language. Install one from the [dictionary table](#dictionaries-and-languages) and restart the program.

**`Could not load the Qt platform plugin "xcb"`, with a message about `xcb-cursor0` or `libxcb-cursor0`.** Qt 6.5 and newer need the XCB cursor library on X11. Install `libxcb-cursor0` (Debian family) or `xcb-util-cursor` (Fedora, Arch).

**The window looks blurry or runs through XWayland on a Wayland session.** Install the Qt Wayland plugin (`qt6-wayland`, `qt6-qtwayland`) and start the program with `QT_QPA_PLATFORM=wayland novelist` to test it.

**PDF or EPUB text uses an unexpected font.** The book style asks for Georgia, Times New Roman, Liberation Serif, Noto Serif, or DejaVu Serif, in that order, and uses the first one that is installed. Install one of them (`fonts-liberation`, `liberation-serif-fonts`, `ttf-liberation`).

**`Permission denied` during the install.** `cmake --install` writes to `/usr/local` by default. Run it with `sudo`, or install into your home directory with `--prefix ~/.local`.

**The install script says the release is too old.** The release ships Qt older than 6.4. Use a newer release, or install a newer Qt from another source and pass `-DCMAKE_PREFIX_PATH`.

## Building for Windows

The GitHub Actions workflow `.github/workflows/windows.yml` builds Novelist on a `windows-2022` runner with Visual Studio 2022 and Qt 6.8.3. It runs for every push to `main`, for pull requests, for tags that start with `v`, and on demand (Actions, Windows, Run workflow). The steps are:

1. Configure, build in Release mode, and package.
2. Install the installer silently, start the installed `novelist.exe --version`, and uninstall it.
3. Upload `Novelist-<version>-windows-x64-setup.exe`, `Novelist-<version>-windows-x64.zip`, and `SHA256SUMS.txt` as the workflow artifact `novelist-windows-x64`.
4. Run the test suites with CTest. The upload comes first, so the files are available even if a test fails.
5. For a tag that starts with `v`, attach the files to the GitHub release of that tag, and create the release when it does not exist.

To build it yourself on Windows, install Visual Studio 2022 with the "Desktop development with C++" workload, Qt 6.4 or newer for MSVC 2022 (the Qt online installer or `aqtinstall`), CMake, and [Inno Setup 6](https://jrsoftware.org/isinfo.php) for the installer. Then run this in PowerShell from the source folder, with the Qt path adjusted:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build --config Release
powershell -ExecutionPolicy Bypass -File packaging\windows\build-installer.ps1
```

The script writes the installer, the zip archive, and the checksums to the `dist` folder. `-SkipInstaller` skips Inno Setup. `packaging\windows\test-installer.ps1 -Installer <file>` repeats the installer check of the workflow. `ctest --test-dir build -C Release --output-on-failure` runs the tests. The drag and drop test is not part of the Windows build, because it needs Xvfb.

The files in `packaging/windows/` are the Inno Setup script (`novelist.iss`), the resource template for the icon and version information (`novelist.rc.in`), the icon (`novelist.ico`, drawn by `make-icon.py`), the Qt license text, and the third-party notices that go into the package.

## Tests

```
ctest --test-dir build --output-on-failure
```

| Test | What it covers |
| --- | --- |
| `test_core` | Storage, snapshot files, the project dictionary, Markdown round trips (including a fuzz test), export in every format, shared export style, PDF margins (when `pdftotext` is installed), the DOCX package and its ZIP container |
| `test_diff` | Tokens, the shortest-edit algorithm checked against an independent reference on random input, paragraph and word comparison, and large scenes with few or many changes |
| `test_search` | Pattern building, matching, replacement, formatting kept through a replace, undo, and search across open and closed scenes |
| `test_spell` | Word splitting, language matching, project and ignored words, the underline highlighter, the right-click corrections, and a run against the installed dictionary of the system, Enchant or the Windows spell checker (skipped when there is none) |
| `test_gui` | Main window behavior: typing, saving, scene switching, reordering, codex, focus mode, find and replace, spell checking, snapshots (take, compare, restore, delete), and the About window |
| `test_dnd` | Real mouse drags in the manuscript tree |

The suites run on Qt's offscreen platform and need no display. `test_dnd` is the exception. Qt's offscreen platform cannot perform drags, so CTest runs this test under Xvfb with `xdotool` moving the pointer. Install Xvfb and xdotool (`scripts/install-deps.sh --with-tests` does this) to include it. If either tool is missing, CMake leaves the test out. If it fails to start on Qt 6.5 or newer, install the XCB cursor library named in [Troubleshooting](#troubleshooting).

## Using Novelist

| Action | Shortcut |
| --- | --- |
| New scene | Ctrl+N |
| New chapter | Ctrl+Shift+N |
| Rename the selected item | F2 |
| Move the selected item up or down | Alt+Up, Alt+Down |
| Bold, italic | Ctrl+B, Ctrl+I |
| Focus mode (leave with Esc) | F11 |
| Typewriter scrolling | Ctrl+T |
| Font size | Ctrl++, Ctrl+- |
| Save (autosave runs five seconds after a change) | Ctrl+S |
| Export | Ctrl+E |
| Find in the open scene and then the rest of the manuscript | Ctrl+F |
| Find next, find previous | F3, Shift+F3 |
| Find and replace | Ctrl+H |
| Find in manuscript (lists every match) | Ctrl+Shift+F |
| Take a snapshot of the open scene | Ctrl+Alt+S |
| Next, previous misspelled word | F7, Shift+F7 |

Scene synopses (right-click a scene, then Edit Synopsis) show as tooltips in the tree. Deleting a scene, chapter, or codex entry moves its file into the project's `.trash` folder. Help, About Novelist describes the features and shows the version, the license, and the Qt and spell-checking details of the installation.

### Find and replace

Ctrl+F opens a bar under the editor, and Ctrl+H adds the replacement field. Next and Previous move through the open scene and continue into the following or preceding scenes, wrapping around at the ends of the manuscript. Esc closes the bar, also in focus mode. Matches in the open scene are highlighted.

- Match case, Whole words, and Regular expression are options in the bar. A plain search treats every character literally.
- A straight quote in the search text matches the curly quote in the manuscript, so searching for `don't` finds `don’t`. Whole-word searches count an apostrophe inside a word as part of it.
- In a regular expression replacement, `\1` to `\9` insert the groups of the match, `\0` inserts the whole match, and `\\` inserts a backslash.
- A replacement takes the bold or italic of the first character it replaces.
- Matches never span paragraphs. Searching for text that crosses a paragraph break finds nothing.
- Replace changes the selected match and moves to the next. Replace All in Scene is one undo step. Find All (or Ctrl+Shift+F) fills the results list at the bottom, and a click on a match opens its scene.
- Replace All in Manuscript asks for confirmation first. It saves everything, then takes a snapshot of every scene it is about to change (labelled "Before Replace All: find → replacement"), unless a snapshot already holds exactly that text. The scene that is open in the editor can also be undone with Ctrl+Z.

Search covers the manuscript and skips the codex. A scene that is not open is read from its Markdown, changed, and written back through the same Markdown writer as any other save, so the limits listed under [Markdown handling](#markdown-handling) apply to it.

### Spell checking

Misspelled words are underlined as you type. Right-click a word for suggestions, Add to Project Dictionary, or Ignore All (which lasts until the program closes). F7 and Shift+F7 select the next and previous misspelled word, continuing through the other scenes.

- The dictionary follows the language in the project properties. A language such as `en` selects the usual dictionary for it (`en_US`). `en-GB` selects British English when that dictionary is installed, and any other English dictionary when it is not. Tools, Spelling Language lists the installed dictionaries. Choosing one changes the project's language, which is also the language written to EPUB and DOCX files.
- Words in the project dictionary are stored in `novel.json` under `dictionary`, are accepted in any capitalization, and also make their possessives (`Zarnak's`) correct. Tools, Project Dictionary lists them and removes mistakes.
- Words with digits and single letters are not checked. A hyphenated word is checked as its parts.
- The underlines are drawn by the editor and are not part of the scene text. They do not mark the project as changed and are never saved.
- Only the manuscript editor is checked. The codex and the scene synopses are skipped.
- Tools, Check Spelling as You Type turns the underlines off and on. The setting applies to all projects.

### Snapshots

A snapshot is a saved copy of one scene's text. Take one before a risky rewrite, compare it with the scene later, and restore it if the rewrite did not work out.

The Snapshots panel is a tab beside the Codex, and View, Snapshots shows or hides it. It lists the snapshots of the open scene, newest first, with the time and word count of each.

- **Take.** Manuscript, Take Snapshot (Ctrl+Alt+S), the button in the panel, and the right-click menu of a scene ask for an optional label. The snapshot holds the text in the editor, including changes that are not saved yet. An empty scene is not snapshotted, and nothing is added when the scene has not changed since its latest snapshot.
- **Compare.** Select a snapshot and press Compare, or double-click it. The window shows the snapshot against the scene as it is now, with removed text struck through and added text underlined. Previous Change and Next Change step through the differences, and the summary counts the words added and removed. The comparison is made paragraph by paragraph and then word by word. A single space between two changes counts as part of the change, so a rewritten sentence shows as one removed and one added stretch. When the two versions differ almost everywhere, the window says so and shows large blocks.
- **Restore.** Restore asks for confirmation, then replaces the text of the open scene. First it saves the text that is about to be replaced as a new snapshot ("Before restoring ..."), unless an existing snapshot already holds exactly that text. The replacement is one edit in the editor, so Ctrl+Z undoes it. The scene file is rewritten at the next save, which autosave does within five seconds.
- **Delete.** Delete asks for confirmation and moves the snapshot file into `.trash`.
- Deleting a scene moves its snapshots into `.trash` with it.

Snapshots are plain Markdown files, one per snapshot, written as soon as they are taken and without waiting for the next save:

```
snapshots/<scene id>/20261113-094549-123_First draft.md
```

The name is the time in UTC to the millisecond, then the label if there is one. The panel shows local time. Characters that file systems reject are percent-encoded in the name, and labels are cut at 80 characters. Two snapshots of one scene never share a name. Files in a scene's folder that do not follow this pattern are ignored. Copying a snapshot file over `manuscript/<scene id>.md` restores it by hand.

Limits:

- Snapshots belong to one scene. There is no snapshot of a whole chapter or manuscript in one step.
- The window compares words and punctuation. It does not mark changes of bold or italic, and when only formatting differs it says so.
- A snapshot cannot be renamed. Delete it and take a new one to change its label.
- A snapshot stores the scene as Markdown, so the limits listed under [Markdown handling](#markdown-handling) apply to it.
- Snapshots are never pruned. They stay in the project folder, and so in its git history or backups, until deleted.

### Export formatting

EPUB, PDF, DOCX, ODT, and HTML share one book style, defined in the `Style` namespace in `src/exporter.cpp`. The style sheet of the EPUB and HTML files and the layout of the PDF and ODT files are both generated from those numbers, so the formats stay consistent.

- Serif text in the first of Georgia, Times New Roman, Liberation Serif, Noto Serif, or DejaVu Serif that is installed, with 1.5 line spacing.
- Paragraphs have a first-line indent and no space between them. The first paragraph after a heading or a scene break has no indent.
- A title page with the title and author, then each chapter on a new page under a centered chapter title in regular weight. Scene breaks print as `* * *`.
- The PDF and the DOCX are A4 with 25 mm margins and 12 pt text, and have page numbers after the title page.

EPUB readers and browsers apply their own font, size, and margins, so those formats match the PDF in proportions and differ in line breaks. The ODT writer in Qt does not save a page size or margins, so the word processor's defaults apply to the ODT.

#### DOCX

The DOCX is written directly as Office Open XML, with named styles so the layout can be changed in the word processor: Title, Author, Heading 1 (chapter titles, which start a new page and appear in the navigation pane), Heading 2 to 4 (headings inside scenes), Normal (indented paragraphs), First Paragraph, Scene Break, and Footer. Bold and italic are carried by the text.

- Checked with LibreOffice 24.2 and python-docx. With the same font, LibreOffice lays the DOCX out on the same pages as the PDF export, with every line at the same place within about 2 pt. It has not been opened in Microsoft Word.
- The document names one font, Georgia, and lists Times New Roman as the stand-in. A computer without Georgia substitutes another serif font, and a wider font can add pages.
- The file declares compatibility mode 14 (Word 2010). In later modes LibreOffice drops the space above a chapter title at the top of a page, which removes the drop on each chapter opening. Word shows "Compatibility Mode" in the title bar for such a file. This is a setting in the file and does not limit editing.
- Tabs and hard line breaks inside a paragraph are kept. Default tab stops are 0.5 inch, so a tab does not line up with the PDF.

### Project format

```
My Novel/
  novel.json            title, author, language, chapter and scene order, codex index
  manuscript/<id>.md    the prose of one scene
  codex/<id>.md         one codex entry
  snapshots/<id>/       saved copies of one scene, named <UTC time>[_<label>].md
  .trash/               files removed from the project
```

The manifest owns titles and ordering. The scene files hold only prose, written as CommonMark. Editing them in another program is safe, and files that were not changed in the application are never rewritten.

### Markdown handling

Qt 6.4's own Markdown writer does not escape special characters, so text such as `<slowly>`, `1. Not a list`, `---`, or `2*3*4` changed or vanished after a save and reload. Newer Qt versions escape more, but this application uses its own writer so that behavior does not depend on the Qt version. Every paragraph is re-read after it is serialized, and a paragraph that would read back differently is written as plain text instead.

What the format keeps: paragraphs, headings, bold, italic, hard line breaks (Shift+Enter), and horizontal rules.

Known limits:

- Lists, block quotes, code, links, and images in a scene file are flattened to plain paragraphs of their text when that scene is edited and saved in the application.
- Empty paragraphs are not stored, because Markdown cannot represent them.
- Bold or italic that starts or ends in the middle of a word next to punctuation cannot be expressed in CommonMark. The paragraph is saved without that emphasis, the words are untouched, and the status bar reports it.

## Source layout

| File | Role |
| --- | --- |
| `src/project.*` | Data model, loading, saving, snapshot files, word counts |
| `src/markdownio.*` | Reads and writes scene text as Markdown |
| `src/exporter.*` | Compiles the manuscript into the export formats, including the DOCX writer and ZIP container |
| `src/search.*` | Pattern building, matching, and replacement on text documents and scenes |
| `src/findbar.*`, `src/searchresults.*` | The find and replace bar and the results list |
| `src/diff.*` | Word and paragraph comparison of two texts |
| `src/snapshotspanel.*`, `src/snapshotcomparedialog.*` | The Snapshots panel and the comparison window |
| `src/spellchecker.*` | The dictionary interface, the Enchant backend, the project word list, word splitting |
| `src/spellhighlighter.*` | Draws the misspelling underlines in a scene |
| `src/editorwidget.*` | The writing surface and its right-click menu |
| `src/manuscripttree.*` | The chapter and scene tree with its drag and drop rules |
| `src/codexpanel.*` | Characters, places, and notes |
| `src/mainwindow.*` | Menus, docks, autosave, focus mode |
| `src/aboutdialog.*` | The About Novelist window |
| `scripts/install-deps.sh` | Installs the build requirements on the supported distributions |
| `tests/` | The Qt Test suites listed under [Tests](#tests) |
| `docs/screenshots/` | The images used in this README |

## Contributing

Bug reports and pull requests are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) explains how to build and test the project, what each part of the source does, and what a good change looks like. Open an issue with the bug report template and include the output of Help, About Novelist, your distribution, and whether the session runs X11 or Wayland.

## Status and limits

Version 1.0, with Windows support added afterwards (see [CHANGELOG.md](CHANGELOG.md) for the history).

- Writing goals and a cover image for EPUB are not included.
- The EPUB output has a valid structure and well-formed XML but has not been run through epubcheck. The DOCX output has not been opened in Microsoft Word.
- Snapshots belong to one scene, and the comparison window does not mark bold or italic changes.
- The Windows build is new. A GitHub Actions job builds it with Visual Studio 2022 and Qt 6.8, runs the test suites, installs the installer, starts the installed program with `--version`, and uninstalls it. The program has not been used on a Windows desktop by the author, and the installer is not code-signed.
- The author has used 1.0 on Fedora 44 with KDE Plasma on Wayland. CI builds and tests it on Ubuntu 24.04 and in Debian 12, Fedora, Arch Linux, and openSUSE Tumbleweed containers, where the test suites run on Qt's offscreen platform and the program itself is not started on a desktop. Alpine, Void, and Gentoo rest on checked package names.

## License

Novelist is free software, released under the [GNU General Public License](LICENSE), version 3 or, at your option, any later version. Copyright (C) 2026 FrostclawPlays.

Novelist uses the Qt toolkit under the GNU Lesser General Public License version 3. On Linux it also uses the Enchant library under the GNU Lesser General Public License version 2.1 or later. The Windows package contains the Qt libraries and the Visual C++ runtime, listed in `THIRD-PARTY-NOTICES.txt`.
