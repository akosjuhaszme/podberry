// SPDX-License-Identifier: MIT
#include "Podcasts.h"
#include "BackgroundState.h"
#include "DownloadRules.h"
#include "Feed.h"
#include "HttpUtil.h"
#include "NetWorker.h"
#include "Network.h"
#include "Opml.h"
#include "PlayUtil.h"
#include "Player.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QLocale>
#include <QSettings>
#include <bb/data/JsonDataAccess>
#include <bb/system/InvokeRequest>
#include <bb/system/LocaleHandler>
#include <bb/system/LocaleType>

namespace {

const char kPodcastDir[] = "/accounts/1000/shared/documents/PodBerry/Podcasts";
const char kSubscriptionDir[] = "/accounts/1000/shared/documents/PodBerry";
const int kMaxOpmlBytes = 2 * 1024 * 1024;
const uint kAutoRefreshSeconds = 6 * 3600;

const int kMaxHandled = 30; // more than autoCount can be
const int kDownloadingMs = 3000, kWaitingMs = 20000; // how often to look at the network

QString nameOf(const QVariantMap &episode)
{
    return episode.contains("file") ? episode.value("file").toString() : episodeFileName(episode); // saved up to 0.2.5
}

QString noRoomText()
{
    return QObject::tr("The space for episodes is full. Delete downloads, or choose more space in Settings.");
}

qint64 usedBytes()
{
    qint64 sum = 0;
    QDirIterator it(kPodcastDir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        sum += it.fileInfo().size();
    }
    return sum;
}

QString sizeText(qint64 bytes)
{
    const double mb = bytes / 1048576.0;
    return mb < 1000 ? QObject::tr("%1 MB").arg(mb, 0, 'f', 0) : QObject::tr("%1 GB").arg(mb / 1024, 0, 'f', 1);
}

} // namespace

Podcasts::Podcasts(QObject *parent)
    : QObject(parent), m_worker(new NetWorker), m_downloader(new NetWorker), m_doneKb(0), m_totalKb(0),
      m_waiting(false), m_pausing(false), m_roomChecked(false), m_noRoom(false)
{
    m_worker->moveToThread(&m_thread);
    connect(this, SIGNAL(startJob(QVariantMap)), m_worker, SLOT(run(QVariantMap)));
    connect(m_worker, SIGNAL(done(QVariantMap, QVariantMap)), SLOT(onDone(QVariantMap, QVariantMap)));
    m_downloader->moveToThread(&m_downloadThread);
    connect(this, SIGNAL(startDownload(QVariantMap)), m_downloader, SLOT(run(QVariantMap)));
    connect(m_downloader, SIGNAL(progress(int, int)), SLOT(onProgress(int, int)));
    connect(m_downloader, SIGNAL(done(QVariantMap, QVariantMap)), SLOT(onDone(QVariantMap, QVariantMap)));
    removeUnfinished(kPodcastDir);
    m_thread.start();
    m_downloadThread.start();
    load();
    connect(&m_networkTimer, SIGNAL(timeout()), SLOT(checkNetwork()));
    connect(&m_checkTimer, SIGNAL(timeout()), SLOT(checkTime()));
    m_checkTimer.start(30 * 60 * 1000); // the app can stay open for days
    QTimer::singleShot(1500, this, SLOT(start())); // let the first page draw
}

// Goes on with the downloads of the last time.
void Podcasts::start()
{
    const QVariantList queue = QSettings().value("podcasts/queue").toList();
    for (int i = 0; i < queue.size(); ++i) {
        const QVariantMap job = queue.at(i).toMap();
        const QString path = job.value("path").toString();
        if (!path.isEmpty() && !QFile::exists(path) && !isDownloading(path))
            addJob(job);
    }
    for (int i = 0; i < m_shows.size(); ++i)
        autoDownload(i);
    Q_EMIT episodesChanged();
    checkTime();
}

void Podcasts::checkTime()
{
    const uint now = QDateTime::currentDateTime().toTime_t();
    const uint checked = QSettings().value("podcasts/checked").toUInt();
    // The background program only notifies new episodes, the list is filled here.
    const uint found = QSettings(kStateOrg, kStateName).value("foundAt").toUInt();
    if (now - checked > kAutoRefreshSeconds || found > checked)
        refreshAll();
}

Podcasts::~Podcasts()
{
    m_worker->requestStop();
    m_downloader->requestStop();
    m_thread.quit();
    m_downloadThread.quit();
    QThread *const threads[] = { &m_thread, &m_downloadThread };
    NetWorker *const workers[] = { m_worker, m_downloader };
    for (int i = 0; i < 2; ++i) {
        if (threads[i]->wait(2000)) {
            delete workers[i];
            continue;
        }
        threads[i]->terminate(); // looking up a server name cannot be stopped
        threads[i]->wait(500);   // the worker may still be in use: leave it to the end of the process
    }
}

int Podcasts::indexOf(const QString &feed) const
{
    for (int i = 0; i < m_shows.size(); ++i)
        if (m_shows.at(i).feed == feed)
            return i;
    return -1;
}

const Podcasts::Show *Podcasts::find(const QString &feed) const
{
    const int i = indexOf(feed);
    if (i >= 0)
        return &m_shows.at(i);
    return !feed.isEmpty() && m_preview.feed == feed ? &m_preview : 0;
}

QString Podcasts::titleOf(const QString &feed) const
{
    const Show *show = find(feed);
    return show ? show->title : QString();
}

QString Podcasts::freeFolder(const QString &title) const
{
    const QString base = safeName(title);
    QStringList used;
    for (int j = 0; j < m_shows.size(); ++j)
        used << m_shows.at(j).folder.toLower();
    QString folder = base;
    for (int n = 2; used.contains(folder.toLower()); ++n)
        folder = base + " " + QString::number(n);
    return folder;
}

int Podcasts::maxStorage() const { return QSettings().value("podcasts/maxStorage", 0).toInt(); }
int Podcasts::autoCount() const { return qBound(0, QSettings().value("podcasts/autoCount", 0).toInt(), 10); }
bool Podcasts::mobileData() const { return QSettings().value("podcasts/mobileData", false).toBool(); }
QString Podcasts::usedText() const { return sizeText(usedBytes()); }

QString Podcasts::saveSubscriptions() const
{
    if (m_shows.isEmpty())
        return tr("There are no subscriptions to save.");
    QDir().mkpath(kSubscriptionDir);
    const QString path = QString(kSubscriptionDir) + "/subscriptions.opml", part = path + ".part";
    const QByteArray bytes = writeOpml(shows());
    QFile f(part);
    const bool ok = f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(bytes) == bytes.size() && f.flush();
    f.close();
    if (ok && (!QFile::exists(path) || QFile::remove(path)) && QFile::rename(part, path))
        return tr("Saved: documents/PodBerry/subscriptions.opml");
    QFile::remove(part);
    return tr("The file cannot be written.");
}

QString Podcasts::addSubscriptions(const QString &file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return tr("The file cannot be read.");
    const QByteArray bytes = f.read(kMaxOpmlBytes);
    f.close();
    const QVariantList list = readOpml(bytes);
    if (list.isEmpty())
        return tr("There are no podcasts in this file.");
    int count = 0;
    QStringList added;
    for (int i = 0; i < list.size(); ++i) {
        const QVariantMap m = list.at(i).toMap();
        const QString feed = m.value("feed").toString();
        if (!feed.isEmpty() && !subscribed(feed)) {
            Show s;
            s.feed = feed;
            s.title = m.value("title").toString();
            if (s.title.isEmpty())
                s.title = feed;
            s.folder = freeFolder(s.title);
            s.seen = QDateTime::currentDateTime().toTime_t();
            m_shows << s;
            added << feed;
            ++count;
        }
    }
    if (count == 0)
        return tr("You are already subscribed to all of them.");
    saveList();
    Q_EMIT showsChanged();
    for (int i = 0; i < added.size(); ++i)
        refresh(added.at(i));
    return tr("Podcasts added: %1").arg(count);
}

void Podcasts::setMaxStorage(int mb)
{
    if (mb == maxStorage())
        return;
    QSettings().setValue("podcasts/maxStorage", mb);
    Q_EMIT settingsChanged();
}

void Podcasts::setAutoCount(int count)
{
    if (count == autoCount())
        return;
    QSettings().setValue("podcasts/autoCount", count);
    Q_EMIT settingsChanged();
    for (int i = 0; i < m_shows.size(); ++i)
        autoDownload(i);
    Q_EMIT episodesChanged();
}

void Podcasts::setMobileData(bool on)
{
    if (on == mobileData())
        return;
    QSettings().setValue("podcasts/mobileData", on);
    Q_EMIT settingsChanged();
    checkNetwork();
}

bool Podcasts::subscribed(const QString &feed) const { return indexOf(feed) >= 0; }

QString Podcasts::episodePath(const Show &show, const QVariantMap &episode) const
{
    return QString(kPodcastDir) + "/" + show.folder + "/" + nameOf(episode);
}

QVariantList Podcasts::shows() const
{
    QVariantList out;
    for (int i = 0; i < m_shows.size(); ++i) {
        const Show &s = m_shows.at(i);
        int fresh = 0;
        while (fresh < s.episodes.size() && s.episodes.at(fresh).toMap().value("date").toUInt() > s.seen)
            ++fresh;
        QVariantMap m;
        m["feed"] = s.feed;
        m["title"] = s.title;
        m["folder"] = QString(kPodcastDir) + "/" + s.folder;
        m["description"] = fresh ? tr("%1 new").arg(fresh) : tr("%1 episodes").arg(s.episodes.size());
        out << m;
    }
    return out;
}

QVariantList Podcasts::episodes(const QString &feed) const
{
    QVariantList out;
    const Show *show = find(feed);
    if (!show)
        return out;
    const Show &s = *show;
    QStringList listed;
    for (int j = 0; j < s.episodes.size(); ++j) {
        const QVariantMap e = s.episodes.at(j).toMap();
        QVariantMap m;
        m["title"] = e.value("title");
        m["path"] = episodePath(s, e);
        listed << m["path"].toString();
        QStringList text;
        const uint date = e.value("date").toUInt();
        if (date)
            text << QDateTime::fromTime_t(date).toString("yyyy-MM-dd");
        if (!e.value("duration").toString().isEmpty())
            text << e.value("duration").toString();
        if (downloadingPath() == m["path"].toString()) {
            m["state"] = QString("waiting");
            text << tr("Downloading");
        } else if (isDownloading(m["path"].toString())) {
            m["state"] = QString("waiting");
            text << tr("Waiting for download");
        } else if (QFile::exists(m["path"].toString())) {
            m["state"] = QString("downloaded");
            text << tr("Downloaded");
            const QString heard = Player::progressText(m["path"].toString());
            if (!heard.isEmpty())
                text << heard;
        } else {
            m["state"] = QString();
        }
        m["description"] = text.join(" · ");
        out << m;
    }
    // Downloads that the feed no longer has, or has under another title.
    const QFileInfoList files = QDir(QString(kPodcastDir) + "/" + s.folder)
                                    .entryInfoList(QDir::Files | QDir::Readable, QDir::Name | QDir::Reversed);
    for (int j = 0; j < files.size(); ++j) {
        const QString path = files.at(j).absoluteFilePath();
        if (listed.contains(path) || !isAudioFile(files.at(j).fileName().toUtf8().constData()))
            continue;
        QVariantMap m;
        m["title"] = files.at(j).completeBaseName();
        m["path"] = path;
        m["state"] = QString("downloaded");
        m["description"] = tr("Downloaded") + " · " + tr("no longer in the feed");
        out << m;
    }
    if (s.oldestFirst)
        for (int i = 0, j = out.size() - 1; i < j; ++i, --j)
            out.swap(i, j);
    return out;
}

bool Podcasts::oldestFirst(const QString &feed) const
{
    const Show *show = find(feed);
    return show && show->oldestFirst;
}

void Podcasts::setOldestFirst(const QString &feed, bool oldest)
{
    const int i = indexOf(feed);
    if (i >= 0) {
        m_shows[i].oldestFirst = oldest;
        saveList();
    } else if (m_preview.feed == feed) { // kept when the user subscribes
        m_preview.oldestFirst = oldest;
    }
    Q_EMIT episodesChanged();
}

void Podcasts::search(const QString &input)
{
    const QString text = input.trimmed();
    if (text.isEmpty())
        return;
    const std::string address = feedAddress(text.toUtf8().constData());
    const std::string appleId = applePodcastId(address);
    if (!address.empty() && appleId.empty()) {
        preview(QString::fromUtf8(address.c_str()), QString());
        return;
    }
    // Apple's podcast directory: free, no key. The country only affects the order and choice.
    const QString locale = bb::system::LocaleHandler(bb::system::LocaleType::Region).locale().name();
    const QString country = locale.section('_', 1, 1);
    QVariantMap job;
    job["kind"] = QString("search");
    const QString where = "&country=" + (country.size() == 2 ? country : QString("US"));
    if (appleId.empty())
        job["url"] = "https://itunes.apple.com/search?media=podcast&entity=podcast&limit=30" + where + "&term="
                     + QString::fromLatin1(percentEncode(text.toUtf8().constData()).c_str());
    else // a link to a show in Apple's directory
        job["url"] = "https://itunes.apple.com/lookup?entity=podcast&id=" + QString::fromLatin1(appleId.c_str()) + where;
    for (int j = m_queue.size() - 1; j >= 0; --j) // only the last search counts
        if (m_queue.at(j).value("kind").toString() == "search")
            m_queue.removeAt(j);
    m_results.clear();
    Q_EMIT resultsChanged();
    setStatus(QString());
    addJob(job);
}

void Podcasts::showSearchResults(const QByteArray &json)
{
    bb::data::JsonDataAccess access;
    const QVariantList list = access.loadFromBuffer(json).toMap().value("results").toList();
    m_results.clear();
    for (int i = 0; i < list.size(); ++i) {
        const QVariantMap r = list.at(i).toMap();
        if (r.value("feedUrl").toString().isEmpty())
            continue;
        QVariantMap m;
        m["feed"] = r.value("feedUrl");
        m["title"] = r.value("collectionName");
        m["description"] = r.value("artistName");
        m_results << m;
    }
    if (access.hasError())
        setStatus(tr("The search answer is not readable."));
    else if (m_results.isEmpty())
        setStatus(tr("No podcasts found."));
    Q_EMIT resultsChanged();
}

void Podcasts::preview(const QString &feed, const QString &title)
{
    m_wanted = feed;
    if (find(feed)) {
        Q_EMIT showReady(feed);
        return;
    }
    setStatus(QString());
    for (int j = m_queue.size() - 1; j >= 0; --j) // only the last tap counts
        if (m_queue.at(j).value("preview").toBool())
            m_queue.removeAt(j);
    if (m_active.value("preview").toBool() && m_active.value("url").toString() == feed)
        return;
    QVariantMap job;
    job["kind"] = QString("feed");
    job["url"] = feed;
    job["title"] = title;
    job["preview"] = true;
    addJob(job);
}

void Podcasts::subscribe(const QString &feed)
{
    if (feed.isEmpty() || subscribed(feed) || m_preview.feed != feed)
        return;
    m_shows << m_preview;
    m_preview = Show();
    saveEpisodes(m_shows.last());
    autoDownload(m_shows.size() - 1);
    saveList();
    Q_EMIT showsChanged();
    Q_EMIT episodesChanged();
}

void Podcasts::unsubscribe(const QString &feed)
{
    const int i = indexOf(feed);
    if (i < 0)
        return;
    const QVariantList list = episodes(feed);
    for (int j = 0; j < list.size(); ++j)
        if (list.at(j).toMap().value("state").toString() == "waiting")
            cancelDownload(list.at(j).toMap().value("path").toString());
    QFile::remove(episodesFile(feed));
    m_shows.removeAt(i);
    saveList();
    Q_EMIT showsChanged();
}

void Podcasts::refresh(const QString &feed)
{
    const int i = indexOf(feed);
    if (i < 0)
        return;
    QVariantMap job;
    job["kind"] = QString("feed");
    job["url"] = feed;
    job["etag"] = m_shows.at(i).etag;
    job["modified"] = m_shows.at(i).modified;
    if (m_active == job || m_queue.contains(job))
        return;
    setStatus(QString());
    addJob(job);
}

void Podcasts::refreshAll()
{
    for (int i = 0; i < m_shows.size(); ++i)
        refresh(m_shows.at(i).feed);
}

void Podcasts::onInvoked(const bb::system::InvokeRequest &request)
{
    if (request.action() != "bb.action.OPEN")
        return;
    Q_EMIT notificationOpened();
    refreshAll();
}

void Podcasts::markSeen(const QString &feed)
{
    const int i = indexOf(feed);
    if (i < 0 || m_shows.at(i).episodes.isEmpty())
        return;
    const uint newest = m_shows.at(i).episodes.first().toMap().value("date").toUInt();
    if (newest <= m_shows.at(i).seen)
        return;
    m_shows[i].seen = newest;
    saveList();
    Q_EMIT showsChanged();
}

bool Podcasts::isDownloading(const QString &path) const
{
    if (downloadingPath() == path)
        return !path.isEmpty();
    for (int j = 0; j < m_downloads.size(); ++j)
        if (m_downloads.at(j).value("path").toString() == path)
            return true;
    return false;
}

void Podcasts::queueDownload(const Show &show, const QVariantMap &episode)
{
    QVariantMap job;
    job["kind"] = QString("audio");
    job["url"] = episode.value("url");
    job["title"] = episode.value("title");
    job["path"] = episodePath(show, episode);
    job["size"] = episode.value("size");
    addJob(job);
}

void Podcasts::download(const QString &feed, const QString &path)
{
    const Show *show = find(feed);
    if (!show || QFile::exists(path) || isDownloading(path))
        return;
    for (int j = 0; j < show->episodes.size(); ++j) {
        const QVariantMap e = show->episodes.at(j).toMap();
        if (episodePath(*show, e) != path)
            continue;
        setStatus(QString());
        queueDownload(*show, e);
        Q_EMIT episodesChanged();
        return;
    }
}

void Podcasts::autoDownload(int index)
{
    if (autoCount() == 0)
        return;
    const Show show = m_shows.at(index); // a copy: a full storage changes the list on the way
    const QStringList names = episodesToDownload(show.episodes, autoCount(), show.handled,
                                                 QDateTime::currentDateTime().toTime_t());
    for (int j = 0; j < show.episodes.size(); ++j) {
        const QVariantMap e = show.episodes.at(j).toMap();
        const QString path = episodePath(show, e);
        if (names.contains(nameOf(e)) && !QFile::exists(path) && !isDownloading(path))
            queueDownload(show, e);
    }
}

void Podcasts::markHandled(const QString &path)
{
    for (int i = 0; i < m_shows.size(); ++i) {
        const QString dir = QString(kPodcastDir) + "/" + m_shows.at(i).folder + "/";
        if (!path.startsWith(dir) || m_shows.at(i).handled.contains(path.mid(dir.size())))
            continue;
        QStringList &handled = m_shows[i].handled;
        handled << path.mid(dir.size());
        // Keep the names of the newest episodes only: no other is downloaded by itself.
        QStringList newest;
        for (int j = 0; j < m_shows.at(i).episodes.size() && j < kMaxHandled; ++j)
            newest << nameOf(m_shows.at(i).episodes.at(j).toMap());
        for (int j = handled.size() - 1; j >= 0; --j)
            if (!newest.contains(handled.at(j)))
                handled.removeAt(j);
        saveList();
        return;
    }
}

// Deletes finished episodes if the limit asks for it. False if that is not enough.
bool Podcasts::makeRoom(qint64 bytes)
{
    const qint64 limit = qint64(maxStorage()) * 1024 * 1024;
    if (limit <= 0)
        return true;
    // Only what the feed can give again, and never the file in the player.
    const QString open = QSettings().value("lastPath").toString();
    QList<StoredFile> finished;
    for (int i = 0; i < m_shows.size(); ++i)
        for (int j = 0; j < m_shows.at(i).episodes.size(); ++j) {
            StoredFile f;
            f.path = episodePath(m_shows.at(i), m_shows.at(i).episodes.at(j).toMap());
            const QFileInfo info(f.path);
            if (f.path == open || !info.exists() || !Player::isFinished(f.path))
                continue;
            f.size = info.size();
            f.date = info.lastModified().toTime_t();
            finished << f;
        }
    bool ok = false;
    const QStringList old = filesToDelete(finished, usedBytes(), bytes, limit, &ok);
    for (int i = 0; i < old.size(); ++i) {
        markHandled(old.at(i));
        QFile::remove(old.at(i));
    }
    if (!old.isEmpty()) {
        Q_EMIT logLine(QString("storage limit: %1 finished episodes deleted").arg(old.size()));
        Q_EMIT filesChanged();
        Q_EMIT episodesChanged();
    }
    return ok;
}

void Podcasts::saveQueue() const
{
    QVariantList queue;
    if (!m_download.isEmpty())
        queue << m_download;
    for (int j = 0; j < m_downloads.size(); ++j)
        queue << m_downloads.at(j);
    QSettings().setValue("podcasts/queue", queue);
}

void Podcasts::cancelDownload(const QString &path)
{
    for (int j = m_downloads.size() - 1; j >= 0; --j)
        if (m_downloads.at(j).value("path").toString() == path)
            m_downloads.removeAt(j);
    if (!path.isEmpty() && downloadingPath() == path) {
        m_pausing = false;
        m_downloader->requestStop();
    }
    markHandled(path);
    saveQueue();
    if (m_downloads.isEmpty())
        next(); // nothing is left to wait for
    Q_EMIT downloadChanged();
    Q_EMIT episodesChanged();
}

void Podcasts::cancelAllDownloads()
{
    while (!m_downloads.isEmpty())
        cancelDownload(m_downloads.last().value("path").toString());
    if (downloading())
        cancelDownload(downloadingPath());
}

void Podcasts::removeDownload(const QString &path)
{
    if (!path.startsWith(QString(kPodcastDir) + "/") || path.contains("/../"))
        return;
    if (!QFile::remove(path))
        setStatus(tr("The file could not be deleted."));
    markHandled(path);
    Q_EMIT episodesChanged();
    Q_EMIT filesChanged();
}

QString Podcasts::downloadingPath() const { return m_download.value("path").toString(); }

bool Podcasts::busy() const
{
    return !m_active.isEmpty() || !m_queue.isEmpty();
}

QString Podcasts::downloadText() const
{
    if (!downloading())
        return m_waiting && !m_downloads.isEmpty()
                   ? tr("%1 downloads wait for Wi-Fi. Mobile data can be allowed in Settings.").arg(m_downloads.size()) : QString();
    QString size = tr("%1 MB").arg(m_doneKb / 1024.0, 0, 'f', 1);
    if (m_totalKb > 0)
        size = tr("%1 of %2 MB").arg(m_doneKb / 1024.0, 0, 'f', 1).arg(m_totalKb / 1024.0, 0, 'f', 1);
    const int waiting = m_downloads.size();
    // Title last and inserted without arg(): it may contain "%1".
    return tr("Downloading") + " " + size + (waiting ? ", " + tr("%1 waiting").arg(waiting) : QString())
           + ": " + m_download.value("title").toString();
}

void Podcasts::addJob(const QVariantMap &job)
{
    (job.value("kind").toString() == "audio" ? m_downloads : m_queue) << job;
    next();
    saveQueue();
    Q_EMIT statusChanged();
    Q_EMIT downloadChanged();
}

void Podcasts::next()
{
    if (m_active.isEmpty() && !m_queue.isEmpty()) {
        m_active = m_queue.takeFirst();
        Q_EMIT startJob(m_active);
    }
    m_waiting = m_download.isEmpty() && !m_downloads.isEmpty() && !mobileData() && onMobileData();
    while (!m_waiting && m_download.isEmpty() && !m_downloads.isEmpty()) {
        const QVariantMap job = m_downloads.takeFirst();
        const qint64 size = job.value("size").toLongLong();
        if (!makeRoom(size)) {
            setStatus(noRoomText());
            continue;
        }
        m_download = job;
        m_doneKb = 0;
        m_totalKb = 0;
        m_roomChecked = false;
        m_noRoom = false;
        m_pausing = false;
        Q_EMIT startDownload(m_download);
    }
    if (m_waiting || (!m_download.isEmpty() && !mobileData()))
        m_networkTimer.start(m_waiting ? kWaitingMs : kDownloadingMs);
    else
        m_networkTimer.stop();
}

// Downloads must not go on over the mobile network when Wi-Fi is lost.
void Podcasts::checkNetwork()
{
    if (!m_download.isEmpty()) {
        if (!mobileData() && onMobileData()) { // asked again if the download had not begun yet
            m_pausing = true;
            m_downloader->requestStop();
        }
        return;
    }
    const bool before = m_waiting;
    next();
    if (before != m_waiting || downloading()) {
        saveQueue();
        Q_EMIT downloadChanged();
        Q_EMIT episodesChanged();
    }
}

void Podcasts::onProgress(int doneKb, int totalKb)
{
    m_doneKb = doneKb;
    m_totalKb = totalKb;
    if (totalKb > 0 && !m_roomChecked) { // feeds often have no size or a wrong one
        m_roomChecked = true;
        if (!makeRoom(qint64(totalKb - doneKb) * 1024)) {
            m_noRoom = true;
            m_downloader->requestStop();
        }
    }
    Q_EMIT downloadChanged();
}

void Podcasts::onDone(const QVariantMap &job, const QVariantMap &result)
{
    const QString kind = job.value("kind").toString();
    const QString error = result.value("error").toString();
    const bool stopped = result.value("stopped").toBool();
    // Errors stay visible while other feeds or downloads go on: every new request
    // of the user clears them.
    (kind == "audio" ? m_download : m_active).clear();
    if (kind == "audio" && stopped && m_pausing)
        m_downloads.prepend(job); // starts again with Wi-Fi
    if (kind == "audio" && stopped && m_noRoom)
        setStatus(noRoomText());
    m_pausing = m_pausing && kind != "audio";
    Q_EMIT logLine(kind + ": " + (stopped ? QString("stopped") : error.isEmpty() ? QString("ok") : error));

    if (stopped) {
        // Nothing to store.
    } else if (kind == "search") {
        if (error.isEmpty())
            showSearchResults(result.value("body").toByteArray());
        else
            setStatus(tr("The search did not work: ") + error);
    } else if (kind == "feed") {
        const QString feed = job.value("url").toString();
        const bool preview = job.value("preview").toBool();
        const int i = indexOf(feed);
        if (error.isEmpty() && !preview) // without a connection, try again at the next start
            QSettings().setValue("podcasts/checked", QDateTime::currentDateTime().toTime_t());
        if (!error.isEmpty()) {
            const QString name = i >= 0 ? m_shows.at(i).title : job.value("title").toString();
            setStatus((name.isEmpty() ? feed : name) + ": " + error);
        } else if (preview && i < 0) {
            if (feed == m_wanted) { // otherwise another show was tapped since
                const QVariantList list = result.value("episodes").toList();
                Show s;
                s.feed = feed;
                s.title = result.value("title").toString();
                if (s.title.isEmpty())
                    s.title = job.value("title").toString();
                if (s.title.isEmpty())
                    s.title = feed;
                s.folder = freeFolder(s.title);
                s.etag = result.value("etag").toString();
                s.modified = result.value("modified").toString();
                s.episodes = list;
                if (!list.isEmpty())
                    s.seen = list.first().toMap().value("date").toUInt();
                m_preview = s;
                Q_EMIT showReady(feed);
            }
        } else if (i >= 0) {
            if (!result.value("notModified").toBool()) {
                m_shows[i].etag = result.value("etag").toString();
                m_shows[i].modified = result.value("modified").toString();
                m_shows[i].episodes = result.value("episodes").toList();
                saveEpisodes(m_shows.at(i));
                saveList();
            }
            autoDownload(i);
            Q_EMIT showsChanged();
            Q_EMIT episodesChanged();
        }
    } else if (error.isEmpty()) {
        markHandled(job.value("path").toString());
        Q_EMIT filesChanged();
    } else {
        setStatus(tr("The download did not work: ") + error);
    }

    next();
    saveQueue();
    Q_EMIT statusChanged();
    Q_EMIT downloadChanged();
    if (kind == "audio")
        Q_EMIT episodesChanged();
}

void Podcasts::setStatus(const QString &text)
{
    if (m_status == text)
        return;
    m_status = text;
    Q_EMIT statusChanged();
}

QString Podcasts::episodesFile(const QString &feed)
{
    return QDir::homePath() + "/feeds/" + QString::fromLatin1(
        QCryptographicHash::hash(feed.toUtf8(), QCryptographicHash::Md5).toHex());
}

void Podcasts::load()
{
    QSettings s;
    const int n = s.beginReadArray("podcasts/shows");
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        Show show;
        show.feed = s.value("feed").toString();
        show.title = s.value("title").toString();
        show.folder = s.value("folder").toString();
        show.seen = s.value("seen").toUInt();
        show.handled = s.value("handled").toStringList();
        show.oldestFirst = s.value("oldestFirst").toBool();
        QFile f(episodesFile(show.feed));
        if (f.open(QIODevice::ReadOnly)) {
            QDataStream in(&f);
            in.setVersion(QDataStream::Qt_4_8);
            in >> show.episodes;
            if (in.status() != QDataStream::Ok) // cut off, for example by a full storage
                show.episodes.clear();
        }
        if (!show.episodes.isEmpty()) { // otherwise ask for the whole feed again
            show.etag = s.value("etag").toString();
            show.modified = s.value("modified").toString();
        }
        if (!show.feed.isEmpty() && !show.folder.isEmpty())
            m_shows << show;
    }
    s.endArray();
}

void Podcasts::saveList() const
{
    QSettings s;
    s.remove("podcasts/shows");
    s.beginWriteArray("podcasts/shows", m_shows.size());
    for (int i = 0; i < m_shows.size(); ++i) {
        const Show &show = m_shows.at(i);
        s.setArrayIndex(i);
        s.setValue("feed", show.feed);
        s.setValue("title", show.title);
        s.setValue("folder", show.folder);
        s.setValue("seen", show.seen);
        s.setValue("handled", show.handled);
        s.setValue("oldestFirst", show.oldestFirst);
        s.setValue("etag", show.etag);
        s.setValue("modified", show.modified);
    }
    s.endArray();
    s.sync();
}

void Podcasts::saveEpisodes(const Show &show) const
{
    QDir().mkpath(QDir::homePath() + "/feeds");
    QFile f(episodesFile(show.feed));
    if (!f.open(QIODevice::WriteOnly))
        return;
    QDataStream out(&f);
    out.setVersion(QDataStream::Qt_4_8);
    out << show.episodes;
}
