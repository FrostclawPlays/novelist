// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QHash>
#include <QSet>
#include <QStringList>
#include <memory>

#include "spellchecker.h"

// A dictionary with a few words, for tests that must not depend on what is installed.
class FakeBackend : public SpellBackend {
public:
    QStringList tags{QStringLiteral("de_DE"), QStringLiteral("en_GB"), QStringLiteral("en_US")};
    QSet<QString> known;  // lowercase words
    QHash<QString, QStringList> suggestionMap;  // lowercase misspelling -> suggestions
    QString current;
    mutable int checks = 0;

    FakeBackend()
    {
        for (const char *word : {"the", "quick", "brown", "fox", "jumps", "over", "lazy", "dog", "said", "stop",
                                 "it's", "don't", "a", "well", "known", "thing", "train", "left", "another",
                                 "came", "nothing", "happened", "here", "and", "then", "she", "he", "walked",
                                 "home", "was", "is", "to", "of", "in", "second", "line", "scene"})
            known.insert(QString::fromLatin1(word));
        suggestionMap.insert(QStringLiteral("brwon"), {QStringLiteral("brown"), QStringLiteral("brawn")});
    }

    QStringList languages() const override { return tags; }
    bool setLanguage(const QString &tag) override
    {
        if (!tags.contains(tag))
            return false;
        current = tag;
        return true;
    }
    bool isCorrect(const QString &word) const override
    {
        ++checks;
        return known.contains(word.toLower());
    }
    QStringList suggestions(const QString &word) const override { return suggestionMap.value(word.toLower()); }
};

inline std::unique_ptr<SpellBackend> makeFakeBackend(FakeBackend **raw = nullptr)
{
    auto backend = std::make_unique<FakeBackend>();
    if (raw)
        *raw = backend.get();
    return backend;
}
