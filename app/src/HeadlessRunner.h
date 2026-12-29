// SPDX-License-Identifier: MIT
#ifndef HEADLESSRUNNER_H
#define HEADLESSRUNNER_H

#include "EpisodeCheck.h"

#include <QDateTime>
#include <QObject>
#include <QSettings>

namespace bb { namespace system { class InvokeRequest; } }
class QTimer;

// Looks for new episodes once without any window, notifies them, then quits.
// Same structure as in WeatherBerry (akosjuhaszme/weatherberry).
class HeadlessRunner : public QObject
{
    Q_OBJECT
public:
    explicit HeadlessRunner(QObject *parent = 0);

private Q_SLOTS:
    void onInvoked(const bb::system::InvokeRequest &request);
    void run();
    void check();
    void onFinished();
    void onTick();
    void notify(const QString &title, const QString &body);

private:
    bool notePause();

    bool m_started;
    QSettings m_state;
    EpisodeCheck m_check;
    QDateTime m_lastTick;
    int m_ran;      // seconds of running time, pauses not counted
    int m_pauses;
    bool m_restart; // check again when the current check has stopped
};

#endif
