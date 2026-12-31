// SPDX-License-Identifier: MIT
#include "EpisodeCheck.h"
#include "BackgroundState.h"
#include "Feed.h"
#include "Http.h"
#include "HttpUtil.h"
#include "NewEpisodes.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QList>
#include <QSettings>
#include <QStringList>

namespace {

const char kCaFile[] = "app/native/assets/cacert.pem";
const char kUserAgent[] = "User-Agent: PodBerry/0.5 (BlackBerry 10)";
const int kTimeoutMs = 15000;
// Feeds list their newest episodes first and can be many MB long. The beginning is enough,
// and saves mobile data and the little memory that a background program gets.
const int kMaxBytes = 256 * 1024;

std::string toStd(const QString &s)
{
    const QByteArray b = s.toUtf8();
    return std::string(b.constData(), size_t(b.size()));
}

class HeadSink : public HttpSink
{
public:
    explicit HeadSink(const EpisodeCheck *check) : full(false), m_check(check) {}
    bool begin(int, long long, const std::string &) { body.clear(); return true; }
    bool data(const char *bytes, size_t len)
    {
        body.append(bytes, int(qMin(len, size_t(kMaxBytes - body.size()))));
        full = body.size() >= kMaxBytes;
        return !full && !m_check->cancelled();
    }
    bool stopped() { return m_check->cancelled(); }
    QByteArray body;
    bool full;

private:
    const EpisodeCheck *m_check;
};

struct Subscription {
    QString feed, title;
    uint seen;
};

QList<Subscription> subscriptions()
{
    QList<Subscription> out;
    QSettings s("PodBerry", "PodBerry"); // written by Podcasts::saveList()
    const int n = s.beginReadArray("podcasts/shows");
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        Subscription x;
        x.feed = s.value("feed").toString();
        x.title = s.value("title").toString();
        x.seen = s.value("seen").toUInt();
        if (!x.feed.isEmpty())
            out << x;
    }
    s.endArray();
    return out;
}

} // namespace

void EpisodeCheck::run()
{
    const QList<Subscription> shows = subscriptions();
    QSettings state(kStateOrg, kStateName);
    // Start with the show after the last one that was finished, so that a check that is cut
    // short does not always leave out the same shows.
    const QString last = state.value("lastFeed").toString();
    int first = 0;
    for (int i = 0; i < shows.size(); ++i)
        if (shows.at(i).feed == last)
            first = i + 1;
    int fresh = 0, errors = 0;
    QStringList keys;
    for (int n = 0; n < shows.size() && !m_cancel; ++n) {
        const Subscription &show = shows.at((first + n) % shows.size());
        const QString key = "feeds/" + QString::fromLatin1(
            QCryptographicHash::hash(show.feed.toUtf8(), QCryptographicHash::Md5).toHex());
        keys << key.mid(6);
        const uint known = state.value(key + "/known").toUInt();
        std::vector<std::string> headers;
        headers.push_back(kUserAgent);
        const QString etag = state.value(key + "/etag").toString();
        const QString modified = state.value(key + "/modified").toString();
        if (known && !etag.isEmpty())
            headers.push_back("If-None-Match: " + toStd(etag));
        if (known && !modified.isEmpty())
            headers.push_back("If-Modified-Since: " + toStd(modified));
        HeadSink sink(this);
        const HttpResult r = httpGet(toStd(show.feed), headers, kCaFile, kTimeoutMs, &sink);
        if (m_cancel)
            break;
        state.setValue("lastFeed", show.feed);
        if (r.status == 304 && r.error.empty())
            continue;
        const Feed feed = r.status == 200 && (sink.full || r.error.empty()) ? parseFeed(sink.body) : Feed();
        if (feed.episodes.isEmpty()) {
            ++errors;
            continue;
        }
        const uint now = QDateTime::currentDateTime().toTime_t();
        const NewEpisodes news = findNewEpisodes(feed.episodes, known, show.seen, now);
        // Saved before it is reported: rather miss a notification than repeat it for ever.
        state.setValue(key + "/known", news.known);
        // An episode that is dated in the future must be found again without a change in the feed.
        const bool waiting = feed.episodes.first().toMap().value("date").toUInt() > news.known;
        const bool keep = !waiting && (sink.full || feed.complete);
        state.setValue(key + "/etag", keep ? QString::fromUtf8(headerValue(r.headers, "etag").c_str()) : QString());
        state.setValue(key + "/modified", keep ? QString::fromUtf8(headerValue(r.headers, "last-modified").c_str()) : QString());
        if (news.count) {
            fresh += news.count;
            state.setValue("foundAt", now);
        }
        state.sync();
        if (news.count == 1)
            Q_EMIT found(show.title, news.newest);
        else if (news.count > 1) // the title is not inserted with arg(): it may contain "%1"
            Q_EMIT found(show.title, tr("%1 new episodes. Newest: ").arg(news.count) + news.newest);
    }
    if (!m_cancel) { // forget the shows that are no longer subscribed
        state.beginGroup("feeds");
        const QStringList old = state.childGroups();
        for (int i = 0; i < old.size(); ++i)
            if (!keys.contains(old.at(i)))
                state.remove(old.at(i));
        state.endGroup();
    }
    m_failed = m_cancel || errors > 0;
    m_summary = tr("%1 shows checked, %2 new episodes").arg(keys.size()).arg(fresh);
    if (errors)
        m_summary += ", " + tr("%1 not reachable").arg(errors);
}
