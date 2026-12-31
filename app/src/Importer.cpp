// SPDX-License-Identifier: MIT
#include "Importer.h"
#include "DownloadRules.h"
#include "PlayUtil.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <bb/data/JsonDataAccess>
#include <bb/system/InvokeRequest>
#include <bb/system/SystemToast>

namespace {

const char kAudiobookDir[] = "/accounts/1000/shared/documents/PodBerry/Audiobooks";

bool isAudio(const QString &path)
{
    return isAudioFile(QFileInfo(path).fileName().toUtf8().constData());
}

bool isCover(const QString &path)
{
    const QFileInfo info(path);
    const QString base = info.completeBaseName().toLower(), type = info.suffix().toLower();
    return (base == "cover" || base == "folder") && (type == "jpg" || type == "jpeg" || type == "png");
}

} // namespace

void CopyThread::run()
{
    qint64 total = 0, done = 0;
    for (int i = 0; i < sources.size(); ++i)
        total += QFileInfo(sources.at(i)).size();
    QDir().mkpath(folder);
    for (int i = 0; i < sources.size() && !m_stop; ++i)
        if (!copy(sources.at(i), &done, total))
            return;
}

bool CopyThread::copy(const QString &from, qint64 *done, qint64 total)
{
    const QFileInfo info(from);
    QString to = folder + "/" + info.fileName();
    for (int n = 2; QFile::exists(to); ++n) {
        if (QFileInfo(to).size() == info.size()) {
            ++present;
            *done += info.size();
            return true;
        }
        to = folder + "/" + info.completeBaseName() + " " + QString::number(n) + "." + info.suffix();
    }
    const QString part = to + ".part"; // not listed as audio while incomplete
    QFile in(from), out(part);
    if (!in.open(QIODevice::ReadOnly)) {
        error = tr("%1 cannot be read.").arg(info.fileName());
        return false;
    }
    bool ok = out.open(QIODevice::WriteOnly | QIODevice::Truncate);
    int shown = -1;
    while (ok && !m_stop) {
        const QByteArray block = in.read(512 * 1024);
        if (block.isEmpty())
            break;
        ok = out.write(block) == block.size();
        *done += block.size();
        const int percent = total > 0 ? int(*done * 100 / total) : 0;
        if (percent != shown) {
            shown = percent;
            Q_EMIT progress(percent);
        }
    }
    ok = ok && out.flush() && (m_stop || out.size() == info.size());
    out.close();
    if (!m_stop && ok && QFile::rename(part, to)) {
        ++copied;
        return true;
    }
    QFile::remove(part);
    if (!m_stop)
        error = tr("%1 could not be copied. Is the storage full?").arg(info.fileName());
    return false;
}

Importer::Importer(QObject *parent) : QObject(parent), m_thread(0)
{
    removeUnfinished(kAudiobookDir);
}

Importer::~Importer()
{
    if (m_thread) {
        m_thread->requestStop();
        m_thread->wait(5000);
    }
}

void Importer::onInvoked(const bb::system::InvokeRequest &request)
{
    if (request.action() != "bb.action.SHARE")
        return;
    QStringList paths;
    if (request.mimeType().startsWith("filelist/")) {
        // Several files: a JSON list, each item with its uri.
        bb::data::JsonDataAccess json;
        const QVariantList list = json.loadFromBuffer(request.data()).toList();
        for (int i = 0; i < list.size(); ++i) {
            const QVariant &item = list.at(i);
            const QString uri = item.type() == QVariant::Map ? item.toMap().value("uri").toString() : item.toString();
            paths << (uri.startsWith("file://") ? QUrl::fromPercentEncoding(uri.mid(7).toUtf8()) : uri);
        }
    } else {
        paths << request.uri().toLocalFile();
    }
    QStringList files, covers;
    for (int i = 0; i < paths.size(); ++i) {
        if (paths.at(i).isEmpty() || !QFileInfo(paths.at(i)).isFile())
            continue;
        if (isAudio(paths.at(i)))
            files << paths.at(i);
        else if (isCover(paths.at(i)))
            covers << paths.at(i);
    }
    Q_EMIT logLine(QString("import: %1, %2 of %3 files are audio").arg(request.mimeType()).arg(files.size()).arg(paths.size()));
    if (files.isEmpty()) {
        say(tr("PodBerry can only import audio files."));
        return;
    }
    if (files.size() > 1) // one picture among several whole books would belong to none of them
        files << (importFolder(files).isEmpty() ? QStringList() : covers);
    m_queue << files;
    next();
}

void Importer::next()
{
    if (m_thread || m_queue.isEmpty())
        return;
    m_thread = new CopyThread(this);
    m_thread->sources = m_queue.takeFirst();
    QStringList audio;
    for (int i = 0; i < m_thread->sources.size(); ++i)
        if (isAudio(m_thread->sources.at(i)))
            audio << m_thread->sources.at(i);
    const QString name = importFolder(audio);
    m_thread->folder = QString(kAudiobookDir) + (name.isEmpty() ? QString() : "/" + name);
    connect(m_thread, SIGNAL(progress(int)), SLOT(onProgress(int)));
    connect(m_thread, SIGNAL(finished()), SLOT(onFinished()));
    setText(tr("Importing..."));
    m_thread->start(QThread::LowPriority); // a playing book must not stutter
}

void Importer::onProgress(int percent)
{
    setText(tr("Importing: %1%").arg(percent));
}

void Importer::onFinished()
{
    CopyThread *t = m_thread;
    m_thread = 0;
    t->deleteLater();
    setText(QString());
    Q_EMIT logLine(QString("import: %1 copied, %2 already there%3").arg(t->copied).arg(t->present)
                       .arg(t->error.isEmpty() ? "" : ", failed"));
    if (t->copied + t->present > 0)
        Q_EMIT imported();
    if (!t->error.isEmpty())
        say(t->error);
    else if (t->copied > 0)
        say(tr("Added to Audiobooks. The original file is still in its place."));
    else
        say(tr("Already in Audiobooks."));
    next();
}

void Importer::setText(const QString &text)
{
    if (m_text == text)
        return;
    m_text = text;
    Q_EMIT textChanged();
}

void Importer::say(const QString &text)
{
    bb::system::SystemToast *toast = new bb::system::SystemToast(this);
    toast->setBody(text);
    connect(toast, SIGNAL(finished(bb::system::SystemUiResult::Type)), toast, SLOT(deleteLater()));
    toast->show();
}
