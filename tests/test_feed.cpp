// SPDX-License-Identifier: MIT
// Needs QtCore (Qt 5 on the build computer, Qt 4.8 on the phone).
#include "Feed.h"

#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main()
{
    const QByteArray xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<rss version=\"2.0\" xmlns:itunes=\"http://www.itunes.com/dtds/podcast-1.0.dtd\"><channel>"
        "<title>M\xc3\xbasor &amp;amp; t\xc3\xa1rsai</title><itunes:author>Some&nbsp;One</itunes:author>"
        "<image><title>Not this</title></image>"
        "<item><title><![CDATA[Old: part 1/2]]></title><itunes:title>Not this</itunes:title>"
        "<pubDate>Wed, 23 Dec 2026 04:00:00 GMT</pubDate><itunes:duration>3661</itunes:duration>"
        "<enclosure url=\"https://a.example/x.php?id=1&amp;b=2\" type=\"audio/x-m4a\" length=\"5\"/></item>"
        "<item><title>New</title><pubDate>Thu, 24 Dec 2026 04:00:00 GMT</pubDate>"
        "<itunes:duration>01:02:03</itunes:duration>"
        "<enclosure url=\"http://a.example/new.MP3?x=/y.ogg\" type=\"audio/mpeg\"></enclosure></item>"
        "<item><title>No sound</title></item>"
        "<item><title>Film</title><enclosure url=\"http://a.example/f.mp4\" type=\"video/mp4\"/></item>"
        "</channel></rss>";
    Feed f = parseFeed(xml);
    CHECK(f.error.isEmpty());
    CHECK(f.title == QString::fromUtf8("M\xc3\xbasor & t\xc3\xa1rsai"));
    CHECK(f.complete);
    CHECK(f.author == "Some One");
    CHECK(f.episodes.size() == 2);
    const QVariantMap a = f.episodes.value(0).toMap(), b = f.episodes.value(1).toMap();
    CHECK(a.value("title") == "New");
    CHECK(a.value("duration") == "01:02:03");
    CHECK(episodeFileName(a) == "2026-12-24 New.mp3");
    CHECK(b.value("url") == "https://a.example/x.php?id=1&b=2");
    CHECK(b.value("duration") == "1:01:01");
    CHECK(b.value("size").toLongLong() == 5 && a.value("size").toLongLong() == 0);
    CHECK(episodeFileName(b) == "2026-12-23 Old part 1 2.m4a");

    // Broken after the first episode: keep what was readable.
    f = parseFeed(xml.left(xml.indexOf("<item><title>New")) + "<item><title>x</oops>");
    CHECK(f.error.isEmpty() && f.episodes.size() == 1);
    CHECK(!f.complete);

    // Several episodes with one title on one day: every one gets a file of its own.
    QByteArray news = "<rss><channel><title>News</title>";
    static const char *const hours[] = { "18", "12", "12", "06" };
    for (int i = 0; i < 4; ++i)
        news += QByteArray("<item><title>News</title><pubDate>Thu, 24 Dec 2026 ") + hours[i]
                + ":00:00 GMT</pubDate><enclosure url=\"http://a.example/" + char('a' + i) + ".mp3\"/></item>";
    f = parseFeed(news + "</channel></rss>");
    CHECK(f.complete && f.episodes.size() == 4);
    CHECK(f.episodes.value(0).toMap().value("file") == "2026-12-24 News 1800.mp3");
    CHECK(f.episodes.value(1).toMap().value("file") == "2026-12-24 News 1200 2.mp3");
    CHECK(f.episodes.value(2).toMap().value("file") == "2026-12-24 News 1200.mp3");
    CHECK(f.episodes.value(3).toMap().value("file") == "2026-12-24 News.mp3");

    CHECK(!parseFeed("<html><body>Hi</body></html>").error.isEmpty());
    CHECK(!parseFeed("").error.isEmpty());

    CHECK(safeName("..") == "Podcast");
    CHECK(safeName("../../etc") == "etc");
    CHECK(safeName(" a:b?  c. ") == "a b c");
    CHECK(safeName(QString(500, QChar(0xe1))).toUtf8().size() == 120);

    if (!failures)
        printf("all tests passed\n");
    return failures ? 1 : 0;
}
