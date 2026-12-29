// SPDX-License-Identifier: MIT
#include "Podcasts.h"
#include "BackgroundState.h"
#include "Feed.h"
#include "HttpUtil.h"
#include "NetWorker.h"
#include "PlayUtil.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QLocale>
#include <QSettings>
#include <bb/data/JsonDataAccess>
#include <bb/system/LocaleHandler>
#include <bb/system/LocaleType>

namespace {

const char kPodcastDir[] = "/accounts/1000/shared/documents/PodBerry/Podcasts";
const uint kAutoRefreshSeconds = 6 * 3600;

// Unfinished downloads stay behind when the app is closed by force.
void removeUnfinished()
{
    QDirIterator it(kPodcastDir, QStringList("*.part"), QDir::Files, QDirIterator::Subdirectories);
    QStringList found;
    while (it.hasNext()) {
        const QString path = it.next();
        if (isAudioFile(path.left(path.size() - 5).toUtf8().constData()))
            found << path;
    }
    for (int i = 0; i < found.size(); ++i)
        QFile::remove(found.at(i));
}

} // namespace

Podcasts::Podcasts(QObject *parent)
    : QObject(parent), m_worker(new NetWorker), m_downloader(new NetWorker), m_doneKb(0), m_totalKb(0)
{
    m_worker->moveToThread(&m_thread);
    connect(this, SIGNAL(startJob(QVariantMap)), m_worker, SLOT(run(QVariantMap)));
    connect(m_worker, SIGNAL(done(QVariantMap, QVariantMap)), SLOT(onDone(QVariantMap, QVariantMap)));
    m_downloader->moveToThread(&m_downloadThread);
    connect(this, SIGNAL(startDownload(QVariantMap)), m_downloader, SLOT(run(QVariantMap)));
    connect(m_downloader, SIGNAL(progress(int, int)), SLOT(onProgress(int, int)));
    connect(m_downloader, SIGNAL(done(QVariantMap, QVariantMap)), SLOT(onDone(QVariantMap, QVariantMap)));
    removeUnfinished();
    m_thread.start();
    m_downloadThread.start();
    load();
    const uint now = QDateTime::currentDateTime().toTime_t();
    const uint checked = QSettings().value("podcasts/checked").toUInt();
    // The background program only notifies new episodes, the list is filled here.
    const uint found = QSettings(kStateOrg, kStateName).value("foundAt").toUInt();
    if (!m_shows.isEmpty() && (now - checked > kAutoRefreshSeconds || found > checked))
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

bool Podcasts::subscribed(const QString &feed) const { return indexOf(feed) >= 0; }

QString Podcasts::episodePath(const Show &show, const QVariantMap &episode) const
{
    return QString(kPodcastDir) + "/" + show.folder + "/" + (episode.contains("file") ? episode.value("file").toString()
                                                                       : episodeFileName(episode)); // saved up to 0.2.5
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
    const int i = indexOf(feed);
    if (i < 0)
        return out;
    const Show &s = m_shows.at(i);
    QStringList waiting(downloadingPath());
    for (int j = 0; j < m_downloads.size(); ++j)
        waiting << m_downloads.at(j).value("path").toString();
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
        if (waiting.contains(m["path"].toString())) {
            m["state"] = QString("waiting");
            text << tr("Downloading");
        } else if (QFile::exists(m["path"].toString())) {
            m["state"] = QString("downloaded");
            text << tr("Downloaded");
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
    return out;
}

void Podcasts::search(const QString &input)
{
    const QString text = input.trimmed();
    if (text.isEmpty())
        return;
    const std::string address = feedAddress(text.toUtf8().constData());
    const std::string appleId = applePodcastId(address);
    if (!address.empty() && appleId.empty()) {
        subscribe(QString::fromUtf8(address.c_str()), QString());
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

void Podcasts::subscribe(const QString &feed, const QString &title)
{
    if (subscribed(feed)) {
        Q_EMIT showAdded(feed);
        return;
    }
    setStatus(QString());
    QVariantMap job;
    job["kind"] = QString("feed");
    job["url"] = feed;
    job["title"] = title;
    job["add"] = true;
    addJob(job);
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

void Podcasts::onNotificationOpened()
{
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

void Podcasts::download(const QString &feed, const QString &path)
{
    const int i = indexOf(feed);
    if (i < 0 || QFile::exists(path) || downloadingPath() == path)
        return;
    for (int j = 0; j < m_downloads.size(); ++j)
        if (m_downloads.at(j).value("path").toString() == path)
            return;
    const Show &s = m_shows.at(i);
    for (int j = 0; j < s.episodes.size(); ++j) {
        const QVariantMap e = s.episodes.at(j).toMap();
        if (episodePath(s, e) != path)
            continue;
        QVariantMap job;
        job["kind"] = QString("audio");
        job["url"] = e.value("url");
        job["title"] = e.value("title");
        job["path"] = path;
        setStatus(QString());
        addJob(job);
        Q_EMIT episodesChanged();
        return;
    }
}

void Podcasts::cancelDownload(const QString &path)
{
    for (int j = m_downloads.size() - 1; j >= 0; --j)
        if (m_downloads.at(j).value("path").toString() == path)
            m_downloads.removeAt(j);
    if (!path.isEmpty() && downloadingPath() == path)
        m_downloader->requestStop();
    Q_EMIT downloadChanged();
    Q_EMIT episodesChanged();
}

void Podcasts::cancelAllDownloads()
{
    m_downloads.clear();
    cancelDownload(downloadingPath());
}

void Podcasts::removeDownload(const QString &path)
{
    if (!path.startsWith(QString(kPodcastDir) + "/") || path.contains("/../"))
        return;
    if (!QFile::remove(path))
        setStatus(tr("The file could not be deleted."));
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
        return QString();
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
    Q_EMIT statusChanged();
    Q_EMIT downloadChanged();
}

void Podcasts::next()
{
    if (m_active.isEmpty() && !m_queue.isEmpty()) {
        m_active = m_queue.takeFirst();
        Q_EMIT startJob(m_active);
    }
    if (m_download.isEmpty() && !m_downloads.isEmpty()) {
        m_download = m_downloads.takeFirst();
        m_doneKb = 0;
        m_totalKb = 0;
        Q_EMIT startDownload(m_download);
    }
}

void Podcasts::onProgress(int doneKb, int totalKb)
{
    m_doneKb = doneKb;
    m_totalKb = totalKb;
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
        const bool add = job.value("add").toBool();
        int i = indexOf(feed);
        if (error.isEmpty() && !add) // without a connection, try again at the next start
            QSettings().setValue("podcasts/checked", QDateTime::currentDateTime().toTime_t());
        if (!error.isEmpty()) {
            const QString name = i >= 0 ? m_shows.at(i).title : job.value("title").toString();
            setStatus((name.isEmpty() ? feed : name) + ": " + error);
        } else if (!result.value("notModified").toBool() && (add || i >= 0)) {
            const QVariantList list = result.value("episodes").toList();
            if (i < 0) {
                Show s;
                s.feed = feed;
                s.title = result.value("title").toString();
                if (s.title.isEmpty())
                    s.title = job.value("title").toString();
                if (s.title.isEmpty())
                    s.title = feed;
                const QString base = safeName(s.title);
                s.folder = base;
                QStringList used;
                for (int j = 0; j < m_shows.size(); ++j)
                    used << m_shows.at(j).folder.toLower();
                for (int n = 2; used.contains(s.folder.toLower()); ++n)
                    s.folder = base + " " + QString::number(n);
                if (!list.isEmpty())
                    s.seen = list.first().toMap().value("date").toUInt();
                m_shows << s;
                i = m_shows.size() - 1;
            }
            m_shows[i].etag = result.value("etag").toString();
            m_shows[i].modified = result.value("modified").toString();
            m_shows[i].episodes = list;
            saveEpisodes(m_shows.at(i));
            saveList();
            Q_EMIT showsChanged();
            Q_EMIT episodesChanged();
        }
        if (add && indexOf(feed) >= 0)
            Q_EMIT showAdded(feed);
    } else if (error.isEmpty()) {
        Q_EMIT filesChanged();
    } else {
        setStatus(tr("The download did not work: ") + error);
    }

    next();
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
