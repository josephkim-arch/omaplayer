#pragma once

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QStringList>
#include <QWindow>

class QDBusPendingCallWatcher;

// Hyprland's native window controls on Omarchy, Qt elsewhere.
// Only the player's own window is ever moved.
class Desktop : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool pictureInPicture READ pictureInPicture NOTIFY pictureInPictureChanged)

public:
    // Tests can pass a stand-in for hyprctl or leave it empty for the Qt path.
    explicit Desktop(QObject *parent = nullptr, const QString &hyprctl = QStringLiteral("hyprctl"));
    ~Desktop() override;

    void setWindow(QWindow *window) {
        m_window = window;
        m_normalMinimum = window ? window->minimumSize() : QSize();
    }
    bool available() const { return !m_hyprctl.isEmpty() || m_window; }
    bool pictureInPicture() const { return m_pictureInPicture; }

    // Pops the window out to a pinned, floating corner of its monitor, sized
    // for a picture of this aspect (width / height), or puts it back.
    Q_INVOKABLE void setPictureInPicture(bool on, double aspect = 16.0 / 9.0);
    // Scale the picture in physical pixels. The bar and playlist sit outside it.
    // On Hyprland, tiling remains entirely under the compositor's control.
    Q_INVOKABLE int resizeVideo(QSize video, int percent, int barHeight, bool playlist);
    Q_INVOKABLE static int playlistWidth(int width);
    static QRect workArea(const QJsonObject &monitor);
    static QSize videoWindowSize(QSize video, double scale, QSize available, int barHeight, bool playlist);
    // Inhibit idle while a video plays.
    void setAwake(bool awake);

    // Where a picture-in-picture window goes on a monitor: its logical size
    // and reserved edges (bar), in the order hyprctl reports them.
    static QRect cornerFor(const QJsonObject &monitor, double aspect);

signals:
    void pictureInPictureChanged();
    void resizeBlockedByTiling(bool omarchy);

private:
    QString m_hyprctl;
    bool m_pictureInPicture = false;
    bool m_awake = false;
    QDBusPendingCallWatcher *m_inhibit = nullptr;
    QPointer<QWindow> m_window;
    QRect m_geometry;
    QSize m_minimum, m_normalMinimum;
    Qt::WindowFlags m_flags;
    Qt::WindowState m_state = Qt::WindowNoState;

    bool hyprlandPictureInPicture(bool on, double aspect);
    void placeFloating(const QString &window, const QRect &target) const;
    void inhibitIdle(bool gnome);
    QJsonObject client() const;
    QJsonObject monitor(int id) const;
    QByteArray run(const QStringList &arguments) const;
    void dispatch(const QString &lua, const QStringList &classic) const;
};
