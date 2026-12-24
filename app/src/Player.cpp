// SPDX-License-Identifier: MIT
#include "Player.h"
#include "PlayUtil.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <bb/multimedia/MediaPlayer>
#include <bb/multimedia/MetaData>
#include <bb/multimedia/NowPlayingConnection>

using namespace bb::multimedia;

namespace {

const unsigned kSaveEveryMs = 5000;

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

QStringList searchRoots()
{
    QStringList bases, names, roots;
    bases << "/accounts/1000/shared" << "/accounts/1000/removable/sdcard";
    names << "podcasts" << "audiobooks" << "music" << "downloads" << "books";
    for (int i = 0; i < bases.size(); ++i)
        for (int j = 0; j < names.size(); ++j) {
            const QString dir = bases.at(i) + "/" + names.at(j);
            if (QDir(dir).exists())
                roots << dir;
        }
    return roots;
}

} // namespace

Player::Player(QObject *parent)
    : QObject(parent), m_media(new MediaPlayer(this)),
      m_system(new NowPlayingConnection("podberry", this)), m_scanning(false), m_playing(false),
      m_prepared(false), m_opening(false), m_viaLink(false), m_pos(0), m_dur(0), m_resume(0), m_resumeTries(0)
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

    const QString last = QSettings().value("lastPath").toString();
    if (!last.isEmpty() && QFile::exists(last))
        load(last, false);
    rescan();
}

QString Player::key(const QString &path)
{
    return "files/" + QString::fromLatin1(
        QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Md5).toHex());
}

QString Player::title() const { return QFileInfo(m_path).completeBaseName(); }
QString Player::folderName() const { return QFileInfo(m_path).dir().dirName(); }
QString Player::positionText() const { return timeText(m_pos); }
QString Player::durationText() const { return m_dur ? timeText(m_dur) : QString(); }

void Player::rescan()
{
    if (m_scanning)
        return;
    m_scanning = true;
    Q_EMIT foldersChanged();
    QTimer::singleShot(100, this, SLOT(scan())); // let the page draw first
}

void Player::scan()
{
    QMap<QString, int> counts;
    const QStringList roots = searchRoots();
    for (int i = 0; i < roots.size(); ++i) {
        QDirIterator it(roots.at(i), QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            if (isAudioFile(utf8(it.fileName())))
                ++counts[it.fileInfo().absolutePath()];
        }
    }
    QStringList dirs = counts.keys();
    qSort(dirs.begin(), dirs.end(), pathLess);
    m_folders.clear();
    for (int i = 0; i < dirs.size(); ++i) {
        QVariantMap m;
        m["path"] = dirs.at(i);
        m["title"] = QDir(dirs.at(i)).dirName();
        m["description"] = tr("%n file(s)", "", counts.value(dirs.at(i)));
        m_folders << m;
    }
    m_scanning = false;
    Q_EMIT foldersChanged();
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

QVariantList Player::files(const QString &folder) const
{
    QVariantList out;
    QSettings s;
    const QStringList list = paths(folder);
    for (int i = 0; i < list.size(); ++i) {
        const QString k = key(list.at(i));
        const unsigned pos = s.value(k + "/pos").toUInt();
        const unsigned dur = s.value(k + "/dur").toUInt();
        QString text;
        if (s.value(k + "/done").toBool())
            text = tr("Finished");
        else if (pos > 0)
            text = dur ? tr("%1 of %2").arg(timeText(pos), timeText(dur)) : timeText(pos);
        else
            text = tr("New");
        QVariantMap m;
        m["path"] = list.at(i);
        m["title"] = QFileInfo(list.at(i)).completeBaseName();
        m["description"] = text;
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
    m_viaLink = false;
    m_dur = s.value(key(path) + "/dur").toUInt();
    m_pos = resumePosition(s.value(key(path) + "/pos").toUInt(), m_dur);
    m_resume = m_pos;
    m_resumeTries = 0;
    s.setValue("lastPath", path);
    setStatus(QString());
    Q_EMIT currentChanged();
    Q_EMIT positionChanged();
    if (start)
        play();
    else
        setPlaying(false);
}

void Player::open(const QString &path)
{
    if (path == m_path)
        play();
    else
        load(path, true);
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
    if (m_resume > 0)
        m_media->seekTime(m_resume);
    if (m_media->play() != MediaError::None) {
        // Open the file again from the last position on the next try.
        closeSource();
        m_resume = m_pos;
        m_resumeTries = 0;
        setPlaying(false);
        setStatus(tr("Playback did not start. Tap Play to try again."));
        return;
    }
    updateSystemInfo();
}

void Player::pause()
{
    if (!m_playing)
        return;
    setPlaying(false);
    if (m_prepared)
        m_media->pause();
    save();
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
    if (m_prepared && m_resume == 0) {
        m_media->seekTime(target);
    } else {
        m_resume = target;
        m_resumeTries = 0;
        if (m_prepared)
            m_media->seekTime(target);
    }
    save();
    Q_EMIT positionChanged();
}

void Player::onPosition(unsigned int ms)
{
    if (!m_prepared || !m_playing)
        return;
    if (m_resume > 0) {
        // Not there yet: never let the start of the file overwrite the saved position.
        if (ms + 5000 < m_resume) {
            if (m_resumeTries < 5) {
                ++m_resumeTries;
                m_media->seekTime(m_resume);
            } else {
                pause();
                setStatus(tr("Could not jump to the saved position (%1). Tap Play to try again.")
                              .arg(timeText(m_resume)));
                m_resumeTries = 0;
            }
            return;
        }
        m_resume = 0;
    }
    if (ms == 0 && m_pos > 2000)
        return; // reported while the engine stops or changes file
    m_pos = ms;
    m_system->setPosition(ms);
    Q_EMIT positionChanged();
    if (m_lastSave.isNull() || m_lastSave.elapsed() > int(kSaveEveryMs))
        save();
}

void Player::onDuration(unsigned int ms)
{
    if (ms == 0 || m_path.isEmpty())
        return;
    m_dur = ms;
    m_system->setDuration(ms);
    Q_EMIT positionChanged();
}

void Player::onState(MediaState::Type state)
{
    // Something else (for example a call) paused the engine.
    if (state == MediaState::Paused && m_prepared && m_playing)
        pause();
}

void Player::onError(MediaError::Type, unsigned int)
{
    if (m_path.isEmpty() || m_opening)
        return;
    const bool retry = m_playing && !m_viaLink && m_path.endsWith(".m4b", Qt::CaseInsensitive);
    closeSource();
    m_resume = m_pos;
    m_resumeTries = 0;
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
    setFinished(m_path);
    step(1);
}

void Player::step(int direction)
{
    const QStringList list = paths(QFileInfo(m_path).absolutePath());
    const int i = list.indexOf(m_path);
    if (i >= 0 && i + direction >= 0 && i + direction < list.size()) {
        load(list.at(i + direction), true);
        return;
    }
}

void Player::nextFile() { step(1); }
void Player::previousFile() { step(-1); }

void Player::save()
{
    if (m_path.isEmpty())
        return;
    m_lastSave.start();
    QSettings s;
    const QString k = key(m_path);
    if (m_pos > 0) {
        s.setValue(k + "/pos", m_pos);
        s.remove(k + "/done");
    }
    if (m_dur > 0)
        s.setValue(k + "/dur", m_dur);
    s.sync();
}

void Player::startOver(const QString &path)
{
    QSettings s;
    s.remove(key(path) + "/pos");
    s.remove(key(path) + "/done");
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
        m_pos = 0;
        m_resume = 0;
        Q_EMIT positionChanged();
    }
    QSettings s;
    s.remove(key(path) + "/pos");
    s.setValue(key(path) + "/done", true);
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
