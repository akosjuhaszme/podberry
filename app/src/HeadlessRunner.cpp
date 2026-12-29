// SPDX-License-Identifier: MIT
#include "HeadlessRunner.h"
#include "BackgroundState.h"
#include "MemoryLimit.h"

#include <QCoreApplication>
#include <QTimer>
#include <bb/platform/Notification>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <unistd.h>

using namespace bb::system;

static const int kTick = 2;     // seconds
static const int kLimit = 90;   // seconds of running time: a connection that hangs must not keep the phone busy
static const int kPause = 30;   // a longer gap between two ticks: the phone had stopped this program
static const int kMaxPauses = 5;

// While the phone sleeps it may stop this program in the middle of a check until the
// next start of the timer, which then only wakes this process. A wall-clock limit would
// then end it at once and both checks would be lost, so only running time is counted,
// and a check that was paused is done again with fresh connections.
HeadlessRunner::HeadlessRunner(QObject *parent)
    : QObject(parent), m_started(false), m_state(kStateOrg, kStateName), m_lastTick(QDateTime::currentDateTime())
    , m_ran(0), m_pauses(0), m_restart(false)
{
    // Queued: the check emits it from its own thread.
    connect(&m_check, SIGNAL(found(QString, QString)), this, SLOT(notify(QString, QString)), Qt::QueuedConnection);
    connect(&m_check, SIGNAL(finished()), this, SLOT(onFinished()), Qt::QueuedConnection);
    InvokeManager *invoke = new InvokeManager(this);
    connect(invoke, SIGNAL(invoked(const bb::system::InvokeRequest &)),
            this, SLOT(onInvoked(const bb::system::InvokeRequest &)));
    QTimer::singleShot(3000, this, SLOT(run())); // in case the request does not arrive
    QTimer *tick = new QTimer(this);
    connect(tick, SIGNAL(timeout()), this, SLOT(onTick()));
    tick->start(kTick * 1000);
}

void HeadlessRunner::onInvoked(const InvokeRequest &request)
{
    if (request.data() == "test") // the button on the Settings page
        notify(tr("PodBerry test"), tr("Notifications for new episodes work."));
    run();
}

void HeadlessRunner::run()
{
    if (m_started)
        return;
    m_started = true;
    check();
}

void HeadlessRunner::check()
{
    m_state.setValue("memory", memoryLimitText()); // the app writes it in its log
    m_state.setValue("lastWake", QDateTime::currentDateTime().toString(Qt::ISODate));
    m_state.setValue("lastResult", tr("not finished"));
    m_state.sync();
    m_check.begin();
}

// True if the phone had stopped this program since the last look.
bool HeadlessRunner::notePause()
{
    const QDateTime now = QDateTime::currentDateTime();
    const int gap = m_lastTick.secsTo(now);
    m_lastTick = now;
    if ((gap <= kPause && gap >= 0) || m_pauses >= kMaxPauses)
        return false;
    ++m_pauses;
    m_ran = 0; // the fresh check gets the whole time again
    m_restart = m_started;
    return true;
}

void HeadlessRunner::onTick()
{
    if (notePause()) {
        m_check.cancel(); // its connections are most likely dead
        return;
    }
    m_ran += kTick;
    if (m_ran < kLimit)
        return;
    // Looking up a server name cannot be interrupted, so leave without waiting for it.
    // The shows that are left come first in the next check.
    m_state.setValue("lastResult", tr("stopped after %1 s").arg(kLimit));
    m_state.sync();
    _exit(1);
}

void HeadlessRunner::onFinished()
{
    notePause();
    const bool again = m_restart && m_check.failed();
    m_restart = false;
    if (again) {
        QTimer::singleShot(3000, this, SLOT(check())); // the phone may still be connecting
        return;
    }
    m_state.setValue("lastResult", m_pauses > 0 ? tr("%1 (the phone had paused the check)").arg(m_check.summary())
                                                : m_check.summary());
    m_state.sync();
    QTimer::singleShot(500, QCoreApplication::instance(), SLOT(quit()));
}

void HeadlessRunner::notify(const QString &title, const QString &body)
{
    // Given to the notification instead of invoking it here: the system is said to refuse
    // invocations by a background program.
    InvokeRequest open;
    open.setTarget("com.github.akosjuhaszme.podberry.ui"); // see bar-descriptor.xml
    open.setAction("bb.action.OPEN");
    open.setMimeType("application/vnd.podberry.open");
    bb::platform::Notification *n = new bb::platform::Notification(this);
    n->setTitle(title);
    n->setBody(body);
    n->setInvokeRequest(open); // a tap in the Hub opens the app
    n->notify();
}
