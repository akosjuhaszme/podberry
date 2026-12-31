// SPDX-License-Identifier: MIT
// What to download, delete and import, and under which name. Needs only QtCore,
// so it can be tested on a computer.
#ifndef DOWNLOADRULES_H
#define DOWNLOADRULES_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>

struct StoredFile {
    QString path;
    qint64 size;
    uint date;
};

// Which of the finished episodes to delete, oldest first, so that need more bytes fit
// under limit when used bytes are taken. Sets *ok to false, and deletes nothing, if
// that is not enough. limit 0 = no limit.
QStringList filesToDelete(QList<StoredFile> finished, qint64 used, qint64 need, qint64 limit, bool *ok);

// File names of the newest count episodes that still have to be downloaded. handled: names
// that were downloaded before, so that a deleted episode does not come back.
QStringList episodesToDownload(const QVariantList &episodes, int count, const QStringList &handled, uint now);

// Folder for files that were shared together: "" when every file is a whole book.
QString importFolder(const QStringList &paths);

// Deletes what a download or an import left behind when the app was closed by force.
void removeUnfinished(const QString &dir);

#endif
