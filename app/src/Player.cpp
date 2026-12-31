// SPDX-License-Identifier: MIT
#include "Player.h"
#include "Cover.h"
#include "PlayUtil.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QtGui/QImage>
#include <QtGui/QImageReader>
#include <QMap>
#include <QRegExp>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <bb/multimedia/MediaPlayer>
#include <bb/multimedia/MetaData>
#include <bb/multimedia/NowPlayingConnection>

using namespace bb::multimedia;

namespace {

const unsigned kSaveEveryMs = 5000;
const int kMaxResumeTries = 5;
const int kRetrySeekMs = 6000;   // long files can take a while to seek
const int kConfirmSeekMs = 1500; // younger position reports may only echo the request
const int kLogLines = 200;
const int kCoverSize = 500; // pixels
const char kDataDir[] = "/accounts/1000/shared/documents/PodBerry";

std::string utf8(const QString &s)
{
    const QByteArray b = s.toUtf8();
    return std::string(b.constData(), size_t(b.size()));
}

bool pathLess(const QString &a, const QString &b)
{
    return naturalLess(utf8(a), utf8(b));
}

QString timeText(unsigned ms)
{
    return QString::fromLatin1(formatTime(ms).c_str());
}

enum Section { Audiobooks = 0, Podcasts = 1, Music = 2 };

struct Root {
    QString path;
    int section;
};

QList<Root> searchRoots()
{
    static const struct { const char *name; int section; } names[] = {
        { "documents/PodBerry/Audiobooks", Audiobooks },
        { "audiobooks", Audiobooks },
        { "books", Audiobooks },
        { "documents/PodBerry/Podcasts", Podcasts },
        { "podcasts", Podcasts },
        { "music", Music },
        { "downloads", Music }
    };
    QStringList bases;
    bases << "/accounts/1000/shared" << "/accounts/1000/removable/sdcard";
    QList<Root> roots;
    for (int i = 0; i < bases.size(); ++i)
        for (size_t j = 0; j < sizeof names / sizeof names[0]; ++j) {
            Root r;
            r.path = bases.at(i) + "/" + names[j].name;
            r.section = names[j].section;
            if (QDir(r.path).exists())
                roots << r;
        }
    return roots;
}

int sectionOf(const QString &path)
{
    const QList<Root> roots = searchRoots();
    for (int i = 0; i < roots.size(); ++i)
        if (path.startsWith(roots.at(i).path + "/"))
            return roots.at(i).section;
    return Music;
}

// Songs are shuffled over the whole music folder, everything else within its own folder.
QString shuffleScope(const QString &path)
{
    const QList<Root> roots = searchRoots();
    for (int i = 0; i < roots.size(); ++i)
        if (roots.at(i).path.endsWith("/music") && path.startsWith(roots.at(i).path + "/"))
            return roots.at(i).path;
    return QFileInfo(path).absolutePath();
}

// A file directly in an audiobook folder is a whole book, not a chapter.
bool isWholeBook(const QString &path)
{
    const QString dir = QFileInfo(path).absolutePath();
    const QList<Root> roots = searchRoots();
    for (int i = 0; i < roots.size(); ++i)
        if (roots.at(i).section == Audiobooks && roots.at(i).path == dir)
            return true;
    return false;
}

// A picture next to the audio files, the usual way for books made of many files.
QByteArray folderCover(const QDir &dir)
{
    const QFileInfoList all = dir.entryInfoList(QDir::Files | QDir::Readable);
    for (int i = 0; i < all.size(); ++i) {
        const QString base = all.at(i).completeBaseName().toLower();
        const QString type = all.at(i).suffix().toLower();
        if ((base != "cover" && base != "folder") || (type != "jpg" && type != "jpeg" && type != "png")
            || all.at(i).size() > 12 * 1024 * 1024)
            continue;
        QFile f(all.at(i).absoluteFilePath());
        if (f.open(QIODevice::ReadOnly))
            return f.readAll();
    }
    return QByteArray();
}

// Covers can be 3000 pixels wide; a small copy saves memory.
bool saveSmall(QByteArray picture, const QString &file)
{
    QBuffer buffer(&picture);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    QSize size = reader.size();
    if (size.width() > kCoverSize || size.height() > kCoverSize) {
        size.scale(kCoverSize, kCoverSize, Qt::KeepAspectRatio);
        reader.setScaledSize(size);
    }
    const QImage image = reader.read();
    if (!image.isNull() && image.save(file, "JPG", 90))
        return true;
    QFile f(file); // the page may still be able to show it
    return f.open(QIODevice::WriteOnly) && f.write(picture) == picture.size();
}

} // namespace

Player::Player(QObject *parent)
    : QObject(parent), m_media(new MediaPlayer(this)),
      m_system(new NowPlayingConnection("podberry", this)), m_section(0), m_scanning(false), m_playing(false),
      m_prepared(false), m_opening(false), m_viaLink(false), m_pos(0), m_moved(false), m_dur(0), m_resume(0), m_resumeTries(0), m_sleepChoice(0), m_speed(100)
{
    connect(m_media, SIGNAL(positionChanged(unsigned int)), SLOT(onPosition(unsigned int)));
    connect(m_media, SIGNAL(durationChanged(unsigned int)), SLOT(onDuration(unsigned int)));
    connect(m_media, SIGNAL(mediaStateChanged(bb::multimedia::MediaState::Type)),
            SLOT(onState(bb::multimedia::MediaState::Type)));
    connect(m_media, SIGNAL(error(bb::multimedia::MediaError::Type, unsigned int)),
            SLOT(onError(bb::multimedia::MediaError::Type, unsigned int)));
    connect(m_media, SIGNAL(playbackCompleted()), SLOT(onCompleted()));

    // Headset buttons, the volume overlay and other apps taking over the sound.
    m_system->setNextEnabled(true);
    m_system->setPreviousEnabled(true);
    connect(m_system, SIGNAL(acquired()), SLOT(onAcquired()));
    connect(m_system, SIGNAL(play()), SLOT(play()));
    connect(m_system, SIGNAL(pause()), SLOT(pause()));
    connect(m_system, SIGNAL(revoked()), SLOT(pause()));
    connect(m_system, SIGNAL(next()), SLOT(nextFile()));
    connect(m_system, SIGNAL(previous()), SLOT(previousFile()));

    connect(QCoreApplication::instance(), SIGNAL(aboutToQuit()), SLOT(save()));

    qsrand(QDateTime::currentDateTime().toTime_t());
    QDir().mkpath(kDataDir);
    QDir().mkpath(QString(kDataDir) + "/Audiobooks");
    QDir().mkpath(QString(kDataDir) + "/Podcasts");
    m_speed = qBound(50, QSettings().value("speed", 100).toInt(), 200);
    m_section = qBound(int(Audiobooks), QSettings().value("section").toInt(), int(Music));
    if (QFileInfo(QString(kDataDir) + "/log.txt").size() > 200 * 1024)
        QFile::remove(QString(kDataDir) + "/log.txt");
    log("--- PodBerry " + QCoreApplication::applicationVersion() + " started");

    const QString last = QSettings().value("lastPath").toString();
    if (!last.isEmpty() && QFile::exists(last))
        load(last, false);
    rescan();
}

// Name and size, not the folder: a file keeps its position when it is moved.
QString Player::key(const QString &path)
{
    const QFileInfo info(path);
    const QByteArray id = info.fileName().toUtf8() + '/' + QByteArray::number(info.size());
    const QString k = "files/" + QString::fromLatin1(
        QCryptographicHash::hash(id, QCryptographicHash::Md5).toHex());
    // Up to 0.1.2 the key was the full path: take over what was saved that way.
    const QString old = "files/" + QString::fromLatin1(
        QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Md5).toHex());
    QSettings s;
    static const char *const names[] = { "/pos", "/dur", "/done" };
    for (size_t n = 0; n < sizeof names / sizeof names[0]; ++n)
        if (s.contains(old + names[n])) {
            if (!s.contains(k + names[n]))
                s.setValue(k + names[n], s.value(old + names[n]));
            s.remove(old + names[n]);
        }
    return k;
}

QString Player::title() const { return QFileInfo(m_path).completeBaseName(); }
QString Player::folderName() const { return QFileInfo(m_path).dir().dirName(); }
QString Player::positionText() const { return timeText(m_pos); }
QString Player::durationText() const { return m_dur ? timeText(m_dur) : QString(); }

QVariantList Player::folders() const
{
    QVariantList out;
    for (int i = 0; i < m_allFolders.size(); ++i)
        if (m_allFolders.at(i).toMap().value("section").toInt() == m_section)
            out << m_allFolders.at(i);
    return out;
}

void Player::setSection(int section)
{
    if (section < Audiobooks || section > Music || section == m_section)
        return;
    m_section = section;
    QSettings().setValue("section", section);
    Q_EMIT foldersChanged();
    Q_EMIT continueChanged();
}

QString Player::continuePath() const
{
    const QString path = QSettings().value(QString("last/%1").arg(m_section)).toString();
    return QFile::exists(path) ? path : QString();
}

QString Player::continueTitle() const
{
    const QString name = QFileInfo(continuePath()).completeBaseName();
    // Downloaded episodes are saved as "2026-12-15 Title"; the date would take the place of the title.
    if (m_section == Podcasts && QRegExp("\\d{4}-\\d{2}-\\d{2} .*\\S.*").exactMatch(name))
        return name.mid(11).trimmed();
    return name;
}

QString Player::coverOf(const QString &path)
{
    if (path.isEmpty())
        return QString();
    if (m_covers.contains(path))
        return m_covers.value(path);
    QString url;
    QByteArray picture = embeddedCover(path);
    if (picture.isEmpty())
        picture = folderCover(QFileInfo(path).dir());
    if (!picture.isEmpty()) {
        // Named after the picture itself, so the files of one book share it.
        const QString dir = QDir::homePath() + "/covers";
        const QString file = dir + "/" + QString::fromLatin1(
            QCryptographicHash::hash(picture, QCryptographicHash::Md5).toHex()) + ".jpg";
        QDir().mkpath(dir);
        if (QFile::exists(file) || saveSmall(picture, file))
            url = QUrl::fromLocalFile(file).toString();
        log(QString("cover: %1 KB, %2").arg(picture.size() / 1024).arg(url.isEmpty() ? "not saved" : "ok"));
    }
    m_covers.insert(path, url);
    return url;
}

void Player::rescan()
{
    if (m_scanning)
        return;
    m_scanning = true;
    Q_EMIT foldersChanged();
    QTimer::singleShot(100, this, SLOT(scan())); // let the page draw first
}

void Player::showAudiobooks()
{
    setSection(Audiobooks);
    rescan();
}

void Player::scan()
{
    QMap<QString, int> counts, sections;
    const QList<Root> roots = searchRoots();
    for (int i = 0; i < roots.size(); ++i) {
        QDirIterator it(roots.at(i).path, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            if (isAudioFile(utf8(it.fileName()))) {
                const QString dir = it.fileInfo().absolutePath();
                ++counts[dir];
                sections[dir] = roots.at(i).section;
            }
        }
    }
    QStringList dirs = counts.keys();
    qSort(dirs.begin(), dirs.end(), pathLess);
    m_allFolders.clear();
    for (int i = 0; i < dirs.size(); ++i) {
        QVariantMap m;
        m["path"] = dirs.at(i);
        m["title"] = QDir(dirs.at(i)).dirName();
        m["description"] = tr("%n file(s)", "", counts.value(dirs.at(i)));
        m["section"] = sections.value(dirs.at(i));
        m_allFolders << m;
    }
    m_scanning = false;
    m_covers.clear(); // a picture may have been added
    m_shuffleScope.clear();
    Q_EMIT foldersChanged();
    Q_EMIT continueChanged(); // files may be gone
}

QStringList Player::paths(const QString &folder) const
{
    const QFileInfoList all = QDir(folder).entryInfoList(QDir::Files | QDir::Readable);
    QStringList out;
    for (int i = 0; i < all.size(); ++i)
        if (isAudioFile(utf8(all.at(i).fileName())))
            out << all.at(i).absoluteFilePath();
    qSort(out.begin(), out.end(), pathLess);
    return out;
}

bool Player::isFinished(const QString &path)
{
    return QSettings().value(key(path) + "/done").toBool();
}

QString Player::progressText(const QString &path)
{
    const QSettings s;
    const QString k = key(path);
    const unsigned pos = s.value(k + "/pos").toUInt(), dur = s.value(k + "/dur").toUInt();
    if (s.value(k + "/done").toBool())
        return tr("Finished");
    if (pos == 0)
        return QString();
    return dur ? tr("%1 of %2").arg(timeText(pos), timeText(dur)) : timeText(pos);
}

QVariantList Player::files(const QString &folder) const
{
    QVariantList out;
    QSettings s;
    const QStringList list = paths(folder);
    for (int i = 0; i < list.size(); ++i) {
        const QString text = progressText(list.at(i));
        QVariantMap m;
        m["path"] = list.at(i);
        m["title"] = QFileInfo(list.at(i)).completeBaseName();
        m["description"] = text.isEmpty() ? tr("New") : text;
        out << m;
    }
    return out;
}

void Player::load(const QString &path, bool start)
{
    save();
    closeSource();
    QSettings s;
    m_path = path;
    m_key = key(path); // kept, because the file can be moved while it is open
    m_viaLink = false;
    m_dur = s.value(key(path) + "/dur").toUInt();
    m_pos = resumePosition(s.value(key(path) + "/pos").toUInt());
    m_moved = false;
    m_resume = m_pos;
    m_resumeTries = 0;
    s.setValue("lastPath", path);
    s.setValue(QString("last/%1").arg(sectionOf(path)), path);
    log(QString("load: saved %1, duration %2, continue at %3")
            .arg(s.value(key(path) + "/pos").toUInt()).arg(m_dur).arg(m_pos));
    setStatus(QString());
    Q_EMIT currentChanged();
    Q_EMIT shuffleChanged();
    Q_EMIT continueChanged();
    Q_EMIT positionChanged();
    if (start)
        play();
    else
        setPlaying(false);
}

void Player::open(const QString &path)
{
    if (path != m_path)
        load(path, true);
    else if (!m_playing)
        play();
}

void Player::togglePlay()
{
    if (m_playing)
        pause();
    else
        play();
}

void Player::play()
{
    if (m_path.isEmpty())
        return;
    if (sleepTimeOver())
        setSleepChoice(0); // it ran out during a pause
    setPlaying(true);
    if (m_system->isAcquired())
        startPlayback();
    else if (m_system->acquire() != MediaError::None)
        startPlayback(); // still playable, only without headset buttons
}

void Player::onAcquired()
{
    if (m_playing)
        startPlayback();
}

bool Player::prepareSource()
{
    QString file = m_path;
    if (m_viaLink) {
        // Same AAC audio, but the media engine may only know the .m4a name.
        const QString dir = QDir::homePath() + "/links";
        QDir().mkpath(dir);
        file = dir + "/current.m4a";
        QFile::remove(file);
        if (!QFile::link(m_path, file))
            return false;
    }
    m_opening = true; // errors are reported by the return values here
    m_media->setStatusInterval(1000);
    m_prepared = m_media->setSourceUrl(QUrl::fromLocalFile(file)) == MediaError::None
                 && m_media->prepare() == MediaError::None;
    m_opening = false;
    log(QString("prepare: %1, link %2").arg(m_prepared ? "ok" : "failed").arg(m_viaLink));
    return m_prepared;
}

void Player::closeSource()
{
    m_prepared = false; // first, so that signals sent by reset() are ignored
    m_media->reset();
}

void Player::startPlayback()
{
    setStatus(QString());
    const bool m4b = m_path.endsWith(".m4b", Qt::CaseInsensitive);
    if (!m_prepared && !prepareSource()) {
        bool ok = false;
        if (m4b && !m_viaLink) {
            m_viaLink = true;
            closeSource();
            ok = prepareSource();
        }
        if (!ok) {
            setPlaying(false);
            setStatus(tr("This file cannot be played."));
            return;
        }
    }
    m_resumeTries = 0;
    m_seekTime.start();
    if (m_resume > 0) {
        // Saves hearing the start when the engine honours it before play();
        // stillResuming() checks and repeats it.
        const int seek = m_media->seekTime(m_resume);
        log(QString("seek before play to %1: result %2").arg(m_resume).arg(seek));
    }
    const int result = m_media->play();
    log(QString("play: result %1").arg(result));
    if (result != MediaError::None) {
        // Open the file again from the last position on the next try.
        closeSource();
        m_resume = m_pos;
        setPlaying(false);
        setStatus(tr("Playback did not start. Tap Play to try again."));
        return;
    }
    if (m_speed != 100)
        applySpeed();
    updateSystemInfo();
}

void Player::applySpeed()
{
    const int result = m_media->setSpeed(m_speed / 100.0);
    log(QString("speed %1%: result %2").arg(m_speed).arg(result));
    if (result == MediaError::None || m_speed == 100)
        return;
    m_speed = 100;
    m_media->setSpeed(1.0);
    setStatus(tr("The phone cannot play this file at that speed."));
    Q_EMIT speedChanged();
}

void Player::setSpeedPercent(int percent)
{
    percent = qBound(50, percent, 200);
    if (percent == m_speed)
        return;
    m_speed = percent;
    if (m_prepared && m_playing) // otherwise with the next play()
        applySpeed();
    QSettings().setValue("speed", m_speed);
    Q_EMIT speedChanged();
}

void Player::setSleepChoice(int minutes)
{
    m_sleepChoice = minutes;
    m_sleepAt = minutes > 0 ? QDateTime::currentDateTime().addSecs(minutes * 60) : QDateTime();
    Q_EMIT sleepChanged();
}

bool Player::sleepTimeOver() const
{
    return m_sleepChoice > 0 && QDateTime::currentDateTime() >= m_sleepAt;
}

QString Player::sleepText() const
{
    if (m_sleepChoice < 0)
        return tr("Stops at the end of this file");
    if (m_sleepChoice == 0)
        return QString();
    const int left = qMax(0, QDateTime::currentDateTime().secsTo(m_sleepAt));
    return tr("Stops in %1 min").arg((left + 59) / 60);
}

void Player::pause()
{
    if (!m_playing)
        return;
    setPlaying(false);
    if (m_prepared)
        m_media->pause();
    save();
    log(QString("pause: saved %1").arg(m_pos));
    m_system->setMediaState(MediaState::Paused);
}

void Player::skip(int ms)
{
    seekTo(int(m_pos) + ms);
}

void Player::seekTo(int ms)
{
    if (m_path.isEmpty())
        return;
    unsigned target = ms > 0 ? unsigned(ms) : 0;
    if (m_dur > 1000 && target > m_dur - 1000)
        target = m_dur - 1000;
    m_pos = target;
    m_moved = true;
    if (!m_prepared || m_resume > 0)
        m_resume = target;
    if (m_prepared) {
        m_seekTime.start();
        log(QString("seek by user to %1: result %2").arg(target).arg(int(m_media->seekTime(target))));
    }
    save();
    Q_EMIT positionChanged();
}

void Player::onPosition(unsigned int ms)
{
    if (!m_prepared || !m_playing)
        return;
    if (m_resume > 0 && stillResuming(ms))
        return; // never let the start of the file overwrite the saved position
    if (ms == 0 && m_pos > 2000)
        return; // reported while the engine stops or changes file
    m_pos = ms;
    m_moved = true;
    m_system->setPosition(ms);
    Q_EMIT positionChanged();
    if (m_sleepChoice > 0) {
        // Checked here and not with a timer: it only matters while sound plays.
        if (sleepTimeOver()) {
            log("sleep timer");
            pause();
            setSleepChoice(0);
            return;
        }
        Q_EMIT sleepChanged(); // minutes left
    }
    if (m_lastSave.isNull() || m_lastSave.elapsed() > int(kSaveEveryMs))
        save();
}

// The engine may report the requested position at once and still play from the
// start, so a jump only counts when a later report confirms it.
bool Player::stillResuming(unsigned ms)
{
    const int age = m_seekTime.elapsed();
    const bool there = ms + 5000 >= m_resume;
    log(QString("resume: at %1, want %2, %3 ms after seek").arg(ms).arg(m_resume).arg(age));
    if (there && age >= kConfirmSeekMs) {
        m_resume = 0;
        setStatus(QString());
        return false;
    }
    if (there || (m_resumeTries > 0 && age < kRetrySeekMs))
        return true;
    if (m_resumeTries >= kMaxResumeTries) {
        const QString wanted = timeText(m_resume);
        pause();
        setStatus(tr("Could not jump to the saved position (%1). Tap Play to try again.").arg(wanted));
        return true;
    }
    ++m_resumeTries;
    m_seekTime.start();
    setStatus(tr("Jumping to %1").arg(timeText(m_resume)));
    log(QString("seek %1 to %2: result %3").arg(m_resumeTries).arg(m_resume)
            .arg(int(m_media->seekTime(m_resume))));
    return true;
}

void Player::log(const QString &text)
{
    const QString line = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss ") + text;
    m_log.prepend(line);
    while (m_log.size() > kLogLines)
        m_log.removeLast();
    QFile f(QString(kDataDir) + "/log.txt");
    if (f.open(QIODevice::Append | QIODevice::Text))
        f.write(line.toUtf8() + "\n");
    Q_EMIT logChanged();
}

void Player::onDuration(unsigned int ms)
{
    if (ms == 0 || m_path.isEmpty())
        return;
    if (ms != m_dur)
        log(QString("duration: %1").arg(ms));
    m_dur = ms;
    m_system->setDuration(ms);
    Q_EMIT positionChanged();
}

void Player::onState(MediaState::Type state)
{
    log(QString("engine state: %1").arg(int(state)));
    // Something else (for example a call) paused the engine.
    if (state == MediaState::Paused && m_prepared && m_playing)
        pause();
}

void Player::onError(MediaError::Type error, unsigned int position)
{
    log(QString("error: %1 at %2").arg(int(error)).arg(position));
    if (m_path.isEmpty() || m_opening)
        return;
    const bool retry = m_playing && !m_viaLink && m_path.endsWith(".m4b", Qt::CaseInsensitive);
    closeSource();
    m_resume = m_pos;
    if (retry) {
        m_viaLink = true;
        startPlayback();
        return;
    }
    setPlaying(false);
    setStatus(tr("This file cannot be played."));
}

void Player::onCompleted()
{
    if (m_path.isEmpty())
        return;
    log(QString("finished at %1").arg(m_pos));
    setFinished(m_path);
    const bool sleep = m_sleepChoice < 0 || sleepTimeOver();
    if (sleep) {
        log("sleep timer at the end of the file");
        setSleepChoice(0);
    }
    if (isWholeBook(m_path))
        return; // the next file is another book
    if (shuffle())
        shuffleStep(1, !sleep, false);
    else
        step(1, !sleep); // after the sleep timer only ready for next time
}

void Player::step(int direction, bool start)
{
    const QStringList list = paths(QFileInfo(m_path).absolutePath());
    const int i = list.indexOf(m_path);
    if (i >= 0 && i + direction >= 0 && i + direction < list.size()) {
        load(list.at(i + direction), start);
        return;
    }
}

void Player::nextFile() { shuffle() ? shuffleStep(1, true, true) : step(1); }
void Player::previousFile() { shuffle() ? shuffleStep(-1, true, true) : step(-1); }

bool Player::canShuffle() const { return !m_path.isEmpty() && sectionOf(m_path) != Audiobooks; }

bool Player::shuffle() const
{
    return canShuffle() && QSettings().value(QString("shuffle/%1").arg(sectionOf(m_path))).toBool();
}

void Player::setShuffle(bool on)
{
    if (!canShuffle() || on == shuffle())
        return;
    QSettings().setValue(QString("shuffle/%1").arg(sectionOf(m_path)), on);
    m_order.reset();
    log(on ? "shuffle on" : "shuffle off");
    Q_EMIT shuffleChanged();
}

QStringList Player::shuffleFiles()
{
    const QString scope = shuffleScope(m_path);
    if (scope != m_shuffleScope) { // also after a rescan
        m_shuffleScope = scope;
        m_shuffleFiles.clear();
        QDirIterator it(scope, QDir::Files | QDir::Readable,
                        scope.endsWith("/music") ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
        while (it.hasNext()) {
            it.next();
            if (isAudioFile(utf8(it.fileName())))
                m_shuffleFiles << it.fileInfo().absoluteFilePath();
        }
    }
    return m_shuffleFiles;
}

void Player::shuffleStep(int direction, bool start, bool byUser)
{
    const bool podcast = sectionOf(m_path) == Podcasts;
    QString path;
    if (direction < 0) {
        path = m_order.previous(m_path);
    } else {
        const QStringList all = shuffleFiles();
        QStringList left;
        for (int i = 0; i < all.size(); ++i)
            if (!podcast || !isFinished(all.at(i))) // episodes are heard once
                left << all.at(i);
        path = m_order.next(left, m_path, qrand());
        if (path.isEmpty() && byUser) // everything was played: a new round
            path = m_order.next(left, m_path, qrand());
    }
    if (path.isEmpty())
        return;
    if (!QFile::exists(path)) {
        log("shuffle: the file is gone");
        m_shuffleScope.clear();
        m_order.reset();
        return;
    }
    if (!podcast)
        startOver(path); // a song starts at its beginning
    load(path, start);
}

void Player::save()
{
    if (m_path.isEmpty())
        return;
    m_lastSave.start();
    QSettings s;
    const QString k = m_key;
    // Opening a file without playing it must not move its saved position back.
    if (m_moved && m_pos > 0) {
        s.setValue(k + "/pos", m_pos);
        s.remove(k + "/done");
    }
    if (m_dur > 0)
        s.setValue(k + "/dur", m_dur);
    s.sync();
}

void Player::startOver(const QString &path)
{
    // The open file may have been moved or deleted: then only m_key still names it.
    const QString k = path == m_path ? m_key : key(path);
    QSettings s;
    s.remove(k + "/pos");
    s.remove(k + "/done");
    if (path == m_path) {
        m_pos = 0;
        m_resume = 0;
        if (m_prepared)
            m_media->seekTime(0);
        Q_EMIT positionChanged();
    }
    Q_EMIT filesChanged();
}

void Player::setFinished(const QString &path)
{
    if (path == m_path) {
        closeSource();
        setPlaying(false);
        m_system->setMediaState(MediaState::Stopped);
        m_pos = 0;
        m_resume = 0;
        Q_EMIT positionChanged();
    }
    const QString k = path == m_path ? m_key : key(path);
    QSettings s;
    s.remove(k + "/pos");
    s.setValue(k + "/done", true);
    Q_EMIT filesChanged();
}

void Player::updateSystemInfo()
{
    QVariantMap meta;
    meta[MetaData::Title] = title();
    meta[MetaData::Album] = folderName();
    m_system->setMetaData(meta);
    if (m_dur > 0)
        m_system->setDuration(m_dur);
    m_system->setPosition(m_pos);
    m_system->setMediaState(MediaState::Started);
}

void Player::setStatus(const QString &text)
{
    if (m_status == text)
        return;
    m_status = text;
    Q_EMIT statusChanged();
}

void Player::setPlaying(bool on)
{
    if (m_playing == on)
        return;
    m_playing = on;
    Q_EMIT playingChanged();
    if (!on)
        Q_EMIT filesChanged();
}
