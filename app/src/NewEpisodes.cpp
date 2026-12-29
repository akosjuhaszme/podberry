// SPDX-License-Identifier: MIT
#include "NewEpisodes.h"

#include <QVariantMap>

NewEpisodes findNewEpisodes(const QVariantList &episodes, uint known, uint seen, uint now)
{
    const uint kClockError = 15 * 60; // the phone's clock may be a little behind
    NewEpisodes r;
    r.known = known;
    for (int i = 0; i < episodes.size(); ++i) {
        const QVariantMap e = episodes.at(i).toMap();
        const uint date = e.value("date").toUInt();
        if (date == 0 || date > now + kClockError)
            continue;
        if (date > r.known)
            r.known = date;
        if (known == 0 || date <= known || date <= seen)
            continue;
        if (r.count++ == 0)
            r.newest = e.value("title").toString();
    }
    // Nothing usable yet: still counts as a first check, so that the first episode is news.
    if (r.known == 0)
        r.known = 1;
    return r;
}
