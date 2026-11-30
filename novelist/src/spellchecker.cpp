// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

#include "spellchecker.h"

#include <algorithm>

#ifdef NOVELIST_HAS_ENCHANT
#include <enchant.h>
#endif

namespace {

bool isApostrophe(QChar c)
{
    return c == QLatin1Char('\'') || c == QChar(0x2019) || c == QChar(0x02BC);
}

bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c.isMark();
}

#ifdef NOVELIST_HAS_ENCHANT
class EnchantBackend : public SpellBackend {
public:
    explicit EnchantBackend(EnchantBroker *broker)
        : broker_(broker)
    {
    }

    ~EnchantBackend() override
    {
        if (dict_)
            enchant_broker_free_dict(broker_, dict_);
        enchant_broker_free(broker_);
    }

    QString name() const override { return QStringLiteral("Enchant"); }

    QStringList languages() const override
    {
        QStringList tags;
        enchant_broker_list_dicts(
            broker_,
            [](const char *tag, const char *, const char *, const char *, void *data) {
                static_cast<QStringList *>(data)->append(QString::fromUtf8(tag));
            },
            &tags);
        tags.removeDuplicates();  // two providers can offer the same language
        tags.sort();
        return tags;
    }

    bool setLanguage(const QString &tag) override
    {
        if (dict_) {
            enchant_broker_free_dict(broker_, dict_);
            dict_ = nullptr;
        }
        const QByteArray utf8 = tag.toUtf8();
        if (!enchant_broker_dict_exists(broker_, utf8.constData()))
            return false;
        dict_ = enchant_broker_request_dict(broker_, utf8.constData());
        return dict_ != nullptr;
    }

    bool isCorrect(const QString &word) const override
    {
        if (!dict_)
            return true;
        const QByteArray utf8 = word.toUtf8();
        // 0: found, 1: not found, negative: the library failed, which must not mark every word.
        return enchant_dict_check(dict_, utf8.constData(), utf8.size()) <= 0;
    }

    QStringList suggestions(const QString &word) const override
    {
        QStringList result;
        if (!dict_)
            return result;
        const QByteArray utf8 = word.toUtf8();
        size_t count = 0;
        char **list = enchant_dict_suggest(dict_, utf8.constData(), utf8.size(), &count);
        if (!list)
            return result;
        for (size_t i = 0; i < count; ++i)
            result << QString::fromUtf8(list[i]);
        enchant_dict_free_string_list(dict_, list);
        return result;
    }

private:
    EnchantBroker *broker_;
    EnchantDict *dict_ = nullptr;
};
#endif

}  // namespace

std::unique_ptr<SpellBackend> createSystemBackend()
{
#ifdef NOVELIST_HAS_ENCHANT
    if (EnchantBroker *broker = enchant_broker_init())
        return std::make_unique<EnchantBackend>(broker);
#endif
#ifdef NOVELIST_HAS_WINDOWS_SPELLCHECK
    return createWindowsSpellBackend();
#else
    return nullptr;
#endif
}

SpellChecker::SpellChecker(QObject *parent)
    : SpellChecker(createSystemBackend(), parent)
{
}

SpellChecker::SpellChecker(std::unique_ptr<SpellBackend> backend, QObject *parent)
    : QObject(parent)
    , backend_(std::move(backend))
{
}

void SpellChecker::setBackend(std::unique_ptr<SpellBackend> backend)
{
    backend_ = std::move(backend);
    language_.clear();
    cache_.clear();
    notifyChanged();
}

void SpellChecker::notifyChanged()
{
    const bool was = refreshing_;
    refreshing_ = true;
    emit changed();
    refreshing_ = was;
}

QStringList SpellChecker::languages() const
{
    return backend_ ? backend_->languages() : QStringList();
}

QString SpellChecker::matchLanguage(const QString &requested, const QStringList &available)
{
    QString wanted = requested.trimmed();
    wanted.replace(QLatin1Char('-'), QLatin1Char('_'));
    if (wanted.isEmpty())
        return QString();

    for (const QString &tag : available) {
        if (tag.compare(wanted, Qt::CaseInsensitive) == 0)
            return tag;
    }

    const QString primary = wanted.section(QLatin1Char('_'), 0, 0).toLower();
    QStringList candidates;
    for (const QString &tag : available) {
        if (tag.section(QLatin1Char('_'), 0, 0).compare(primary, Qt::CaseInsensitive) == 0)
            candidates << tag;
    }
    if (candidates.isEmpty())
        return QString();
    candidates.sort();

    // The dictionary most people mean: de_DE for de, fr_FR for fr, en_US for en.
    QStringList preferred{primary + QLatin1Char('_') + primary.toUpper()};
    if (primary == QLatin1String("en"))
        preferred.prepend(QStringLiteral("en_US"));
    preferred << primary;
    for (const QString &want : std::as_const(preferred)) {
        for (const QString &tag : std::as_const(candidates)) {
            if (tag.compare(want, Qt::CaseInsensitive) == 0)
                return tag;
        }
    }
    return candidates.first();
}

bool SpellChecker::setLanguage(const QString &requested)
{
    QString tag;
    if (backend_) {
        tag = matchLanguage(requested, backend_->languages());
        if (!tag.isEmpty() && !backend_->setLanguage(tag))
            tag.clear();
    }
    if (tag != language_) {
        language_ = tag;
        cache_.clear();
        notifyChanged();
    }
    return !tag.isEmpty();
}

void SpellChecker::setEnabled(bool on)
{
    if (on == enabled_)
        return;
    enabled_ = on;
    notifyChanged();
}

QString SpellChecker::straighten(const QString &word)
{
    QString result = word;
    result.replace(QChar(0x2019), QLatin1Char('\''));
    result.replace(QChar(0x02BC), QLatin1Char('\''));
    return result;
}

QString SpellChecker::fold(const QString &word)
{
    return straighten(word).toCaseFolded();
}

void SpellChecker::setPersonalWords(const QStringList &words)
{
    QStringList clean;
    QSet<QString> seen;
    for (const QString &raw : words) {
        const QString word = straighten(raw.trimmed());
        if (word.isEmpty() || seen.contains(fold(word)))
            continue;
        seen.insert(fold(word));
        clean << word;
    }
    clean.sort(Qt::CaseInsensitive);
    personalWords_ = clean;
    personalFolded_ = seen;
    cache_.clear();
    notifyChanged();
}

void SpellChecker::addWord(const QString &raw)
{
    const QString word = straighten(raw.trimmed());
    if (word.isEmpty() || personalFolded_.contains(fold(word)))
        return;
    personalWords_ << word;
    personalWords_.sort(Qt::CaseInsensitive);
    personalFolded_.insert(fold(word));
    cache_.clear();
    emit personalWordsChanged();
    notifyChanged();
}

void SpellChecker::removeWords(const QStringList &words)
{
    bool removed = false;
    for (const QString &raw : words) {
        const QString key = fold(raw);
        if (!personalFolded_.remove(key))
            continue;
        removed = true;
        for (int i = personalWords_.size() - 1; i >= 0; --i) {
            if (fold(personalWords_.at(i)) == key)
                personalWords_.removeAt(i);
        }
    }
    if (!removed)
        return;
    cache_.clear();
    emit personalWordsChanged();
    notifyChanged();
}

void SpellChecker::ignoreWord(const QString &word)
{
    const QString key = fold(word.trimmed());
    if (key.isEmpty() || ignoredFolded_.contains(key))
        return;
    ignoredFolded_.insert(key);
    cache_.clear();
    notifyChanged();
}

void SpellChecker::clearIgnoredWords()
{
    if (ignoredFolded_.isEmpty())
        return;
    ignoredFolded_.clear();
    cache_.clear();
    notifyChanged();
}

bool SpellChecker::isCorrect(const QString &word) const
{
    if (!backend_ || language_.isEmpty())
        return true;
    const QString straight = straighten(word);
    const auto cached = cache_.constFind(straight);
    if (cached != cache_.constEnd())
        return cached.value();

    bool ok = false;
    const QString key = straight.toCaseFolded();
    if (personalFolded_.contains(key) || ignoredFolded_.contains(key)) {
        ok = true;
    } else if (key.endsWith(QLatin1String("'s")) && key.size() > 2
               && (personalFolded_.contains(key.chopped(2)) || ignoredFolded_.contains(key.chopped(2)))) {
        ok = true;  // Zarnak's, when Zarnak is on the list
    } else {
        ok = backend_->isCorrect(straight);
    }
    cache_.insert(straight, ok);
    return ok;
}

QStringList SpellChecker::suggestions(const QString &word, int limit) const
{
    if (!backend_ || language_.isEmpty())
        return {};
    QStringList list = backend_->suggestions(straighten(word));
    if (list.size() > limit)
        list = list.mid(0, limit);
    if (word.contains(QChar(0x2019)) || word.contains(QChar(0x02BC))) {
        // Keep the writer's curly apostrophes.
        for (QString &s : list)
            s.replace(QLatin1Char('\''), QChar(0x2019));
    }
    return list;
}

QList<SpellChecker::Span> SpellChecker::words(const QString &text)
{
    QList<Span> spans;
    const int size = text.size();
    int i = 0;
    while (i < size) {
        if (!isWordChar(text.at(i))) {
            ++i;
            continue;
        }
        const int start = i;
        while (i < size) {
            const QChar c = text.at(i);
            if (isWordChar(c)) {
                ++i;
            } else if (isApostrophe(c) && i + 1 < size && text.at(i + 1).isLetter()) {
                ++i;
            } else {
                break;
            }
        }
        spans.append({start, i - start});
    }
    return spans;
}

QList<SpellChecker::Span> SpellChecker::misspellings(const QString &text) const
{
    QList<Span> result;
    if (!isActive())
        return result;
    for (const Span &span : words(text)) {
        if (span.length < 2)
            continue;
        const QString word = text.mid(span.start, span.length);
        bool hasDigit = false;
        for (const QChar c : word) {
            if (c.isDigit()) {
                hasDigit = true;
                break;
            }
        }
        if (hasDigit)
            continue;
        if (!isCorrect(word))
            result.append(span);
    }
    return result;
}
