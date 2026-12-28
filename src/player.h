#pragma once

#include <QDeadlineTimer>
#include <QHash>
#include <QObject>
#include <QSize>
#include <QTimer>
#include <QVariant>
#include <memory>

class ClipSaver;
class QProcess;
struct mpv_handle;
struct mpv_event;

// The one libmpv instance behind the window. Playback state mpv reports is
// mirrored into properties QML binds to; actions go to mpv asynchronously so
// the interface never waits on the player core.
class Player : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool idle READ idle NOTIFY idleChanged)
    // A file has been asked for and hasn't started (or failed) yet.
    Q_PROPERTY(bool opening READ opening NOTIFY openingChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(bool seekable READ seekable NOTIFY seekableChanged)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(double subDelay READ subDelay NOTIFY subDelayChanged)
    // The subtitle on now, for a song's lyrics: empty when they're hidden.
    Q_PROPERTY(QString subtitleText READ subtitleText NOTIFY subtitleTextChanged)
    Q_PROPERTY(double audioDelay READ audioDelay NOTIFY audioDelayChanged)
    // The A-B repeat's ends in seconds, -1 where one isn't set.
    Q_PROPERTY(double loopStart READ loopStart NOTIFY loopChanged)
    Q_PROPERTY(double loopEnd READ loopEnd NOTIFY loopChanged)
    // How far a stream has been read ahead, in seconds; 0 for local files.
    Q_PROPERTY(double buffered READ buffered NOTIFY bufferedChanged)
    // Playback is held up waiting for data (or a seek), and how full the
    // buffer is while it is, or -1 when that isn't known.
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(int bufferingPercent READ bufferingPercent NOTIFY bufferingChanged)
    Q_PROPERTY(int playlistPosition READ playlistPosition NOTIFY playlistChanged)
    Q_PROPERTY(int playlistCount READ playlistCount NOTIFY playlistChanged)
    Q_PROPERTY(QVariantList playlist READ playlist NOTIFY playlistChanged)
    Q_PROPERTY(bool repeat READ repeat NOTIFY repeatChanged)
    // "off", "file" (this one over and over), or "playlist".
    // The sleep timer: minutes chosen, 0 when off, or -1 for the end of the
    // file, and the minutes left, rounded up.
    Q_PROPERTY(int sleepTimer READ sleepTimer NOTIFY sleepChanged)
    Q_PROPERTY(int sleepLeft READ sleepLeft NOTIFY sleepChanged)
    Q_PROPERTY(QString repeatMode READ repeatMode NOTIFY repeatChanged)
    Q_PROPERTY(QSize videoSize READ videoSize NOTIFY videoSizeChanged)
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY tracksChanged)
    // [{ title, time }], and the index of the one playing, or -1.
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int chapter READ chapter NOTIFY chapterChanged)
    // Bookmarks and chapters in timeline order. Chapter numbers stay mpv's.
    Q_PROPERTY(QVariantList markers READ markers NOTIFY markersChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    // Video renders into the window; None decodes without any output, for
    // tests and anything else that has no screen.
    enum class Output { Video, None };

    explicit Player(Output output = Output::Video, QObject *parent = nullptr);
    ~Player() override;

    mpv_handle *handle() const { return m_mpv; }
    bool mpvAtLeast(int minor) const;

    bool idle() const { return m_idle; }
    bool paused() const { return m_paused; }
    bool opening() const { return m_opening; }
    QString title() const { return m_title; }
    QString path() const { return m_path; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    bool seekable() const { return m_seekable; }
    double volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    double speed() const { return m_speed; }
    QString subtitleText() const { return m_subtitlesShown ? m_subtitleText : QString(); }
    double subDelay() const { return m_subDelay; }
    double audioDelay() const { return m_audioDelay; }
    double loopStart() const { return m_loopStart; }
    double loopEnd() const { return m_loopEnd; }
    double buffered() const { return m_buffered; }
    bool buffering() const { return m_starved || m_seeking; }
    int bufferingPercent() const { return m_starved ? m_bufferingPercent : -1; }
    int playlistPosition() const { return m_playlistPosition; }
    int playlistCount() const { return m_playlistCount; }
    QVariantList playlist() const { return m_playlist; }
    bool repeat() const { return m_loopFile || m_loopPlaylist; }
    int sleepTimer() const { return m_sleepTimer; }
    int sleepLeft() const { return m_sleepLeft; }
    QString repeatMode() const { return m_loopFile ? "file" : m_loopPlaylist ? "playlist" : "off"; }
    QSize videoSize() const { return m_videoSize; }
    QVariantList tracks() const { return m_tracks; }
    QVariantList chapters() const { return m_chapters; }
    int chapter() const { return m_chapter; }
    QVariantList markers() const;
    QString error() const { return m_error; }

    // Paths, file URLs, or stream URLs. The first replaces what's playing and
    // the rest queue behind it; a single local file brings its folder along
    // as the playlist.
    // With append, queue media instead. Subtitle-only drops always join the current file.
    Q_INVOKABLE void open(const QVariantList &items, bool append = false);
    Q_INVOKABLE void openPaths(const QStringList &items);
    Q_INVOKABLE bool openClipboard();

    // Runs an mpv command. When osd names what the command changes, osd() is
    // emitted once mpv has carried it out, so the message shows the result.
    Q_INVOKABLE void command(const QVariantList &args, const QString &osd = {});
    Q_INVOKABLE void set(const QString &name, const QVariant &value);
    Q_INVOKABLE QVariant get(const QString &name) const;

    Q_INVOKABLE void playIndex(int index);
    // Put an existing entry next in line without interrupting playback.
    Q_INVOKABLE void playNext(int index);
    Q_INVOKABLE void removeIndex(int index);
    // Moves an entry so that it ends up at index to; what's playing plays on.
    Q_INVOKABLE void moveIndex(int from, int to);
    Q_INVOKABLE void togglePause();
    // Off, then this file over and over, then the whole playlist.
    Q_INVOKABLE void cycleRepeat();
    // Pauses after this many minutes, or at the end of the file (-1). 0 turns
    // it off.
    Q_INVOKABLE void setSleepTimer(int minutes);
    // Off, then longer and longer, then the end of the file.
    Q_INVOKABLE void cycleSleepTimer();
    // A-B repeat: "a" and "b" mark the ends at the current moment, "clear"
    // ends the loop. Marking B first loops from the start.
    Q_INVOKABLE void setLoopPoint(const QString &which);
    // Subtitle sync by ear: called when a line is heard and when it's seen,
    // in either order. The second call sets the delay between them.
    Q_INVOKABLE void markSubtitle(bool heard);
    // Saves the current frame to the screenshot folder, or copies it.
    Q_INVOKABLE void screenshot(bool toClipboard = false);
    Q_INVOKABLE QString lastScreenshot() const { return m_lastScreenshot; }
    // Brightness, contrast, saturation, hue, and gamma off; again, back to
    // what they were.
    Q_INVOKABLE void resetPicture();
    // The subtitle on screen now, to the clipboard: for looking up a word.
    Q_INVOKABLE void copySubtitle();
    void loopSubtitle();
    Q_INVOKABLE void loopRange(double start, double end);
    Q_INVOKABLE void readSubtitleLines();
    Q_INVOKABLE void cancelSubtitleRead();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void seekTo(double seconds, bool exact);
    void setBookmarks(const QList<double> &times);
    void toggleBookmark();
    void stepMarker(bool forward);
    Q_INVOKABLE void goToMarker(const QVariantMap &marker);
    // Fractions of the window the video keeps clear of, for docked controls.
    Q_INVOKABLE void setVideoMargins(double left, double top, double right, double bottom);
    Q_INVOKABLE void clearError();

    Q_INVOKABLE void reportError(const QString &message);
    // The window's render context exists; files asked for before it now load.
    void setVideoReady();
    // Whether the last file holds its final frame instead of closing.
    void setHoldAtEnd(bool hold);
    // For tests: a minute of the sleep timer in milliseconds.
    void setSleepMinute(int ms) { m_sleepMinute = ms; }
    // Opening a single local file queues the rest of its folder around it.
    void setFolderPlaylist(bool enabled) { m_folderPlaylist = enabled; }

    // Subtitle files beside a video are found and decoded here, not by mpv,
    // so any encoding reads right. mode: "fuzzy", "exact", or "no"; encoding:
    // a codepage to force, or empty to tell it from the text.
    void setSubtitleMode(const QString &mode) { m_subtitleMode = mode; }
    void setSubtitleEncoding(const QString &encoding) { m_subtitleEncoding = encoding; }
    void setLanguage(const QString &language) { m_language = language; }
    // A second subtitle in these language codes shows at the top, for
    // watching in two languages at once. Empty turns it off.
    void setSecondLanguage(const QStringList &codes);
    // Save the A-B range or the last 30 seconds without moving either marker.
    Q_INVOKABLE void saveClip(bool recent = false);
    Q_INVOKABLE QString lastClip() const { return m_lastClip; }

    // folder: where screenshots go; subtitles: whether they're in the picture;
    // format: png, jpg, or webp.
    void setScreenshotOptions(const QString &folder, bool subtitles, const QString &format);
    // Adds subtitle files to what's playing; the first is shown.
    Q_INVOKABLE void addSubtitles(const QStringList &paths, bool select = true);
    QStringList folderOf(const QString &path) const;

signals:
    void subtitleLinesReady(const QVariantList &lines);
    void idleChanged();
    void openingChanged();
    void pausedChanged();
    void titleChanged();
    void pathChanged();
    void positionChanged();
    void durationChanged();
    void seekableChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void subDelayChanged();
    void subtitleTextChanged();
    void audioDelayChanged();
    void loopChanged();
    void bufferedChanged();
    void bufferingChanged();
    void playlistChanged();
    void repeatChanged();
    void sleepChanged();
    void videoSizeChanged();
    void tracksChanged();
    void chaptersChanged();
    void chapterChanged();
    void markersChanged();
    void bookmarksEdited(const QList<double> &times);
    void errorChanged();
    void fileLoaded();
    // A file that had been playing is gone, and where it stood; 0 once it
    // was watched to the end.
    void fileLeft(const QString &path, double position, double duration);
    // Playback picked up again after a seek (or at a file's start).
    void seeked();
    // The last file played to its end and nothing more is queued.
    void finished();
    void osd(const QString &kind);

private:
    void processEvents();
    void handleEvent(const mpv_event &event);
    void handleProperty(quint64 id, const QVariant &value);
    void refresh(const QString &kind);
    void updateBuffered();
    void rememberPosition();
    void sendCommand(const QList<QByteArray> &args, quint64 userdata = 0);
    void load(const QStringList &paths);
    void setOpening(bool opening);
    void loadStreamSupport();
    void loadSubtitles();
    void chooseSecondSubtitle();
    void addNextSubtitle();
    void updateSleep();
    void sleepNow();
    void applyKeepOpen();
    QString momentName(double from, double to = -1);
    struct Screenshot;
    void screenshotInSoftware(const std::shared_ptr<Screenshot> &result);
    void finishScreenshot(Screenshot &shot);
    static QStringList normalize(const QVariantList &items);

    mpv_handle *m_mpv = nullptr;
    quint64 m_nextRequest = 1;
    QHash<quint64, QString> m_pendingOsd;
    int m_stoppedAt = -1;
    bool m_videoReady = false;
    bool m_folderPlaylist = true;
    bool m_streamSupport = false;
    QString m_subtitleMode = "fuzzy";
    QString m_subtitleEncoding;
    QString m_language = "en";
    QStringList m_waiting;
    double m_margins[4] = {0, 0, 0, 0};

    bool m_idle = true;
    bool m_paused = false;
    bool m_opening = false;
    QString m_title;
    QString m_path;
    double m_position = 0;
    double m_duration = 0;
    bool m_seekable = false;
    double m_volume = 100;
    bool m_muted = false;
    double m_speed = 1;
    int m_sleepTimer = 0;
    int m_sleepLeft = 0;
    int m_sleepMinute = 60000;
    QTimer m_sleepTick;
    QDeadlineTimer m_sleepAt;
    // The sleep timer stopped at the end of a file, and it's still there.
    bool m_sleptAtEnd = false;
    bool m_holdAtEnd = true;
    QByteArray m_keepOpen = "yes";
    double m_subDelay = 0;
    QString m_subtitleText;
    bool m_subtitlesShown = true;
    // Where a line was last heard and seen on the marked track, and the
    // delay when it appeared. Negative times mean there's no mark.
    double m_heardAt = -1;
    double m_seenAt = -1;
    double m_seenDelay = 0;
    int m_markedTrack = 0;
    double m_audioDelay = 0;
    double m_loopStart = -1;
    double m_loopEnd = -1;
    bool m_network = false;
    double m_cacheTime = 0;
    double m_buffered = 0;
    bool m_starved = false;
    bool m_seeking = false;
    int m_bufferingPercent = 0;
    int m_playlistPosition = -1;
    int m_playlistCount = 0;
    QVariantList m_playlist;
    bool m_loopFile = false;
    bool m_loopPlaylist = false;
    bool m_endedAtEof = false;
    QStringList m_secondLanguage;
    bool m_secondChosen = false;
    QString m_screenshotFolder;
    bool m_screenshotSubtitles = true;
    QString m_screenshotFormat = "png";
    QHash<quint64, std::shared_ptr<Screenshot>> m_pendingScreenshots;
    QString m_lastScreenshot;
    ClipSaver *m_clipSaver = nullptr;
    QProcess *m_subtitleRead = nullptr;
    QString m_lastClip;
    QVariantMap m_savedPicture;
    QList<QList<QByteArray>> m_subtitleQueue;
    bool m_announceSubtitle = false;
    // Where the file playing now has got to, kept as mpv takes it away.
    bool m_loaded = false;
    double m_lastPosition = 0;
    double m_lastDuration = 0;
    // What to go back to when something opened from the clipboard won't play.
    QString m_fallbackPath;
    double m_fallbackPosition = 0;
    bool m_restoring = false;
    QSize m_videoSize;
    QVariantList m_tracks;
    QVariantList m_chapters;
    QList<double> m_bookmarks;
    int m_chapter = -1;
    QString m_error;
};
