// SPDX-License-Identifier: MIT
// Copies audiobooks from the phone's Share menu into PodBerry's own folder.
#ifndef IMPORTER_H
#define IMPORTER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>

namespace bb { namespace system { class InvokeRequest; } }

class CopyThread : public QThread
{
    Q_OBJECT
public:
    explicit CopyThread(QObject *parent) : QThread(parent), copied(0), present(0), m_stop(false) {}
    void requestStop() { m_stop = true; }

    QStringList sources;
    QString folder; // where to
    // After the end:
    int copied, present; // present: was there already
    QString error;

Q_SIGNALS:
    void progress(int percent);

protected:
    void run();

private:
    bool copy(const QString &from, qint64 *done, qint64 total);
    volatile bool m_stop;
};

class Importer : public QObject
{
    Q_OBJECT
    // "" when nothing is being imported.
    Q_PROPERTY(QString text READ text NOTIFY textChanged)
public:
    explicit Importer(QObject *parent = 0);
    ~Importer();
    QString text() const { return m_text; }

public Q_SLOTS:
    void onInvoked(const bb::system::InvokeRequest &request);

Q_SIGNALS:
    void textChanged();
    void imported();
    void logLine(const QString &text);

private Q_SLOTS:
    void onProgress(int percent);
    void onFinished();

private:
    void next();
    void setText(const QString &text);
    void say(const QString &text);

    CopyThread *m_thread;
    QList<QStringList> m_queue; // files shared while others are copied
    QString m_text;
};

#endif
