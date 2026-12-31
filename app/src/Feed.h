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
    QVariantList episodes; // newest first: { title, url, type, size, date, duration, file }
    QString error;         // empty when at least the head of the feed was readable
    bool complete;         // false when the end is missing or not readable
    Feed() : complete(false) {}
};

// date is in seconds since 1970, duration a text like "1:02:03" (may be empty).
Feed parseFeed(const QByteArray &xml);

// A name that is safe as a file or folder name, never empty.
QString safeName(const QString &text);

// "2026-12-24 Title.mp3". parseFeed() stores it as "file", with the time of day added
// where a show has several episodes with the same title on one day.
QString episodeFileName(const QVariantMap &episode);

#endif
