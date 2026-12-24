// SPDX-License-Identifier: MIT
// Reads podcast RSS feeds. Needs only QtCore, so it can be tested on a computer.
#ifndef FEED_H
#define FEED_H

#include <QByteArray>
#include <QString>
#include <QVariantList>

struct Feed {
    QString title;
    QString author;
    QVariantList episodes; // newest first: { title, url, type, date, duration }
    QString error;         // empty when at least the head of the feed was readable
};

// date is in seconds since 1970, duration a text like "1:02:03" (may be empty).
Feed parseFeed(const QByteArray &xml);

// A name that is safe as a file or folder name, never empty.
QString safeName(const QString &text);

// "2026-12-24 Title.mp3"
QString episodeFileName(const QVariantMap &episode);

#endif
