// SPDX-License-Identifier: MIT
// Finds the cover picture stored inside an audio file. Needs only QtCore, so it
// can be tested on a computer.
#ifndef COVER_H
#define COVER_H

#include <QByteArray>
#include <QString>

// The picture as it is in the file (normally JPEG or PNG), empty if there is
// none. Reads MP4 (m4a, m4b), ID3v2 (mp3, aac) and FLAC.
QByteArray embeddedCover(const QString &path);

#endif
