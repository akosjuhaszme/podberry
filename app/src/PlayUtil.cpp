// SPDX-License-Identifier: MIT
#include "PlayUtil.h"

#include <stdio.h>
#include <string.h>

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

char lower(char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; }

} // namespace

bool naturalLess(const std::string &a, const std::string &b)
{
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (isDigit(a[i]) && isDigit(b[j])) {
            while (i < a.size() && a[i] == '0') ++i;
            while (j < b.size() && b[j] == '0') ++j;
            size_t ie = i, je = j;
            while (ie < a.size() && isDigit(a[ie])) ++ie;
            while (je < b.size() && isDigit(b[je])) ++je;
            if (ie - i != je - j)
                return ie - i < je - j;
            const int c = a.compare(i, ie - i, b, j, je - j);
            if (c != 0)
                return c < 0;
            i = ie;
            j = je;
            continue;
        }
        const unsigned char x = (unsigned char)lower(a[i]);
        const unsigned char y = (unsigned char)lower(b[j]);
        if (x != y)
            return x < y;
        ++i;
        ++j;
    }
    if (i < a.size() || j < b.size())
        return i >= a.size();
    return a < b; // same apart from letter case or leading zeros: keep a fixed order
}

bool isAudioFile(const std::string &name)
{
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0)
        return false;
    std::string ext = name.substr(dot + 1);
    for (size_t i = 0; i < ext.size(); ++i)
        ext[i] = lower(ext[i]);
    static const char *const known[] = { "mp3", "m4a", "m4b", "aac", "ogg", "oga",
                                         "flac", "wav", "amr", "wma" };
    for (size_t i = 0; i < sizeof known / sizeof known[0]; ++i)
        if (strcmp(ext.c_str(), known[i]) == 0)
            return true;
    return false;
}

std::string formatTime(unsigned ms)
{
    const unsigned s = ms / 1000;
    char buf[32];
    if (s >= 3600)
        snprintf(buf, sizeof buf, "%u:%02u:%02u", s / 3600, (s / 60) % 60, s % 60);
    else
        snprintf(buf, sizeof buf, "%u:%02u", s / 60, s % 60);
    return buf;
}

unsigned resumePosition(unsigned savedMs, unsigned durationMs)
{
    if (savedMs < 5000)
        return 0;
    if (durationMs > 0 && savedMs + 5000 >= durationMs)
        return 0;
    return savedMs - 3000;
}
