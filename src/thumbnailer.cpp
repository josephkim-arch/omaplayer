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

// HDR to SDR, on a picture already shrunk: mpv's own conversion for a
// screenshot cuts off everything brighter than 100 nits. White is 203 nits, as
// HDR is graded, and highlights up to 1000 are rolled off into what's left.
// Going through RGB first uses whatever matrix and range the file says.
QByteArray toneMapping(const QByteArray &transfer, const QByteArray &primaries) {
    return ",format=gbrp10le,zscale=tin=" + transfer + ":pin=" + primaries + ":min=gbr:rin=full:t=linear:p=709:npl=203,format=gbrpf32le"
           ",tonemap=mobius:param=0.3:desat=0:peak=4.93"
           ",zscale=tin=linear:pin=709:min=gbr:rin=full:t=iec61966-2-1:p=709:m=gbr:r=full:npl=203,format=gbrp";
}
}

// Lives on the thumbnail thread, with the mpv that takes the pictures.
class ThumbnailWorker : public QObject {
    Q_OBJECT

public:
    ~ThumbnailWorker() override { release(); }

    // Set from the main thread to give up on whatever is being waited for.
    std::atomic<bool> stopping = false;

    void take(const QString &path, qint64 slot, double seconds, double scale, int rotate) {
        const bool exact = slot >= pictures;
        const bool fresh = !m_mpv || path != m_path || scale != m_scale;
        bool ready = true;
        if (fresh) {
            release();
            ready = open(path, seconds, scale, rotate, exact);
        } else {
            // Leftovers of the last seek aren't this one's.
            while (mpv_wait_event(m_mpv, 0)->event_id != MPV_EVENT_NONE) {}
            mpv_set_property_string(m_mpv, "video-rotate", QByteArray::number(rotate).constData());
            ready = seek(seconds, exact);
        }
        QImage image;
        if (ready && waitForFrame())
            image = grab();
        // Only the first picture tells whether the file is HDR.
        if (fresh && !image.isNull() && path != m_unmappable) {
            const QByteArray mapping = hdrMapping();
            if (!mapping.isEmpty()) {
                const QImage mapped = remap(mapping, seconds, exact);
                if (!mapped.isNull()) {
                    image = mapped;
                } else if (!stopping) {
                    // Better too bright than no pictures at all.
                    m_unmappable = path;
                    release();
                }
            }
        }
        emit taken(path, slot, rotate, image);
    }

    void release() {
        if (m_mpv)
            mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }

signals:
    void taken(const QString &path, qint64 slot, int rotate, const QImage &image);

private:
    mpv_handle *m_mpv = nullptr;
    QString m_path;
    double m_scale = 1;
    QByteArray m_shrink;
    // A file whose HDR couldn't be converted is shown as it is.
    QString m_unmappable;

    bool seek(double seconds, bool exact) {
        const QByteArray at = QByteArray::number(seconds, 'f', 3);
        const char *command[] = {"seek", at.constData(), exact ? "absolute+exact" : "absolute+keyframes", nullptr};
        return mpv_command(m_mpv, command) >= 0;
    }

    QByteArray text(const char *property) {
        char *value = mpv_get_property_string(m_mpv, property);
        const QByteArray text = value;
        mpv_free(value);
        return text;
    }

    // The filters an HDR file needs, or nothing for SDR. The decoder's own
    // parameters won't do: they miss what only the container says.
    QByteArray hdrMapping() {
        const QByteArray gamma = text("video-params/gamma"), primaries = text("video-params/primaries");
        if (gamma != "pq" && gamma != "hlg")
            return {};
        return toneMapping(gamma == "pq" ? "smpte2084" : "arib-std-b67",
                           primaries == "bt.709" ? "709" : primaries == "display-p3" ? "smpte432" : "2020");
    }

    // The same moment again, tone mapped, as every picture after it will be.
    QImage remap(const QByteArray &mapping, double seconds, bool exact) {
        const QByteArray filter = "lavfi=[" + m_shrink + mapping + "]";
        if (mpv_set_property_string(m_mpv, "vf", filter.constData()) < 0)
            return {};
        while (mpv_wait_event(m_mpv, 0)->event_id != MPV_EVENT_NONE) {}
        return seek(seconds, exact) && waitForFrame() ? grab() : QImage();
    }

    bool open(const QString &path, double seconds, double scale, int rotate, bool exact) {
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
        m_shrink = QString("scale=w='max(2,trunc(min(%1,%2*dar)/2)*2)':h='max(2,trunc(min(%2,%1/dar)/2)*2)'"
                           ":flags=fast_bilinear,setsar=1").arg(most.width()).arg(most.height()).toUtf8();
        for (const auto &[name, value] : std::initializer_list<std::pair<const char *, QByteArray>>{
                 {"config", "no"}, {"load-scripts", "no"}, {"ytdl", "no"}, {"idle", "yes"}, {"keep-open", "yes"},
                 {"pause", "yes"}, {"resume-playback", "no"}, {"vo", "null"}, {"ao", "null"}, {"aid", "no"}, {"sid", "no"},
                 {"sub-auto", "no"}, {"audio-file-auto", "no"}, {"cover-art-auto", "no"}, {"hwdec", "no"},
                 // The cheapest decode that still gives a picture this small.
                 {"hr-seek", exact ? "yes" : "no"}, {"vd-lavc-threads", "2"}, {"vd-lavc-skiploopfilter", "all"}, {"vd-lavc-fast", "yes"},
                 // Only what the next picture needs is read from disk.
                 {"cache", "no"}, {"demuxer-readahead-secs", "0"}, {"demuxer-max-bytes", "8MiB"}, {"demuxer-max-back-bytes", "0"},
                 {"video-rotate", QByteArray::number(rotate)}, {"vf", "lavfi=[" + m_shrink + "]"}, {"start", QByteArray::number(seconds, 'f', 3)}})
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
        // bgr0 leaves the fourth byte unspecified. Qt uploads RGB32 as
        // opaque BGRA, so a zero byte can hide the preview on Wayland.
        for (int y = 0; y < image.height(); ++y) {
            auto *row = reinterpret_cast<QRgb *>(image.scanLine(y));
            for (int x = 0; x < image.width(); ++x)
                row[x] |= 0xff000000u;
        }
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
    select(qBound(0, int(seconds / slotLength()), pictures - 1), scale);
}

QString Thumbnailer::requestScene(double seconds, double scale) {
    if (!available() || !m_player->seekable())
        return {};
    // After the timeline slots, scenes are cached by their exact millisecond.
    const qint64 slot = pictures + qRound64(seconds * 1000);
    select(slot, scale);
    return m_cache.contains(slot) ? QString("image://thumbnail/scene/%1").arg(slot) : QString();
}

void Thumbnailer::select(qint64 slot, double scale) {
    // Turned from the menu, the pictures turn too.
    const int rotate = m_player->get("video-rotate").toInt();
    if (scale != m_scale || rotate != m_rotate) {
        m_cache.clear();
        m_slot = -1;
        m_scale = scale;
        m_rotate = rotate;
    }
    m_release.start();
    if (slot == m_slot)
        return;
    m_slot = slot;
    if (const QImage *known = m_cache.object(slot)) {
        if (slot < pictures)
            show(*known);
    } else if (!m_busy)
        ask();
}

void Thumbnailer::ask() {
    m_busy = true;
    if (!m_thread.isRunning())
        m_thread.start();
    const double at = m_slot < pictures ? m_slot * slotLength() : (m_slot - pictures) / 1000.;
    emit wanted(m_player->path(), m_slot, at, m_scale, m_rotate);
}

void Thumbnailer::taken(const QString &path, qint64 slot, int rotate, const QImage &image) {
    m_busy = false;
    if (path == m_player->path() && available()) {
        // An exact seek can time out even when keyframes work fine.
        if (image.isNull() && slot < pictures) {
            m_unusable = path;
            clear();
            return;
        }
        if (image.isNull() && slot == m_slot) {
            clear();
            emit sceneReady(false);
            return;
        }
        // One taken before the scale or rotation changed is no use now.
        if (!image.isNull() && image.devicePixelRatio() == m_scale && rotate == m_rotate) {
            m_cache.insert(slot, new QImage(image));
            // Even when the pointer has moved on: a sweep shows what it passes.
            if (m_slot >= 0 && m_slot < pictures && slot < pictures)
                show(image);
        }
    }
    if (m_slot < 0 || !available())
        return;
    if (!m_cache.contains(m_slot))
        ask();
    else if (m_slot >= pictures)
        emit sceneReady(true);
    else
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
        QImage requestImage(const QString &id, QSize *size, const QSize &) override {
            QImage image = m_thumbnailer->image();
            if (id.startsWith("scene/")) {
                const auto *cached = m_thumbnailer->m_cache.object(id.mid(6).toLongLong());
                image = cached ? *cached : QImage();
            }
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
