// SPDX-License-Identifier: MIT
// Small helpers without Qt, so they can be tested on a normal computer.
#ifndef PLAYUTIL_H
#define PLAYUTIL_H

#include <string>

// "chapter 2" sorts before "chapter 10"; ASCII letters compare case-insensitively.
bool naturalLess(const std::string &a, const std::string &b);

// By file extension: mp3, m4a, m4b, aac, ogg, oga, flac, wav, amr, wma.
bool isAudioFile(const std::string &name);

// 65000 -> "1:05", 3661000 -> "1:01:01"
std::string formatTime(unsigned ms);

// Where to continue: a few seconds before the saved position, or the start
// when the file was (almost) finished or hardly begun.
unsigned resumePosition(unsigned savedMs, unsigned durationMs);

#endif
