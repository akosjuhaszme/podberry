// SPDX-License-Identifier: MIT
#include "Shuffle.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main()
{
    const QStringList all = QStringList() << "a" << "b" << "c" << "d";
    Shuffle s;
    QStringList seen("b");
    QString now = "b";
    for (int i = 0; i < 3; ++i) {
        now = s.next(all, now, 32767 - i * 5);
        CHECK(all.contains(now) && !seen.contains(now));
        seen << now;
    }
    CHECK(s.previous(seen.at(3)) == seen.at(2));
    CHECK(s.next(all, seen.at(2), 0) == seen.at(3)); // forward again to the same file
    CHECK(s.next(all, now, 0).isEmpty());            // everything was played once
    CHECK(!s.next(all, now, 0).isEmpty());           // a new round
    s.reset();
    CHECK(s.previous("a").isEmpty());
    CHECK(s.next(QStringList("a"), "a", 7).isEmpty());
    CHECK(s.next(QStringList(), "a", 7).isEmpty());
    if (!failures)
        printf("all tests passed\n");
    return failures ? 1 : 0;
}
