# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 FrostclawPlays

cmake_minimum_required(VERSION 3.21)
project(Novelist VERSION 1.1.0 LANGUAGES CXX)
if(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)
find_package(Qt6 6.4 OPTIONAL_COMPONENTS Test)

# Spell checking uses the dictionaries of the system. On Linux that is Enchant 2, which
# picks up whatever dictionaries are installed (Hunspell, Aspell, and others). On Windows
# it is the Windows Spell Checking API, which needs no extra library. Without a backend
# the program builds and runs, and the spelling menu entries are disabled.
option(NOVELIST_ENABLE_SPELLCHECK "Build with spell checking (Enchant 2 on Linux, the Windows API on Windows)" ON)
set(NOVELIST_USE_ENCHANT OFF)
set(NOVELIST_USE_WINDOWS_SPELL OFF)
if(NOVELIST_ENABLE_SPELLCHECK)
    if(WIN32)
        set(NOVELIST_USE_WINDOWS_SPELL ON)
    else()
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(ENCHANT IMPORTED_TARGET enchant-2)
        endif()
        if(ENCHANT_FOUND)
            set(NOVELIST_USE_ENCHANT ON)
        else()
            message(STATUS "Enchant 2 not found: building without spell checking "
                           "(Fedora: enchant2-devel, Debian and Ubuntu: libenchant-2-dev)")
        endif()
    endif()
else()
    message(STATUS "NOVELIST_ENABLE_SPELLCHECK is OFF: building without spell checking")
endif()

# Everything except main() lives in a static library so the tests can link it.
add_library(novelist_core STATIC
    src/project.cpp
    src/project.h
    src/exporter.cpp
    src/exporter.h
    src/markdownio.cpp
    src/markdownio.h
    src/diff.cpp
    src/diff.h
    src/search.cpp
    src/search.h
    src/searchresults.cpp
    src/searchresults.h
    src/findbar.cpp
    src/findbar.h
    src/snapshotspanel.cpp
    src/snapshotspanel.h
    src/snapshotcomparedialog.cpp
    src/snapshotcomparedialog.h
    src/spellchecker.cpp
    src/spellchecker.h
    src/spellhighlighter.cpp
    src/spellhighlighter.h
    src/editorwidget.cpp
    src/editorwidget.h
    src/manuscripttree.cpp
    src/manuscripttree.h
    src/aboutdialog.cpp
    src/aboutdialog.h
    src/codexpanel.cpp
    src/codexpanel.h
    src/mainwindow.cpp
    src/mainwindow.h
)
target_include_directories(novelist_core PUBLIC src)
target_link_libraries(novelist_core PUBLIC Qt6::Widgets)
target_compile_options(novelist_core PUBLIC
    "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU,Clang,AppleClang>>:-Wall;-Wextra>"
    # The sources are UTF-8, and MSVC would read them in the system code page.
    "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:MSVC>>:/utf-8>")
if(NOVELIST_USE_ENCHANT)
    target_link_libraries(novelist_core PUBLIC PkgConfig::ENCHANT)
    target_compile_definitions(novelist_core PUBLIC NOVELIST_HAS_ENCHANT)
endif()
if(NOVELIST_USE_WINDOWS_SPELL)
    target_sources(novelist_core PRIVATE src/spellbackend_windows.cpp)
    target_link_libraries(novelist_core PUBLIC ole32)
    target_compile_definitions(novelist_core PUBLIC NOVELIST_HAS_WINDOWS_SPELLCHECK)
endif()

set(NOVELIST_SOURCES src/main.cpp)
if(WIN32)
    # Icon and version information of novelist.exe.
    set(NOVELIST_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
    set(NOVELIST_VERSION_MINOR ${PROJECT_VERSION_MINOR})
    set(NOVELIST_VERSION_PATCH ${PROJECT_VERSION_PATCH})
    if(NOT NOVELIST_VERSION_MINOR)
        set(NOVELIST_VERSION_MINOR 0)
    endif()
    if(NOT NOVELIST_VERSION_PATCH)
        set(NOVELIST_VERSION_PATCH 0)
    endif()
    configure_file(packaging/windows/novelist.rc.in ${CMAKE_CURRENT_BINARY_DIR}/novelist.rc @ONLY)
    list(APPEND NOVELIST_SOURCES ${CMAKE_CURRENT_BINARY_DIR}/novelist.rc)
endif()

add_executable(novelist ${NOVELIST_SOURCES})
target_link_libraries(novelist PRIVATE novelist_core)
target_compile_definitions(novelist PRIVATE NOVELIST_VERSION="${PROJECT_VERSION}")
if(WIN32)
    # A window program without a console. Qt6::Core adds the entry point that lets main() stay main().
    set_target_properties(novelist PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(WIN32)
    # Staged by the packaging script, which then runs windeployqt on the result.
    install(TARGETS novelist RUNTIME DESTINATION .)
    install(FILES LICENSE DESTINATION . RENAME LICENSE.txt)
    install(FILES README.md packaging/windows/THIRD-PARTY-NOTICES.txt DESTINATION .)
    install(FILES packaging/windows/licenses/LGPL-3.0.txt DESTINATION licenses)
else()
    install(TARGETS novelist RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES data/novelist.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES LICENSE README.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/novelist)
endif()

if(TARGET Qt6::Test)
    enable_testing()
    foreach(test_name test_core test_diff test_search test_spell test_gui)
        add_executable(${test_name} tests/${test_name}.cpp)
        target_link_libraries(${test_name} PRIVATE novelist_core Qt6::Test)
        add_test(NAME ${test_name} COMMAND ${test_name})
        set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endforeach()

    # Drag and drop needs a real X11 session (the offscreen platform cannot drag).
    # The test runs under Xvfb with xdotool moving the pointer, and is left out
    # when either tool is missing, and on Windows.
    if(NOT WIN32)
        find_program(XVFB_RUN xvfb-run)
        find_program(XDOTOOL xdotool)
    endif()
    if(XVFB_RUN AND XDOTOOL)
        add_executable(test_dnd tests/test_dnd.cpp)
        target_link_libraries(test_dnd PRIVATE novelist_core Qt6::Test)
        add_test(NAME test_dnd
                 COMMAND ${XVFB_RUN} -a -s "-screen 0 1280x1024x24" $<TARGET_FILE:test_dnd>)
        set_tests_properties(test_dnd PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=xcb" TIMEOUT 120)
    else()
        message(STATUS "xvfb-run and xdotool not found: the drag and drop test is not built")
    endif()
endif()
