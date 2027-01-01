// SPDX-License-Identifier: MIT
#ifndef OPML_H
#define OPML_H

#include <QByteArray>
#include <QVariantList>

// The subscriptions as OPML 2.0, UTF-8. Each show is a map with "title" and "feed".
QByteArray writeOpml(const QVariantList &shows);

#endif
