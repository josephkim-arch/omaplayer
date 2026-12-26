#pragma once

#include <QObject>
#include <QProcess>

// Saves part of a file as a file of its own with ffmpeg, copying the video and
// audio as they are, so it's quick and loses nothing. The copy can only begin
// on a keyframe: MP4 and MOV hide what comes before the start, other formats
// begin up to a few seconds early.
class ClipSaver : public QObject {
    Q_OBJECT

public:
    explicit ClipSaver(QObject *parent = nullptr);
    // Gives a clip that's nearly done a moment to finish.
    ~ClipSaver() override;

    struct Clip {
        QString source;
        double start = 0;
        double end = 0;
        // Where the clip goes, without its extension.
        QString target;
        // For MPEG streams, the timestamp the file begins at. They can't be
        // cut like the others: see cut().
        bool mpeg = false;
        double mpegStart = 0;
    };

    // Where Omarchy's screen recordings go.
    static QString folder();
    // The clip's extension: the source's own when ffmpeg can write it, or mkv.
    static QString extensionFor(const QString &source);

    bool busy() const { return m_process.state() != QProcess::NotRunning; }
    void save(const Clip &clip);

signals:
    // An empty path when it couldn't be saved.
    void finished(const QString &path);

private:
    void next(bool ok);
    void findKeyframe();
    void cut();
    QString finish(bool ok);

    enum class Step { Keyframe, Cut, CutPlain };

    QProcess m_process;
    Clip m_clip;
    Step m_step = Step::Cut;
    double m_keyframe = -1;
    QString m_extension;
    QString m_partial;
};
