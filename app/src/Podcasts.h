// SPDX-License-Identifier: MIT
// Podcast search, subscriptions and episode downloads.
#ifndef PODCASTS_H
#define PODCASTS_H

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace bb { namespace system { class InvokeRequest; } }
class NetWorker;

class Podcasts : public QObject
{
    Q_OBJECT
    // Subscriptions: { feed, title, description, folder }
    Q_PROPERTY(QVariantList shows READ shows NOTIFY showsChanged)
    // Search results: { feed, title, author, description }
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY statusChanged) // search or feeds, not downloads
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadChanged)
    // Also not empty while downloads wait for Wi-Fi.
    Q_PROPERTY(QString downloadText READ downloadText NOTIFY downloadChanged)
    // Settings. Space for all episodes in MB, 0 = no limit.
    Q_PROPERTY(int maxStorage READ maxStorage WRITE setMaxStorage NOTIFY settingsChanged)
    // How many of the newest episodes of every subscription are downloaded without a tap.
    Q_PROPERTY(int autoCount READ autoCount WRITE setAutoCount NOTIFY settingsChanged)
    Q_PROPERTY(bool mobileData READ mobileData WRITE setMobileData NOTIFY settingsChanged)

public:
    explicit Podcasts(QObject *parent = 0);
    ~Podcasts();

    QVariantList shows() const;
    QVariantList results() const { return m_results; }
    bool busy() const;
    QString status() const { return m_status; }
    bool downloading() const { return !downloadingPath().isEmpty(); }
    QString downloadText() const;

    int maxStorage() const;
    void setMaxStorage(int mb);
    int autoCount() const;
    void setAutoCount(int count);
    bool mobileData() const;
    void setMobileData(bool on);
    Q_INVOKABLE QString usedText() const;
    // The subscriptions as an OPML file in documents/PodBerry. Both return a text for the user.
    Q_INVOKABLE QString saveSubscriptions() const;
    Q_INVOKABLE QString addSubscriptions(const QString &file);

    // A name to search for, or the http(s) address of a feed to look at.
    Q_INVOKABLE void search(const QString &text);
    // Reads the episodes of a show without subscribing to it; showReady() follows.
    Q_INVOKABLE void preview(const QString &feed, const QString &title);
    Q_INVOKABLE void subscribe(const QString &feed); // a show from preview()
    Q_INVOKABLE QString titleOf(const QString &feed) const;
    Q_INVOKABLE void unsubscribe(const QString &feed); // keeps the downloaded files
    Q_INVOKABLE bool subscribed(const QString &feed) const;
    Q_INVOKABLE void refresh(const QString &feed);
    Q_INVOKABLE void markSeen(const QString &feed);
    // { title, description, path, state }; state: "" (on the server), "waiting" or "downloaded".
    Q_INVOKABLE QVariantList episodes(const QString &feed) const;
    Q_INVOKABLE bool oldestFirst(const QString &feed) const; // order of episodes(), kept for each show
    Q_INVOKABLE void setOldestFirst(const QString &feed, bool oldest);
    Q_INVOKABLE void download(const QString &feed, const QString &path);
    Q_INVOKABLE void cancelDownload(const QString &path);
    Q_INVOKABLE void cancelAllDownloads();
    Q_INVOKABLE void removeDownload(const QString &path);

public Q_SLOTS:
    void refreshAll();
    // A tap on a notification for a new episode opened the app or brought it to the front.
    void onInvoked(const bb::system::InvokeRequest &request);

Q_SIGNALS:
    void notificationOpened();
    void showsChanged();
    void resultsChanged();
    void statusChanged();
    void downloadChanged();
    void episodesChanged();
    void filesChanged();              // a file was added or removed
    void showReady(const QString &feed);
    void settingsChanged();
    void logLine(const QString &text);
    void startJob(const QVariantMap &job);
    void startDownload(const QVariantMap &job);

private Q_SLOTS:
    void start();
    void checkTime();
    void checkNetwork();
    void onProgress(int doneKb, int totalKb);
    void onDone(const QVariantMap &job, const QVariantMap &result);

private:
    struct Show {
        QString feed, title, folder, etag, modified;
        uint seen;            // date of the newest episode the user has seen listed
        QVariantList episodes;
        QStringList handled;  // files that were downloaded once: not again by themselves
        bool oldestFirst;     // order on the show page
        Show() : seen(0), oldestFirst(false) {}
    };

    int indexOf(const QString &feed) const;
    const Show *find(const QString &feed) const; // also the previewed show, 0 if unknown
    QString freeFolder(const QString &title) const;
    bool isDownloading(const QString &path) const; // running or waiting
    void queueDownload(const Show &show, const QVariantMap &episode);
    void autoDownload(int index);
    void markHandled(const QString &path);
    bool makeRoom(qint64 bytes);
    void saveQueue() const;
    QString episodePath(const Show &show, const QVariantMap &episode) const;
    QString downloadingPath() const;
    void addJob(const QVariantMap &job);
    void next();
    void setStatus(const QString &text);
    void showSearchResults(const QByteArray &json);
    void load();
    void saveList() const;
    void saveEpisodes(const Show &show) const;
    static QString episodesFile(const QString &feed);

    // Searches and feeds do not have to wait for a long download: each has its own thread.
    QThread m_thread, m_downloadThread;
    NetWorker *m_worker, *m_downloader;
    QList<Show> m_shows;
    QString m_wanted; // feed of the show tapped last
    Show m_preview; // looked at, not subscribed; feed is "" if there is none
    QVariantList m_results;
    QList<QVariantMap> m_queue, m_downloads; // waiting
    QVariantMap m_active, m_download;        // running, empty if none
    QString m_status;
    int m_doneKb, m_totalKb;
    QTimer m_networkTimer, m_checkTimer;
    bool m_waiting;     // for Wi-Fi
    bool m_pausing;     // the running download is being stopped to wait for Wi-Fi
    bool m_roomChecked; // for the running download
    bool m_noRoom;      // the running download is being stopped because of the limit
};

#endif
