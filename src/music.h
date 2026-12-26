#pragma once

#include <QByteArray>
#include <QMutex>
#include <QObject>
#include <QProcess>
#include <QQuickImageProvider>
#include <memory>

class Player;

// What the window shows when there's sound and no picture: the song's name,
// who it's by, and its cover. The cover is the one mpv found, in the file or
// beside it.
class Music : public QObject {
    Q_OBJECT
    // A song is playing: sound, and no video but cover art.
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString artist READ artist NOTIFY changed)
    Q_PROPERTY(QString album READ album NOTIFY changed)
    // The cover, for an Image; empty when there's none.
    Q_PROPERTY(QString cover READ cover NOTIFY coverChanged)

public:
    explicit Music(Player *player, QObject *parent = nullptr);
    ~Music() override;

    bool active() const { return m_active; }
    QString title() const { return m_title; }
    QString artist() const { return m_artist; }
    QString album() const { return m_album; }
    QString cover() const;

    // Hands the cover to QML as image://cover/…; the engine owns it.
    QQuickImageProvider *provider();

signals:
    void changed();
    void coverChanged();

private:
    void refresh();
    void findCover(const QVariantList &tracks);
    void setCover(const QByteArray &data);

    Player *m_player;
    bool m_active = false;
    QString m_title;
    QString m_artist;
    QString m_album;
    // The cover as it is in the file, decoded on the image loader's thread;
    // shared with it, since it may outlive this.
    struct Cover {
        QMutex mutex;
        QByteArray data;
    };
    std::shared_ptr<Cover> m_cover = std::make_shared<Cover>();
    bool m_covered = false;
    int m_revision = 0;
    // The file and track the cover came from, so a song isn't read twice.
    QString m_coverKey;
    QProcess m_extract;
};
