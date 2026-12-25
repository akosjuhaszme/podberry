// SPDX-License-Identifier: MIT
#include "Http.h"
#include "HttpUtil.h"
#include "SocketConnect.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

namespace {

std::string mbedErr(const char *what, int code)
{
    char buf[160];
    mbedtls_strerror(code, buf, sizeof buf);
    char out[256];
    snprintf(out, sizeof out, "%s: -0x%04X %s", what, (unsigned)(-code), buf);
    return out;
}

std::string verifyErr(unsigned flags)
{
    char buf[512];
    mbedtls_x509_crt_verify_info(buf, sizeof buf, "", flags);
    std::string s(buf);
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] == '\n')
            s[i] = ';';
    return "certificate: " + s;
}

const int kConnectMs = 20000;
const int kSliceMs = 1000; // waiting is cut into pieces, so that it can be stopped

bool sinkStopped(void *sink) { return static_cast<HttpSink *>(sink)->stopped(); }

// One connection, with or without TLS.
class Connection
{
public:
    Connection(int timeoutMs, HttpSink *sink) : m_tls(false), m_timeout(timeoutMs), m_quiet(0), m_sink(sink)
    {
        mbedtls_net_init(&m_net);
        mbedtls_ssl_init(&m_ssl);
        mbedtls_ssl_config_init(&m_conf);
        mbedtls_x509_crt_init(&m_ca);
        mbedtls_entropy_init(&m_entropy);
        mbedtls_ctr_drbg_init(&m_drbg);
    }
    ~Connection()
    {
        if (m_tls)
            mbedtls_ssl_close_notify(&m_ssl);
        mbedtls_net_free(&m_net);
        mbedtls_ssl_free(&m_ssl);
        mbedtls_ssl_config_free(&m_conf);
        mbedtls_x509_crt_free(&m_ca);
        mbedtls_ctr_drbg_free(&m_drbg);
        mbedtls_entropy_free(&m_entropy);
    }

    // Returns an error text, empty on success.
    std::string open(const Url &url, const std::string &caFile)
    {
        SocketConnect::Error error = SocketConnect::Ok;
        m_net.fd = SocketConnect::open(url.host.c_str(), url.port.c_str(), kConnectMs, sinkStopped, m_sink, &error);
        if (m_net.fd < 0)
            return SocketConnect::errorText(error);
        if (!url.tls)
            return std::string();
        int ret;
        static const char pers[] = "podberry";
        ret = mbedtls_ctr_drbg_seed(&m_drbg, mbedtls_entropy_func, &m_entropy,
                                    (const unsigned char *)pers, sizeof pers - 1);
        if (ret != 0)
            return mbedErr("rng", ret);
        ret = mbedtls_x509_crt_parse_file(&m_ca, caFile.c_str());
        if (ret < 0)
            return mbedErr("CA file", ret);
        ret = mbedtls_ssl_config_defaults(&m_conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                          MBEDTLS_SSL_PRESET_DEFAULT);
        if (ret != 0)
            return mbedErr("config", ret);
        mbedtls_ssl_conf_authmode(&m_conf, MBEDTLS_SSL_VERIFY_REQUIRED);
        mbedtls_ssl_conf_ca_chain(&m_conf, &m_ca, 0);
        mbedtls_ssl_conf_rng(&m_conf, mbedtls_ctr_drbg_random, &m_drbg);
        mbedtls_ssl_conf_read_timeout(&m_conf, (uint32_t)kSliceMs);
        ret = mbedtls_ssl_setup(&m_ssl, &m_conf);
        if (ret == 0)
            ret = mbedtls_ssl_set_hostname(&m_ssl, url.host.c_str()); // SNI + name check
        if (ret != 0)
            return mbedErr("setup", ret);
        mbedtls_ssl_set_bio(&m_ssl, &m_net, mbedtls_net_send, 0, mbedtls_net_recv_timeout);
        m_quiet = 0;
        while ((ret = mbedtls_ssl_handshake(&m_ssl)) != 0) {
            if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE || waitMore(ret))
                continue;
            const unsigned flags = mbedtls_ssl_get_verify_result(&m_ssl);
            return ret == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED && flags ? verifyErr(flags)
                                                                       : mbedErr("TLS handshake", ret);
        }
        m_tls = true;
        return std::string();
    }

    std::string send(const std::string &text)
    {
        size_t sent = 0;
        while (sent < text.size()) {
            const unsigned char *p = (const unsigned char *)text.data() + sent;
            const int ret = m_tls ? mbedtls_ssl_write(&m_ssl, p, text.size() - sent)
                                  : mbedtls_net_send(&m_net, p, text.size() - sent);
            if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE)
                continue;
            if (ret <= 0)
                return mbedErr("send", ret);
            sent += size_t(ret);
        }
        return std::string();
    }

    // > 0: bytes read, 0: the server closed the connection, < 0: error
    int read(unsigned char *buf, size_t len)
    {
        m_quiet = 0;
        for (;;) {
            const int ret = m_tls ? mbedtls_ssl_read(&m_ssl, buf, len)
                                  : mbedtls_net_recv_timeout(&m_net, buf, len, (uint32_t)kSliceMs);
            if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE
                || ret == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET || waitMore(ret))
                continue;
            return ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY ? 0 : ret;
        }
    }

private:
    Connection(const Connection &);
    Connection &operator=(const Connection &);

    // After a slice without data: is it worth waiting for another one?
    bool waitMore(int ret)
    {
        if (ret != MBEDTLS_ERR_SSL_TIMEOUT || m_sink->stopped())
            return false;
        m_quiet += kSliceMs;
        return m_quiet < m_timeout;
    }

    bool m_tls;
    int m_timeout;
    int m_quiet; // milliseconds without data
    HttpSink *m_sink;
    mbedtls_net_context m_net;
    mbedtls_ssl_context m_ssl;
    mbedtls_ssl_config m_conf;
    mbedtls_x509_crt m_ca;
    mbedtls_entropy_context m_entropy;
    mbedtls_ctr_drbg_context m_drbg;
};

const char kStopped[] = "stopped";

void getOnce(const Url &url, const std::vector<std::string> &extra, const std::string &caFile,
             int timeoutMs, HttpSink *sink, HttpResult *r)
{
    r->status = 0;
    r->headers.clear();
    Connection c(timeoutMs, sink);
    r->error = c.open(url, caFile);
    if (!r->error.empty())
        return;
    std::string req = "GET " + url.path + " HTTP/1.1\r\nHost: " + url.hostHeader() + "\r\n";
    for (size_t i = 0; i < extra.size(); ++i)
        req += extra[i] + "\r\n";
    req += "Accept-Encoding: identity\r\nConnection: close\r\n\r\n";
    r->error = c.send(req);
    if (!r->error.empty())
        return;

    unsigned char buf[16384];
    std::string raw;
    size_t end = std::string::npos;
    while (end == std::string::npos) {
        const int n = c.read(buf, sizeof buf);
        if (n <= 0) {
            r->error = n < 0 ? mbedErr("read", n) : "the server closed the connection";
            return;
        }
        raw.append((const char *)buf, size_t(n));
        end = raw.find("\r\n\r\n");
        if (end == std::string::npos && raw.size() > 64 * 1024) {
            r->error = "not an HTTP answer";
            return;
        }
    }
    const size_t sp = raw.find(' ');
    if (raw.compare(0, 5, "HTTP/") != 0 || sp > end) {
        r->error = "not an HTTP answer";
        return;
    }
    r->headers = raw.substr(0, end);
    r->status = atoi(raw.c_str() + sp + 1);
    raw.erase(0, end + 4);
    if (r->status != 200 && r->status != 206)
        return; // the body of redirects and errors is not needed

    const bool chunked = headerValue(r->headers, "transfer-encoding").find("chunked") != std::string::npos;
    const std::string lengthText = headerValue(r->headers, "content-length");
    long long left = !chunked && !lengthText.empty() ? atoll(lengthText.c_str()) : -1;
    if (!sink->begin(r->status, left, r->headers)) {
        r->error = kStopped;
        return;
    }
    ChunkDecoder decoder;
    std::string decoded;
    const char *data = raw.data();
    size_t len = raw.size();
    for (;;) {
        if (chunked) {
            decoded.clear();
            if (!decoder.feed(data, len, &decoded)) {
                r->error = "invalid chunked answer";
                return;
            }
            data = decoded.data();
            len = decoded.size();
        } else if (left >= 0 && (long long)len > left) {
            len = size_t(left);
        }
        if (len > 0 && !sink->data(data, len)) {
            r->error = kStopped;
            return;
        }
        if (left >= 0)
            left -= (long long)len;
        if (left == 0 || decoder.finished())
            return;
        const int n = c.read(buf, sizeof buf);
        if (n <= 0) {
            if (n < 0)
                r->error = mbedErr("read", n);
            else if (left > 0 || chunked)
                r->error = "the connection closed before the end";
            return;
        }
        data = (const char *)buf;
        len = size_t(n);
    }
}

} // namespace

bool httpGlobalInit()
{
    return psa_crypto_init() == PSA_SUCCESS;
}

HttpResult httpGet(const std::string &url, const std::vector<std::string> &headers,
                   const std::string &caFile, int timeoutMs, HttpSink *sink)
{
    HttpResult r;
    r.finalUrl = url;
    for (int hop = 0; hop <= 10; ++hop) {
        Url u;
        if (!parseUrl(r.finalUrl, &u)) {
            r.error = "invalid address";
            return r;
        }
        getOnce(u, headers, caFile, timeoutMs, sink, &r);
        if (!r.error.empty())
            return r;
        if (r.status != 301 && r.status != 302 && r.status != 303 && r.status != 307 && r.status != 308)
            return r;
        const std::string next = resolveUrl(r.finalUrl, headerValue(r.headers, "location"));
        if (next.empty()) {
            r.error = "invalid redirect";
            return r;
        }
        r.finalUrl = next;
    }
    r.error = "too many redirects";
    return r;
}
