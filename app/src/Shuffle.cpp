// SPDX-License-Identifier: MIT
#include "Shuffle.h"

QString Shuffle::next(const QStringList &candidates, const QString &current, int random)
{
    if (!m_history.contains(current)) // the first file, or one the user opened
        m_history << current;
    const int i = m_history.indexOf(current) + 1;
    if (i < m_history.size())
        return m_history.at(i);
    QStringList left;
    for (int j = 0; j < candidates.size(); ++j)
        if (!m_history.contains(candidates.at(j)))
            left << candidates.at(j);
    if (left.isEmpty()) {
        m_history.clear();
        return QString();
    }
    m_history << left.at(random % left.size());
    return m_history.last();
}

QString Shuffle::previous(const QString &current) const
{
    const int i = m_history.indexOf(current);
    return i > 0 ? m_history.at(i - 1) : QString();
}
