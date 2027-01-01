// SPDX-License-Identifier: MIT
#include "Opml.h"

#include <QVariantMap>
#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main()
{
    // Empty list
    QByteArray empty = writeOpml(QVariantList());
    CHECK(empty.contains("<body/>") || empty.contains("<body></body>"));
    CHECK(empty.startsWith("<?xml"));

    // Normal list with escaping and UTF-8
    QVariantList list;
    QVariantMap show1;
    show1["title"] = "A & B";
    show1["feed"] = "https://a.example/feed?x=1&y=2";
    list << show1;

    QVariantMap show2;
    show2["title"] = QString::fromUtf8("Gr\xc3\xbcn");
    show2["feed"] = "https://b.example/rss";
    list << show2;

    // Empty title fallback
    QVariantMap show3;
    show3["feed"] = "https://c.example/feed";
    list << show3;

    // Empty feed (should be skipped)
    QVariantMap show4;
    show4["title"] = "Skip me";
    list << show4;

    QByteArray result = writeOpml(list);

    // Check escaping
    CHECK(result.contains("text=\"A &amp; B\""));
    CHECK(result.contains("xmlUrl=\"https://a.example/feed?x=1&amp;y=2\""));

    // Check UTF-8
    CHECK(result.contains("title=\"Gr\xc3\xbcn\""));

    // Check fallback
    CHECK(result.contains("text=\"https://c.example/feed\""));

    // Check skip
    CHECK(!result.contains("Skip me"));

    // Check structure
    CHECK(result.contains("<opml version=\"2.0\">"));
    CHECK(result.contains("<head><title>PodBerry subscriptions</title></head>"));

    // Test readOpml
    QVariantList readBack = readOpml(result);
    CHECK(readBack.size() == 3);
    CHECK(readBack.at(0).toMap().value("title").toString() == "A & B");
    CHECK(readBack.at(0).toMap().value("feed").toString() == "https://a.example/feed?x=1&y=2");
    CHECK(readBack.at(1).toMap().value("title").toString() == QString::fromUtf8("Gr\xc3\xbcn"));
    CHECK(readBack.at(2).toMap().value("title").toString() == "https://c.example/feed");

    // Groups and duplicates
    QByteArray nested =
        "<opml version=\"2.0\"><body>"
        "  <outline title=\"Group\">"
        "    <outline title=\"Inner\" xmlUrl=\"https://inner.example/rss\"/>"
        "  </outline>"
        "  <outline text=\"Duplicate\" xmlUrl=\"https://inner.example/rss\"/>"
        "  <outline title=\"FTP\" xmlUrl=\"ftp://x.example/a\"/>"
        "</body></opml>";
    QVariantList nestedList = readOpml(nested);
    CHECK(nestedList.size() == 1);
    CHECK(nestedList.at(0).toMap().value("title").toString() == "Inner");

    // Invalid XML
    CHECK(readOpml("not xml").isEmpty());

    // Truncated XML
    QByteArray truncated =
        "<opml><body>"
        "  <outline title=\"First\" xmlUrl=\"https://first.example/rss\"/>"
        "  <outline title=\"Sec";
    QVariantList truncatedList = readOpml(truncated);
    CHECK(truncatedList.size() == 1);
    CHECK(truncatedList.at(0).toMap().value("title").toString() == "First");

    printf(failures ? "opml: %d failed\n" : "opml: ok\n", failures);
    return failures ? 1 : 0;
}
