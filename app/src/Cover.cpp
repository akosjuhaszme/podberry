// SPDX-License-Identifier: MIT
#include "Cover.h"

#include <QFile>

namespace {

const qint64 kMaxPicture = 12 * 1024 * 1024;
const qint64 kMaxTag = 24 * 1024 * 1024;

// Big-endian number of the given number of bytes; 0 outside the data.
quint32 number(const QByteArray &b, int at, int bytes)
{
    if (at < 0 || at > b.size() - bytes)
        return 0;
    quint32 n = 0;
    for (int i = 0; i < bytes; ++i)
        n = (n << 8) | uchar(b.at(at + i));
    return n;
}

// ID3 sizes use only 7 bits of every byte.
quint32 syncsafe(const QByteArray &b, int at)
{
    const quint32 n = number(b, at, 4);
    return (n & 0x7f) | ((n >> 1) & 0x3f80) | ((n >> 2) & 0x1fc000) | ((n >> 3) & 0xfe00000);
}

// Looks for one box between from and to; its content is then between *from and *to.
bool enterBox(QFile &f, const char *name, qint64 *from, qint64 *to)
{
    qint64 at = *from;
    while (at + 8 <= *to) {
        if (!f.seek(at))
            return false;
        const QByteArray head = f.read(16);
        if (head.size() < 8)
            return false;
        qint64 size = number(head, 0, 4);
        int skip = 8;
        if (size == 1) {
            size = qint64((quint64(number(head, 8, 4)) << 32) | number(head, 12, 4));
            skip = 16;
        } else if (size == 0) {
            size = *to - at;
        }
        if (size < skip || size > *to - at)
            return false;
        if (head.mid(4, 4) == name) {
            *from = at + skip;
            *to = at + size;
            return true;
        }
        at += size;
    }
    return false;
}

QByteArray mp4Cover(QFile &f)
{
    qint64 from = 0, to = f.size();
    if (!enterBox(f, "moov", &from, &to) || !enterBox(f, "udta", &from, &to) || !enterBox(f, "meta", &from, &to))
        return QByteArray();
    // "meta" starts with 4 bytes of version and flags, except in QuickTime files.
    if (!f.seek(from))
        return QByteArray();
    if (f.read(8).mid(4) != "hdlr")
        from += 4;
    if (!enterBox(f, "ilst", &from, &to) || !enterBox(f, "covr", &from, &to) || !enterBox(f, "data", &from, &to))
        return QByteArray();
    from += 8; // type and language
    if (to <= from || to - from > kMaxPicture || !f.seek(from))
        return QByteArray();
    return f.read(to - from);
}

// Undoes ID3 unsynchronisation: a zero byte was put after every 0xff.
QByteArray resynced(const QByteArray &in)
{
    QByteArray out;
    out.reserve(in.size());
    for (int i = 0; i < in.size(); ++i) {
        out.append(in.at(i));
        if (uchar(in.at(i)) == 0xff && i + 1 < in.size() && in.at(i + 1) == 0)
            ++i;
    }
    return out;
}

// Picture frame: encoding, type of the image, picture type, description, data.
QByteArray id3Picture(const QByteArray &frame, bool v22, int *pictureType)
{
    int at = 4; // v2.2: encoding and three letters
    if (!v22) {
        const int end = frame.indexOf('\0', 1);
        if (end < 0)
            return QByteArray();
        at = end + 1;
    }
    if (at >= frame.size())
        return QByteArray();
    *pictureType = uchar(frame.at(at++));
    const bool wide = frame.at(0) == 1 || frame.at(0) == 2; // UTF-16 description
    const int step = wide ? 2 : 1;
    while (at + step <= frame.size() && (frame.at(at) != 0 || (wide && frame.at(at + 1) != 0)))
        at += step;
    return frame.mid(at + step);
}

QByteArray id3Cover(QFile &f)
{
    f.seek(0);
    const QByteArray head = f.read(10);
    const int version = head.size() == 10 ? head.at(3) : 0;
    const qint64 size = syncsafe(head, 6);
    if (version < 2 || version > 4 || size > kMaxTag)
        return QByteArray();
    const uchar flags = uchar(head.at(5));
    QByteArray tag = f.read(size);
    if ((flags & 0x80) && version < 4) // in 2.4 every frame says it for itself
        tag = resynced(tag);
    int at = 0;
    if ((flags & 0x40) && version == 3)
        at = int(qMin(number(tag, 0, 4), quint32(tag.size()))) + 4;
    else if ((flags & 0x40) && version == 4)
        at = int(syncsafe(tag, 0));

    const bool v22 = version == 2;
    const int headSize = v22 ? 6 : 10;
    QByteArray first;
    while (at >= 0 && at <= tag.size() - headSize && tag.at(at) != 0) {
        const quint32 length = v22 ? number(tag, at + 3, 3) : version == 4 ? syncsafe(tag, at + 4) : number(tag, at + 4, 4);
        const uchar format = v22 ? 0 : uchar(tag.at(at + 9));
        const QByteArray name = tag.mid(at, v22 ? 3 : 4);
        at += headSize;
        if (length > quint32(tag.size() - at))
            break;
        if (name == (v22 ? "PIC" : "APIC")) {
            QByteArray frame = tag.mid(at, int(length));
            const bool packed = version == 4 ? (format & 0x0c) : (format & 0xc0); // compressed or encrypted
            int extra = 0;
            if (version == 4)
                extra = ((format & 0x40) ? 1 : 0) + ((format & 0x01) ? 4 : 0);
            else if (format & 0x20)
                extra = 1;
            frame = frame.mid(extra);
            if (version == 4 && (format & 0x02))
                frame = resynced(frame);
            int type = 0;
            const QByteArray picture = packed || frame.isEmpty() ? QByteArray() : id3Picture(frame, v22, &type);
            if (type == 3 && !picture.isEmpty())
                return picture; // the front cover
            if (first.isEmpty())
                first = picture;
        }
        at += int(length);
    }
    return first;
}

QByteArray flacCover(QFile &f)
{
    qint64 at = 4;
    QByteArray first;
    for (;;) {
        if (!f.seek(at))
            return first;
        const QByteArray head = f.read(4);
        if (head.size() < 4)
            return first;
        const qint64 size = number(head, 1, 3);
        if ((head.at(0) & 0x7f) == 6) {
            const QByteArray block = f.read(size);
            // type, length + text of the image type, length + description, 16 bytes, length + data
            qint64 pos = 4;
            pos += 4 + qint64(number(block, int(pos), 4));
            if (pos < block.size())
                pos += 4 + qint64(number(block, int(pos), 4)) + 16;
            if (pos + 4 < block.size()) {
                const QByteArray picture = block.mid(int(pos) + 4, int(qMin(number(block, int(pos), 4), quint32(block.size()))));
                if (number(block, 0, 4) == 3)
                    return picture;
                if (first.isEmpty())
                    first = picture;
            }
        }
        if (head.at(0) & 0x80) // last block
            return first;
        at += 4 + size;
    }
}

} // namespace

QByteArray embeddedCover(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
    const QByteArray head = f.read(8);
    QByteArray picture;
    if (head.startsWith("ID3"))
        picture = id3Cover(f);
    else if (head.startsWith("fLaC"))
        picture = flacCover(f);
    else if (head.mid(4) == "ftyp")
        picture = mp4Cover(f);
    return picture.size() > kMaxPicture ? QByteArray() : picture;
}
