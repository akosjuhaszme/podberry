// SPDX-License-Identifier: MIT
#include "DownloadRules.h"
#include "Feed.h"
#include "PlayUtil.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QVariantMap>

namespace {

bool olderFirst(const StoredFile &a, const StoredFile &b) { return a.date < b.date; }

} // namespace

QStringList filesToDelete(QList<StoredFile> finished, qint64 used, qint64 need, qint64 limit, bool *ok)
{
    QStringList out;
    *ok = true;
    if (limit <= 0)
        return out;
    qStableSort(finished.begin(), finished.end(), olderFirst);
    qint64 excess = used + need - limit;
    for (int i = 0; i < finished.size() && excess > 0; ++i) {
        out << finished.at(i).path;
        excess -= finished.at(i).size;
    }
    if (excess > 0) {
        *ok = false;
        out.clear();
    }
    return out;
}

QStringList episodesToDownload(const QVariantList &episodes, int count, const QStringList &handled, uint now)
{
    QStringList out;
    for (int i = 0; i < episodes.size() && count > 0; ++i) {
        const QVariantMap e = episodes.at(i).toMap();
        if (e.value("date").toUInt() > now) // announced, not published yet
            continue;
        --count;
        const QString name = e.contains("file") ? e.value("file").toString() : episodeFileName(e);
        if (!handled.contains(name))
            out << name;
    }
    return out;
}

QString importFolder(const QStringList &paths)
{
    bool allBooks = true; // .m4b holds a whole book
    QString parent, prefix;
    for (int i = 0; i < paths.size(); ++i) {
        const QFileInfo info(paths.at(i));
        const QString name = info.completeBaseName();
        if (info.suffix().toLower() != "m4b")
            allBooks = false;
        if (i == 0) {
            parent = info.dir().dirName();
            prefix = name;
            continue;
        }
        if (parent != info.dir().dirName())
            parent.clear();
        while (!name.startsWith(prefix))
            prefix.chop(1);
    }
    if (paths.size() < 2 || allBooks)
        return QString();
    // A folder made for the book has its name; these collect all kinds of files.
    static const char *const general[] = { "", "downloads", "documents", "misc", "music", "shared", "sdcard",
                                           "audiobooks", "books", "podcasts", "podberry", "bluetooth", "tmp", "data" };
    bool known = false;
    for (size_t i = 0; i < sizeof general / sizeof general[0]; ++i)
        known = known || parent.toLower() == general[i];
    if (!known)
        return safeName(parent);
    // "My book - 01", "My book - 02": what the names have in common, without the number.
    while (!prefix.isEmpty() && !prefix.at(prefix.size() - 1).isLetter())
        prefix.chop(1);
    return prefix.size() < 3 ? QString("Audiobook") : safeName(prefix);
}

void removeUnfinished(const QString &dir)
{
    QDirIterator it(dir, QStringList("*.part"), QDir::Files, QDirIterator::Subdirectories);
    QStringList found;
    while (it.hasNext()) {
        const QString path = it.next();
        if (isAudioFile(path.left(path.size() - 5).toUtf8().constData()))
            found << path;
    }
    for (int i = 0; i < found.size(); ++i)
        QFile::remove(found.at(i));
}
