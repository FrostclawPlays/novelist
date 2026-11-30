// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "diff.h"

#include <QHash>
#include <algorithm>

namespace Diff {

namespace {

bool isWordStart(QChar c)
{
    return c.isLetterOrNumber();
}

bool isWordPart(QChar c)
{
    return c.isLetterOrNumber() || c.isMark();
}

bool isInnerMark(QChar c)
{
    return c == QLatin1Char('\'') || c == QChar(0x2019) || c == QLatin1Char('-');
}

bool isBlank(QChar c)
{
    return c != QLatin1Char('\n') && c.isSpace();
}

class Interner {
public:
    QList<int> ids(const QStringList &items)
    {
        QList<int> result;
        result.reserve(items.size());
        for (const QString &item : items) {
            auto it = table_.find(item);
            if (it == table_.end())
                it = table_.insert(item, table_.size());
            result.append(it.value());
        }
        return result;
    }

private:
    QHash<QString, int> table_;
};

// Lines including their line break, so the pieces add up to the text exactly.
QStringList splitLines(const QString &text)
{
    QStringList lines;
    int start = 0;
    while (start < text.size()) {
        const int end = text.indexOf(QLatin1Char('\n'), start);
        if (end < 0) {
            lines << text.mid(start);
            break;
        }
        lines << text.mid(start, end - start + 1);
        start = end + 1;
    }
    return lines;
}

struct Segment {
    bool equal = true;
    QString text;      // for an equal segment
    QString removed;   // for a changed one
    QString added;
};

void appendEqual(QList<Segment> *segments, const QString &text)
{
    if (text.isEmpty())
        return;
    if (!segments->isEmpty() && segments->last().equal)
        segments->last().text += text;
    else
        segments->append({true, text, QString(), QString()});
}

void appendChange(QList<Segment> *segments, const QString &removed, const QString &added)
{
    if (removed.isEmpty() && added.isEmpty())
        return;
    if (segments->isEmpty() || segments->last().equal)
        segments->append({false, QString(), QString(), QString()});
    segments->last().removed += removed;
    segments->last().added += added;
}

void compareWords(const QString &before, const QString &after, QList<Segment> *segments, bool *exact)
{
    const QStringList a = tokens(before);
    const QStringList b = tokens(after);
    Interner interner;
    const QList<int> ia = interner.ids(a);
    const QList<int> ib = interner.ids(b);
    bool stepExact = true;
    const QList<Op> script = editScript(ia, ib, &stepExact);
    if (!stepExact)
        *exact = false;

    int i = 0;
    int j = 0;
    QString removed;
    QString added;
    auto flush = [&] {
        appendChange(segments, removed, added);
        removed.clear();
        added.clear();
    };
    for (const Op op : script) {
        switch (op) {
        case Op::Equal:
            flush();
            appendEqual(segments, a.at(i));
            ++i;
            ++j;
            break;
        case Op::Delete:
            removed += a.at(i++);
            break;
        case Op::Insert:
            added += b.at(j++);
            break;
        }
    }
    flush();
}

bool isLoneSpace(const QString &text)
{
    if (text.isEmpty())
        return false;
    for (const QChar c : text) {
        if (!isBlank(c))
            return false;
    }
    return true;
}

}  // namespace

QStringList tokens(const QString &text)
{
    QStringList result;
    const int size = text.size();
    int i = 0;
    while (i < size) {
        const QChar c = text.at(i);
        int end = i + 1;
        if (isWordStart(c)) {
            while (end < size) {
                const QChar d = text.at(end);
                if (isWordPart(d))
                    ++end;
                else if (isInnerMark(d) && end + 1 < size && isWordStart(text.at(end + 1)))
                    ++end;
                else
                    break;
            }
        } else if (isBlank(c)) {
            while (end < size && isBlank(text.at(end)))
                ++end;
        } else if (c.isHighSurrogate() && end < size && text.at(end).isLowSurrogate()) {
            ++end;
        }
        result << text.mid(i, end - i);
        i = end;
    }
    return result;
}

int wordCount(const QString &text)
{
    int count = 0;
    for (const QString &token : tokens(text)) {
        if (isWordStart(token.at(0)))
            ++count;
    }
    return count;
}

QList<Op> editScript(const QList<int> &a, const QList<int> &b, bool *exact, int maxEdits)
{
    if (exact)
        *exact = true;
    const int n = a.size();
    const int m = b.size();

    int prefix = 0;
    while (prefix < n && prefix < m && a.at(prefix) == b.at(prefix))
        ++prefix;
    int suffix = 0;
    while (suffix < n - prefix && suffix < m - prefix && a.at(n - 1 - suffix) == b.at(m - 1 - suffix))
        ++suffix;
    const int N = n - prefix - suffix;
    const int M = m - prefix - suffix;

    QList<Op> script;
    script.reserve(n + m);
    for (int i = 0; i < prefix; ++i)
        script.append(Op::Equal);

    auto replaceMiddle = [&] {
        for (int i = 0; i < N; ++i)
            script.append(Op::Delete);
        for (int j = 0; j < M; ++j)
            script.append(Op::Insert);
    };

    if (N == 0 || M == 0) {
        replaceMiddle();
    } else {
        // Myers' O(ND) algorithm. v[k] is the furthest x reached on diagonal k = x - y.
        const int maxD = std::min(N + M, maxEdits);
        const int offset = maxD + 1;
        QList<int> v(2 * maxD + 3, 0);
        // trace[d] holds v as it was before round d, for the diagonals -(d+1)..d+1.
        QList<QList<int>> trace;
        int found = -1;
        for (int d = 0; d <= maxD && found < 0; ++d) {
            QList<int> window(2 * d + 3);
            for (int k = -d - 1; k <= d + 1; ++k)
                window[k + d + 1] = v.at(offset + k);
            trace.append(window);
            for (int k = -d; k <= d; k += 2) {
                int x;
                if (k == -d || (k != d && v.at(offset + k - 1) < v.at(offset + k + 1)))
                    x = v.at(offset + k + 1);
                else
                    x = v.at(offset + k - 1) + 1;
                int y = x - k;
                while (x < N && y < M && a.at(prefix + x) == b.at(prefix + y)) {
                    ++x;
                    ++y;
                }
                v[offset + k] = x;
                if (x >= N && y >= M) {
                    found = d;
                    break;
                }
            }
        }
        if (found < 0) {
            if (exact)
                *exact = false;
            replaceMiddle();
        } else {
            QList<Op> reversed;
            reversed.reserve(N + M);
            int x = N;
            int y = M;
            for (int d = found; d >= 0; --d) {
                const QList<int> &before = trace.at(d);
                auto at = [&](int k) { return before.at(k + d + 1); };
                const int k = x - y;
                int prevK;
                if (k == -d || (k != d && at(k - 1) < at(k + 1)))
                    prevK = k + 1;
                else
                    prevK = k - 1;
                const int prevX = at(prevK);
                const int prevY = prevX - prevK;
                while (x > prevX && y > prevY) {
                    reversed.append(Op::Equal);
                    --x;
                    --y;
                }
                if (d > 0)
                    reversed.append(x == prevX ? Op::Insert : Op::Delete);
                x = prevX;
                y = prevY;
            }
            for (int i = reversed.size() - 1; i >= 0; --i)
                script.append(reversed.at(i));
        }
    }

    for (int i = 0; i < suffix; ++i)
        script.append(Op::Equal);
    return script;
}

Result compare(const QString &before, const QString &after)
{
    Result result;
    bool exact = true;

    // Paragraphs first: lines that are the same on both sides need no closer look.
    const QStringList linesA = splitLines(before);
    const QStringList linesB = splitLines(after);
    Interner interner;
    bool lineExact = true;
    const QList<Op> script = editScript(interner.ids(linesA), interner.ids(linesB), &lineExact);
    if (!lineExact)
        exact = false;

    QList<Segment> segments;
    int i = 0;
    int j = 0;
    QString removed;
    QString added;
    auto flush = [&] {
        if (removed.isEmpty() && added.isEmpty())
            return;
        compareWords(removed, added, &segments, &exact);
        removed.clear();
        added.clear();
    };
    for (const Op op : script) {
        switch (op) {
        case Op::Equal:
            flush();
            appendEqual(&segments, linesA.at(i));
            ++i;
            ++j;
            break;
        case Op::Delete:
            removed += linesA.at(i++);
            break;
        case Op::Insert:
            added += linesB.at(j++);
            break;
        }
    }
    flush();

    // A lone space between two changes belongs to the change.
    QList<Segment> merged;
    for (int s = 0; s < segments.size(); ++s) {
        const Segment &segment = segments.at(s);
        const bool bridge = segment.equal && isLoneSpace(segment.text) && !merged.isEmpty()
            && !merged.last().equal && s + 1 < segments.size() && !segments.at(s + 1).equal;
        if (bridge) {
            merged.last().removed += segment.text + segments.at(s + 1).removed;
            merged.last().added += segment.text + segments.at(s + 1).added;
            ++s;
        } else {
            merged.append(segment);
        }
    }

    for (const Segment &segment : std::as_const(merged)) {
        if (segment.equal) {
            result.pieces.append({Op::Equal, segment.text});
            continue;
        }
        ++result.changes;
        if (!segment.removed.isEmpty()) {
            result.pieces.append({Op::Delete, segment.removed});
            result.wordsRemoved += wordCount(segment.removed);
        }
        if (!segment.added.isEmpty()) {
            result.pieces.append({Op::Insert, segment.added});
            result.wordsAdded += wordCount(segment.added);
        }
    }
    result.approximate = !exact;
    return result;
}

QString beforeText(const Result &result)
{
    QString text;
    for (const Piece &piece : result.pieces) {
        if (piece.op != Op::Insert)
            text += piece.text;
    }
    return text;
}

QString afterText(const Result &result)
{
    QString text;
    for (const Piece &piece : result.pieces) {
        if (piece.op != Op::Delete)
            text += piece.text;
    }
    return text;
}

}  // namespace Diff
