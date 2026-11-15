// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "exporter.h"

#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QObject>
#include <QRegularExpression>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#include <QStringList>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentWriter>
#include <QTextFragment>
#include <QTextFrame>
#include <QTextLayout>
#include <QAbstractTextDocumentLayout>

#include "markdownio.h"

namespace Exporter {
namespace {

// Intermediate representation: paragraphs made of styled runs. Every output
// format except Markdown is rendered from this, so they all agree on content.

struct Run {
    QString text;
    bool bold = false;
    bool italic = false;
};

struct Para {
    int heading = 0;
    bool sceneBreak = false;
    QList<Run> runs;
};

struct Chapter {
    QString title;
    QList<Para> paras;
};

QList<Para> parseMarkdown(const QString &markdown)
{
    QTextDocument doc;
    MarkdownIO::fromMarkdown(&doc, markdown);

    QList<Para> paras;
    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next()) {
        Para para;
        const QTextBlockFormat format = block.blockFormat();
        para.heading = format.headingLevel();
        if (block.text().isEmpty()) {
            if (format.hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
                para.sceneBreak = true;
                paras.append(para);
            }
            continue;
        }
        for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (!fragment.isValid())
                continue;
            const QTextCharFormat cf = fragment.charFormat();
            Run run;
            run.text = fragment.text();
            run.bold = cf.fontWeight() >= QFont::DemiBold;
            run.italic = cf.fontItalic();
            para.runs.append(run);
        }
        paras.append(para);
    }
    return paras;
}

QList<Chapter> compile(const Project &project)
{
    QList<Chapter> chapters;
    for (const ChapterNode &node : project.chapters) {
        Chapter chapter;
        chapter.title = node.title;
        for (const SceneNode &scene : node.scenes) {
            const QList<Para> scenePars = parseMarkdown(project.sceneMarkdown.value(scene.id));
            if (scenePars.isEmpty())
                continue;
            if (!chapter.paras.isEmpty()) {
                Para breakPara;
                breakPara.sceneBreak = true;
                chapter.paras.append(breakPara);
            }
            chapter.paras.append(scenePars);
        }
        chapters.append(chapter);
    }
    return chapters;
}

// XML 1.0 cannot hold most control characters or unpaired surrogates, not even as character
// references. A paste can bring them in, and one such character makes a whole EPUB or DOCX
// unreadable, so they are dropped.
QString xmlSafe(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        const ushort c = text.at(i).unicode();
        if (QChar::isHighSurrogate(c) && i + 1 < text.size() && QChar::isLowSurrogate(text.at(i + 1).unicode())) {
            out += text.at(i);
            out += text.at(++i);
        } else if (c == 0x9 || c == 0xA || c == 0xD || (c >= 0x20 && c <= 0xD7FF) || (c >= 0xE000 && c <= 0xFFFD)) {
            out += text.at(i);
        }
    }
    return out;
}

QString escapeXml(const QString &text)
{
    return xmlSafe(text).toHtmlEscaped();
}

QString runsToXhtml(const Para &para)
{
    QString out;
    for (const Run &run : para.runs) {
        QString text = escapeXml(run.text);
        text.replace(QChar::LineSeparator, QStringLiteral("<br/>"));
        text.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
        if (para.heading == 0) {
            if (run.bold)
                text = QStringLiteral("<strong>%1</strong>").arg(text);
            if (run.italic)
                text = QStringLiteral("<em>%1</em>").arg(text);
        }
        out += text;
    }
    return out;
}

QString parasToXhtml(const QList<Para> &paras)
{
    QString out;
    for (const Para &para : paras) {
        if (para.sceneBreak) {
            out += QStringLiteral("<p class=\"scenebreak\">* * *</p>\n");
        } else if (para.heading > 0) {
            const int level = qBound(3, para.heading + 2, 6);  // keep chapter titles on top
            out += QStringLiteral("<h%1>%2</h%1>\n").arg(level).arg(runsToXhtml(para));
        } else {
            out += QStringLiteral("<p>%1</p>\n").arg(runsToXhtml(para));
        }
    }
    return out;
}

// The book's typography, defined once. The CSS for EPUB and HTML and the
// QTextDocument for PDF and ODT are both generated from these numbers, so the
// formats cannot drift apart. Sizes are in em (multiples of the font size of the
// element they apply to, as in CSS), except where noted.

namespace Style {

const QStringList &families()
{
    static const QStringList list = {QStringLiteral("Georgia"), QStringLiteral("Times New Roman"),
                                     QStringLiteral("Liberation Serif"), QStringLiteral("Noto Serif"),
                                     QStringLiteral("DejaVu Serif")};
    return list;
}

constexpr double bodyPt = 12.0;       // PDF and ODT only; readers choose their own size
constexpr double bodyLine = 1.5;      // line height, times the font size
constexpr double headingLine = 1.2;
constexpr double indent = 1.5;        // first-line indent of a paragraph
constexpr double titleSize = 2.5;
constexpr double titleTop = 4.0;
constexpr double authorSize = 1.4;
constexpr double authorTop = 1.0;
constexpr double chapterSize = 1.6;
constexpr double chapterTop = 3.0;
constexpr double chapterBottom = 2.0;
constexpr double subheadingSize = 1.2;
constexpr double subheadingTop = 1.5;
constexpr double subheadingBottom = 0.5;
constexpr double sceneBreakMargin = 1.5;
constexpr double pageMarginMm = 25.0;

}  // namespace Style

QString num(double value)
{
    return QString::number(value, 'g', 4);
}

QString cssFamilies()
{
    QStringList quoted;
    for (const QString &family : Style::families())
        quoted << (family.contains(QLatin1Char(' ')) ? QStringLiteral("\"%1\"").arg(family) : family);
    quoted << QStringLiteral("serif");
    return quoted.join(QStringLiteral(", "));
}

// singlePage: one HTML file for a browser. Otherwise the style sheet of the EPUB.
QString bookCss(bool singlePage)
{
    using namespace Style;
    QString css;
    css += QStringLiteral("body { font-family: %1; line-height: %2; text-align: left; %3 }\n")
               .arg(cssFamilies(), num(bodyLine),
                    singlePage ? QStringLiteral("max-width: 38em; margin: 0 auto; padding: 0 5%;")
                               : QStringLiteral("margin: 5%;"));
    css += QStringLiteral("h1, h2, h3, h4, h5, h6 { line-height: %1; }\n").arg(num(headingLine));
    css += QStringLiteral("h1.title { text-align: center; font-weight: normal; font-size: %1em; margin: %2em 0 0 0; }\n")
               .arg(num(titleSize), num(titleTop));
    css += QStringLiteral("p.author { text-align: center; text-indent: 0; font-size: %1em; margin: %2em 0 0 0; line-height: %3; }\n")
               .arg(num(authorSize), num(authorTop), num(headingLine));
    css += QStringLiteral("h2 { text-align: center; font-weight: normal; font-size: %1em; margin: %2em 0 %3em 0;%4 }\n")
               .arg(num(chapterSize), num(chapterTop), num(chapterBottom),
                    singlePage ? QStringLiteral(" page-break-before: always;") : QString());
    css += QStringLiteral("h3, h4, h5, h6 { text-align: left; font-weight: bold; font-size: %1em; margin: %2em 0 %3em 0; }\n")
               .arg(num(subheadingSize), num(subheadingTop), num(subheadingBottom));
    css += QStringLiteral("p { margin: 0; text-indent: %1em; }\n").arg(num(indent));
    css += QStringLiteral("h2 + p, h3 + p, h4 + p, h5 + p, h6 + p, p.scenebreak + p { text-indent: 0; }\n");
    css += QStringLiteral("p.scenebreak { text-align: center; text-indent: 0; margin: %1em 0; }\n")
               .arg(num(sceneBreakMargin));
    return css;
}

QString xhtmlPage(const QString &title, const QString &language, const QString &body, bool epub)
{
    return QStringLiteral(
               "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
               "<!DOCTYPE html>\n"
               "<html xmlns=\"http://www.w3.org/1999/xhtml\"%4 lang=\"%1\" xml:lang=\"%1\">\n"
               "<head>\n<meta charset=\"utf-8\"/>\n<title>%2</title>\n"
               "<link rel=\"stylesheet\" type=\"text/css\" href=\"style.css\"/>\n</head>\n"
               "<body>\n%3</body>\n</html>\n")
        .arg(escapeXml(language), escapeXml(title), body,
             epub ? QStringLiteral(" xmlns:epub=\"http://www.idpf.org/2007/ops\"") : QString());
}

QString singleHtml(const Project &project, const QList<Chapter> &chapters)
{
    QString body = QStringLiteral("<h1 class=\"title\">%1</h1>\n").arg(escapeXml(project.title));
    if (!project.author.isEmpty())
        body += QStringLiteral("<p class=\"author\">%1</p>\n").arg(escapeXml(project.author));
    for (const Chapter &chapter : chapters) {
        body += QStringLiteral("<h2>%1</h2>\n").arg(escapeXml(chapter.title));
        body += parasToXhtml(chapter.paras);
    }
    return QStringLiteral(
               "<!DOCTYPE html>\n<html lang=\"%1\">\n<head>\n<meta charset=\"utf-8\">\n"
               "<title>%2</title>\n<style>\n%3</style>\n</head>\n<body>\n%4</body>\n</html>\n")
        .arg(escapeXml(project.language), escapeXml(project.title), bookCss(true), body);
}

QFont bookFont(double pointSize)
{
    QFont font;
    font.setFamilies(Style::families());
    font.setStyleHint(QFont::Serif);
    font.setPointSizeF(pointSize);
    return font;
}

// Qt measures block margins, indents, and fixed line heights in "document pixels".
// When a document is laid out on a device whose resolution differs from the
// screen's, Qt rescales some of these lengths (top and bottom margins, line
// heights) and leaves others alone (left and right margins, indents). The screen
// resolution is private to Qt, so measure it: lay out a probe with a known margin
// and see where it lands. A document laid out on a device of exactly this
// resolution is not rescaled at all, which makes every length mean what it says.
int layoutReferenceDpi(QPaintDevice *device)
{
    QTextDocument probe;
    probe.setDocumentMargin(0);
    probe.documentLayout()->setPaintDevice(device);
    QTextFrameFormat frame = probe.rootFrame()->frameFormat();
    frame.setTopMargin(1000);
    probe.rootFrame()->setFrameFormat(frame);
    probe.setTextWidth(100000);
    probe.setPlainText(QStringLiteral("x"));
    const double top = probe.documentLayout()->blockBoundingRect(probe.begin()).top();
    if (top <= 0)
        return 96;
    return qRound(1000.0 * device->logicalDpiY() / top);
}

// dpi is the number of document pixels per inch: layoutReferenceDpi() for the PDF, 96 for the ODT.
// lineType: the PDF uses fixed line heights. The ODF writer saves a fixed or proportional height under
// an attribute word processors do not read, but it saves a minimum height correctly, so the ODT uses that.
void buildDocument(QTextDocument *doc, const Project &project, const QList<Chapter> &chapters, double dpi,
                   QTextBlockFormat::LineHeightTypes lineType)
{
    using namespace Style;
    auto px = [dpi](double points) { return points * dpi / 72.0; };

    doc->setDefaultFont(bookFont(bodyPt));
    doc->setDocumentMargin(0);
    doc->setUseDesignMetrics(true);

    QTextCursor cursor(doc);
    bool first = true;

    // Margins and indents are in em of the block's own font size, like the CSS.
    auto addBlock = [&](double size, bool bold, Qt::Alignment align, double lineHeight, double topEm,
                        double bottomEm, double indentEm, bool pageBreak, const QString &text) {
        const double pt = bodyPt * size;
        QTextBlockFormat blockFormat;
        blockFormat.setAlignment(align);
        blockFormat.setLineHeight(px(pt * lineHeight), lineType);
        blockFormat.setTopMargin(px(pt * topEm));
        blockFormat.setBottomMargin(px(pt * bottomEm));
        blockFormat.setTextIndent(px(pt * indentEm));
        if (pageBreak)
            blockFormat.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        QTextCharFormat charFormat;
        charFormat.setFontFamilies(families());
        charFormat.setFontPointSize(pt);
        charFormat.setFontWeight(bold ? QFont::Bold : QFont::Normal);
        if (first) {
            cursor.setBlockFormat(blockFormat);
            cursor.setBlockCharFormat(charFormat);
            first = false;
        } else {
            cursor.insertBlock(blockFormat, charFormat);
        }
        if (!text.isEmpty())
            cursor.insertText(text, charFormat);
    };

    addBlock(titleSize, false, Qt::AlignHCenter, headingLine, titleTop, 0, 0, false, project.title);
    if (!project.author.isEmpty())
        addBlock(authorSize, false, Qt::AlignHCenter, headingLine, authorTop, 0, 0, false, project.author);

    for (const Chapter &chapter : chapters) {
        addBlock(chapterSize, false, Qt::AlignHCenter, headingLine, chapterTop, chapterBottom, 0, true,
                 chapter.title);
        bool afterBreak = true;  // no indent after a heading or a scene break

        for (const Para &para : chapter.paras) {
            if (para.sceneBreak) {
                addBlock(1.0, false, Qt::AlignHCenter, bodyLine, sceneBreakMargin, sceneBreakMargin, 0, false,
                         QStringLiteral("* * *"));
                afterBreak = true;
                continue;
            }
            if (para.heading > 0) {
                QString headingText;
                for (const Run &run : para.runs)
                    headingText += run.text;
                addBlock(subheadingSize, true, Qt::AlignLeft, headingLine, subheadingTop, subheadingBottom, 0,
                         false, headingText);
                afterBreak = true;
                continue;
            }
            addBlock(1.0, false, Qt::AlignLeft, bodyLine, 0, 0, afterBreak ? 0.0 : indent, false, QString());
            afterBreak = false;
            QTextCharFormat base = cursor.blockCharFormat();
            for (const Run &run : para.runs) {
                QTextCharFormat runChar = base;
                if (run.bold)
                    runChar.setFontWeight(QFont::Bold);
                if (run.italic)
                    runChar.setFontItalic(true);
                cursor.insertText(run.text, runChar);
            }
        }
    }
}

// Lays the document out on pages and paints them line by line, with a body margin of
// Style::pageMarginMm on every side. QTextDocument::print() is not used because it adds a 2 cm
// margin of its own on top of the writer's margins. Painting through the document layout with a
// clip rectangle is avoided too: Qt then also paints the last line of the previous page, which the
// clip hides but which stays in the PDF's text layer and shows up when text is copied or searched.
bool writePdf(const Project &project, const QList<Chapter> &chapters, const QString &path)
{
    QPdfWriter pdf(path);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    pdf.setTitle(project.title);
    pdf.setCreator(QStringLiteral("Novelist"));

    pdf.setResolution(600);
    const int dpi = layoutReferenceDpi(&pdf);
    pdf.setResolution(dpi);  // one device pixel is one document pixel

    const double margin = Style::pageMarginMm / 25.4 * dpi;
    const QSizeF page(pdf.width(), pdf.height());
    const QSizeF body(page.width() - 2 * margin, page.height() - 2 * margin);

    QTextDocument doc;  // declared after pdf: it must be destroyed first
    doc.documentLayout()->setPaintDevice(&pdf);
    buildDocument(&doc, project, chapters, dpi, QTextBlockFormat::FixedHeight);
    doc.setPageSize(body);

    // A line belongs to the page its baseline falls on.
    struct PlacedLine {
        QTextLine line;
        QPointF origin;
    };
    const int pageCount = qMax(1, doc.pageCount());
    QList<QList<PlacedLine>> pages(pageCount);
    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next()) {
        const QTextLayout *layout = block.layout();
        for (int i = 0; i < layout->lineCount(); ++i) {
            const QTextLine line = layout->lineAt(i);
            const double baseline = layout->position().y() + line.y() + line.ascent();
            const int index = qBound(0, int(baseline / body.height()), pageCount - 1);
            pages[index].append({line, layout->position()});
        }
    }

    // The layout ignores the top margin of the first block in a document, but the title page
    // wants the space above the title, so apply it by hand. The first page holds only the title
    // and the author.
    const double titleOffset = doc.begin().blockFormat().topMargin();

    QPainter painter(&pdf);
    if (!painter.isActive())
        return false;
    painter.setPen(Qt::black);
    const QFont numberFont = bookFont(10);
    for (int index = 0; index < pageCount; ++index) {
        if (index > 0)
            pdf.newPage();
        painter.save();
        painter.translate(margin, margin - index * body.height());
        if (index == 0)
            painter.translate(0, titleOffset);
        for (const PlacedLine &placed : pages.at(index))
            placed.line.draw(&painter, placed.origin);
        painter.restore();

        if (index > 0) {  // the title page carries no number
            painter.setFont(numberFont);
            painter.drawText(QRectF(0, page.height() - margin, page.width(), margin),
                             Qt::AlignHCenter | Qt::AlignVCenter, QString::number(index + 1));
        }
    }
    painter.end();
    return true;
}

quint32 crc32(const QByteArray &data)
{
    static quint32 table[256];
    static bool ready = false;
    if (!ready) {
        for (quint32 n = 0; n < 256; ++n) {
            quint32 c = n;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[n] = c;
        }
        ready = true;
    }
    quint32 crc = 0xFFFFFFFFu;
    for (char byte : data)
        crc = table[(crc ^ static_cast<quint8>(byte)) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

void put16(QByteArray *out, quint16 v)
{
    out->append(char(v & 0xFF));
    out->append(char((v >> 8) & 0xFF));
}

void put32(QByteArray *out, quint32 v)
{
    put16(out, quint16(v & 0xFFFF));
    put16(out, quint16((v >> 16) & 0xFFFF));
}

// A ZIP writer. Entries are stored by default (the EPUB mimetype entry must be); Deflate
// compresses with zlib through qCompress, which wraps the raw deflate stream in a 4-byte length
// prefix, a 2-byte zlib header, and a 4-byte checksum.
class ZipWriter {
public:
    enum Method { Stored, Deflate };

    void add(const QString &name, const QByteArray &data, Method method = Stored)
    {
        QByteArray payload = data;
        quint16 methodCode = 0;
        if (method == Deflate && !data.isEmpty()) {
            const QByteArray zlib = qCompress(data, 9);
            if (zlib.size() > 10 && zlib.size() - 10 < data.size()) {
                payload = zlib.mid(6, zlib.size() - 10);
                methodCode = 8;
            }
        }
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const quint16 dosTime = quint16((now.time().hour() << 11) | (now.time().minute() << 5)
                                        | (now.time().second() / 2));
        const quint16 dosDate = quint16(((qMax(1980, now.date().year()) - 1980) << 9)
                                        | (now.date().month() << 5) | now.date().day());
        Entry entry;
        entry.name = name.toUtf8();
        entry.crc = crc32(data);
        entry.size = quint32(data.size());
        entry.packedSize = quint32(payload.size());
        entry.method = methodCode;
        entry.offset = quint32(body_.size());
        entry.dosTime = dosTime;
        entry.dosDate = dosDate;
        entries_.append(entry);

        put32(&body_, 0x04034B50u);
        put16(&body_, 20);       // version needed
        put16(&body_, 0x0800);   // flags: UTF-8 file names
        put16(&body_, methodCode);
        put16(&body_, dosTime);
        put16(&body_, dosDate);
        put32(&body_, entry.crc);
        put32(&body_, entry.packedSize);
        put32(&body_, entry.size);
        put16(&body_, quint16(entry.name.size()));
        put16(&body_, 0);        // extra field length
        body_.append(entry.name);
        body_.append(payload);
    }

    QByteArray finish() const
    {
        QByteArray out = body_;
        const quint32 centralStart = quint32(out.size());
        for (const Entry &e : entries_) {
            put32(&out, 0x02014B50u);
            put16(&out, 20);      // version made by
            put16(&out, 20);      // version needed
            put16(&out, 0x0800);
            put16(&out, e.method);
            put16(&out, e.dosTime);
            put16(&out, e.dosDate);
            put32(&out, e.crc);
            put32(&out, e.packedSize);
            put32(&out, e.size);
            put16(&out, quint16(e.name.size()));
            put16(&out, 0);       // extra
            put16(&out, 0);       // comment
            put16(&out, 0);       // disk number
            put16(&out, 0);       // internal attributes
            put32(&out, 0);       // external attributes
            put32(&out, e.offset);
            out.append(e.name);
        }
        const quint32 centralSize = quint32(out.size()) - centralStart;
        put32(&out, 0x06054B50u);
        put16(&out, 0);
        put16(&out, 0);
        put16(&out, quint16(entries_.size()));
        put16(&out, quint16(entries_.size()));
        put32(&out, centralSize);
        put32(&out, centralStart);
        put16(&out, 0);
        return out;
    }

private:
    struct Entry {
        QByteArray name;
        quint32 crc = 0;
        quint32 size = 0;
        quint32 packedSize = 0;
        quint16 method = 0;
        quint32 offset = 0;
        quint16 dosTime = 0;
        quint16 dosDate = 0;
    };
    QByteArray body_;
    QList<Entry> entries_;
};

QByteArray buildEpub(const Project &project, const QList<Chapter> &chapters)
{
    ZipWriter zip;
    // The mimetype entry must come first and must not be compressed.
    zip.add(QStringLiteral("mimetype"), QByteArrayLiteral("application/epub+zip"));
    zip.add(QStringLiteral("META-INF/container.xml"),
            QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                              "<container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">\n"
                              "  <rootfiles>\n"
                              "    <rootfile full-path=\"OEBPS/content.opf\" media-type=\"application/oebps-package+xml\"/>\n"
                              "  </rootfiles>\n</container>\n"));
    zip.add(QStringLiteral("OEBPS/style.css"), bookCss(false).toUtf8());

    QString titleBody = QStringLiteral("<h1 class=\"title\">%1</h1>\n").arg(escapeXml(project.title));
    if (!project.author.isEmpty())
        titleBody += QStringLiteral("<p class=\"author\">%1</p>\n").arg(escapeXml(project.author));
    zip.add(QStringLiteral("OEBPS/title.xhtml"),
            xhtmlPage(project.title, project.language, titleBody, true).toUtf8());

    QString manifestItems;
    QString spineItems = QStringLiteral("    <itemref idref=\"title\"/>\n");
    QString navItems;
    for (int i = 0; i < chapters.size(); ++i) {
        const QString file = QStringLiteral("chapter-%1.xhtml").arg(i + 1, 3, 10, QLatin1Char('0'));
        const QString body = QStringLiteral("<h2>%1</h2>\n").arg(escapeXml(chapters[i].title))
            + parasToXhtml(chapters[i].paras);
        zip.add(QStringLiteral("OEBPS/") + file,
                xhtmlPage(chapters[i].title, project.language, body, true).toUtf8());
        manifestItems += QStringLiteral("    <item id=\"ch%1\" href=\"%2\" media-type=\"application/xhtml+xml\"/>\n")
                             .arg(i + 1).arg(file);
        spineItems += QStringLiteral("    <itemref idref=\"ch%1\"/>\n").arg(i + 1);
        navItems += QStringLiteral("      <li><a href=\"%1\">%2</a></li>\n").arg(file, escapeXml(chapters[i].title));
    }

    const QString navBody = QStringLiteral("<nav epub:type=\"toc\" id=\"toc\">\n<h1>%1</h1>\n<ol>\n%2</ol>\n</nav>\n")
                                .arg(escapeXml(project.title), navItems);
    zip.add(QStringLiteral("OEBPS/nav.xhtml"),
            xhtmlPage(project.title, project.language, navBody, true).toUtf8());

    const QString modified = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ssZ"));
    const QString creator = project.author.isEmpty()
        ? QString()
        : QStringLiteral("    <dc:creator>%1</dc:creator>\n").arg(escapeXml(project.author));
    const QString opf = QStringLiteral(
                            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                            "<package xmlns=\"http://www.idpf.org/2007/opf\" version=\"3.0\" unique-identifier=\"bookid\" xml:lang=\"%1\">\n"
                            "  <metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\">\n"
                            "    <dc:identifier id=\"bookid\">urn:uuid:%2</dc:identifier>\n"
                            "    <dc:title>%3</dc:title>\n"
                            "    <dc:language>%1</dc:language>\n"
                            "%4"
                            "    <meta property=\"dcterms:modified\">%5</meta>\n"
                            "  </metadata>\n"
                            "  <manifest>\n"
                            "    <item id=\"nav\" href=\"nav.xhtml\" media-type=\"application/xhtml+xml\" properties=\"nav\"/>\n"
                            "    <item id=\"css\" href=\"style.css\" media-type=\"text/css\"/>\n"
                            "    <item id=\"title\" href=\"title.xhtml\" media-type=\"application/xhtml+xml\"/>\n"
                            "%6"
                            "  </manifest>\n"
                            "  <spine>\n%7  </spine>\n"
                            "</package>\n")
                            .arg(escapeXml(project.language), escapeXml(project.uid), escapeXml(project.title),
                                 creator, modified, manifestItems, spineItems);
    zip.add(QStringLiteral("OEBPS/content.opf"), opf.toUtf8());
    return zip.finish();
}

// DOCX (Office Open XML). The same paragraphs and the same Style numbers as the other
// formats, written as named styles so the writer can change them in Word: Title, Author,
// Heading 1 (chapters), Heading 2 to 4 (headings inside scenes), Normal, First Paragraph,
// Scene Break, and Footer. Lengths are in twips (twentieths of a point).

namespace Docx {

const char *const kW = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
const char *const kR = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";

QString twips(double points)
{
    return QString::number(qRound(points * 20.0));
}

QString halfPoints(double points)
{
    return QString::number(qRound(points * 2.0));
}

// The language attribute takes a tag such as en or en-GB. Anything else falls back to en.
QString language(const QString &projectLanguage)
{
    QString tag = projectLanguage.trimmed();
    tag.replace(QLatin1Char('_'), QLatin1Char('-'));
    static const QRegularExpression valid(QStringLiteral("^[A-Za-z]{2,3}(-[A-Za-z0-9]{2,8})*$"));
    return valid.match(tag).hasMatch() ? tag : QStringLiteral("en");
}

QString header()
{
    return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
}

// Text of a run. Tabs and line breaks are elements in Word, not characters.
QString runContent(const QString &text)
{
    QString out;
    QString current;
    auto flush = [&] {
        if (!current.isEmpty())
            out += QStringLiteral("<w:t xml:space=\"preserve\">%1</w:t>").arg(escapeXml(current));
        current.clear();
    };
    for (const QChar c : text) {
        if (c == QLatin1Char('\t')) {
            flush();
            out += QStringLiteral("<w:tab/>");
        } else if (c == QLatin1Char('\n') || c == QChar::LineSeparator || c == QChar::ParagraphSeparator) {
            flush();
            out += QStringLiteral("<w:br/>");
        } else {
            current += c;
        }
    }
    flush();
    return out;
}

QString runsXml(const Para &para)
{
    QString out;
    for (const Run &run : para.runs) {
        const QString content = runContent(run.text);
        if (content.isEmpty())
            continue;
        QString props;
        if (run.bold)
            props += QStringLiteral("<w:b/><w:bCs/>");
        if (run.italic)
            props += QStringLiteral("<w:i/><w:iCs/>");
        out += QStringLiteral("<w:r>%1%2</w:r>")
                   .arg(props.isEmpty() ? QString() : QStringLiteral("<w:rPr>%1</w:rPr>").arg(props), content);
    }
    return out;
}

QString plainText(const Para &para)
{
    QString text;
    for (const Run &run : para.runs)
        text += run.text;
    return text;
}

QString paragraph(const QString &style, const QString &runs)
{
    return QStringLiteral("<w:p><w:pPr><w:pStyle w:val=\"%1\"/></w:pPr>%2</w:p>").arg(style, runs);
}

QString textRun(const QString &text)
{
    const QString content = runContent(text);
    return content.isEmpty() ? QString() : QStringLiteral("<w:r>%1</w:r>").arg(content);
}

QString documentXml(const Project &project, const QList<Chapter> &chapters)
{
    QString body;
    body += paragraph(QStringLiteral("Title"), textRun(project.title));
    if (!project.author.isEmpty())
        body += paragraph(QStringLiteral("Author"), textRun(project.author));

    for (const Chapter &chapter : chapters) {
        body += paragraph(QStringLiteral("Heading1"), textRun(chapter.title));
        bool afterBreak = true;  // no indent after a heading or a scene break
        for (const Para &para : chapter.paras) {
            if (para.sceneBreak) {
                body += paragraph(QStringLiteral("SceneBreak"), textRun(QStringLiteral("* * *")));
                afterBreak = true;
            } else if (para.heading > 0) {
                const int level = qBound(2, para.heading + 1, 4);
                body += paragraph(QStringLiteral("Heading%1").arg(level), textRun(plainText(para)));
                afterBreak = true;
            } else {
                body += paragraph(afterBreak ? QStringLiteral("FirstParagraph") : QStringLiteral("Normal"),
                                  runsXml(para));
                afterBreak = false;
            }
        }
    }

    const QString margin = twips(Style::pageMarginMm / 25.4 * 72.0);
    const QString section = QStringLiteral(
                                "<w:sectPr>"
                                "<w:footerReference w:type=\"default\" r:id=\"rIdFooter\"/>"
                                "<w:footerReference w:type=\"first\" r:id=\"rIdFooterFirst\"/>"
                                "<w:pgSz w:w=\"11906\" w:h=\"16838\"/>"  // A4
                                "<w:pgMar w:top=\"%1\" w:right=\"%1\" w:bottom=\"%1\" w:left=\"%1\" "
                                "w:header=\"709\" w:footer=\"567\" w:gutter=\"0\"/>"
                                "<w:titlePg/>"  // the title page carries no number
                                "</w:sectPr>")
                                .arg(margin);
    return header()
        + QStringLiteral("<w:document xmlns:w=\"%1\" xmlns:r=\"%2\"><w:body>%3%4</w:body></w:document>\n")
              .arg(QLatin1String(kW), QLatin1String(kR), body, section);
}

// One paragraph style. Elements follow the order the schema requires.
struct ParagraphStyle {
    QString id;
    QString name;
    QString basedOn = QStringLiteral("Normal");
    QString next;
    bool isDefault = false;
    bool custom = false;
    bool pageBreakBefore = false;
    bool keepNext = false;
    double beforePt = 0;
    double afterPt = 0;
    double linePt = 0;          // minimum line height; 0 inherits
    bool singleSpaced = false;  // line height from the font, for the footer
    double indentPt = -1;       // first-line indent; negative inherits
    QString align;              // left, center
    int outline = -1;
    double sizePt = 0;          // 0 inherits
    bool bold = false;
    bool setBold = false;       // write <w:b w:val="0"/> when not bold, to undo an inherited bold
};

QString styleXml(const ParagraphStyle &st)
{
    QString out = QStringLiteral("<w:style w:type=\"paragraph\"%1%2 w:styleId=\"%3\"><w:name w:val=\"%4\"/>")
                      .arg(st.isDefault ? QStringLiteral(" w:default=\"1\"") : QString(),
                           st.custom ? QStringLiteral(" w:customStyle=\"1\"") : QString(), st.id, st.name);
    if (!st.isDefault)
        out += QStringLiteral("<w:basedOn w:val=\"%1\"/>").arg(st.basedOn);
    if (!st.next.isEmpty())
        out += QStringLiteral("<w:next w:val=\"%1\"/>").arg(st.next);
    out += QStringLiteral("<w:qFormat/>");

    QString ppr;
    if (st.keepNext)
        ppr += QStringLiteral("<w:keepNext/>");
    if (st.pageBreakBefore)
        ppr += QStringLiteral("<w:pageBreakBefore/>");
    if (st.linePt > 0 || st.singleSpaced || st.beforePt > 0 || st.afterPt > 0) {
        QString spacing = QStringLiteral(" w:before=\"%1\" w:after=\"%2\"").arg(twips(st.beforePt), twips(st.afterPt));
        if (st.singleSpaced)
            spacing += QStringLiteral(" w:line=\"240\" w:lineRule=\"auto\"");
        else if (st.linePt > 0)
            spacing += QStringLiteral(" w:line=\"%1\" w:lineRule=\"atLeast\"").arg(twips(st.linePt));
        ppr += QStringLiteral("<w:spacing%1/>").arg(spacing);
    }
    if (st.indentPt >= 0)
        ppr += QStringLiteral("<w:ind w:firstLine=\"%1\"/>").arg(twips(st.indentPt));
    if (!st.align.isEmpty())
        ppr += QStringLiteral("<w:jc w:val=\"%1\"/>").arg(st.align);
    if (st.outline >= 0)
        ppr += QStringLiteral("<w:outlineLvl w:val=\"%1\"/>").arg(st.outline);
    if (!ppr.isEmpty())
        out += QStringLiteral("<w:pPr>%1</w:pPr>").arg(ppr);

    QString rpr;
    if (st.setBold)
        rpr += st.bold ? QStringLiteral("<w:b/><w:bCs/>") : QStringLiteral("<w:b w:val=\"0\"/><w:bCs w:val=\"0\"/>");
    if (st.sizePt > 0)
        rpr += QStringLiteral("<w:sz w:val=\"%1\"/><w:szCs w:val=\"%1\"/>").arg(halfPoints(st.sizePt));
    if (!rpr.isEmpty())
        out += QStringLiteral("<w:rPr>%1</w:rPr>").arg(rpr);
    return out + QStringLiteral("</w:style>");
}

QString stylesXml(const QString &lang)
{
    using namespace Style;
    const QString font = families().first();
    auto line = [](double sizePt, double lineHeight) { return sizePt * lineHeight; };

    QList<ParagraphStyle> styles;

    ParagraphStyle normal;
    normal.id = QStringLiteral("Normal");
    normal.name = QStringLiteral("Normal");
    normal.isDefault = true;
    normal.indentPt = bodyPt * indent;
    normal.align = QStringLiteral("left");
    styles << normal;

    ParagraphStyle first;
    first.id = QStringLiteral("FirstParagraph");
    first.name = QStringLiteral("First Paragraph");
    first.indentPt = 0;
    styles << first;

    const double titlePt = bodyPt * titleSize;
    ParagraphStyle title;
    title.id = QStringLiteral("Title");
    title.name = QStringLiteral("Title");
    title.next = QStringLiteral("Author");
    title.beforePt = titlePt * titleTop;
    title.linePt = line(titlePt, headingLine);
    title.indentPt = 0;
    title.align = QStringLiteral("center");
    title.sizePt = titlePt;
    title.setBold = true;
    styles << title;

    const double authorPt = bodyPt * authorSize;
    ParagraphStyle author;
    author.id = QStringLiteral("Author");
    author.name = QStringLiteral("Author");
    author.custom = true;
    author.beforePt = authorPt * authorTop;
    author.linePt = line(authorPt, headingLine);
    author.indentPt = 0;
    author.align = QStringLiteral("center");
    author.sizePt = authorPt;
    styles << author;

    const double chapterPt = bodyPt * chapterSize;
    ParagraphStyle chapter;
    chapter.id = QStringLiteral("Heading1");
    chapter.name = QStringLiteral("heading 1");
    chapter.next = QStringLiteral("FirstParagraph");
    chapter.keepNext = true;
    chapter.pageBreakBefore = true;
    chapter.beforePt = chapterPt * chapterTop;
    chapter.afterPt = chapterPt * chapterBottom;
    chapter.linePt = line(chapterPt, headingLine);
    chapter.indentPt = 0;
    chapter.align = QStringLiteral("center");
    chapter.outline = 0;
    chapter.sizePt = chapterPt;
    chapter.setBold = true;
    styles << chapter;

    const double subPt = bodyPt * subheadingSize;
    for (int level = 2; level <= 4; ++level) {
        ParagraphStyle sub;
        sub.id = QStringLiteral("Heading%1").arg(level);
        sub.name = QStringLiteral("heading %1").arg(level);
        sub.next = QStringLiteral("FirstParagraph");
        sub.keepNext = true;
        sub.beforePt = subPt * subheadingTop;
        sub.afterPt = subPt * subheadingBottom;
        sub.linePt = line(subPt, headingLine);
        sub.indentPt = 0;
        sub.align = QStringLiteral("left");
        sub.outline = level - 1;
        sub.sizePt = subPt;
        sub.bold = true;
        sub.setBold = true;
        styles << sub;
    }

    ParagraphStyle sceneBreak;
    sceneBreak.id = QStringLiteral("SceneBreak");
    sceneBreak.name = QStringLiteral("Scene Break");
    sceneBreak.custom = true;
    sceneBreak.next = QStringLiteral("FirstParagraph");
    sceneBreak.beforePt = bodyPt * sceneBreakMargin;
    sceneBreak.afterPt = bodyPt * sceneBreakMargin;
    sceneBreak.indentPt = 0;
    sceneBreak.align = QStringLiteral("center");
    styles << sceneBreak;

    ParagraphStyle footer;
    footer.id = QStringLiteral("Footer");
    footer.name = QStringLiteral("footer");
    footer.singleSpaced = true;
    footer.indentPt = 0;
    footer.align = QStringLiteral("center");
    footer.sizePt = 10;
    styles << footer;

    QString out = header();
    out += QStringLiteral("<w:styles xmlns:w=\"%1\">").arg(QLatin1String(kW));
    out += QStringLiteral("<w:docDefaults><w:rPrDefault><w:rPr>"
                          "<w:rFonts w:ascii=\"%1\" w:hAnsi=\"%1\" w:eastAsia=\"%1\" w:cs=\"%1\"/>"
                          "<w:sz w:val=\"%2\"/><w:szCs w:val=\"%2\"/><w:lang w:val=\"%3\"/>"
                          "</w:rPr></w:rPrDefault>"
                          "<w:pPrDefault><w:pPr><w:spacing w:before=\"0\" w:after=\"0\" w:line=\"%4\" w:lineRule=\"atLeast\"/>"
                          "</w:pPr></w:pPrDefault></w:docDefaults>")
               .arg(escapeXml(font), halfPoints(bodyPt), escapeXml(lang), twips(bodyPt * bodyLine));
    out += QStringLiteral("<w:style w:type=\"character\" w:default=\"1\" w:styleId=\"DefaultParagraphFont\">"
                          "<w:name w:val=\"Default Paragraph Font\"/><w:uiPriority w:val=\"1\"/><w:semiHidden/>"
                          "</w:style>");
    for (const ParagraphStyle &st : std::as_const(styles))
        out += styleXml(st);
    out += QStringLiteral("</w:styles>\n");
    return out;
}

// compatibilityMode 14 is Word 2010. From 15 (Word 2013) on, LibreOffice drops the space above a
// paragraph at the top of a page even after a page break, which would remove the drop above
// every chapter title. The cost is that Word shows "Compatibility Mode" in the title bar.
QString settingsXml()
{
    return header()
        + QStringLiteral("<w:settings xmlns:w=\"%1\"><w:zoom w:percent=\"100\"/><w:defaultTabStop w:val=\"720\"/>"
                         "<w:characterSpacingControl w:val=\"doNotCompress\"/>"
                         "<w:compat><w:compatSetting w:name=\"compatibilityMode\" "
                         "w:uri=\"http://schemas.microsoft.com/office/word\" w:val=\"14\"/></w:compat>"
                         "</w:settings>\n")
              .arg(QLatin1String(kW));
}

QString fontTableXml()
{
    // The first family of the book style, with a serif stand-in for computers that lack it.
    const QStringList &list = Style::families();
    return header()
        + QStringLiteral("<w:fonts xmlns:w=\"%1\"><w:font w:name=\"%2\"><w:altName w:val=\"%3\"/>"
                         "<w:charset w:val=\"00\"/><w:family w:val=\"roman\"/><w:pitch w:val=\"variable\"/></w:font>"
                         "</w:fonts>\n")
              .arg(QLatin1String(kW), escapeXml(list.at(0)), escapeXml(list.at(1)));
}

QString footerXml(bool withNumber)
{
    const QString content = withNumber
        ? QStringLiteral("<w:fldSimple w:instr=\" PAGE \"><w:r><w:t>2</w:t></w:r></w:fldSimple>")
        : QString();
    return header()
        + QStringLiteral("<w:ftr xmlns:w=\"%1\" xmlns:r=\"%2\"><w:p><w:pPr><w:pStyle w:val=\"Footer\"/></w:pPr>%3</w:p></w:ftr>\n")
              .arg(QLatin1String(kW), QLatin1String(kR), content);
}

QList<QPair<QString, QByteArray>> parts(const Project &project, const QList<Chapter> &chapters)
{
    const QString lang = language(project.language);
    const QString now = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ssZ"));
    const QString wordRels = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QString mainType = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");

    QList<QPair<QString, QByteArray>> out;
    out.append({QStringLiteral("[Content_Types].xml"),
            (header()
             + QStringLiteral("<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                              "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                              "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                              "<Override PartName=\"/word/document.xml\" ContentType=\"%1document.main+xml\"/>"
                              "<Override PartName=\"/word/styles.xml\" ContentType=\"%1styles+xml\"/>"
                              "<Override PartName=\"/word/settings.xml\" ContentType=\"%1settings+xml\"/>"
                              "<Override PartName=\"/word/fontTable.xml\" ContentType=\"%1fontTable+xml\"/>"
                              "<Override PartName=\"/word/footer1.xml\" ContentType=\"%1footer+xml\"/>"
                              "<Override PartName=\"/word/footer2.xml\" ContentType=\"%1footer+xml\"/>"
                              "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
                              "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/>"
                              "</Types>\n")
                   .arg(mainType))
                .toUtf8()});
    out.append({QStringLiteral("_rels/.rels"),
            (header()
             + QStringLiteral("<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                              "<Relationship Id=\"rId1\" Type=\"%1officeDocument\" Target=\"word/document.xml\"/>"
                              "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
                              "<Relationship Id=\"rId3\" Type=\"%1extended-properties\" Target=\"docProps/app.xml\"/>"
                              "</Relationships>\n")
                   .arg(wordRels))
                .toUtf8()});
    out.append({QStringLiteral("word/_rels/document.xml.rels"),
            (header()
             + QStringLiteral("<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                              "<Relationship Id=\"rIdStyles\" Type=\"%1styles\" Target=\"styles.xml\"/>"
                              "<Relationship Id=\"rIdSettings\" Type=\"%1settings\" Target=\"settings.xml\"/>"
                              "<Relationship Id=\"rIdFonts\" Type=\"%1fontTable\" Target=\"fontTable.xml\"/>"
                              "<Relationship Id=\"rIdFooter\" Type=\"%1footer\" Target=\"footer1.xml\"/>"
                              "<Relationship Id=\"rIdFooterFirst\" Type=\"%1footer\" Target=\"footer2.xml\"/>"
                              "</Relationships>\n")
                   .arg(wordRels))
                .toUtf8()});
    out.append({QStringLiteral("word/document.xml"), documentXml(project, chapters).toUtf8()});
    out.append({QStringLiteral("word/styles.xml"), stylesXml(lang).toUtf8()});
    out.append({QStringLiteral("word/settings.xml"), settingsXml().toUtf8()});
    out.append({QStringLiteral("word/fontTable.xml"), fontTableXml().toUtf8()});
    out.append({QStringLiteral("word/footer1.xml"), footerXml(true).toUtf8()});
    out.append({QStringLiteral("word/footer2.xml"), footerXml(false).toUtf8()});

    const QString creator = project.author.isEmpty()
        ? QString()
        : QStringLiteral("<dc:creator>%1</dc:creator>").arg(escapeXml(project.author));
    out.append({QStringLiteral("docProps/core.xml"),
            (header()
             + QStringLiteral("<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
                              "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" "
                              "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
                              "<dc:title>%1</dc:title>%2<dc:language>%3</dc:language>"
                              "<dcterms:created xsi:type=\"dcterms:W3CDTF\">%4</dcterms:created>"
                              "<dcterms:modified xsi:type=\"dcterms:W3CDTF\">%4</dcterms:modified>"
                              "</cp:coreProperties>\n")
                   .arg(escapeXml(project.title), creator, escapeXml(lang), now))
                .toUtf8()});
    out.append({QStringLiteral("docProps/app.xml"),
            (header()
             + QStringLiteral("<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\">"
                              "<Application>Novelist</Application></Properties>\n"))
                .toUtf8()});
    return out;
}

QByteArray build(const Project &project, const QList<Chapter> &chapters)
{
    ZipWriter zip;
    for (const auto &part : parts(project, chapters))
        zip.add(part.first, part.second, ZipWriter::Deflate);
    return zip.finish();
}

}  // namespace Docx

QString buildMarkdown(const Project &project)
{
    QString out = QStringLiteral("# %1\n\n").arg(MarkdownIO::escapeText(project.title));
    if (!project.author.isEmpty())
        out += QStringLiteral("*%1*\n\n").arg(MarkdownIO::escapeText(project.author));
    for (const ChapterNode &chapter : project.chapters) {
        out += QStringLiteral("## %1\n\n").arg(MarkdownIO::escapeText(chapter.title));
        bool firstScene = true;
        for (const SceneNode &scene : chapter.scenes) {
            const QString text = project.sceneMarkdown.value(scene.id).trimmed();
            if (text.isEmpty())
                continue;
            if (!firstScene)
                out += QStringLiteral("* * *\n\n");
            out += text + QStringLiteral("\n\n");
            firstScene = false;
        }
    }
    return out.trimmed() + QLatin1Char('\n');
}

bool writeBytes(const QString &path, const QByteArray &bytes, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        if (error)
            *error = QObject::tr("Could not write %1: %2").arg(path, file.errorString());
        return false;
    }
    return true;
}

}  // namespace

bool formatFromPath(const QString &path, Format *format)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QLatin1String("md") || suffix == QLatin1String("markdown"))
        *format = Format::Markdown;
    else if (suffix == QLatin1String("html") || suffix == QLatin1String("htm"))
        *format = Format::Html;
    else if (suffix == QLatin1String("pdf"))
        *format = Format::Pdf;
    else if (suffix == QLatin1String("odt"))
        *format = Format::Odt;
    else if (suffix == QLatin1String("epub"))
        *format = Format::Epub;
    else if (suffix == QLatin1String("docx"))
        *format = Format::Docx;
    else
        return false;
    return true;
}

QList<QPair<QString, QByteArray>> docxParts(const Project &project)
{
    return Docx::parts(project, compile(project));
}

bool exportProject(const Project &project, Format format, const QString &path, QString *error)
{
    switch (format) {
    case Format::Markdown:
        return writeBytes(path, buildMarkdown(project).toUtf8(), error);
    case Format::Html:
        return writeBytes(path, singleHtml(project, compile(project)).toUtf8(), error);
    case Format::Epub:
        return writeBytes(path, buildEpub(project, compile(project)), error);
    case Format::Docx:
        return writeBytes(path, Docx::build(project, compile(project)), error);
    case Format::Odt: {
        QTextDocument doc;
        buildDocument(&doc, project, compile(project), 96.0, QTextBlockFormat::MinimumHeight);  // the ODF writer assumes 96 dpi
        QTextDocumentWriter writer(path, "odf");
        if (!writer.write(&doc)) {
            if (error)
                *error = QObject::tr("Could not write %1").arg(path);
            return false;
        }
        return true;
    }
    case Format::Pdf: {
        const bool ok = writePdf(project, compile(project), path);
        // The writer flushes the file when it is destroyed, which happened inside writePdf.
        if (!ok || QFileInfo(path).size() == 0) {
            if (error)
                *error = QObject::tr("Could not write %1").arg(path);
            return false;
        }
        return true;
    }
    }
    return false;
}

}  // namespace Exporter
