// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>

#include "mainwindow.h"

#ifndef NOVELIST_VERSION
#define NOVELIST_VERSION "1.0"
#endif

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("novelist"));
    QApplication::setApplicationDisplayName(QStringLiteral("Novelist"));
    QApplication::setOrganizationName(QStringLiteral("Novelist"));
    QApplication::setApplicationVersion(QStringLiteral(NOVELIST_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("novelist"));  // matches novelist.desktop on Wayland

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("A native application for writing novels."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("project"), QStringLiteral("Project folder to open."),
                                 QStringLiteral("[project]"));
    parser.process(app);

    MainWindow window;
    window.show();
    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty())
        window.openProject(QDir(args.first()).absolutePath());

    return app.exec();
}
