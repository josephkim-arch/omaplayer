#pragma once

#include <QCache>
#include <QImage>
#include <QObject>
#include <QQuickImageProvider>
#include <QThread>
#include <QTimer>
#include <atomic>

class Player;
class ThumbnailWorker;

// Small pictures of other moments in the file that's playing, for the
// timeline and scene browser. A second, software-only mpv takes them on a
// thread at low priority so playback always comes first. It starts with the
// first picture asked for and goes away once nobody has asked for a while.
class Thumbnailer : public QObject {
    Q_OBJECT
    // The picture to show, for an Image; empty when there's none.
    Q_PROPERTY(QString source READ source NOTIFY changed)
    // Its size in the window's own units.
    Q_PROPERTY(QSizeF size READ size NOTIFY changed)

public:
    explicit Thumbnailer(Player *player, QObject *parent = nullptr);
    ~Thumbnailer() override;

    QString source() const;
    QSizeF size() const { return m_image.deviceIndependentSize(); }
    QImage image() const { return m_image; }
    // Whether the timeline can show pictures of this file: a local one, with
    // a video track that isn't cover art.
    Q_INVOKABLE bool available() const;

    // The picture nearest a moment; scale is the screen's. The last one stays
    // up until it's there. Moments asked for meanwhile replace each other, so
    // a sweep along the timeline never queues up.
    Q_INVOKABLE void request(double seconds, double scale = 1);
    // A scene needs its own picture, never a passing one from the timeline.
    // Returns its URL if cached, otherwise try again on sceneReady.
    Q_INVOKABLE QString requestScene(double seconds, double scale = 1);
    // The pointer left or the browser closed.
    Q_INVOKABLE void clear();

    // Hands the picture to QML as image://thumbnail/…; the engine owns it.
    QQuickImageProvider *provider();

signals:
    void changed();
    void sceneReady(bool success);
    // To the worker's thread.
    void wanted(const QString &path, qint64 slot, double seconds, double scale, int rotate);
    void released();

private:
    void select(qint64 slot, double scale);
    void ask();
    void show(const QImage &image);
    void taken(const QString &path, qint64 slot, int rotate, const QImage &image);
    void forget();

    Player *m_player;
    QThread m_thread;
    ThumbnailWorker *m_worker;
    QTimer m_release;
    QCache<qint64, QImage> m_cache;
    QImage m_image;
    int m_revision = 0;
    double m_scale = 1;
    int m_rotate = 0;
    // The requested timeline or scene slot (-1 when hidden).
    qint64 m_slot = -1;
    bool m_busy = false;
    // A file no picture can be taken from isn't tried again.
    QString m_unusable;

    double slotLength() const;
};
