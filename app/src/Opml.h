// SPDX-License-Identifier: MIT
#ifndef OPML_H
#define OPML_H

#include <QByteArray>
#include <QVariantList>

// The subscriptions as OPML 2.0, UTF-8. Each show is a map with "title" and "feed".
QByteArray writeOpml(const QVariantList &shows);

// The shows of an OPML file, each a map with "title" and "feed". Also finds shows inside groups.
// What was read before a fault in the file is kept.
QVariantList readOpml(const QByteArray &xml);

#endif
