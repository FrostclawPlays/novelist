// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

#include "project.h"

namespace Exporter {

enum class Format { Markdown, Html, Pdf, Odt, Docx, Epub };

// Picks a format from a file name suffix (.md, .html, .pdf, .odt, .docx, .epub).
bool formatFromPath(const QString &path, Format *format);

// The files of a .docx package, as (path, content) pairs, before they are zipped. The export
// writes exactly these; the tests read them without unpacking anything.
QList<QPair<QString, QByteArray>> docxParts(const Project &project);

// Compiles the whole manuscript (title page, chapters, scene breaks) into one file.
bool exportProject(const Project &project, Format format, const QString &path, QString *error);

}  // namespace Exporter
