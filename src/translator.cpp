#include "translator.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>

// Keep the picker, saved preferences and desktop detection in agreement.
static const struct {
    const char *code, *name, *english;
    const char *fallbackLocale = nullptr;
} catalogs[] = {
    {"en", "English", ""},
    {"am", "አማርኛ", "Amharic"},
    {"ar", "العربية", "Arabic"},
    {"arz", "مصري", "Arabic (Egyptian)", "ar-EG"},
    {"apc", "شامي", "Arabic (Levantine)", "ar-LB"},
    {"apd", "عربي سوداني", "Arabic (Sudanese)", "ar-SD"},
    {"bn", "বাংলা", "Bengali"},
    {"bg", "Български", "Bulgarian"},
    {"zh-CN", "简体中文", "Chinese (Simplified)"},
    {"zh-TW", "繁體中文", "Chinese (Traditional)"},
    {"cs", "Čeština", "Czech"},
    {"da", "Dansk", "Danish"},
    {"nl", "Nederlands", "Dutch"},
    {"fi", "Suomi", "Finnish"},
    {"fr", "Français", "French"},
    {"de", "Deutsch", "German"},
    {"el", "Ελληνικά", "Greek"},
    {"ha", "Hausa", "Hausa"},
    {"he", "עברית", "Hebrew"},
    {"hi", "हिन्दी", "Hindi"},
    {"hu", "Magyar", "Hungarian"},
    {"id", "Bahasa Indonesia", "Indonesian"},
    {"it", "Italiano", "Italian"},
    {"ja", "日本語", "Japanese"},
    {"jv", "Basa Jawa", "Javanese"},
    {"ko", "한국어", "Korean"},
    {"pcm", "Naijá", "Nigerian Pidgin", "en-NG"},
    {"fa", "فارسی", "Persian"},
    {"pl", "Polski", "Polish"},
    {"pt", "Português", "Portuguese"},
    {"pnb", "پنجابی", "Punjabi (Western)", "pa-Arab-PK"},
    {"ro", "Română", "Romanian"},
    {"ru", "Русский", "Russian"},
    {"sk", "Slovenčina", "Slovak"},
    {"es", "Español", "Spanish"},
    {"sw", "Kiswahili", "Swahili"},
    {"sv", "Svenska", "Swedish"},
    {"tl", "Tagalog", "Tagalog", "fil-PH"},
    {"ta", "தமிழ்", "Tamil"},
    {"te", "తెలుగు", "Telugu"},
    {"th", "ไทย", "Thai"},
    {"tr", "Türkçe", "Turkish"},
    {"uk", "Українська", "Ukrainian"},
    {"ur", "اردو", "Urdu"},
    {"vi", "Tiếng Việt", "Vietnamese"},
    {"yo", "Yorùbá", "Yoruba"},
};

QStringList Translator::supportedLanguages() {
    QStringList codes;
    for (const auto &catalog : catalogs)
        codes.append(catalog.code);
    return codes;
}

QVariantList Translator::languages() const {
    QVariantList options;
    for (const auto &catalog : catalogs)
        options.append(QVariantMap{{"code", catalog.code}, {"name", catalog.name}, {"english", catalog.english}});
    return options;
}

Translator::Translator(const QString &languageFile, const QString &catalogDirectory, QObject *parent)
    : QTranslator(parent),
      m_languageFile(languageFile.isEmpty() ? QDir::homePath() + "/.config/omarchy/language" : languageFile),
      m_catalogDirectory(catalogDirectory) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Translator::reload);
    reload();
}

// Match the writing system of desktop tags and choices saved by 1.6.0.
// Media tracks still use their original language codes.
QString Translator::catalogCode(const QString &tag) {
    const QString base = tag.section('-', 0, 0).toLower();
    if (base == "fil" || base == "tgl")
        return "tl";
    if (base == "pa" && QLocale(tag).script() == QLocale::ArabicScript)
        return "pnb";
    if (base == "zh" || base == "cmn" || base == "yue" || base == "nan" || base == "wuu" || base == "cjy") {
        if (tag.size() == base.size() && (base == "yue" || base == "nan"))
            return "zh-TW";
        return QLocale("zh" + tag.mid(base.size())).script() == QLocale::TraditionalHanScript ? "zh-TW" : "zh-CN";
    }
    return base;
}

QString Translator::languageName(const QString &code) const {
    const auto base = code.section('-', 0, 0).toLower();
    for (const auto &catalog : catalogs)
        if (catalog.code == base || catalog.code == code)
            return catalog.name;
    // Subtitle tags without a Qt locale or an interface catalog.
    static const QHash<QString, QString> tracks{{"cjy", "晋语"}, {"nan", "閩南語"}, {"wuu", "吴语"}};
    return tracks.value(base);
}

QString Translator::systemLanguage(const QStringList &uiLanguages) {
    const auto supported = supportedLanguages();
    for (const QString &tag : uiLanguages) {
        const auto code = catalogCode(QString(tag).replace('_', '-'));
        if (supported.contains(code))
            return code;
    }
    return "en";
}

// One Omarchy registry code on the first line.
QString Translator::readLanguage(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return systemLanguage(QLocale::system().uiLanguages());
    const QString code = QString::fromUtf8(file.readLine()).trimmed();
    static const QRegularExpression valid("^[a-z]{2,3}(-[A-Za-z]{2})?$");
    if (!valid.match(code).hasMatch())
        return "en";
    const auto catalog = catalogCode(code);
    return catalog.startsWith("zh-") && !code.startsWith("zh-") ? catalog : code;
}

// CLDR cardinal plural categories for whole counts, for Omarchy's languages
// (the same rules as Omarchy's shell/Commons/Plural.js).
QString Translator::pluralCategory(const QString &language, long long count) {
    const long long n = count < 0 ? -count : count, n10 = n % 10, n100 = n % 100;
    const bool millions = n != 0 && n % 1000000 == 0;
    const bool teens = n100 >= 12 && n100 <= 14;
    const QString code = language.section('-', 0, 0);
    auto in = [&](std::initializer_list<const char *> codes) {
        for (const char *c : codes) if (code == QLatin1String(c)) return true;
        return false;
    };
    if (in({"ja", "ko", "zh", "yue", "cjy", "nan", "wuu", "th", "id", "jv", "yo", "ms"})) return "other";
    if (in({"hi", "bn", "fa", "si", "gu", "kn", "bho", "am", "pnb", "pcm", "vi"})) return n <= 1 ? "one" : "other";
    if (code == "fr" || language == "pt" || language == "pt-BR") return n <= 1 ? "one" : millions ? "many" : "other";
    if (in({"ca", "es", "it", "pt"})) return n == 1 ? "one" : millions ? "many" : "other";
    if (in({"fil", "tl"})) return (n10 == 4 || n10 == 6 || n10 == 9) ? "other" : "one";
    if (code == "is") return n10 == 1 && n100 != 11 ? "one" : "other";
    if (in({"cs", "sk"})) return n == 1 ? "one" : n >= 2 && n <= 4 ? "few" : "other";
    if (code == "pl") return n == 1 ? "one" : n10 >= 2 && n10 <= 4 && !teens ? "few" : "many";
    if (in({"ru", "uk"})) return n10 == 1 && n100 != 11 ? "one" : n10 >= 2 && n10 <= 4 && !teens ? "few" : "many";
    if (in({"hr", "sr"})) return n10 == 1 && n100 != 11 ? "one" : n10 >= 2 && n10 <= 4 && !teens ? "few" : "other";
    if (code == "sl") return n100 == 1 ? "one" : n100 == 2 ? "two" : n100 >= 3 && n100 <= 4 ? "few" : "other";
    if (code == "lt") return n100 >= 11 && n100 <= 19 ? "other" : n10 == 1 ? "one" : n10 >= 2 ? "few" : "other";
    if (code == "lv") return n10 == 0 || (n100 >= 11 && n100 <= 19) ? "zero" : n10 == 1 ? "one" : "other";
    if (code == "ro") return n == 1 ? "one" : n == 0 || (n100 >= 1 && n100 <= 19) ? "few" : "other";
    if (in({"ar", "arz", "apc", "apd"})) {
        if (n <= 2) return n == 0 ? "zero" : n == 1 ? "one" : "two";
        return n100 >= 3 && n100 <= 10 ? "few" : n100 >= 11 ? "many" : "other";
    }
    if (code == "he") return n == 1 ? "one" : n == 2 ? "two" : "other";
    if (code == "ga") return n == 1 ? "one" : n == 2 ? "two" : n >= 3 && n <= 6 ? "few" : n >= 7 && n <= 10 ? "many" : "other";
    return n == 1 ? "one" : "other";
}

// The locale Omarchy formats this language with, from its registry, so the
// app's numbers and dates match the desktop's (Arabic there uses Western
// digits); without Omarchy, Qt's own locale for the code.
QLocale Translator::formatLocale(const QString &language) {
    QFile registry(qEnvironmentVariable("OMARCHY_PATH") + "/default/i18n/locales.json");
    if (registry.open(QIODevice::ReadOnly)) {
        const QString name = QJsonDocument::fromJson(registry.readAll()).object()
                                 .value(language).toObject().value("formatLocale").toString();
        if (!name.isEmpty())
            return QLocale(name);
    }
    // Several ISO 639-3 languages have no Qt locale. "C" would also
    // incorrectly display Shahmukhi and regional Arabic left to right.
    const QLocale locale(language);
    if (locale.language() == QLocale::C)
        for (const auto &catalog : catalogs)
            if (catalog.fallbackLocale && language.section('-', 0, 0) == catalog.code)
                return QLocale(catalog.fallbackLocale);
    return locale;
}

QString Translator::translate(const char *, const char *sourceText, const char *, int n) const {
    // A null string tells Qt there is no translation, so it shows the English.
    const QJsonValue value = m_strings.value(QString::fromUtf8(sourceText));
    if (value.isString())
        return value.toString();
    if (value.isObject()) {
        const QJsonObject forms = value.toObject();
        const QString form = forms.value(n < 0 ? "other" : pluralCategory(m_language, n)).toString();
        return form.isEmpty() ? forms.value("other").toString() : form;
    }
    return {};
}

void Translator::setOverride(const QString &language) {
    if (language == m_override)
        return;
    m_override = language;
    reload();
}

void Translator::reload() {
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    // omarchy-language replaces the file, which drops it from the watch, and a
    // first pick creates it; watch its directory too and re-arm every time.
    const QString directory = QFileInfo(m_languageFile).absolutePath();
    if (QFileInfo::exists(directory))
        m_watcher.addPath(directory);
    if (QFileInfo::exists(m_languageFile))
        m_watcher.addPath(m_languageFile);

    // Catalogs are compiled in, so only a different language needs a reload.
    const QString language = m_override.isEmpty() ? readLanguage(m_languageFile) : m_override;
    if (language == m_language)
        return;

    // English first (it carries the plural forms of counted strings), then
    // the base language and the regional file over it (pt, then pt-BR), so a
    // missing string falls back toward English one step at a time.
    QHash<QString, QJsonValue> strings;
    QStringList codes{"en", catalogCode(language), language};
    codes.removeDuplicates();
    for (const auto &code : codes) {
        QFile catalog(m_catalogDirectory + "/" + code + ".json");
        if (!catalog.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject object = QJsonDocument::fromJson(catalog.readAll()).object();
        for (auto it = object.begin(); it != object.end(); ++it)
            if ((it.value().isString() && !it.value().toString().isEmpty()) || it.value().isObject())
                strings.insert(it.key(), it.value());
    }

    m_language = language;
    m_strings = strings;
    // Dates, numbers, and Qt's own day and month names follow the language
    // too, and right-to-left languages mirror the window.
    const QLocale locale = formatLocale(language);
    QLocale::setDefault(locale);
    QGuiApplication::setLayoutDirection(locale.textDirection());
    emit changed();
}
