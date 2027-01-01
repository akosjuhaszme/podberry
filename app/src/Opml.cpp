// SPDX-License-Identifier: MIT
#include "Opml.h"

#include <QStringList>
#include <QVariantMap>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

QByteArray writeOpml(const QVariantList &shows)
{
    QByteArray bytes;
    QXmlStreamWriter xml(&bytes);
    xml.setAutoFormatting(false);
    xml.writeStartDocument("1.0", true);

    xml.writeStartElement("opml");
    xml.writeAttribute("version", "2.0");

    xml.writeStartElement("head");
    xml.writeTextElement("title", "PodBerry subscriptions");
    xml.writeEndElement(); // head

    xml.writeStartElement("body");
    for (int i = 0; i < shows.size(); ++i) {
        QVariantMap show = shows.at(i).toMap();
        QString feed = show.value("feed").toString();
        if (feed.isEmpty()) {
            continue;
        }

        QString title = show.value("title").toString();
        if (title.isEmpty()) {
            title = feed;
        }

        xml.writeEmptyElement("outline");
        xml.writeAttribute("type", "rss");
        xml.writeAttribute("text", title);
        xml.writeAttribute("title", title);
        xml.writeAttribute("xmlUrl", feed);
    }
    xml.writeEndElement(); // body

    xml.writeEndElement(); // opml
    xml.writeEndDocument();

    return bytes;
}

QVariantList readOpml(const QByteArray &xml)
{
    QVariantList shows;
    QStringList seen;
    QXmlStreamReader x(xml);

    while (!x.atEnd()) {
        if (x.readNext() != QXmlStreamReader::StartElement || x.name() != "outline") {
            continue;
        }

        const QString feed = x.attributes().value("xmlUrl").toString().trimmed();
        if (!feed.startsWith("http://", Qt::CaseInsensitive) && !feed.startsWith("https://", Qt::CaseInsensitive)) {
            continue;
        }

        if (seen.contains(feed)) {
            continue;
        }

        QString title = x.attributes().value("title").toString();
        if (title.isEmpty()) {
            title = x.attributes().value("text").toString();
        }
        if (title.isEmpty()) {
            title = feed;
        }

        QVariantMap show;
        show["title"] = title;
        show["feed"] = feed;
        shows << show;
        seen << feed;
    }

    return shows;
}
