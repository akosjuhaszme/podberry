// SPDX-License-Identifier: MIT
#include "HttpUtil.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

std::string lowered(std::string s)
{
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] = char(s[i] - 'A' + 'a');
    return s;
}

std::string trimmed(const std::string &s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return std::string();
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

} // namespace

std::string Url::hostHeader() const
{
    return port == (tls ? "443" : "80") ? host : host + ":" + port;
}

bool parseUrl(const std::string &input, Url *out)
{
    const std::string text = trimmed(input);
    const size_t colon = text.find("://");
    if (colon == std::string::npos)
        return false;
    const std::string scheme = lowered(text.substr(0, colon));
    if (scheme != "http" && scheme != "https")
        return false;
    out->tls = scheme == "https";
    const size_t start = colon + 3;
    size_t end = text.find_first_of("/?#", start);
    if (end == std::string::npos)
        end = text.size();
    const std::string authority = text.substr(start, end - start);
    if (authority.empty() || authority.find('@') != std::string::npos)
        return false;
    const size_t pc = authority.find(':');
    out->host = lowered(authority.substr(0, pc));
    out->port = out->tls ? "443" : "80";
    if (pc != std::string::npos && pc + 1 < authority.size())
        out->port = authority.substr(pc + 1);
    if (out->host.empty() || out->port.size() > 5
        || out->port.find_first_not_of("0123456789") != std::string::npos)
        return false;
    for (size_t i = 0; i < out->host.size(); ++i)
        if (!isalnum((unsigned char)out->host[i]) && !strchr("-._", out->host[i]))
            return false;

    std::string path = text.substr(end, text.find('#', end) == std::string::npos
                                            ? std::string::npos : text.find('#', end) - end);
    if (path.empty() || path[0] != '/')
        path = "/" + path;
    // Feeds contain addresses with spaces and accents: encode only what may not be sent.
    out->path.clear();
    for (size_t i = 0; i < path.size(); ++i) {
        const unsigned char c = (unsigned char)path[i];
        if (c < 0x20 || c == 0x7f)
            return false;
        if (c == ' ' || c == '"' || c == '<' || c == '>' || c >= 0x80) {
            char buf[4];
            snprintf(buf, sizeof buf, "%%%02X", c);
            out->path += buf;
        } else {
            out->path += char(c);
        }
    }
    return true;
}

std::string resolveUrl(const std::string &base, const std::string &location)
{
    const std::string loc = trimmed(location);
    Url b, test;
    if (loc.empty() || !parseUrl(base, &b))
        return std::string();
    std::string full;
    const std::string origin = std::string(b.tls ? "https://" : "http://") + b.hostHeader();
    if (loc.compare(0, 2, "//") == 0) {
        full = (b.tls ? "https:" : "http:") + loc;
    } else if (loc[0] == '/') {
        full = origin + loc;
    } else if (loc.find("://") != std::string::npos && loc.find("://") < loc.find_first_of("/?#")) {
        full = loc;
    } else {
        const std::string path = b.path.substr(0, b.path.find('?'));
        full = origin + (loc[0] == '?' ? path : path.substr(0, path.rfind('/') + 1)) + loc;
    }
    return parseUrl(full, &test) ? full : std::string();
}

std::string feedAddress(const std::string &input)
{
    const std::string text = trimmed(input);
    const std::string low = lowered(text);
    if (low.compare(0, 7, "http://") == 0 || low.compare(0, 8, "https://") == 0)
        return text;
    if (low.compare(0, 12, "feed:http://") == 0 || low.compare(0, 13, "feed:https://") == 0)
        return text.substr(5);
    static const char *const schemes[] = { "feed://", "itpc://", "pcast://" };
    for (size_t i = 0; i < sizeof schemes / sizeof schemes[0]; ++i) {
        const size_t n = strlen(schemes[i]);
        if (low.compare(0, n, schemes[i]) == 0)
            return "http://" + text.substr(n);
    }
    return std::string();
}

std::string applePodcastId(const std::string &url)
{
    Url u;
    if (!parseUrl(url, &u) || (u.host != "podcasts.apple.com" && u.host != "itunes.apple.com"))
        return std::string();
    const std::string path = u.path.substr(0, u.path.find('?'));
    const size_t at = path.rfind("/id");
    if (at == std::string::npos)
        return std::string();
    const std::string id = path.substr(at + 3);
    return id.find_first_not_of("0123456789") == std::string::npos ? id : std::string();
}

std::string percentEncode(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = (unsigned char)s[i];
        if ((c < 0x80 && isalnum(c)) || (c && strchr("-_.~", c))) {
            out += char(c);
        } else {
            char buf[4];
            snprintf(buf, sizeof buf, "%%%02X", c);
            out += buf;
        }
    }
    return out;
}

std::string headerValue(const std::string &headers, const char *name)
{
    size_t pos = headers.find("\r\n");
    while (pos != std::string::npos) {
        const size_t start = pos + 2;
        pos = headers.find("\r\n", start);
        const std::string line = headers.substr(start, pos == std::string::npos ? pos : pos - start);
        const size_t colon = line.find(':');
        if (colon != std::string::npos && lowered(line.substr(0, colon)) == name)
            return trimmed(line.substr(colon + 1));
    }
    return std::string();
}

bool ChunkDecoder::feed(const char *data, size_t len, std::string *out)
{
    size_t i = 0;
    while (i < len && m_state != Done) {
        if (m_state == Data) {
            const size_t n = len - i < m_left ? len - i : size_t(m_left);
            out->append(data + i, n);
            i += n;
            m_left -= (unsigned long)n;
            if (m_left == 0)
                m_state = DataEnd;
            continue;
        }
        const char c = data[i++];
        if (c != '\n') {
            if (m_line.size() > 4096)
                return false;
            m_line += c;
            continue;
        }
        if (!m_line.empty() && m_line[m_line.size() - 1] == '\r')
            m_line.erase(m_line.size() - 1);
        const std::string line = m_line;
        m_line.clear();
        if (m_state == DataEnd) {
            if (!line.empty())
                return false;
            m_state = Size;
        } else if (m_state == Trailer) {
            if (line.empty())
                m_state = Done;
        } else {
            if (line.empty() || !isxdigit((unsigned char)line[0]))
                return false;
            char *end = 0;
            m_left = strtoul(line.c_str(), &end, 16);
            if (end - line.c_str() > 8 || (*end && *end != ';' && *end != ' '))
                return false;
            m_state = m_left ? Data : Trailer;
        }
    }
    return true;
}

unsigned parseFeedDate(const std::string &text)
{
    std::string s = text;
    const size_t comma = s.find(',');
    if (comma != std::string::npos)
        s = s.substr(comma + 1);
    int day = 0, year = 0, hour = 0, minute = 0, second = 0;
    char month[16] = "", zone[16] = "";
    const int n = sscanf(s.c_str(), "%d %15[A-Za-z] %d %d:%d:%d %15s", &day, month, &year, &hour,
                         &minute, &second, zone);
    if (n < 5)
        return 0;
    if (n == 5) // no seconds
        sscanf(s.c_str(), "%*d %*s %*d %*d:%*d %15s", zone);
    static const char names[] = "janfebmaraprmayjunjulaugsepoctnovdec";
    const std::string m = lowered(std::string(month).substr(0, 3));
    const char *at = m.size() == 3 ? strstr(names, m.c_str()) : 0;
    if (!at || (at - names) % 3 != 0)
        return 0;
    const int mon = int(at - names) / 3 + 1;
    if (year < 100)
        year += year < 70 ? 2000 : 1900;
    if (year < 1970 || year > 2105 || day < 1 || day > 31 || hour < 0 || hour > 24 || minute < 0
        || minute > 59 || second < 0 || second > 60)
        return 0;
    int offset = 0; // minutes east of UTC
    if (zone[0] == '+' || zone[0] == '-') {
        const int z = atoi(zone + 1);
        offset = (z / 100) * 60 + z % 100;
        if (zone[0] == '-')
            offset = -offset;
    } else {
        static const struct { const char *name; int minutes; } zones[] = {
            { "EST", -300 }, { "EDT", -240 }, { "CST", -360 }, { "CDT", -300 },
            { "MST", -420 }, { "MDT", -360 }, { "PST", -480 }, { "PDT", -420 },
            { "CET", 60 }, { "CEST", 120 }, { "BST", 60 }
        };
        for (size_t i = 0; i < sizeof zones / sizeof zones[0]; ++i)
            if (strcmp(zone, zones[i].name) == 0)
                offset = zones[i].minutes;
    }
    // Days since 1970-01-01, counting years from March.
    const int y = mon <= 2 ? year - 1 : year;
    const int doy = (153 * (mon + (mon > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const long days = 365L * y + y / 4 - y / 100 + y / 400 + doy - 719468L;
    const long long t = days * 86400LL + hour * 3600 + minute * 60 + second - offset * 60;
    return t > 0 ? unsigned(t) : 0;
}
