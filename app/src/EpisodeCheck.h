// SPDX-License-Identifier: MIT
#ifndef EPISODECHECK_H
#define EPISODECHECK_H

#include <QString>
#include <QThread>

// Looks through the feeds of all subscriptions once, in its own thread. Only reads the app's own
// settings; what was already reported is kept in a second file (see BackgroundState.h), which the app
// only reads.
class EpisodeCheck : public QThread
{
    Q_OBJECT
public:
    explicit EpisodeCheck(QObject *parent = 0) : QThread(parent), m_cancel(false), m_failed(false) {}
    void begin() { m_cancel = false; m_failed = false; m_summary.clear(); start(); }
    void cancel() { m_cancel = true; }
    bool cancelled() const { return m_cancel; }
    // After the end:
    bool failed() const { return m_failed; } // at least one feed was not reached
    QString summary() const { return m_summary; }

Q_SIGNALS:
    void found(const QString &show, const QString &text);

protected:
    void run();

private:
    volatile bool m_cancel;
    bool m_failed;
    QString m_summary;
};

#endif
