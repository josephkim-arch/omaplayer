#include "thumbnailer.h"

#include <QElapsedTimer>
#include <QFileInfo>

#include <mpv/client.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "player.h"

namespace {
// The box every picture fits in, in the window's units.
constexpr QSize box(240, 136);
// The timeline's distinct pictures: finer than a pointer can tell apart.
constexpr int pictures = 400;
}

// Lives on the thumbnail thread, with the mpv that takes the pictures.
class ThumbnailWorker : public QObject {
    Q_OBJECT

public:
    ~ThumbnailWorker() override { release(); }

    // Set from the main thread to give up on whatever is being waited for.
    std::atomic<bool> stopping = false;

    void take(const QString &path, double seconds, double scale, int rotate) {
        const bool fresh = !m_mpv || path != m_path || scale != m_scale;
        bool ready = true;
        if (fresh) {
            release();
            ready = open(path, seconds, scale, rotate);
        } else {
            // Leftovers of the last seek aren't this one's.
            while (mpv_wait_event(m_mpv, 0)->event_id != MPV_EVENT_NONE) {}
            mpv_set_property_string(m_mpv, "video-rotate", QByteArray::number(rotate).constData());
            const QByteArray at = QByteArray::number(seconds, 'f', 3);
            const char *seek[] = {"seek", at.constData(), "absolute+keyframes", nullptr};
            ready = mpv_command(m_mpv, seek) >= 0;
        }
        QImage image;
        if (ready && waitForFrame())
            image = grab();
        emit taken(path, seconds, image);
    }

    void release() {
        if (m_mpv)
            mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }

signals:
    void taken(const QString &path, double seconds, const QImage &image);

private:
    mpv_handle *m_mpv = nullptr;
    QString m_path;
    double m_scale = 1;

    bool open(const QString &path, double seconds, double scale, int rotate) {
        // Reading a pipe or a device a second time would take from playback.
        if (!QFileInfo(path).isFile())
            return false;
        // On Linux a thread's niceness is its own, and threads it starts
        // inherit it: every thread of this mpv yields to playback.
        setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), 10);
        m_mpv = mpv_create();
        if (!m_mpv)
            return false;
        m_path = path;
        m_scale = scale;
        // Shrunk before anything is copied, with the pixels made square.
        const QSize most = (QSizeF(box) * scale).toSize();
        const QByteArray shrink = QString("lavfi=[scale=w='max(2,trunc(min(%1,%2*dar)/2)*2)':h='max(2,trunc(min(%2,%1/dar)/2)*2)'"
                                          ":flags=fast_bilinear,setsar=1]").arg(most.width()).arg(most.height()).toUtf8();
        for (const auto &[name, value] : std::initializer_list<std::pair<const char *, QByteArray>>{
                 {"config", "no"}, {"load-scripts", "no"}, {"ytdl", "no"}, {"idle", "yes"}, {"keep-open", "yes"},
                 {"pause", "yes"}, {"resume-playback", "no"}, {"vo", "null"}, {"ao", "null"}, {"aid", "no"}, {"sid", "no"},
                 {"sub-auto", "no"}, {"audio-file-auto", "no"}, {"cover-art-auto", "no"}, {"hwdec", "no"},
                 // The cheapest decode that still gives a picture this small.
                 {"hr-seek", "no"}, {"vd-lavc-threads", "2"}, {"vd-lavc-skiploopfilter", "all"}, {"vd-lavc-fast", "yes"},
                 // Only what the next picture needs is read from disk.
                 {"cache", "no"}, {"demuxer-readahead-secs", "0"}, {"demuxer-max-bytes", "8MiB"}, {"demuxer-max-back-bytes", "0"},
                 {"video-rotate", QByteArray::number(rotate)}, {"vf", shrink}, {"start", QByteArray::number(seconds, 'f', 3)}})
            if (mpv_set_option_string(m_mpv, name, value.constData()) < 0)
                qWarning("mpv rejected thumbnail option %s=%s", name, value.constData());
        if (mpv_initialize(m_mpv) < 0)
            return false;
        const QByteArray file = path.toUtf8();
        const char *load[] = {"loadfile", file.constData(), nullptr};
        return mpv_command(m_mpv, load) >= 0;
    }

    bool waitForFrame() {
        QElapsedTimer clock;
        clock.start();
        while (!stopping && clock.elapsed() < 5000) {
            const mpv_event *event = mpv_wait_event(m_mpv, 0.1);
            if (event->event_id == MPV_EVENT_PLAYBACK_RESTART)
                return true;
            if (event->event_id == MPV_EVENT_END_FILE || event->event_id == MPV_EVENT_SHUTDOWN)
                return false;
        }
        return false;
    }

    // mpv turns the picture itself, by the file's rotation and video-rotate.
    QImage grab() {
        const char *take[] = {"screenshot-raw", "video", nullptr};
        mpv_node result;
        if (mpv_command_ret(m_mpv, take, &result) < 0)
            return {};
        qint64 width = 0, height = 0, stride = 0;
        const mpv_byte_array *data = nullptr;
        bool known = false;
        if (result.format == MPV_FORMAT_NODE_MAP) {
            for (int i = 0; i < result.u.list->num; ++i) {
                const QByteArray key = result.u.list->keys[i];
                const mpv_node &value = result.u.list->values[i];
                if (key == "w" && value.format == MPV_FORMAT_INT64)
                    width = value.u.int64;
                else if (key == "h" && value.format == MPV_FORMAT_INT64)
                    height = value.u.int64;
                else if (key == "stride" && value.format == MPV_FORMAT_INT64)
                    stride = value.u.int64;
                else if (key == "format" && value.format == MPV_FORMAT_STRING)
                    known = qstrcmp(value.u.string, "bgr0") == 0;
                else if (key == "data" && value.format == MPV_FORMAT_BYTE_ARRAY)
                    data = value.u.ba;
            }
        }
        QImage image;
        if (known && data && width > 0 && height > 0 && stride >= width * 4 && data->size >= size_t(stride * height))
            image = QImage(static_cast<const uchar *>(data->data), int(width), int(height), stride, QImage::Format_RGB32).copy();
        mpv_free_node_contents(&result);
        if (image.isNull())
            return image;
        const QSize most = (QSizeF(box) * m_scale).toSize();
        if (image.width() > most.width() || image.height() > most.height())
            image = image.scaled(most, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        image.setDevicePixelRatio(m_scale);
        return image;
    }
};

Thumbnailer::Thumbnailer(Player *player, QObject *parent)
    : QObject(parent), m_player(player), m_worker(new ThumbnailWorker), m_cache(150) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(this, &Thumbnailer::wanted, m_worker, &ThumbnailWorker::take);
    connect(this, &Thumbnailer::released, m_worker, &ThumbnailWorker::release);
    connect(m_worker, &ThumbnailWorker::taken, this, &Thumbnailer::taken);

    m_release.setSingleShot(true);
    m_release.setInterval(20000);
    connect(&m_release, &QTimer::timeout, this, &Thumbnailer::released);

    connect(player, &Player::pathChanged, this, &Thumbnailer::forget);
    connect(player, &Player::fileLoaded, this, &Thumbnailer::forget);
    connect(player, &Player::idleChanged, this, &Thumbnailer::forget);
}

Thumbnailer::~Thumbnailer() {
    m_worker->stopping = true;
    if (m_thread.isRunning()) {
        m_thread.quit();
        m_thread.wait();
    } else {
        delete m_worker;
    }
}

QString Thumbnailer::source() const {
    return m_image.isNull() ? QString() : QString("image://thumbnail/%1").arg(m_revision);
}

bool Thumbnailer::available() const {
    if (m_player->idle() || m_player->duration() <= 0 || m_player->path().contains("://") || m_player->path() == "-"
        || m_player->path() == m_unusable)
        return false;
    for (const auto &item : m_player->tracks()) {
        const QVariantMap track = item.toMap();
        if (track.value("type") == "video" && !track.value("albumart").toBool() && !track.value("image").toBool())
            return true;
    }
    return false;
}

double Thumbnailer::slotLength() const {
    return m_player->duration() / pictures;
}

void Thumbnailer::request(double seconds, double scale) {
    if (!available()) {
        clear();
        return;
    }
    // Turned from the menu, the pictures turn too.
    const int rotate = m_player->get("video-rotate").toInt();
    if (scale != m_scale || rotate != m_rotate) {
        m_cache.clear();
        m_scale = scale;
        m_rotate = rotate;
    }
    m_release.start();
    const int slot = qBound(0, int(seconds / slotLength()), pictures - 1);
    if (slot == m_slot)
        return;
    m_slot = slot;
    if (const QImage *known = m_cache.object(slot))
        show(*known);
    else if (!m_busy)
        ask();
}

void Thumbnailer::ask() {
    m_busy = true;
    if (!m_thread.isRunning())
        m_thread.start();
    emit wanted(m_player->path(), m_slot * slotLength(), m_scale, m_rotate);
}

void Thumbnailer::taken(const QString &path, double seconds, const QImage &image) {
    m_busy = false;
    if (path == m_player->path() && available()) {
        if (image.isNull()) {
            m_unusable = path;
            clear();
            return;
        }
        // One taken before the scale or rotation changed is no use now.
        if (image.devicePixelRatio() == m_scale) {
            m_cache.insert(qRound(seconds / slotLength()), new QImage(image));
            // Even when the pointer has moved on: a sweep shows what it passes.
            if (m_slot >= 0)
                show(image);
        }
    }
    if (m_slot >= 0 && available() && !m_cache.contains(m_slot))
        ask();
    else if (m_slot >= 0 && m_cache.contains(m_slot))
        show(*m_cache.object(m_slot));
}

void Thumbnailer::show(const QImage &image) {
    if (image.cacheKey() == m_image.cacheKey())
        return;
    m_image = image;
    ++m_revision;
    emit changed();
}

void Thumbnailer::clear() {
    m_slot = -1;
    if (m_image.isNull())
        return;
    m_image = {};
    emit changed();
}

// Another file, or none: its pictures and its mpv go.
void Thumbnailer::forget() {
    clear();
    m_cache.clear();
    m_unusable.clear();
    m_release.stop();
    if (m_thread.isRunning())
        emit released();
}

QQuickImageProvider *Thumbnailer::provider() {
    // Asked on the main thread, since the Image isn't asynchronous.
    class Provider : public QQuickImageProvider {
    public:
        explicit Provider(Thumbnailer *thumbnailer) : QQuickImageProvider(Image), m_thumbnailer(thumbnailer) {}
        QImage requestImage(const QString &, QSize *size, const QSize &) override {
            const QImage image = m_thumbnailer->image();
            if (size)
                *size = image.size();
            return image;
        }

    private:
        Thumbnailer *m_thumbnailer;
    };
    return new Provider(this);
}

#include "thumbnailer.moc"
