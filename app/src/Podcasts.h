// SPDX-License-Identifier: MIT
// Podcast search, subscriptions and episode downloads.
#ifndef PODCASTS_H
#define PODCASTS_H

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>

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
    Q_PROPERTY(QString downloadText READ downloadText NOTIFY downloadChanged)

public:
    explicit Podcasts(QObject *parent = 0);
    ~Podcasts();

    QVariantList shows() const;
    QVariantList results() const { return m_results; }
    bool busy() const;
    QString status() const { return m_status; }
    bool downloading() const { return !downloadingPath().isEmpty(); }
    QString downloadText() const;

    // A name to search for, or the http(s) address of a feed to subscribe to.
    Q_INVOKABLE void search(const QString &text);
    Q_INVOKABLE void subscribe(const QString &feed, const QString &title);
    Q_INVOKABLE void unsubscribe(const QString &feed); // keeps the downloaded files
    Q_INVOKABLE bool subscribed(const QString &feed) const;
    Q_INVOKABLE void refresh(const QString &feed);
    Q_INVOKABLE void markSeen(const QString &feed);
    // { title, description, path, state }; state: "" (on the server), "waiting" or "downloaded".
    Q_INVOKABLE QVariantList episodes(const QString &feed) const;
    Q_INVOKABLE void download(const QString &feed, const QString &path);
    Q_INVOKABLE void cancelDownload(const QString &path);
    Q_INVOKABLE void cancelAllDownloads();
    Q_INVOKABLE void removeDownload(const QString &path);

public Q_SLOTS:
    void refreshAll();
    // A tap on a notification for a new episode opened the app or brought it to the front.
    void onNotificationOpened();

Q_SIGNALS:
    void notificationOpened();
    void showsChanged();
    void resultsChanged();
    void statusChanged();
    void downloadChanged();
    void episodesChanged();
    void filesChanged();              // a file was added or removed
    void showAdded(const QString &feed);
    void logLine(const QString &text);
    void startJob(const QVariantMap &job);
    void startDownload(const QVariantMap &job);

private Q_SLOTS:
    void onProgress(int doneKb, int totalKb);
    void onDone(const QVariantMap &job, const QVariantMap &result);

private:
    struct Show {
        QString feed, title, folder, etag, modified;
        uint seen;            // date of the newest episode the user has seen listed
        QVariantList episodes;
        Show() : seen(0) {}
    };

    int indexOf(const QString &feed) const;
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
    QVariantList m_results;
    QList<QVariantMap> m_queue, m_downloads; // waiting
    QVariantMap m_active, m_download;        // running, empty if none
    QString m_status;
    int m_doneKb, m_totalKb;
};

#endif
