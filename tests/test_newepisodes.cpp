// SPDX-License-Identifier: MIT
#include "NewEpisodes.h"

#include <QVariantMap>
#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static QVariantMap episode(const char *title, uint date)
{
    QVariantMap m;
    m["title"] = QString(title);
    m["date"] = date;
    return m;
}

int main()
{
    const uint now = 100000;
    QVariantList list;
    list << episode("c", 90000) << episode("b", 80000) << episode("a", 70000);

    NewEpisodes r = findNewEpisodes(list, 0, 0, now); // the first check reports nothing
    CHECK(r.count == 0 && r.known == 90000);
    r = findNewEpisodes(list, 90000, 0, now); // nothing changed
    CHECK(r.count == 0 && r.known == 90000);
    r = findNewEpisodes(list, 70000, 0, now);
    CHECK(r.count == 2 && r.newest == "c" && r.known == 90000);
    r = findNewEpisodes(list, 70000, 80000, now); // one was already seen in the app
    CHECK(r.count == 1 && r.newest == "c");
    r = findNewEpisodes(list, 70000, 90000, now);
    CHECK(r.count == 0 && r.known == 90000);

    // Dated in the future: news only when the time has come, and then once.
    list.prepend(episode("d", 200000));
    r = findNewEpisodes(list, 90000, 0, now);
    CHECK(r.count == 0 && r.known == 90000);
    r = findNewEpisodes(list, 90000, 0, 200000);
    CHECK(r.count == 1 && r.newest == "d" && r.known == 200000);

    // The newest episode was taken back: the older ones are not news again.
    r = findNewEpisodes(list.mid(2), 90000, 0, now);
    CHECK(r.count == 0 && r.known == 90000);

    // A show without episodes at the first check: its first one is news.
    r = findNewEpisodes(QVariantList(), 0, 0, now);
    CHECK(r.count == 0 && r.known > 0);
    r = findNewEpisodes(list.mid(3), r.known, 0, now);
    CHECK(r.count == 1 && r.newest == "a");

    // Without a date there is no way to tell.
    r = findNewEpisodes(QVariantList() << episode("x", 0), 90000, 0, now);
    CHECK(r.count == 0 && r.known == 90000);

    printf(failures ? "newepisodes: %d failed\n" : "newepisodes: ok\n", failures);
    return failures ? 1 : 0;
}
