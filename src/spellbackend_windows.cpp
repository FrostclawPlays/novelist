// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 FrostclawPlays

// Spell checking through the Windows Spell Checking API (Windows 8 and later). The
// dictionaries belong to the operating system, so Novelist ships none: a language is
// available when Windows offers it (Settings, Time & language, Language & region).

// The Qt headers come first. The Windows headers define macros (min, max, interface) that
// would break them.
#include "spellchecker.h"

#include <string>
#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <objbase.h>
#include <spellcheck.h>
#include <wrl/client.h>

namespace {

using Microsoft::WRL::ComPtr;

// CLSID of SpellCheckerFactory, written out so no uuid library has to be linked.
const CLSID kSpellCheckerFactory = {0x7AB36653, 0x1796, 0x484B, {0xBD, 0xFA, 0xE7, 0x4F, 0x1D, 0xB7, 0xC1, 0xDC}};

// Windows names languages like "en-US"; the rest of the program uses "en_US".
QString toTag(const QString &windowsTag)
{
    QString tag = windowsTag;
    tag.replace(QLatin1Char('-'), QLatin1Char('_'));
    return tag;
}

std::wstring toWindowsTag(const QString &tag)
{
    QString windowsTag = tag;
    windowsTag.replace(QLatin1Char('_'), QLatin1Char('-'));
    return windowsTag.toStdWString();
}

// Reads up to `limit` strings from an enumeration and frees them.
QStringList readStrings(IEnumString *list, int limit)
{
    QStringList result;
    while (list && result.size() < limit) {
        LPOLESTR text = nullptr;
        ULONG fetched = 0;
        const HRESULT hr = list->Next(1, &text, &fetched);
        // The pointer, not the return code, says whether a string came back: an enumeration may
        // return S_FALSE together with its last string.
        if (FAILED(hr) || !text)
            break;
        result << QString::fromWCharArray(text);
        CoTaskMemFree(text);
        if (hr != S_OK)
            break;
    }
    return result;
}

class WindowsBackend : public SpellBackend {
public:
    WindowsBackend(ComPtr<ISpellCheckerFactory> factory, bool ownsComInit)
        : factory_(std::move(factory))
        , ownsComInit_(ownsComInit)
    {
    }

    ~WindowsBackend() override
    {
        checker_.Reset();
        factory_.Reset();
        if (ownsComInit_)
            CoUninitialize();
    }

    QString name() const override { return QStringLiteral("Windows spell checker"); }

    QStringList languages() const override
    {
        ComPtr<IEnumString> list;
        if (FAILED(factory_->get_SupportedLanguages(list.ReleaseAndGetAddressOf())))
            return {};
        QStringList tags;
        for (const QString &windowsTag : readStrings(list.Get(), 1000))
            tags << toTag(windowsTag);
        tags.removeDuplicates();
        tags.sort();
        return tags;
    }

    bool setLanguage(const QString &tag) override
    {
        checker_.Reset();
        const std::wstring windowsTag = toWindowsTag(tag);
        BOOL supported = FALSE;
        if (FAILED(factory_->IsSupported(windowsTag.c_str(), &supported)) || !supported)
            return false;
        return SUCCEEDED(factory_->CreateSpellChecker(windowsTag.c_str(), checker_.ReleaseAndGetAddressOf()))
            && checker_.Get() != nullptr;
    }

    bool isCorrect(const QString &word) const override
    {
        if (!checker_.Get())
            return true;
        const std::wstring text = word.toStdWString();
        ComPtr<IEnumSpellingError> errors;
        // A failure must not mark every word, so it counts as correct.
        if (FAILED(checker_->Check(text.c_str(), errors.ReleaseAndGetAddressOf())) || !errors.Get())
            return true;
        ComPtr<ISpellingError> error;
        return errors->Next(error.ReleaseAndGetAddressOf()) != S_OK;  // S_OK: an error was found
    }

    QStringList suggestions(const QString &word) const override
    {
        if (!checker_.Get())
            return {};
        const std::wstring text = word.toStdWString();
        QStringList result;

        // Windows autocorrects some misspellings. For those, Check names the replacement and
        // Suggest does not list it: for "hosue" Suggest returns "hose" and "housed", but not "house".
        // The autocorrection is the best guess Windows has, so it goes first.
        const QString correction = autocorrection(text);
        if (!correction.isEmpty())
            result << correction;

        ComPtr<IEnumString> list;
        const HRESULT hr = checker_->Suggest(text.c_str(), list.ReleaseAndGetAddressOf());
        if (FAILED(hr) || !list.Get()) {
            qWarning("Windows spell checker: Suggest failed with 0x%08lx", static_cast<unsigned long>(hr));
            return result;
        }
        for (const QString &suggestion : readStrings(list.Get(), 16)) {
            if (!result.contains(suggestion))
                result << suggestion;
        }
        return result;
    }

private:
    // The replacement Windows applies by itself to a misspelled word, or an empty string.
    QString autocorrection(const std::wstring &text) const
    {
        ComPtr<IEnumSpellingError> errors;
        if (FAILED(checker_->Check(text.c_str(), errors.ReleaseAndGetAddressOf())) || !errors.Get())
            return {};
        ComPtr<ISpellingError> error;
        if (errors->Next(error.ReleaseAndGetAddressOf()) != S_OK || !error.Get())
            return {};
        CORRECTIVE_ACTION action = CORRECTIVE_ACTION_NONE;
        if (FAILED(error->get_CorrectiveAction(&action)) || action != CORRECTIVE_ACTION_REPLACE)
            return {};
        LPWSTR replacement = nullptr;
        if (FAILED(error->get_Replacement(&replacement)) || !replacement)
            return {};
        const QString result = QString::fromWCharArray(replacement);
        CoTaskMemFree(replacement);
        return result;
    }

    ComPtr<ISpellCheckerFactory> factory_;
    ComPtr<ISpellChecker> checker_;
    bool ownsComInit_;
};

}  // namespace

std::unique_ptr<SpellBackend> createWindowsSpellBackend()
{
    // Qt normally has COM running on the GUI thread already, which makes this return S_FALSE.
    // Either success code must be balanced by CoUninitialize. RPC_E_CHANGED_MODE means the
    // thread uses another threading model: COM works, but it is not ours to shut down.
    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool ownsComInit = SUCCEEDED(init);
    if (FAILED(init) && init != RPC_E_CHANGED_MODE)
        return nullptr;

    ComPtr<ISpellCheckerFactory> factory;
    if (FAILED(CoCreateInstance(kSpellCheckerFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.ReleaseAndGetAddressOf())))
        || !factory.Get()) {
        if (ownsComInit)
            CoUninitialize();
        return nullptr;
    }
    return std::make_unique<WindowsBackend>(std::move(factory), ownsComInit);
}
