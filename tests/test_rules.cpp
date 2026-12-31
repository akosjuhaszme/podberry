// SPDX-License-Identifier: MIT
#include "DownloadRules.h"

#include <QVariantMap>
#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static StoredFile stored(const char *path, qint64 size, uint date)
{
    StoredFile f;
    f.path = path;
    f.size = size;
    f.date = date;
    return f;
}

static QVariantMap episode(const char *file, uint date)
{
    QVariantMap e;
    e["file"] = QString(file);
    e["date"] = date;
    return e;
}

int main()
{
    QList<StoredFile> done;
    done << stored("new", 50, 3) << stored("old", 40, 1) << stored("middle", 30, 2);
    bool ok = false;
    CHECK(filesToDelete(done, 500, 100, 0, &ok).isEmpty() && ok);     // no limit
    CHECK(filesToDelete(done, 500, 100, 600, &ok).isEmpty() && ok);   // fits exactly
    CHECK(filesToDelete(done, 500, 101, 600, &ok) == QStringList("old") && ok);
    CHECK(filesToDelete(done, 500, 150, 600, &ok) == (QStringList() << "old" << "middle") && ok);
    CHECK(filesToDelete(done, 500, 221, 600, &ok).isEmpty() && !ok);  // not enough: keep all
    const qint64 gb = 1024LL * 1024 * 1024;
    CHECK(filesToDelete(done, 7 * gb, gb, 8 * gb, &ok).isEmpty() && ok);

    QVariantList list;
    list << episode("future", 200) << episode("c", 90) << episode("b", 80) << episode("a", 70);
    CHECK(episodesToDownload(list, 0, QStringList(), 100).isEmpty());
    CHECK(episodesToDownload(list, 2, QStringList(), 100) == (QStringList() << "c" << "b"));
    CHECK(episodesToDownload(list, 2, QStringList("c"), 100) == QStringList("b")); // "a" does not move up
    CHECK(episodesToDownload(list, 9, QStringList(), 100).size() == 3);

    CHECK(importFolder(QStringList("/s/downloads/Book.mp3")) == "");
    CHECK(importFolder(QStringList() << "/s/downloads/A.m4b" << "/s/downloads/B.M4B") == "");
    CHECK(importFolder(QStringList() << "/s/x/My Book/01.mp3" << "/s/x/My Book/02.mp3") == "My Book");
    CHECK(importFolder(QStringList() << "/s/downloads/My Book - 01.mp3" << "/s/downloads/My Book - 02.mp3") == "My Book");
    CHECK(importFolder(QStringList() << "/s/downloads/01.mp3" << "/s/downloads/02.mp3") == "Audiobook");
    CHECK(importFolder(QStringList() << "/s/a/Tale 1.mp3" << "/s/b/Tale 2.mp3") == "Tale");
    CHECK(importFolder(QStringList() << "/s/../x.mp3" << "/s/../y.mp3") == "Audiobook"
          || !importFolder(QStringList() << "/s/../x.mp3" << "/s/../y.mp3").contains('.'));

    if (!failures)
        printf("all tests passed\n");
    return failures ? 1 : 0;
}
