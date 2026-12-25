// SPDX-License-Identifier: MIT
// URL, HTTP and date helpers without Qt or sockets, so they can be tested on a computer.
#ifndef HTTPUTIL_H
#define HTTPUTIL_H

#include <stddef.h>
#include <string>

struct Url {
    bool tls;
    std::string host;
    std::string port;
    std::string path;       // with the query, starts with "/", percent-encoded
    Url() : tls(false) {}
    std::string hostHeader() const; // host, plus the port when it is not the default
};

// Only http:// and https://. Drops a fragment and refuses user names, control
// characters and bad ports.
bool parseUrl(const std::string &text, Url *out);

// The address a Location header points to, seen from the page at base. Empty = invalid.
std::string resolveUrl(const std::string &base, const std::string &location);

// Feed links also exist as feed://, itpc:// and pcast://. Returns the http(s) address,
// "" when the text is not an address but something to search for.
std::string feedAddress(const std::string &text);

// "https://podcasts.apple.com/us/podcast/name/id123?i=4" -> "123", "" for other addresses.
std::string applePodcastId(const std::string &url);

// Encodes everything except letters, digits and -_.~ (for a query value).
std::string percentEncode(const std::string &s);

// Value of a header in a raw header block, "" when missing. The name must be lower case.
std::string headerValue(const std::string &headers, const char *name);

// Undoes "Transfer-Encoding: chunked" piece by piece.
class ChunkDecoder
{
public:
    ChunkDecoder() : m_state(Size), m_left(0) {}
    // Appends the decoded bytes to out; false when the data is not valid.
    bool feed(const char *data, size_t len, std::string *out);
    bool finished() const { return m_state == Done; }

private:
    enum State { Size, Data, DataEnd, Trailer, Done };
    State m_state;
    unsigned long m_left;
    std::string m_line;
};

// "Wed, 24 Dec 2026 05:00:00 +0100" -> seconds since 1970 (UTC), 0 when unreadable.
unsigned parseFeedDate(const std::string &text);

#endif
