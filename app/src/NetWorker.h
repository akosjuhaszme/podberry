// SPDX-License-Identifier: MIT
// Runs one network job at a time in its own thread.
#ifndef NETWORKER_H
#define NETWORKER_H

#include <QObject>
#include <QString>
#include <QVariantMap>

class NetWorker : public QObject
{
    Q_OBJECT
public:
    NetWorker() : m_stop(false) {}
    // Called from the main thread; the current job ends with result["stopped"].
    void requestStop() { m_stop = true; }
    bool stopRequested() const { return m_stop; }
    void report(int doneKb, int totalKb) { Q_EMIT progress(doneKb, totalKb); }

public Q_SLOTS:
    // job: kind "search" (url), "feed" (url, etag, modified) or "audio" (url, path).
    // result: error, stopped; body for search; notModified or title, author,
    // episodes, etag, modified for feed.
    void run(const QVariantMap &job);

Q_SIGNALS:
    void progress(int doneKb, int totalKb); // totalKb 0 = unknown
    void done(const QVariantMap &job, const QVariantMap &result);

private:
    void fetchText(const QVariantMap &job, QVariantMap *result);
    void fetchAudio(const QVariantMap &job, QVariantMap *result);

    volatile bool m_stop;
};

#endif
