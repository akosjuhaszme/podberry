// SPDX-License-Identifier: MIT
#include "PlayUtil.h"

#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main()
{
    CHECK(naturalLess("chapter 2.mp3", "chapter 10.mp3"));
    CHECK(!naturalLess("chapter 10.mp3", "chapter 2.mp3"));
    CHECK(naturalLess("02 b", "2 c"));
    CHECK(naturalLess("Alpha", "beta"));
    CHECK(naturalLess("part", "part 2"));
    CHECK(!naturalLess("same", "same"));
    CHECK(naturalLess("01", "1") != naturalLess("1", "01"));
    CHECK(naturalLess("99999999999999999998", "99999999999999999999"));

    CHECK(isAudioFile("Book.M4B"));
    CHECK(isAudioFile("a.b.mp3"));
    CHECK(!isAudioFile("cover.jpg"));
    CHECK(!isAudioFile(".mp3"));
    CHECK(!isAudioFile("mp3"));

    CHECK(formatTime(0) == "0:00");
    CHECK(formatTime(65000) == "1:05");
    CHECK(formatTime(3661000) == "1:01:01");
    CHECK(formatTime(36000000) == "10:00:00");

    CHECK(resumePosition(4000, 100000) == 0);
    CHECK(resumePosition(60000, 100000) == 57000);
    CHECK(resumePosition(60000, 0) == 57000);
    CHECK(resumePosition(96000, 100000) == 0);

    if (!failures)
        printf("all tests passed\n");
    return failures ? 1 : 0;
}
