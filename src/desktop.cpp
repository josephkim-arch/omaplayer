#include "desktop.h"

#include <QGuiApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QRect>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>
#include <cmath>
#include <utility>

Desktop::Desktop(QObject *parent, const QString &hyprctl)
    : QObject(parent), m_hyprctl(qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE") ? QString() : hyprctl) {}

Desktop::~Desktop() {
    if (m_inhibit)
        setAwake(false);
}

QByteArray Desktop::run(const QStringList &arguments) const {
    QProcess process;
    process.start(m_hyprctl, arguments);
    if (!process.waitForFinished(2000))
        return {};
    return process.readAllStandardOutput();
}

// Hyprland set up in Lua takes the first form; older setups the classic one.
void Desktop::dispatch(const QString &lua, const QStringList &classic) const {
    const QByteArray reply = run({"dispatch", lua});
    if (reply.isEmpty() || reply.contains("error"))
        run(QStringList{"dispatch"} + classic);
}

QJsonObject Desktop::client() const {
    const qint64 pid = QCoreApplication::applicationPid();
    for (const auto &value : QJsonDocument::fromJson(run({"clients", "-j"})).array())
        if (value.toObject().value("pid").toInteger() == pid)
            return value.toObject();
    return {};
}

QJsonObject Desktop::monitor(int id) const {
    for (const auto &value : QJsonDocument::fromJson(run({"monitors", "-j"})).array())
        if (value.toObject().value("id").toInt() == id)
            return value.toObject();
    return {};
}

// A third of the monitor's width, as tall as the picture needs (but no more
// than 40% of the height), in the bottom-right corner clear of the bar and
// any other reserved edge.
static QRect corner(const QRect &screen, double aspect, QSize minimum = {}) {
    if (!(aspect > 0.1 && aspect < 10))
        aspect = 16.0 / 9.0;
    int w = int(std::lround(screen.width() / 3.0));
    int h = int(std::lround(w / aspect));
    if (h > screen.height() * 0.4) {
        h = int(std::lround(screen.height() * 0.4));
        w = int(std::lround(h * aspect));
    }
    QRect result(QPoint(), QSize(w, h).expandedTo(minimum));
    result.moveBottomRight(screen.bottomRight() - QPoint(20, 20));
    return result;
}

QRect Desktop::cornerFor(const QJsonObject &monitor, double aspect) {
    const double scale = monitor.value("scale").toDouble(1);
    const int x = monitor.value("x").toInt(), y = monitor.value("y").toInt();
    const int width = int(std::lround(monitor.value("width").toInt() / scale));
    const int height = int(std::lround(monitor.value("height").toInt() / scale));
    const QJsonArray reserved = monitor.value("reserved").toArray(); // left, top, right, bottom
    const int right = reserved.size() == 4 ? reserved[2].toInt() : 0;
    const int bottom = reserved.size() == 4 ? reserved[3].toInt() : 0;
    return corner({x, y, width, height}, aspect).translated(-right, -bottom);
}

void Desktop::setPictureInPicture(bool on, double aspect) {
    if (on == m_pictureInPicture || !available())
        return;
    const bool fullscreen = m_window && m_window->windowState() == Qt::WindowFullScreen;
    if (on && fullscreen)
        m_window->showNormal();
    if (!m_hyprctl.isEmpty()) {
        if (!hyprlandPictureInPicture(on, aspect))
            return;
    } else {
        if (!m_window->screen())
            return;
        // Wayland compositors choose the position and stacking order.
        const bool wayland = QGuiApplication::platformName().startsWith("wayland");
        if (on) {
            m_geometry = m_window->geometry();
            m_minimum = m_window->minimumSize();
            m_state = m_window->windowState();
            m_flags = m_window->flags();
            // Even a portrait video needs room for the smallest control bar.
            const QRect target = corner(m_window->screen()->availableGeometry(), aspect, {240, 135});
            m_window->setWindowState(Qt::WindowNoState);
            // KWin reconfigures the old window size if this flag changes.
            if (!wayland)
                m_window->setFlag(Qt::WindowStaysOnTopHint);
            m_window->setMinimumSize(m_minimum.boundedTo(target.size()));
            if (fullscreen || m_state == Qt::WindowMaximized) {
                // The compositor first restores the normal size. Resize after
                // that configure, or after a short wait if the size didn't change.
                auto *settle = new QTimer(this);
                settle->setSingleShot(true);
                connect(this, &Desktop::pictureInPictureChanged, settle, [this, settle] {
                    if (!m_pictureInPicture)
                        settle->deleteLater();
                });
                connect(m_window, &QWindow::widthChanged, settle, [settle] { settle->start(0); });
                connect(m_window, &QWindow::heightChanged, settle, [settle] { settle->start(0); });
                connect(settle, &QTimer::timeout, this, [this, settle, target] {
                    settle->deleteLater();
                    if (m_pictureInPicture && m_window) {
                        m_geometry = m_window->geometry();
                        m_window->setGeometry(target);
                    }
                });
                settle->start(350);
            } else {
                m_window->setGeometry(target);
            }
        } else {
            m_window->setFlags(m_flags);
            m_window->setMinimumSize(m_minimum);
            m_window->setGeometry(m_geometry);
            if (wayland && m_state == Qt::WindowMaximized) {
                // Let Mutter remember the normal size before maximizing.
                QTimer::singleShot(0, this, [this] {
                    if (m_window && !m_pictureInPicture)
                        m_window->setWindowState(Qt::WindowMaximized);
                });
            } else {
                m_window->setWindowState(m_state);
            }
        }
    }
    m_pictureInPicture = on;
    emit pictureInPictureChanged();
}

bool Desktop::hyprlandPictureInPicture(bool on, double aspect) {
    const QJsonObject self = client();
    const QString address = self.value("address").toString();
    if (address.isEmpty())
        return false;
    const QString window = "address:" + address;
    if (on) {
        const QRect corner = cornerFor(monitor(self.value("monitor").toInt()), aspect);
        if (!self.value("floating").toBool())
            dispatch(QString("hl.dsp.window.float({ window = \"%1\", action = \"on\" })").arg(window), {"setfloating", window});
        dispatch(QString("hl.dsp.window.resize({ window = \"%1\", x = %2, y = %3 })").arg(window).arg(corner.width()).arg(corner.height()),
                 {"resizewindowpixel", QString("exact %1 %2,%3").arg(corner.width()).arg(corner.height()).arg(window)});
        dispatch(QString("hl.dsp.window.move({ window = \"%1\", x = %2, y = %3 })").arg(window).arg(corner.x()).arg(corner.y()),
                 {"movewindowpixel", QString("exact %1 %2,%3").arg(corner.x()).arg(corner.y()).arg(window)});
        if (!self.value("pinned").toBool())
            dispatch(QString("hl.dsp.window.pin({ window = \"%1\" })").arg(window), {"pin", window});
        dispatch(QString("hl.dsp.window.alter_zorder({ window = \"%1\", mode = \"top\" })").arg(window), {"alterzorder", "top," + window});
        // Omarchy's own popped windows wear this tag (Super+O): rounded, and
        // re-centered when moved to another monitor.
        dispatch(QString("hl.dsp.window.tag({ window = \"%1\", tag = \"+pop\" })").arg(window), {"tagwindow", "+pop", window});
    } else {
        if (self.value("pinned").toBool())
            dispatch(QString("hl.dsp.window.pin({ window = \"%1\" })").arg(window), {"pin", window});
        dispatch(QString("hl.dsp.window.float({ window = \"%1\", action = \"off\" })").arg(window), {"settiled", window});
        dispatch(QString("hl.dsp.window.tag({ window = \"%1\", tag = \"-pop\" })").arg(window), {"tagwindow", "-pop", window});
    }
    return true;
}

static const QString kPortal = QStringLiteral("org.freedesktop.portal.Desktop");

static QDBusMessage gnomeSessionCall(const QString &method) {
    const QString service = QStringLiteral("org.gnome.SessionManager");
    return QDBusMessage::createMethodCall(service, "/org/gnome/SessionManager", service, method);
}

void Desktop::inhibitIdle(bool gnome) {
    QDBusMessage call;
    if (gnome) {
        // Outside an app scope the portal can forward a blank application ID,
        // which GNOME rejects even though the portal reports success.
        call = gnomeSessionCall("Inhibit");
        call << QStringLiteral("omaplayer") << 0u << tr("Playing") << 8u; // idle only
    } else {
        call = QDBusMessage::createMethodCall(kPortal, "/org/freedesktop/portal/desktop",
                                              "org.freedesktop.portal.Inhibit", "Inhibit");
        call << QString() << 8u << QVariantMap{{"reason", tr("Playing")}};
    }
    m_inhibit = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call),
                                            QCoreApplication::instance());
    if (gnome) {
        connect(m_inhibit, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *request) {
            if (request == m_inhibit && request->isError()) {
                request->deleteLater();
                inhibitIdle(false);
            }
        });
    }
}

static void releaseInhibit(QDBusPendingCallWatcher *request) {
    request->deleteLater();
    // GNOME returns a cookie, the portal a request path.
    if (request->reply().signature() == "u") {
        const QDBusPendingReply<uint> cookie = *request;
        if (cookie.isValid())
            QDBusConnection::sessionBus().send(gnomeSessionCall("Uninhibit") << cookie.value());
        return;
    }
    const QDBusPendingReply<QDBusObjectPath> reply = *request;
    if (reply.isValid())
        QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(
            kPortal, reply.value().path(), "org.freedesktop.portal.Request", "Close"));
}

void Desktop::setAwake(bool awake) {
    if (awake == m_awake)
        return;
    m_awake = awake;
    // Omarchy ships a rule for the noidle tag. On plain Hyprland the tag
    // alone has no effect, so use the portal just as on other desktops.
    static const bool omarchy = !qEnvironmentVariableIsEmpty("OMARCHY_PATH")
                             || !QStandardPaths::findExecutable("omarchy").isEmpty();
    if (m_hyprctl.isEmpty() || !omarchy) {
        if (awake) {
            static const bool gnome = qEnvironmentVariable("XDG_CURRENT_DESKTOP")
                                          .split(':').contains("GNOME", Qt::CaseInsensitive);
            inhibitIdle(gnome);
        } else {
            // A quick pause can beat the reply. Close that request as soon
            // as its handle arrives, even if playback has started again.
            auto *request = std::exchange(m_inhibit, nullptr);
            if (request->isFinished())
                releaseInhibit(request);
            else
                connect(request, &QDBusPendingCallWatcher::finished, request, releaseInhibit);
        }
        return;
    }
    const QString tag = QString(awake ? "+" : "-") + "noidle";
    const QString self = QString("pid:%1").arg(QCoreApplication::applicationPid());
    dispatch(QString("hl.dsp.window.tag({ tag = \"%1\", window = \"%2\" })").arg(tag, self), {"tagwindow", tag, self});
}
