// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <memory>

// What the checker needs from a dictionary library. Enchant (Linux) and the Windows spell
// checker are the real implementations; the tests use a small fake.
class SpellBackend {
public:
    virtual ~SpellBackend() = default;
    // The name of the library, for the About dialog.
    virtual QString name() const { return QStringLiteral("Spell checker"); }
    // Language tags of the installed dictionaries, such as "en_US".
    virtual QStringList languages() const = 0;
    // Selects a dictionary by one of the tags above. Returns false if it cannot be loaded.
    virtual bool setLanguage(const QString &tag) = 0;
    virtual bool isCorrect(const QString &word) const = 0;
    virtual QStringList suggestions(const QString &word) const = 0;
};

// The backend of this platform (Enchant, or the Windows spell checker), or null when the
// program was built without one or the library cannot be started.
std::unique_ptr<SpellBackend> createSystemBackend();

#ifdef NOVELIST_HAS_WINDOWS_SPELLCHECK
std::unique_ptr<SpellBackend> createWindowsSpellBackend();  // spellbackend_windows.cpp
#endif

// Spell checking for the manuscript: the dictionary of the project's language plus the
// words the writer added to the project (character names, invented places) and the
// words ignored for this session.
class SpellChecker : public QObject {
    Q_OBJECT
public:
    // A word found in a piece of text: start offset and length in characters.
    struct Span {
        int start = 0;
        int length = 0;
    };

    explicit SpellChecker(QObject *parent = nullptr);
    explicit SpellChecker(std::unique_ptr<SpellBackend> backend, QObject *parent = nullptr);

    // Replaces the dictionary library, for tests. Resets the language.
    void setBackend(std::unique_ptr<SpellBackend> backend);

    // True when a dictionary library is present, even if it has no dictionaries.
    bool hasBackend() const { return backend_ != nullptr; }
    // The name of the dictionary library, or an empty string without one.
    QString backendName() const { return backend_ ? backend_->name() : QString(); }
    QStringList languages() const;

    // Picks the dictionary that fits a language such as "en", "en-GB", or "de_AT". A language
    // without a region gets the usual dictionary of that language (en gives en_US). A region
    // that is not installed falls back to any dictionary of the same language. Returns the
    // tag, or an empty string when nothing fits.
    static QString matchLanguage(const QString &requested, const QStringList &available);

    // Uses the dictionary that matches the language. Returns false when there is none, and
    // then nothing is marked as misspelled.
    bool setLanguage(const QString &requested);
    QString language() const { return language_; }

    bool enabled() const { return enabled_; }
    void setEnabled(bool on);
    bool isActive() const { return enabled_ && !language_.isEmpty(); }

    // The words that belong to this project. The list is kept sorted, without duplicates
    // (compared without regard to case).
    QStringList personalWords() const { return personalWords_; }
    void setPersonalWords(const QStringList &words);
    void addWord(const QString &word);
    void removeWords(const QStringList &words);
    // Accepts a word until the program closes or clearIgnoredWords() is called.
    void ignoreWord(const QString &word);
    void clearIgnoredWords();

    // Words that are not in the dictionary, the project list, or the ignore list.
    bool isCorrect(const QString &word) const;
    QStringList suggestions(const QString &word, int limit = 8) const;

    // The words in a paragraph of text, as ranges. Apostrophes between letters belong to the
    // word (don't), hyphens and dashes separate words. Words with digits are included.
    static QList<Span> words(const QString &text);
    // The words of a paragraph that are misspelled. Single letters and words with digits are
    // never reported. Empty when spell checking is not active.
    QList<Span> misspellings(const QString &text) const;

    // True while changed() is being delivered. Redrawing the marks makes a document report
    // contentsChanged even though its text is the same; listeners that treat that signal as
    // an edit use this to tell the two apart.
    bool isRefreshing() const { return refreshing_; }

signals:
    // The dictionary, the word lists, or the on/off state changed, so marks must be redrawn.
    void changed();
    // The project word list changed (added or removed words), so the project must be saved.
    void personalWordsChanged();

private:
    void notifyChanged();
    static QString fold(const QString &word);
    static QString straighten(const QString &word);

    std::unique_ptr<SpellBackend> backend_;
    QString language_;
    bool enabled_ = true;
    bool refreshing_ = false;
    QStringList personalWords_;
    QSet<QString> personalFolded_;
    QSet<QString> ignoredFolded_;
    mutable QHash<QString, bool> cache_;
};
