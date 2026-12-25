// SPDX-License-Identifier: MIT
#include "NetWorker.h"
#include "Feed.h"
#include "Http.h"
#include "HttpUtil.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTime>
#include <unistd.h>

namespace {

const char kCaFile[] = "app/native/assets/cacert.pem";
const char kUserAgent[] = "User-Agent: PodBerry/0.3 (BlackBerry 10)";
const int kTimeoutMs = 30000;
const int kMaxRestarts = 3; // each one downloads everything again
const int kMaxTextBytes = 24 * 1024 * 1024;

QString fromStd(const std::string &s) { return QString::fromUtf8(s.data(), int(s.size())); }

std::string toStd(const QString &s)
{
    const QByteArray b = s.toUtf8();
    return std::string(b.constData(), size_t(b.size()));
}

class TextSink : public HttpSink
{
public:
    explicit TextSink(NetWorker *w) : tooLarge(false), m_worker(w) {}
    bool begin(int, long long, const std::string &) { body.clear(); return true; }
    bool data(const char *bytes, size_t len)
    {
        if (body.size() + int(len) > kMaxTextBytes) {
            tooLarge = true;
            return false;
        }
        body.append(bytes, int(len));
        return !m_worker->stopRequested();
    }
    bool stopped() { return m_worker->stopRequested(); }
    QByteArray body;
    bool tooLarge;

private:
    NetWorker *m_worker;
};

// Writes to a file and can continue it after a lost connection.
class FileSink : public HttpSink
{
public:
    FileSink(NetWorker *w, const QString &path) : have(0), total(-1), changed(false), m_file(path), m_worker(w) {}
    bool open() { return m_file.open(QIODevice::WriteOnly | QIODevice::Truncate); }
    bool close()
    {
        const bool ok = m_file.flush();
        m_file.close();
        return ok;
    }

    bool begin(int status, long long length, const std::string &headers)
    {
        if (headerValue(headers, "content-type").compare(0, 5, "text/") == 0) {
            error = "The server sent a web page instead of the episode.";
            return false;
        }
        if (status == 206) {
            // "bytes 100-199/200": continue only the very same file at the right place.
            // Shows with changing adverts can have another length every time.
            const std::string range = headerValue(headers, "content-range");
            const size_t slash = range.find('/');
            const long long from = range.compare(0, 6, "bytes ") == 0 ? atoll(range.c_str() + 6) : -1;
            const long long size = slash != std::string::npos ? atoll(range.c_str() + slash + 1) : -1;
            if (from != have || size != total) {
                changed = true;
                return false;
            }
            return true;
        }
        have = 0;
        total = length;
        etag = headerValue(headers, "etag");
        return m_file.resize(0) && m_file.seek(0);
    }

    bool data(const char *bytes, size_t len)
    {
        if (m_file.write(bytes, qint64(len)) != qint64(len)) {
            error = "The file could not be written. Is the storage full?";
            return false;
        }
        have += (long long)len;
        if (m_shown.isNull() || m_shown.elapsed() > 1000) {
            m_shown.start();
            m_worker->report(int(have / 1024), total > 0 ? int(total / 1024) : 0);
        }
        return !m_worker->stopRequested();
    }

    bool stopped() { return m_worker->stopRequested(); }

    long long have, total;
    std::string etag;
    bool changed;
    QString error;

private:
    QFile m_file;
    NetWorker *m_worker;
    QTime m_shown;
};

} // namespace

void NetWorker::run(const QVariantMap &job)
{
    m_stop = false; // a late request meant the job before this one
    QVariantMap result;
    if (job.value("kind").toString() == "audio")
        fetchAudio(job, &result);
    else
        fetchText(job, &result);
    if (m_stop) {
        result.clear();
        result["stopped"] = true;
    }
    Q_EMIT done(job, result);
}

void NetWorker::fetchText(const QVariantMap &job, QVariantMap *result)
{
    std::vector<std::string> headers;
    headers.push_back(kUserAgent);
    if (!job.value("etag").toString().isEmpty())
        headers.push_back("If-None-Match: " + toStd(job.value("etag").toString()));
    if (!job.value("modified").toString().isEmpty())
        headers.push_back("If-Modified-Since: " + toStd(job.value("modified").toString()));
    TextSink sink(this);
    const HttpResult r = httpGet(toStd(job.value("url").toString()), headers, kCaFile, kTimeoutMs, &sink);
    if (sink.tooLarge) {
        (*result)["error"] = QString("The answer is too large.");
    } else if (!r.error.empty()) {
        (*result)["error"] = fromStd(r.error);
    } else if (r.status == 304) {
        (*result)["notModified"] = true;
    } else if (r.status != 200) {
        (*result)["error"] = QString("HTTP %1").arg(r.status);
    } else if (job.value("kind").toString() == "search") {
        (*result)["body"] = sink.body;
    } else {
        const Feed f = parseFeed(sink.body);
        if (!f.error.isEmpty())
            (*result)["error"] = f.error;
        (*result)["title"] = f.title;
        (*result)["author"] = f.author;
        (*result)["episodes"] = f.episodes;
        if (f.complete) { // otherwise ask for the whole feed again next time
            (*result)["etag"] = fromStd(headerValue(r.headers, "etag"));
            (*result)["modified"] = fromStd(headerValue(r.headers, "last-modified"));
        }
    }
}

void NetWorker::fetchAudio(const QVariantMap &job, QVariantMap *result)
{
    const QString path = job.value("path").toString();
    const QString part = path + ".part"; // not listed as audio while incomplete
    QDir().mkpath(QFileInfo(path).absolutePath());
    FileSink sink(this, part);
    if (!sink.open()) {
        (*result)["error"] = QString("The file could not be created.");
        return;
    }
    QString error;
    int failures = 0; // in a row, without any new data
    int restarts = 0;
    for (;;) {
        const long long before = sink.have;
        sink.changed = false;
        std::vector<std::string> headers;
        headers.push_back(kUserAgent);
        if (sink.have > 0 && sink.total > 0) {
            char range[64];
            snprintf(range, sizeof range, "Range: bytes=%lld-", sink.have);
            headers.push_back(range);
            if (!sink.etag.empty() && sink.etag.compare(0, 2, "W/") != 0)
                headers.push_back("If-Range: " + sink.etag);
        }
        const HttpResult r = httpGet(toStd(job.value("url").toString()), headers, kCaFile, kTimeoutMs, &sink);
        error = sink.error;
        if (m_stop || !error.isEmpty())
            break;
        if (sink.changed) {
            sink.have = 0; // start again from the beginning
            error = "The episode changed on the server.";
            if (++restarts > kMaxRestarts)
                break;
        } else if (r.error.empty()) {
            if (r.status != 200 && r.status != 206)
                error = QString("HTTP %1").arg(r.status);
            else if (sink.have == 0)
                error = "The server sent an empty file.";
            break;
        } else {
            error = fromStd(r.error);
        }
        failures = sink.have > before ? 0 : failures + 1;
        if (failures >= 4)
            break;
        for (int i = 0; i < 3 && !m_stop; ++i)
            sleep(1);
        if (m_stop)
            break;
    }
    if (!sink.close() && error.isEmpty())
        error = "The file could not be written. Is the storage full?";
    if (!m_stop && error.isEmpty()) {
        QFile::remove(path);
        if (!QFile::rename(part, path))
            error = "The file could not be renamed.";
    }
    if (m_stop || !error.isEmpty())
        QFile::remove(part);
    if (!error.isEmpty())
        (*result)["error"] = error;
}
