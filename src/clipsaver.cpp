#include "clipsaver.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

ClipSaver::ClipSaver(QObject *parent) : QObject(parent) {
    m_process.setStandardInputFile(QProcess::nullDevice());
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        next(status == QProcess::NormalExit && code == 0);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // Every other error ends in finished() as well.
        if (error == QProcess::FailedToStart)
            emit finished({});
    });
}

ClipSaver::~ClipSaver() {
    m_process.disconnect(this);
    if (!busy())
        return;
    const bool done = m_step != Step::Keyframe && m_process.waitForFinished(10000);
    if (!done) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
    finish(done && m_process.exitStatus() == QProcess::NormalExit && m_process.exitCode() == 0);
}

QString ClipSaver::folder() {
    const QString omarchy = qEnvironmentVariable("OMARCHY_SCREENRECORD_DIR");
    if (!omarchy.isEmpty())
        return omarchy;
    const QString videos = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return videos.isEmpty() ? QDir::home().filePath("Videos") : videos;
}

QString ClipSaver::extensionFor(const QString &source) {
    static const QStringList own{"mkv", "mka", "webm", "mp4", "m4v", "mov", "ts", "m2ts", "mts",
                                 "mp3", "m4a", "flac", "ogg", "opus", "wav"};
    const QString extension = QFileInfo(source).suffix().toLower();
    return own.contains(extension) ? extension : QString("mkv");
}

void ClipSaver::save(const Clip &clip) {
    m_clip = clip;
    m_keyframe = -1;
    if (clip.mpeg) {
        findKeyframe();
    } else {
        m_step = Step::Cut;
        cut();
    }
}

void ClipSaver::next(bool ok) {
    if (m_step == Step::Keyframe) {
        // The last keyframe at or before the start. Without one (audio only),
        // the start itself will do.
        for (const auto &line : m_process.readAllStandardOutput().split('\n')) {
            const auto fields = line.split(',');
            bool number = false;
            const double at = fields.first().toDouble(&number) - m_clip.mpegStart;
            if (number && fields.size() > 1 && fields.at(1).startsWith('K') && at <= m_clip.start + 0.001)
                m_keyframe = qMax(m_keyframe, at);
        }
        m_step = Step::Cut;
        cut();
        return;
    }
    if (!ok && m_step == Step::Cut) {
        // Something in there doesn't fit the format. Matroska takes nearly
        // any video and audio.
        QFile::remove(m_partial);
        m_step = Step::CutPlain;
        cut();
        return;
    }
    emit finished(finish(ok));
}

void ClipSaver::findKeyframe() {
    m_step = Step::Keyframe;
    const double start = m_clip.start + m_clip.mpegStart;
    m_process.start("ffprobe", {"-v", "error", "-select_streams", "V:0",
                                "-read_intervals", QString("%1%%2").arg(qMax(0.0, start - 30), 0, 'f', 3).arg(start + 0.5, 0, 'f', 3),
                                "-show_entries", "packet=pts_time,flags", "-of", "csv=p=0", "file:" + m_clip.source});
}

void ClipSaver::cut() {
    const bool plain = m_step == Step::CutPlain;
    m_extension = plain ? QString("mkv") : extensionFor(m_clip.source);
    // Hidden until it's whole.
    const QFileInfo target(m_clip.target);
    m_partial = target.dir().filePath("." + target.fileName() + ".part." + m_extension);

    const auto seconds = [](double value) { return QString::number(value, 'f', 3); };
    QStringList arguments{"-v", "error", "-nostdin", "-y", "-fflags", "+genpts"};
    if (m_keyframe >= 0) {
        // ffmpeg's seek lands after the keyframe in MPEG streams, which would
        // leave the clip without a picture until the next one. So it reads
        // from well before, and drops everything up to just ahead of the
        // keyframe; decoding order puts it a few frames before its own time.
        const double from = qMax(0.0, m_keyframe - 5), begin = qMax(0.0, m_keyframe - 0.3);
        arguments << "-ss" << seconds(from) << "-i" << "file:" + m_clip.source
                  << "-ss" << seconds(begin - from) << "-t" << seconds(m_clip.end - begin);
    } else {
        arguments << "-ss" << seconds(m_clip.start) << "-i" << "file:" + m_clip.source
                  << "-t" << seconds(m_clip.end - m_clip.start);
    }
    // Every track, but no cover art: it would pass for the video.
    arguments << "-map" << "0:V?" << "-map" << "0:a?";
    if (!plain)
        arguments << "-map" << "0:s?";
    if (m_extension == "mkv" && !plain)
        arguments << "-map" << "0:t?";
    // MP4 can't place a subtitle that begins before the clip, and shifts every
    // line after it. So lines that are over by then go, and one still on
    // screen begins with the clip.
    if (!plain && QStringList{"mp4", "m4v", "mov"}.contains(m_extension))
        arguments << "-bsf:s" << "noise=drop=lte(pts+duration\\,0),"
                                 "setts=pts=max(PTS\\,0):dts=max(DTS\\,0):duration=if(lt(PTS\\,0)\\,DURATION+PTS\\,DURATION)";
    arguments << "-c" << "copy" << "-abort_on" << "empty_output" << "file:" + m_partial;
    m_process.start("ffmpeg", arguments);
}

// Puts the finished clip in place, without writing over another.
QString ClipSaver::finish(bool ok) {
    if (m_partial.isEmpty())
        return {};
    QString path = m_clip.target + "." + m_extension;
    for (int n = 2; ok && QFileInfo::exists(path); ++n)
        path = QString("%1 (%2).%3").arg(m_clip.target).arg(n).arg(m_extension);
    ok = ok && QFile::rename(m_partial, path);
    if (!ok)
        QFile::remove(m_partial);
    m_partial.clear();
    return ok ? path : QString();
}
