// SPDX-License-Identifier: MIT
// Random order without repeats. Needs only QtCore, so it can be tested on a computer.
#ifndef SHUFFLE_H
#define SHUFFLE_H

#include <QStringList>

class Shuffle
{
public:
    void reset() { m_history.clear(); }
    // A file of candidates that has not been played in this round, or the one that
    // previous() went back from. "" when all were played: the next call starts a new round.
    // random: any number >= 0.
    QString next(const QStringList &candidates, const QString &current, int random);
    // The file played before current, "" if there is none.
    QString previous(const QString &current) const;

private:
    QStringList m_history; // files of this round in the order they were played
};

#endif
