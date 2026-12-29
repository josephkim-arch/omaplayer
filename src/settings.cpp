#include "settings.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLocale>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QThreadPool>

#include "actions.h"
#include "player.h"
#include "subtitles.h"
#include "textencoding.h"
#include "translator.h"

// Only timestamps go in the store. Removing a file from Recent doesn't
// discard its bookmarks or leave another copy of the filename behind.
static QString bookmarkKey(const QString &path) {
    return "bookmarks/" + QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex());
}

Settings::Settings(Player *player, Actions *actions, const QString &file, QObject *parent)
    : QObject(parent),
      m_store(file.isEmpty() ? std::make_unique<QSettings>() : std::make_unique<QSettings>(file, QSettings::IniFormat)),
      m_player(player),
      m_actions(actions) {
    // 0.1 had a "hold the last frame" switch where "when the last file ends" is now.
    if (m_store->contains("playback/keepOpen") && !m_store->contains("playback/atEnd"))
        m_store->setValue("playback/atEnd", m_store->value("playback/keepOpen").toString() == "false" ? "clear" : "hold");
    m_store->remove("playback/keepOpen");

    for (const auto &spec : specs())
        m_values.insert(spec.key, normalize(spec, m_store->value(spec.key, spec.fallback)));
    m_session = m_values;

    connect(m_player, &Player::tracksChanged, this, [this] {
        if (value("subtitles/font").toString().isEmpty())
            apply("subtitles/font");
    });
    connect(m_player, &Player::fileLoaded, this, [this] {
        const QString path = m_player->path();
        remember(path);
        if (!QDir::isAbsolutePath(path))
            return;
        QList<double> times;
        for (const auto &value : m_store->value(bookmarkKey(path)).toStringList()) {
            bool ok;
            const double at = value.toDouble(&ok);
            if (ok && at >= 0 && (times.isEmpty() || at > times.last()))
                times.append(at);
        }
        m_player->setBookmarks(times);
    });
    connect(m_player, &Player::bookmarksEdited, this, [this](const QList<double> &times) {
        const QString key = bookmarkKey(m_player->path());
        QStringList values;
        for (double at : times)
            values.append(QString::number(at, 'f', 3));
        if (values.isEmpty())
            m_store->remove(key);
        else
            m_store->setValue(key, values);
    });
    connect(m_player, &Player::fileLeft, this, [this](const QString &path, double position, double duration) {
        rememberDetails(path, {{"position", position}, {"duration", duration}});
        findMissing();
    });
    // A stream's name can come after the stream does.
    connect(m_player, &Player::titleChanged, this, [this] {
        if (!m_player->idle() && !m_player->title().isEmpty() && m_player->path().contains("://"))
            rememberDetails(m_player->path(), {{"title", m_player->title()}});
    });
    findMissing();

    // One line per key, so any key, ";" and "," included, round-trips.
    m_store->beginGroup("keys");
    for (const auto &id : m_store->childKeys())
        m_bindings.insert(id, m_store->value(id).toString().split('\n', Qt::SkipEmptyParts));
    m_store->endGroup();
    m_actions->setOverrides(m_bindings);
}

Settings::~Settings() {
    // Closing the window in the middle of a file.
    if (m_player->idle() || m_player->duration() <= 0)
        return;
    const bool done = m_player->position() > m_player->duration() - 5;
    rememberDetails(m_player->path(), {{"position", done ? 0 : m_player->position()}, {"duration", m_player->duration()}});
}

const QList<Settings::Spec> &Settings::specs() {
    static const QList<Spec> table = {
        {"playback/resume", true},
        {"playback/folderPlaylist", true},
        {"playback/recent", true},
        {"playback/atEnd", "hold", {"hold", "clear", "quit"}},
        {"playback/seekStep", "5", {"1", "3", "5", "10"}},
        {"playback/seekLongStep", "30", {"10", "30", "60"}},
        {"playback/exactSeek", false},
        {"playback/openIn", "replace", {"replace", "window"}},
        {"playback/clickPause", true},
        {"playback/wheel", "volume", {"volume", "seek"}},

        {"video/hwdec", true},
        {"video/smooth", false},
        {"video/scale", "balanced", {"fast", "balanced", "sharp"}},
        {"video/deband", false},
        {"video/deinterlace", false},
        {"video/keepAwake", true},
        {"video/thumbnails", true},
        // 1080p by default: "best" is often 4K AV1, which many graphics cards
        // can't decode, and software decoding at that size drops frames.
        {"video/streamQuality", "1080", {"best", "2160", "1440", "1080", "720", "480"}},
        {"video/screenshotFolder", ""},
        {"video/screenshotFormat", "png", {"png", "jpg", "webp"}},
        {"video/screenshotSubtitles", true},

        {"audio/boost", false},
        {"audio/normalize", false},
        {"audio/language", ""},
        {"audio/device", "auto"},
        {"audio/surround", "auto", {"auto", "stereo", "receiver"}},
        {"audio/rememberVolume", true},

        {"subtitles/auto", "fuzzy", {"fuzzy", "exact", "no"}},
        {"subtitles/language", ""},
        {"subtitles/encoding", "auto", {"auto", "utf-8", "japanese", "chinese-simplified", "chinese-traditional", "korean"}},
        // A size people read from the couch, as the Windows players set theirs.
        {"subtitles/scale", 1.3, {}, 0.5, 2.0},
        {"subtitles/lift", 0.0, {}, 0.0, 0.3},
        {"subtitles/background", false},
        {"subtitles/restyle", false},
        {"subtitles/second", ""},
        {"subtitles/font", ""},

        {"interface/keymap", "omaplayer", {"omaplayer", "mpv"}},
        {"interface/theme", "auto"},
        {"interface/font", ""},
        {"interface/language", "omarchy", QStringList{"omarchy"} + Translator::supportedLanguages()},
        {"interface/controls", "docked", {"docked", "floating"}},
        {"interface/remaining", false},
        {"interface/hideDelay", 2, {}, 1, 10},
        {"interface/startFullscreen", false},
    };
    return table;
}

const Settings::Spec *Settings::find(const QString &key) {
    for (const auto &spec : specs())
        if (spec.key == key)
            return &spec;
    return nullptr;
}

// Stored values come back as strings from the ini file and as anything at all
// from QML, so every value is brought back to its setting's type and range.
QVariant Settings::normalize(const Spec &spec, const QVariant &value) {
    switch (spec.fallback.typeId()) {
    case QMetaType::Bool:
        if (value.typeId() == QMetaType::QString)
            return value.toString() == "true" || value.toString() == "1";
        return value.toBool();
    case QMetaType::Int: {
        bool ok = false;
        const int number = value.toInt(&ok);
        return ok ? qBound(int(spec.minimum), number, int(spec.maximum)) : spec.fallback;
    }
    case QMetaType::Double: {
        bool ok = false;
        const double number = value.toDouble(&ok);
        return ok ? qBound(spec.minimum, number, spec.maximum) : spec.fallback;
    }
    default: {
        QString text = value.toString().trimmed();
        if (spec.key == "interface/language" && !spec.choices.contains(text))
            text = Translator::catalogCode(text);
        if (!spec.choices.isEmpty() && !spec.choices.contains(text))
            return spec.fallback;
        return text;
    }
    }
}

QStringList Settings::changedKeys() const {
    QStringList keys;
    for (const auto &spec : specs())
        if (m_values.value(spec.key) != m_session.value(spec.key))
            keys.append(spec.key);
    // Shortcuts count too, as "keys/<action>", so Undo all takes them back.
    QStringList ids = m_bindings.keys() + m_sessionBindings.keys();
    ids.removeDuplicates();
    ids.sort();
    for (const auto &id : ids)
        if (m_bindings.value(id) != m_sessionBindings.value(id))
            keys.append("keys/" + id);
    return keys;
}

void Settings::set(const QString &key, const QVariant &value) {
    const Spec *spec = find(key);
    if (!spec)
        return;
    const QVariant next = normalize(*spec, value);
    if (next == m_values.value(key))
        return;
    m_values.insert(key, next);
    m_store->setValue(key, next);
    apply(key);
    emit changed();
}

void Settings::undo(const QString &key) {
    if (key.startsWith("keys/")) {
        const QString id = key.mid(5);
        if (m_sessionBindings.contains(id))
            m_bindings.insert(id, m_sessionBindings.value(id));
        else
            m_bindings.remove(id);
        storeBindings();
    } else if (m_session.contains(key)) {
        set(key, m_session.value(key));
    }
}

void Settings::undoAll() {
    for (const auto &key : changedKeys())
        if (!key.startsWith("keys/"))
            set(key, m_session.value(key));
    if (m_bindings != m_sessionBindings) {
        m_bindings = m_sessionBindings;
        storeBindings();
    }
}

void Settings::beginSession() {
    m_session = m_values;
    m_sessionBindings = m_bindings;
    emit changed();
}

void Settings::applyAll() {
    for (const auto &spec : specs())
        apply(spec.key);
}

// Generic fallback can mix tiny Arabic letters with full-size Latin digits
// or select Japanese glyphs for Chinese. Use the selected track's script.
static QString subtitleFont(const QVariantList &tracks) {
    for (const auto &item : tracks) {
        const auto track = item.toMap();
        if (track.value("type") != "sub" || !track.value("selected").toBool())
            continue;
        const auto tag = Subtitles::languageTag(track.value("lang").toString());
        const auto base = tag.section('-', 0, 0);
        static const QSet<QString> arabic{"ar", "arz", "apc", "apd", "fa", "ur", "pnb"};
        if (arabic.contains(base) && QFontDatabase::hasFamily("Noto Sans Arabic UI"))
            return "Noto Sans Arabic UI";
        static const QHash<QString, QString> cjk{
            {"ko", "KR"}, {"ja", "JP"}, {"yue", "HK"}, {"wuu", "SC"}, {"cjy", "SC"}, {"nan", "TC"}};
        const auto region = base == "zh" ? (QLocale(tag).script() == QLocale::TraditionalHanScript ? "TC" : "SC")
                                         : cjk.value(base);
        if (!region.isEmpty() && QFontDatabase::hasFamily("Noto Sans CJK " + region))
            return "Noto Sans CJK " + region;
    }
    return "sans-serif";
}

void Settings::apply(const QString &key) {
    const QVariant value = m_values.value(key);
    if (key == "playback/resume")
        m_player->set("resume-playback", value.toBool());
    else if (key == "playback/folderPlaylist")
        m_player->setFolderPlaylist(value.toBool());
    else if (key == "playback/recent")
        emit recentChanged();
    else if (key == "playback/atEnd")
        // Quitting at the end is the window's to do, on Player::finished.
        m_player->setHoldAtEnd(value.toString() == "hold");
    else if (key == "playback/seekStep" || key == "playback/seekLongStep")
        m_actions->setSeekSteps(m_values.value("playback/seekStep").toInt(), m_values.value("playback/seekLongStep").toInt());
    else if (key == "playback/exactSeek")
        m_player->set("hr-seek", value.toBool() ? "yes" : "default");
    else if (key == "video/hwdec")
        m_player->set("hwdec", value.toBool() ? "auto-safe" : "no");
    else if (key == "video/smooth") {
        // Resampling to the display's refresh, with interpolation, removes
        // the judder of 24 fps film on 60 Hz screens.
        m_player->set("video-sync", value.toBool() ? "display-resample" : "audio");
        m_player->set("interpolation", value.toBool());
    } else if (key == "video/scale") {
        const QString scale = value.toString();
        // Four taps fill mpv's weight texture. The six-tap spline36 can
        // leave NaNs in its padding and turn upscaled frames black on Mesa.
        m_player->set("scale", scale == "fast" ? "bilinear" : scale == "sharp" ? "ewa_lanczossharp" : "spline16");
    } else if (key == "video/deband")
        m_player->set("deband", value.toBool());
    else if (key == "video/deinterlace")
        m_player->set("deinterlace", value.toBool() ? (m_player->mpvAtLeast(38) ? "auto" : "yes") : "no");
    else if (key == "video/streamQuality") {
        // The tallest picture yt-dlp fetches, in VP9 or H.264 over AV1:
        // many graphics cards can't decode AV1, and software decoding drops
        // frames. "Best" takes whatever is best.
        const QString height = value.toString();
        m_player->set("ytdl-format", height == "best" ? QString("bestvideo+bestaudio/best")
                                   : QString("bestvideo[height<=?%1][vcodec!^=av01]+bestaudio/bestvideo[height<=?%1]+bestaudio/best[height<=?%1]/best").arg(height));
    }
    else if (key.startsWith("video/screenshot")) {
        const QString folder = m_values.value("video/screenshotFolder").toString();
        m_player->setScreenshotOptions(folder.isEmpty() ? defaultScreenshotFolder() : folder,
                                       m_values.value("video/screenshotSubtitles").toBool(),
                                       m_values.value("video/screenshotFormat").toString());
    }
    else if (key == "audio/boost")
        m_player->set("volume-max", value.toBool() ? 150 : 100);
    else if (key == "audio/normalize")
        m_player->set("af", value.toBool() ? "lavfi=[dynaudnorm=f=250:g=15:p=0.9]" : "");
    else if (key == "audio/language")
        m_player->set("alang", value.toString());
    else if (key == "audio/device")
        m_player->set("audio-device", value.toString().isEmpty() ? QString("auto") : value.toString());
    else if (key == "audio/surround") {
        // Stereo folds surround into two channels; a receiver gets Dolby and
        // DTS untouched over HDMI or S/PDIF and decodes them itself.
        m_player->set("audio-channels", value.toString() == "stereo" ? "stereo" : "auto-safe");
        m_player->set("audio-spdif", value.toString() == "receiver" ? "ac3,eac3,dts,dts-hd,truehd" : "");
    }

    else if (key == "subtitles/auto")
        m_player->setSubtitleMode(value.toString());
    else if (key == "subtitles/language") {
        const QString chosen = value.toString().trimmed();
        m_player->set("slang", languageCodes(chosen.isEmpty() ? m_language : chosen));
        // Subtitles in the language being spoken only come up when forced.
        m_player->set("subs-with-matching-audio", m_player->mpvAtLeast(38) ? "forced" : "no");
    } else if (key == "subtitles/encoding") {
        // Auto tells each file's encoding from its text (TextEncoding); the
        // others force one, for the rare file that's ambiguous.
        static const QHash<QString, QString> codepages = {
            {"utf-8", "utf-8"}, {"japanese", "cp932"}, {"chinese-simplified", "gb18030"},
            {"chinese-traditional", "big5"}, {"korean", "cp949"},
        };
        m_player->setSubtitleEncoding(codepages.value(value.toString()));
    }
    else if (key == "subtitles/scale")
        m_player->set("sub-scale", value.toDouble());
    else if (key == "subtitles/lift")
        m_player->set("sub-pos", qRound(100 - value.toDouble() * 100));
    else if (key == "subtitles/font") {
        const QString font = value.toString().isEmpty() ? subtitleFont(m_player->tracks()) : value.toString();
        if (font != m_appliedSubtitleFont) {
            m_appliedSubtitleFont = font;
            m_player->set("sub-font", font);
        }
    } else if (key == "subtitles/background") {
        if (m_player->mpvAtLeast(39))
            m_player->set("sub-border-style", value.toBool() ? "background-box" : "outline-and-shadow");
        else
            // Older mpv draws a box whenever the background isn't transparent.
            m_player->set("sub-back-color", value.toBool() ? m_player->get("sub-border-color") : m_player->get("option-info/sub-back-color/default-value"));
    } else if (key == "subtitles/restyle")
        // Styled (ASS) subtitles bring their own look; this puts ours on them.
        m_player->set("sub-ass-override", value.toBool() ? "force" : "scale");
    else if (key == "subtitles/second") {
        m_player->setSecondLanguage(languageCodes(value.toString()).toLower().split(',', Qt::SkipEmptyParts));
    }
    else if (key == "interface/keymap")
        m_actions->setKeymap(value.toString());
}

void Settings::setSystemLanguage(const QString &language) {
    if (language.isEmpty() || language == m_language)
        return;
    m_language = language;
    m_player->setLanguage(language);
    apply("subtitles/language");
}

QString Settings::legacyCodepage(const QString &language) {
    return TextEncoding::legacyCodepage(language);
}

// mpv can see any of the ISO codes in an embedded track. Keep a requested
// script or region ahead of the generic language, then try the next choice.
QString Settings::languageCodes(const QString &languages) {
    QStringList codes;
    for (const auto &entry : languages.split(',', Qt::SkipEmptyParts)) {
        const QString tag = entry.trimmed();
        const QString language = Subtitles::languageTag(tag);
        if (language.isEmpty()) {
            if (!tag.isEmpty())
                codes.append(tag);
            continue;
        }
        const QString base = language.section('-', 0, 0);
        codes.append(language);
        if (base == "zh" && language != base) {
            const bool traditional = QLocale(language).script() == QLocale::TraditionalHanScript;
            codes += traditional ? QStringList{"zh-Hant", "zh-TW", "cht"} : QStringList{"zh-Hans", "zh-CN", "chs"};
        }
        codes.append(base);
        const auto spoken = QLocale::codeToLanguage(base);
        for (auto type : {QLocale::ISO639Part2B, QLocale::ISO639Part2T}) {
            const QString code = QLocale::languageToCode(spoken, type);
            if (!code.isEmpty())
                codes.append(code);
        }
        if (base == "tl") codes += QStringList{"tgl", "fil"};
        if (base == "ar") codes.append("arb");
        if (base == "fa") codes.append("pes");
        if (base == "zh") codes.append("cmn");
        if (base == "sw") codes.append("swh");
        if (base == "pnb") codes += QStringList{"pa-Arab", "pa-PK"};
    }
    codes.removeDuplicates();
    return codes.join(',');
}

QString Settings::bindKey(const QString &id, const QString &key) {
    if (key.isEmpty())
        return {};
    const QString owner = m_actions->idForKey(key);
    if (owner == id)
        return {};
    const QString portable = QKeySequence(key).toString(QKeySequence::PortableText);
    if (!owner.isEmpty()) {
        QStringList rest = m_actions->keys(owner);
        rest.removeIf([&](const QString &bound) {
            return QKeySequence(bound).toString(QKeySequence::PortableText) == portable;
        });
        m_bindings.insert(owner, rest);
    }
    QStringList mine = m_actions->keys(id);
    mine.append(portable);
    m_bindings.insert(id, mine);
    storeBindings();
    return owner;
}

void Settings::unbindKey(const QString &id, const QString &key) {
    const QString portable = QKeySequence(key).toString(QKeySequence::PortableText);
    QStringList mine = m_actions->keys(id);
    mine.removeIf([&](const QString &bound) {
        return QKeySequence(bound).toString(QKeySequence::PortableText) == portable;
    });
    m_bindings.insert(id, mine);
    storeBindings();
}

void Settings::resetKeys(const QString &id) {
    if (m_bindings.remove(id))
        storeBindings();
}

void Settings::resetAllKeys() {
    if (m_bindings.isEmpty())
        return;
    m_bindings.clear();
    storeBindings();
}

void Settings::storeBindings() {
    // A binding that ends up the same as the layout's isn't a customization.
    m_actions->setOverrides({});
    for (auto it = m_bindings.begin(); it != m_bindings.end();) {
        if (m_actions->keys(it.key()) == it.value())
            it = m_bindings.erase(it);
        else
            ++it;
    }
    m_store->remove("keys");
    m_store->beginGroup("keys");
    for (auto it = m_bindings.cbegin(); it != m_bindings.cend(); ++it)
        m_store->setValue(it.key(), it.value().join('\n'));
    m_store->endGroup();
    m_actions->setOverrides(m_bindings);
    emit changed();
}

// Where Omarchy's own screenshots go.
QString Settings::defaultScreenshotFolder() {
    const QString omarchy = qEnvironmentVariable("OMARCHY_SCREENSHOT_DIR");
    if (!omarchy.isEmpty())
        return omarchy;
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return pictures.isEmpty() ? QDir::home().filePath("Pictures") : pictures;
}

void Settings::resetAll() {
    for (const auto &spec : specs())
        set(spec.key, spec.fallback);
    resetAllKeys();
}

// The MIME types OmaPlayer's launcher entry says it plays.
QStringList Settings::mediaTypes() {
    QFile desktop(QStandardPaths::locate(QStandardPaths::ApplicationsLocation, "omaplayer.desktop"));
    if (!desktop.open(QIODevice::ReadOnly))
        return {};
    for (const auto &line : QString::fromUtf8(desktop.readAll()).split('\n'))
        if (line.startsWith("MimeType="))
            return line.mid(9).split(';', Qt::SkipEmptyParts);
    return {};
}

void Settings::checkDefaultPlayer() {
    auto *query = new QProcess(this);
    connect(query, &QProcess::finished, this, [this, query] {
        const bool isDefault = QString::fromUtf8(query->readAllStandardOutput()).trimmed() == "omaplayer.desktop";
        query->deleteLater();
        if (isDefault != m_defaultPlayer) {
            m_defaultPlayer = isDefault;
            emit defaultPlayerChanged();
        }
    });
    query->start("xdg-mime", {"query", "default", "video/mp4"});
}

void Settings::makeDefaultPlayer() {
    const QStringList types = mediaTypes();
    if (types.isEmpty()) {
        m_defaultPlayerError = tr("OmaPlayer's launcher entry wasn't found. Install it as a package first.");
        emit defaultPlayerChanged();
        return;
    }
    auto *assign = new QProcess(this);
    connect(assign, &QProcess::finished, this, [this, assign](int code, QProcess::ExitStatus status) {
        assign->deleteLater();
        m_defaultPlayerError = status == QProcess::NormalExit && code == 0
                                   ? QString() : tr("xdg-mime couldn't set it: %1").arg(QString::fromUtf8(assign->readAllStandardError()).trimmed());
        emit defaultPlayerChanged();
        checkDefaultPlayer();
    });
    connect(assign, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_defaultPlayerError = tr("xdg-mime isn't installed.");
            emit defaultPlayerChanged();
        }
    });
    assign->start("xdg-mime", QStringList{"default", "omaplayer.desktop"} + types);
}

// What Reopen Last File opens: the newest file that isn't playing now.
QString Settings::lastFile() const {
    for (const auto &path : m_store->value("state/recent").toStringList())
        if (!m_missing.contains(path) && (path != m_player->path() || m_player->idle()))
            return path;
    return {};
}

// Recent files are two entries in the store: the paths, newest first, and a
// JSON object of what's known about each, keyed by path. Every change starts
// from the file, which another window may have written since.
void Settings::remember(const QString &path) {
    if (path.isEmpty())
        return;
    m_missing.remove(path);
    m_store->sync();
    QStringList paths = m_store->value("state/recent").toStringList();
    paths.removeAll(path);
    paths.prepend(path);
    // With the list off, only what Reopen Last File needs.
    storeRecent(paths.mid(0, m_values.value("playback/recent").toBool() ? 10 : 2), recentDetails());
    if (path.contains("://"))
        rememberDetails(path, {{"title", m_player->title()}});
}

void Settings::rememberDetails(const QString &path, const QVariantMap &details) {
    m_store->sync();
    // Cleared or taken off the list while it played: it stays off.
    const QStringList paths = m_store->value("state/recent").toStringList();
    if (!paths.contains(path))
        return;
    QVariantMap all = recentDetails();
    QVariantMap entry = all.value(path).toMap();
    entry.insert(details);
    all.insert(path, entry);
    storeRecent(paths, all);
}

QVariantMap Settings::recentDetails() const {
    return QJsonDocument::fromJson(m_store->value("state/recentDetails").toString().toUtf8()).object().toVariantMap();
}

void Settings::storeRecent(const QStringList &paths, const QVariantMap &details) {
    QVariantMap kept;
    for (const auto &path : paths)
        if (details.contains(path))
            kept.insert(path, details.value(path));
    m_store->setValue("state/recent", paths);
    m_store->setValue("state/recentDetails",
                      QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(kept)).toJson(QJsonDocument::Compact)));
    emit recentChanged();
}

QVariantList Settings::recent() const {
    QVariantList list;
    if (!m_values.value("playback/recent").toBool())
        return list;
    const QVariantMap details = recentDetails();
    for (const auto &path : m_store->value("state/recent").toStringList()) {
        if (m_missing.contains(path))
            continue;
        QVariantMap entry = details.value(path).toMap();
        entry.insert("path", path);
        list.append(entry);
    }
    return list;
}

void Settings::forgetRecent(const QString &path) {
    m_store->sync();
    QStringList paths = m_store->value("state/recent").toStringList();
    paths.removeAll(path);
    storeRecent(paths, recentDetails());
}

void Settings::clearRecent() {
    storeRecent({}, {});
}

// On a thread of its own: a network drive that's gone can take a minute to
// say so, and the window doesn't wait for it.
void Settings::findMissing() {
    const QStringList paths = m_store->value("state/recent").toStringList();
    QThreadPool::globalInstance()->start([paths, settings = QPointer<Settings>(this)] {
        QSet<QString> missing;
        for (const auto &path : paths)
            if (!path.contains("://") && !QFile::exists(path))
                missing.insert(path);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [settings, missing] {
            if (!settings || settings->m_missing == missing)
                return;
            settings->m_missing = missing;
            emit settings->recentChanged();
        }, Qt::QueuedConnection);
    });
}

bool Settings::updatesWithOmarchy() {
    return QFile::exists(QDir::home().filePath(".config/omarchy/hooks/post-update.d/omaplayer"));
}
