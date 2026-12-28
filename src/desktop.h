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

    void setWindow(QWindow *window) { m_window = window; }
    bool available() const { return !m_hyprctl.isEmpty() || m_window; }
    bool pictureInPicture() const { return m_pictureInPicture; }

    // Pops the window out to a pinned, floating corner of its monitor, sized
    // for a picture of this aspect (width / height), or puts it back.
    Q_INVOKABLE void setPictureInPicture(bool on, double aspect = 16.0 / 9.0);
    // Inhibit idle while a video plays.
    void setAwake(bool awake);

    // Where a picture-in-picture window goes on a monitor: its logical size
    // and reserved edges (bar), in the order hyprctl reports them.
    static QRect cornerFor(const QJsonObject &monitor, double aspect);

signals:
    void pictureInPictureChanged();

private:
    QString m_hyprctl;
    bool m_pictureInPicture = false;
    bool m_awake = false;
    QDBusPendingCallWatcher *m_inhibit = nullptr;
    QPointer<QWindow> m_window;
    QRect m_geometry;
    QSize m_minimum;
    Qt::WindowFlags m_flags;
    Qt::WindowState m_state = Qt::WindowNoState;

    bool hyprlandPictureInPicture(bool on, double aspect);
    void inhibitIdle(bool gnome);
    QJsonObject client() const;
    QJsonObject monitor(int id) const;
    QByteArray run(const QStringList &arguments) const;
    void dispatch(const QString &lua, const QStringList &classic) const;
};
