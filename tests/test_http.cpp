// SPDX-License-Identifier: MIT
#include "HttpUtil.h"

#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static std::string dechunk(const std::string &in, size_t step, bool *ok, bool *done)
{
    ChunkDecoder d;
    std::string out;
    *ok = true;
    for (size_t i = 0; i < in.size() && *ok; i += step)
        *ok = d.feed(in.data() + i, in.size() - i < step ? in.size() - i : step, &out);
    *done = d.finished();
    return out;
}

int main()
{
    Url u;
    CHECK(parseUrl("https://Example.com/a b.mp3?x=1#frag", &u));
    CHECK(u.tls && u.host == "example.com" && u.port == "443" && u.path == "/a%20b.mp3?x=1");
    CHECK(u.hostHeader() == "example.com");
    CHECK(parseUrl("http://example.com:8080", &u));
    CHECK(!u.tls && u.path == "/" && u.hostHeader() == "example.com:8080");
    CHECK(parseUrl("http://example.com?x=1", &u) && u.path == "/?x=1");
    CHECK(parseUrl(" https://example.com/\xc3\xa1\n", &u) && u.path == "/%C3%A1");
    CHECK(parseUrl("https://example.com/a%20b", &u) && u.path == "/a%20b");
    CHECK(!parseUrl("ftp://example.com/", &u));
    CHECK(!parseUrl("example.com", &u));
    CHECK(!parseUrl("https://user@example.com/", &u));
    CHECK(!parseUrl("https:///x", &u));
    CHECK(!parseUrl("https://example.com:8a/", &u));
    CHECK(!parseUrl("https://example.com/a\r\nHost: b", &u));

    CHECK(resolveUrl("https://a.com/x/y?q=1", "/z") == "https://a.com/z");
    CHECK(resolveUrl("https://a.com/x/y?q=/1", "z") == "https://a.com/x/z");
    CHECK(resolveUrl("https://a.com/x/y?q=1", "?r=2") == "https://a.com/x/y?r=2");
    CHECK(resolveUrl("https://a.com/x", "//b.com/z") == "https://b.com/z");
    CHECK(resolveUrl("http://a.com/x", "https://b.com/z?u=http://c.com") == "https://b.com/z?u=http://c.com");
    CHECK(resolveUrl("https://a.com:8443/x", "/r?u=http://c.com") == "https://a.com:8443/r?u=http://c.com");
    CHECK(resolveUrl("https://a.com/x", "") == "");
    CHECK(resolveUrl("https://a.com/x", "file:///etc/passwd") == "");

    CHECK(feedAddress(" https://a.com/f ") == "https://a.com/f");
    CHECK(feedAddress("feed://a.com/f") == "http://a.com/f");
    CHECK(feedAddress("Feed:https://a.com/f") == "https://a.com/f");
    CHECK(feedAddress("pcast://a.com/f") == "http://a.com/f");
    CHECK(feedAddress("feed the birds") == "");
    CHECK(applePodcastId("https://podcasts.apple.com/hu/podcast/some-idea/id1234?i=5") == "1234");
    CHECK(applePodcastId("https://itunes.apple.com/podcast/id77") == "77");
    CHECK(applePodcastId("https://podcasts.apple.com/hu/genre/ideas") == "");
    CHECK(applePodcastId("https://example.com/id1234") == "");

    CHECK(percentEncode("h\xc3\xadr & more") == "h%C3%ADr%20%26%20more");

    const std::string h = "HTTP/1.1 200 OK\r\nContent-Length: 12\r\nETag:  \"a:b\" ";
    CHECK(headerValue(h, "content-length") == "12");
    CHECK(headerValue(h, "etag") == "\"a:b\"");
    CHECK(headerValue(h, "location") == "");

    bool ok, done;
    const std::string chunks = "5\r\nhello\r\n6;x=y\r\n world\r\n0\r\nT: 1\r\n\r\n";
    for (size_t step = 1; step < 40; ++step) {
        CHECK(dechunk(chunks, step, &ok, &done) == "hello world");
        CHECK(ok && done);
    }
    dechunk("5\r\nhel", 3, &ok, &done);
    CHECK(ok && !done);
    dechunk("zz\r\n", 3, &ok, &done);
    CHECK(!ok);

    CHECK(parseFeedDate("Thu, 01 Jan 1970 00:00:01 GMT") == 1);
    CHECK(parseFeedDate("Thu, 24 Dec 2026 05:00:00 +0100") == 1798084800u);
    CHECK(parseFeedDate("24 Dec 2026 04:00 GMT") == 1798084800u);
    CHECK(parseFeedDate("Wed, 23 Dec 2026 23:00:00 EST") == 1798084800u);
    CHECK(parseFeedDate("Thu, 29 Feb 2024 12:00:00 -0000") == 1709208000u);
    CHECK(parseFeedDate("yesterday") == 0);
    CHECK(parseFeedDate("") == 0);

    if (!failures)
        printf("all tests passed\n");
    return failures ? 1 : 0;
}
