#include "music.h"

#include "player.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>

Music::Music(Player *player, QObject *parent) : QObject(parent), m_player(player) {
    connect(player, &Player::fileLoaded, this, &Music::refresh);
    connect(player, &Player::tracksChanged, this, &Music::refresh);
    connect(player, &Player::titleChanged, this, &Music::refresh);
    connect(player, &Player::idleChanged, this, &Music::refresh);

    m_extract.setStandardInputFile(QProcess::nullDevice());
    connect(&m_extract, &QProcess::finished, this, [this] { setCover(m_extract.readAllStandardOutput()); });
    connect(&m_extract, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            setCover({});
    });
}

Music::~Music() {
    m_extract.disconnect(this);
    m_extract.kill();
    m_extract.waitForFinished(1000);
}

void Music::refresh() {
    const QVariantList tracks = m_player->idle() ? QVariantList() : m_player->get("track-list").toList();
    // Between two files nothing is known yet. The last song stays up, so an
    // album doesn't blink from one to the next.
    if (tracks.isEmpty() && !m_player->idle())
        return;

    const QString path = m_player->path();
    const bool stream = path.contains("://");
    bool sound = false, picture = false;
    for (const auto &item : tracks) {
        const QVariantMap track = item.toMap();
        if (track.value("type") == "audio")
            sound = true;
        // Only a local file's cover can be shown here; a stream's stays with
        // mpv, as a picture.
        else if (track.value("type") == "video" && (stream || !track.value("albumart").toBool()))
            picture = true;
    }
    const bool active = sound && !picture;

    QString title, artist, album;
    if (active) {
        title = m_player->get("media-title").toString();
        // A song without a title goes by its file's name.
        if (!stream && title == QFileInfo(path).fileName())
            title = QFileInfo(path).completeBaseName();
        const QVariantMap tags = m_player->get("metadata").toMap();
        QString albumArtist, station;
        for (auto it = tags.begin(); it != tags.end(); ++it) {
            const QString key = it.key().toLower(), value = it.value().toString().simplified();
            if (key == "artist")
                artist = value;
            else if (key == "album_artist")
                albumArtist = value;
            else if (key == "album")
                album = value;
            else if (key == "icy-name")
                station = value;
        }
        if (artist.isEmpty())
            artist = albumArtist.isEmpty() ? station : albumArtist;
        findCover(tracks);
    } else {
        m_coverKey.clear();
        m_extract.kill();
        setCover({});
    }

    if (active == m_active && title == m_title && artist == m_artist && album == m_album)
        return;
    m_active = active;
    m_title = title;
    m_artist = artist;
    m_album = album;
    emit changed();
}

void Music::findCover(const QVariantList &tracks) {
    QVariantMap cover;
    for (const auto &item : tracks) {
        const QVariantMap track = item.toMap();
        if (track.value("type") == "video" && track.value("albumart").toBool()
            && (cover.isEmpty() || track.value("selected").toBool()))
            cover = track;
    }
    const QString beside = cover.value("external-filename").toString();
    const QString key = cover.isEmpty() ? QString() : beside.isEmpty() ? m_player->path() + "\n" + cover.value("ff-index").toString() : beside;
    if (key == m_coverKey && !key.isEmpty())
        return;
    m_coverKey = key;
    // The one being read is another song's. Its finished() is dealt with
    // before the next starts.
    if (m_extract.state() != QProcess::NotRunning) {
        const QSignalBlocker quiet(m_extract);
        m_extract.kill();
        m_extract.waitForFinished(1000);
    }
    if (cover.isEmpty()) {
        setCover({});
    } else if (!beside.isEmpty()) {
        QFile file(beside);
        setCover(file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray());
    } else {
        m_extract.start("ffmpeg", {"-v", "error", "-nostdin", "-i", "file:" + QFileInfo(m_player->path()).absoluteFilePath(),
                                   "-map", "0:" + cover.value("ff-index").toString(), "-c", "copy", "-frames:v", "1",
                                   "-f", "image2pipe", "-"});
    }
}

void Music::setCover(const QByteArray &data) {
    {
        const QMutexLocker lock(&m_cover->mutex);
        // The next song on an album has the same one.
        if (m_cover->data == data)
            return;
        m_cover->data = data;
    }
    m_covered = !data.isEmpty();
    ++m_revision;
    emit coverChanged();
}

QString Music::cover() const {
    return m_covered ? QString("image://cover/%1").arg(m_revision) : QString();
}

QQuickImageProvider *Music::provider() {
    class Provider : public QQuickImageProvider {
    public:
        explicit Provider(std::shared_ptr<Cover> cover) : QQuickImageProvider(Image), m_cover(std::move(cover)) {}
        QImage requestImage(const QString &, QSize *size, const QSize &) override {
            QByteArray data;
            {
                const QMutexLocker lock(&m_cover->mutex);
                data = m_cover->data;
            }
            QBuffer buffer(&data);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer);
            // Tags sometimes call a PNG a JPEG.
            reader.setDecideFormatFromContent(true);
            reader.setAutoTransform(true);
            // Scans can be huge; this is sharp at any size it's shown.
            constexpr int most = 1600;
            const QSize full = reader.size();
            if (full.width() > most || full.height() > most)
                reader.setScaledSize(full.scaled(most, most, Qt::KeepAspectRatio));
            const QImage image = reader.read();
            if (size)
                *size = image.size();
            return image;
        }

    private:
        std::shared_ptr<Cover> m_cover;
    };
    return new Provider(m_cover);
}
