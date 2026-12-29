#include "subtitles.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QHash>
#include <QSet>
#include <QSaveFile>
#include <QTemporaryDir>

#include "sami.h"
#include "textencoding.h"

namespace {
const QSet<QString> &textFormats() {
    static const QSet<QString> set = {"srt", "ass", "ssa", "vtt", "sub", "sbv", "lrc", "utf", "utf8", "utf-8", "rt", "scc", "txt"};
    return set;
}

const QSet<QString> &imageFormats() {
    static const QSet<QString> set = {"idx", "sup", "pgs", "mks"};
    return set;
}

bool isSami(const QString &suffix) {
    return suffix == "smi" || suffix == "sami";
}

// Keep the language in Movie.pt-BR.sdh.srt. A lone .hi means Hindi.
bool hasLanguageAndFlag(const QString &stem) {
    static const QSet<QString> flags{"forced", "sdh", "cc", "hi"};
    return flags.contains(stem.section('.', -1).toLower()) && !Subtitles::languageTag(stem.section('.', -2, -2)).isEmpty();
}

}

QString Subtitles::cacheText(const QString &directory, const QString &text, const QString &suffix) {
    // A different language hint can change the decoded text for the same file.
    const QByteArray bytes = text.toUtf8();
    const auto name = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex()) + "." + suffix;
    auto save = [&](const QString &folder) -> QString {
        const QString path = QDir(folder).filePath(name);
        if (QFileInfo(path).isReadable())
            return path;
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            return {};
        return path;
    };
    if (QDir().mkpath(directory)) {
        const auto path = save(directory);
        if (!path.isEmpty())
            return path;
    }

    // mpv expects UTF-8 even if the cache is read-only. Keep a private
    // copy until exit so both playback and subtitle search can read it.
    static QTemporaryDir temporary;
    qWarning("Cannot cache subtitles in %s, using temporary storage", qPrintable(directory));
    return temporary.isValid() ? save(temporary.path()) : QString();
}

// Normalize ISO 639-1/2 spellings and keep regional and script subtags.
// Some 639-3 languages have no Qt locale. Others have common file aliases.
QString Subtitles::languageTag(const QString &tag) {
    static const QHash<QString, QString> aliases = {
        {"kr", "ko"}, {"korean", "ko"}, {"한국어", "ko"}, {"한글", "ko"},
        {"jp", "ja"}, {"japanese", "ja"}, {"english", "en"}, {"chinese", "zh"},
        {"chs", "zh-Hans"}, {"sc", "zh-Hans"}, {"cht", "zh-Hant"}, {"tc", "zh-Hant"},
        {"cmn", "zh"}, {"arb", "ar"}, {"pes", "fa"}, {"swh", "sw"},
        {"fil", "tl"}, {"tgl", "tl"}, {"tl", "tl"}, {"pa-pk", "pnb"}, {"pa-arab", "pnb"},
        {"pa-arab-pk", "pnb"}, {"apc", "apc"}, {"apd", "apd"}, {"arz", "arz"},
        {"pnb", "pnb"}, {"wuu", "wuu"}, {"nan", "nan"}, {"cjy", "cjy"},
    };
    const QString normalized = tag.toLower().replace('_', '-');
    if (aliases.contains(normalized))
        return aliases.value(normalized);
    static const QRegularExpression pattern("^([a-z]{2,3})(?:-([a-z]{4}))?(?:-([a-z]{2}|[0-9]{3}))?$");
    const auto match = pattern.match(normalized);
    if (!match.hasMatch())
        return {};
    const auto base = match.captured(1);
    QString code = aliases.value(base);
    if (code.isEmpty())
        code = QLocale::languageToCode(QLocale::codeToLanguage(base));
    if (code.isEmpty() || code == "C")
        return {};
    const auto script = match.captured(2);
    if (!script.isEmpty())
        code += "-" + script.left(1).toUpper() + script.mid(1);
    if (!match.captured(3).isEmpty())
        code += "-" + match.captured(3).toUpper();
    return code;
}

QVariantList Subtitles::lines(const QByteArray &srt, double delay) {
    static const QRegularExpression stamp(
        R"(^(\d+):(\d\d):(\d\d),(\d\d\d) --> (\d+):(\d\d):(\d\d),(\d\d\d).*$)");
    static const QRegularExpression tags(R"(<\/?(?:[bius]|font\b[^>]*)>|\{\\[^}]*\}|\x{2060})",
                                         QRegularExpression::CaseInsensitiveOption);
    QVariantList result;
    const auto blocks = QString::fromUtf8(srt).remove('\r').split("\n\n", Qt::SkipEmptyParts);
    for (const QString &block : blocks) {
        // ffmpeg numbers each cue, then emits the time range on its own line.
        const auto match = stamp.match(block.section('\n', 1, 1));
        if (!match.hasMatch())
            continue;
        auto seconds = [&](int i) {
            return 3600.0 * match.captured(i).toInt() + 60 * match.captured(i+1).toInt()
                   + match.captured(i+2).toInt() + match.captured(i+3).toInt() / 1000.0 + delay;
        };
        const double start = qMax(0.0, seconds(1)), end = seconds(5);
        const QString text = block.section('\n', 2).remove(tags).simplified();
        if (end > start && !text.isEmpty())
            result.append(QVariantMap{{"start", start}, {"end", end}, {"text", text}});
    }
    return result;
}

bool Subtitles::isSubtitle(const QString &path) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    return textFormats().contains(suffix) || imageFormats().contains(suffix) || isSami(suffix);
}

QStringList Subtitles::besides(const QString &video, const QString &mode) {
    if (mode == "no" || video.contains("://"))
        return {};
    const QFileInfo info(video);
    const QString base = info.completeBaseName();
    QStringList found;
    for (const auto &entry : info.dir().entryInfoList(QDir::Files | QDir::Readable, QDir::Name)) {
        const QString suffix = entry.suffix().toLower();
        if (!isSubtitle(entry.fileName()) || suffix == "txt")
            continue;
        // A VobSub's .sub is the picture data for its .idx, not text.
        if (suffix == "sub" && QFileInfo::exists(entry.dir().filePath(entry.completeBaseName() + ".idx")))
            continue;
        const QString name = entry.completeBaseName();
        const auto suffixes = name.mid(base.size() + 1);
        const bool exact = name.compare(base, Qt::CaseInsensitive) == 0
                           || (name.startsWith(base + ".", Qt::CaseInsensitive)
                               && (!suffixes.contains('.') || (suffixes.count('.') == 1 && hasLanguageAndFlag(suffixes))));
        if (exact || (mode == "fuzzy" && name.contains(base, Qt::CaseInsensitive)))
            found.append(entry.absoluteFilePath());
    }
    return found;
}

QList<Subtitles::Track> Subtitles::prepare(const QString &path, const QString &forced, const QString &language,
                                           const QString &cacheDirectory) {
    const QFileInfo info(path);
    const QString suffix = info.suffix().toLower();

    const QString stem = info.completeBaseName();
    const int field = stem.count('.') >= 2 && hasLanguageAndFlag(stem) ? -2 : -1;
    const QString tag = stem.contains('.') ? stem.section('.', field, field) : QString();
    const QString tagged = languageTag(tag);
    const QString hint = tagged.isEmpty() ? language : tagged;

    if (isSami(suffix)) {
        QList<Track> tracks;
        for (const auto &track : Sami::convert(path, forced, hint, cacheDirectory))
            tracks.append({track.path, track.name, track.language.isEmpty() ? tagged : track.language});
        return tracks;
    }

    const QString title = tagged.isEmpty() ? info.fileName() : tag;

    if (!textFormats().contains(suffix))
        return {{path, title, tagged}};

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto decoded = TextEncoding::decode(file.readAll(), forced, hint);
    const QString text = keepKoreanWords(decoded.text, suffix == "ass" || suffix == "ssa");
    if (decoded.encoding == "utf-8" && text == decoded.text)
        return {{path, title, tagged}};

    const auto target = cacheText(cacheDirectory, text, suffix);
    if (target.isEmpty())
        return {};
    return {{target, title, tagged}};
}

QString Subtitles::keepKoreanWords(const QString &text, bool ass) {
    auto hangul = [](QChar c) {
        const ushort u = c.unicode();
        return (u >= 0xAC00 && u <= 0xD7A3) || (u >= 0x1100 && u <= 0x11FF) || (u >= 0x3130 && u <= 0x318F);
    };
    auto glue = [&](QStringView s) {
        QString out;
        out.reserve(s.size() + s.size() / 2);
        bool tag = false;
        for (qsizetype i = 0; i < s.size();) {
            const QChar c = s[i];
            if (c == '{')
                tag = true;
            else if (c == '}')
                tag = false;
            if (tag || !hangul(c)) {
                out += c;
                ++i;
                continue;
            }
            qsizetype end = i;
            while (end < s.size() && hangul(s[end]))
                ++end;
            const bool keep = end - i <= 12;
            for (qsizetype k = i; k < end; ++k) {
                out += s[k];
                if (keep && k + 1 < end)
                    out += QChar(0x2060);
            }
            i = end;
        }
        return out;
    };
    if (!text.contains(QRegularExpression("[\\x{AC00}-\\x{D7A3}]")))
        return text;
    if (!ass)
        return glue(text);
    // Only Dialogue lines' last field is text; styles hold font names.
    QStringList lines = text.split('\n');
    for (auto &line : lines) {
        if (!line.startsWith("Dialogue:"))
            continue;
        qsizetype at = 0;
        for (int field = 0; field < 9 && at >= 0; ++field)
            at = line.indexOf(',', at + (field ? 1 : 0));
        if (at > 0)
            line = line.left(at + 1) + glue(QStringView(line).mid(at + 1));
    }
    return lines.join('\n');
}
