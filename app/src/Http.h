// SPDX-License-Identifier: MIT
// Small blocking HTTP client with a bundled Mbed TLS (TLS 1.2 + 1.3), because
// the phone's own TLS cannot talk to many current servers. Plain C++, no Qt.
// Based on TlsHttp from SyncBerry, FitBerry and CloudBerry.
#ifndef HTTP_H
#define HTTP_H

#include <stddef.h>
#include <string>
#include <vector>

// Receives the body of a 200 or 206 answer. Returning false stops the transfer.
class HttpSink
{
public:
    virtual ~HttpSink() {}
    // length: size of the body that follows, -1 when unknown.
    virtual bool begin(int status, long long length, const std::string &headers) = 0;
    virtual bool data(const char *bytes, size_t len) = 0;
    // Asked about once a second while waiting for the server: true gives up.
    virtual bool stopped() { return false; }
};

struct HttpResult {
    int status;            // of the last answer, 0 if there was none
    std::string headers;   // raw header block of the last answer
    std::string finalUrl;  // after redirects
    std::string error;     // empty when the whole answer arrived (whatever its status)
    HttpResult() : status(0) {}
};

// Call once from the main thread before any request.
bool httpGlobalInit();

// GET with up to 10 redirects. May run in several threads at once: Mbed TLS is
// built with its own locks (see CMakeLists.txt).
// timeoutMs: how long the server may stay silent.
// headers: full lines without CRLF. caFile: PEM file with the trusted roots.
HttpResult httpGet(const std::string &url, const std::vector<std::string> &headers,
                   const std::string &caFile, int timeoutMs, HttpSink *sink);

#endif
