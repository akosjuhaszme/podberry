// SPDX-License-Identifier: MIT
#include "Feed.h"
#include "HttpUtil.h"
#include "PlayUtil.h"

#include <QDateTime>
#include <QStringList>
#include <QVariantMap>
#include <QXmlStreamEntityResolver>
#include <QXmlStreamReader>

namespace {

const int kMaxEpisodes = 300;

// Feeds use HTML entities such as &nbsp; without declaring them.
class LooseEntities : public QXmlStreamEntityResolver
{
public:
    QString resolveUndeclaredEntity(const QString &) { return QString(QLatin1Char(' ')); }
};

// Titles are often escaped twice.
QString plain(QString s)
{
    s.replace("&quot;", "\"").replace("&#39;", "'").replace("&#039;", "'").replace("&apos;", "'")
        .replace("&nbsp;", " ").replace("&lt;", "<").replace("&gt;", ">").replace("&amp;", "&");
    return s.simplified();
}

QString durationText(const QString &text)
{
    bool ok = false;
    const double seconds = text.trimmed().toDouble(&ok);
    if (ok)
        return seconds > 0 && seconds < 360000
                   ? QString::fromLatin1(formatTime(unsigned(seconds) * 1000).c_str()) : QString();
    const QString t = text.trimmed();
    return t.size() <= 8 && t.contains(':') ? t : QString();
}

bool newerFirst(const QVariant &a, const QVariant &b)
{
    return a.toMap().value("date").toUInt() > b.toMap().value("date").toUInt();
}

QVariantMap readItem(QXmlStreamReader *x)
{
    QVariantMap e;
    while (x->readNextStartElement()) {
        const QString name = x->qualifiedName().toString();
        if (name == "title") {
            e["title"] = plain(x->readElementText(QXmlStreamReader::IncludeChildElements));
        } else if (name == "pubDate") {
            e["date"] = parseFeedDate(x->readElementText().toLatin1().constData());
        } else if (name == "itunes:duration") {
            e["duration"] = durationText(x->readElementText());
        } else if (name == "enclosure") {
            const QString type = x->attributes().value("type").toString();
            if (!e.contains("url") && !type.startsWith("video/") && !type.startsWith("image/")) {
                e["url"] = x->attributes().value("url").toString().trimmed();
                e["type"] = type;
                e["size"] = x->attributes().value("length").toString().toLongLong();
            }
            x->skipCurrentElement();
        } else {
            x->skipCurrentElement();
        }
    }
    return e;
}

// The oldest episode keeps the plain name, so its download is still found when more
// episodes with that title appear.
void nameFiles(QVariantList *episodes)
{
    QStringList used;
    for (int i = episodes->size() - 1; i >= 0; --i) {
        QVariantMap e = episodes->at(i).toMap();
        const QString plainName = episodeFileName(e);
        QString name = plainName;
        const int dot = plainName.lastIndexOf('.');
        const uint date = e.value("date").toUInt();
        if (used.contains(name.toLower()) && date)
            name = plainName.left(dot) + QDateTime::fromTime_t(date).toUTC().toString(" hhmm") + plainName.mid(dot);
        const QString base = name;
        for (int n = 2; used.contains(name.toLower()); ++n)
            name = base.left(base.lastIndexOf('.')) + " " + QString::number(n) + plainName.mid(dot);
        used << name.toLower();
        e["file"] = name;
        episodes->replace(i, e);
    }
}

} // namespace

Feed parseFeed(const QByteArray &xml)
{
    Feed f;
    QXmlStreamReader x(xml);
    LooseEntities entities;
    x.setEntityResolver(&entities);
    if (!x.readNextStartElement() || x.name() != QLatin1String("rss")) {
        f.error = "This is not a podcast feed.";
        return f;
    }
    while (x.readNextStartElement()) {
        if (x.name() != QLatin1String("channel")) {
            x.skipCurrentElement();
            continue;
        }
        while (x.readNextStartElement()) {
            const QString name = x.qualifiedName().toString();
            if (name == "title") {
                f.title = plain(x.readElementText(QXmlStreamReader::IncludeChildElements));
            } else if (name == "itunes:author") {
                f.author = plain(x.readElementText(QXmlStreamReader::IncludeChildElements));
            } else if (name == "item") {
                QVariantMap e = readItem(&x);
                Url u;
                if (x.hasError() || !parseUrl(e.value("url").toString().toUtf8().constData(), &u))
                    continue;
                if (e.value("title").toString().isEmpty())
                    e["title"] = QString("Episode");
                f.episodes << e;
            } else {
                x.skipCurrentElement();
            }
        }
    }
    f.complete = !x.hasError();
    // Keep what was readable before a mistake in the feed.
    if (x.hasError() && f.episodes.isEmpty())
        f.error = QString("The feed is not readable: ") + x.errorString();
    qStableSort(f.episodes.begin(), f.episodes.end(), newerFirst);
    while (f.episodes.size() > kMaxEpisodes)
        f.episodes.removeLast();
    nameFiles(&f.episodes);
    return f;
}

QString safeName(const QString &text)
{
    QString s = text;
    for (int i = 0; i < s.size(); ++i) {
        const QChar c = s.at(i);
        if (c.unicode() < 0x20 || c.unicode() == 0x7f || QString("/\\:*?\"<>|").contains(c))
            s[i] = QLatin1Char(' ');
    }
    s = s.simplified();
    while (s.toUtf8().size() > 120) {
        s.chop(1);
        if (!s.isEmpty() && s.at(s.size() - 1).isHighSurrogate())
            s.chop(1);
    }
    while (s.startsWith('.') || s.startsWith(' '))
        s.remove(0, 1);
    while (s.endsWith('.') || s.endsWith(' '))
        s.chop(1);
    s = s.trimmed();
    return s.isEmpty() ? QString("Podcast") : s;
}

QString episodeFileName(const QVariantMap &e)
{
    const QString type = e.value("type").toString().toLower();
    QString path = e.value("url").toString();
    path = path.left(path.indexOf('?') < 0 ? path.size() : path.indexOf('?'));
    const QString last = path.mid(path.lastIndexOf('/') + 1);
    QString ext = "mp3";
    if (isAudioFile(last.toUtf8().constData()))
        ext = last.mid(last.lastIndexOf('.') + 1).toLower();
    else if (type.contains("mp4") || type.contains("m4a"))
        ext = "m4a";
    else if (type.contains("ogg") || type.contains("opus"))
        ext = "ogg";
    const uint date = e.value("date").toUInt();
    const QString day = date ? QDateTime::fromTime_t(date).toUTC().toString("yyyy-MM-dd ") : QString();
    return day + safeName(e.value("title").toString()) + "." + ext;
}
