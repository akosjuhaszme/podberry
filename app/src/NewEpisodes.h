// SPDX-License-Identifier: MIT
// Which episodes of a feed are news. Needs only QtCore, so it can be tested on a computer.
#ifndef NEWEPISODES_H
#define NEWEPISODES_H

#include <QString>
#include <QVariantList>

struct NewEpisodes {
    int count;
    QString newest; // title
    uint known;     // to remember for the next check
    NewEpisodes() : count(0), known(0) {}
};

// episodes: newest first, as from parseFeed(). known: date of the newest episode reported so far,
// 0 at the first check of a feed, which reports nothing. seen: the newest one the user has seen in
// the app. Episodes dated in the future wait until their time has come.
NewEpisodes findNewEpisodes(const QVariantList &episodes, uint known, uint seen, uint now);

#endif
