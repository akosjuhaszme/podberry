// SPDX-License-Identifier: MIT
#include "Cover.h"

#include <QDir>
#include <QFile>
#include <stdio.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static QByteArray big(quint32 n)
{
    QByteArray b;
    for (int s = 24; s >= 0; s -= 8)
        b.append(char(n >> s));
    return b;
}
static QByteArray safe(quint32 n)
{
    QByteArray b;
    for (int s = 21; s >= 0; s -= 7)
        b.append(char((n >> s) & 0x7f));
    return b;
}
static QByteArray box(const char *name, const QByteArray &body) { return big(quint32(body.size() + 8)) + name + body; }
static QByteArray zeros(int n) { return QByteArray(n, '\0'); }

static QByteArray cover(const QByteArray &file)
{
    const QString path = QDir::tempPath() + "/podberry-cover-test";
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(file);
    f.close();
    const QByteArray out = embeddedCover(path);
    QFile::remove(path);
    return out;
}

static QByteArray id3(char version, char flags, const QByteArray &frames)
{
    return QByteArray("ID3") + version + '\0' + flags + safe(quint32(frames.size())) + frames + "audio";
}
static QByteArray apic(char type, const QByteArray &picture)
{
    return QByteArray(1, '\0') + "image/jpeg" + '\0' + type + "text" + '\0' + picture;
}
static QByteArray frame(const char *name, char version, char format, const QByteArray &body)
{
    return QByteArray(name) + (version == 4 ? safe(quint32(body.size())) : big(quint32(body.size()))) + '\0' + format + body;
}

int main()
{
    const QByteArray jpeg = QByteArray("\xff\xd8\xff\xe0", 4) + QByteArray(300, 'x');
    const QByteArray other = "another picture";

    // MP4: moov after the audio, as in many audiobooks
    const QByteArray ftyp = box("ftyp", "M4B ");
    const QByteArray ilst = box("ilst", box("\251nam", "x") + box("covr", box("data", big(13) + zeros(4) + jpeg)));
    const QByteArray hdlr = box("hdlr", zeros(24));
    const QByteArray moov = box("moov", box("mvhd", zeros(100)) + box("udta", box("meta", zeros(4) + hdlr + ilst)));
    CHECK(cover(ftyp + box("mdat", zeros(5000)) + moov) == jpeg);
    CHECK(cover(ftyp + big(1) + "mdat" + big(0) + big(16 + 50) + zeros(50) + moov) == jpeg);
    CHECK(cover(ftyp + box("moov", box("udta", box("meta", hdlr + ilst)))) == jpeg); // QuickTime
    CHECK(cover(ftyp + box("moov", box("mvhd", zeros(100)))).isEmpty());
    CHECK(cover(ftyp + big(3) + "moov").isEmpty());
    for (int n = 0; n < moov.size(); n += 7)
        CHECK(cover(ftyp + moov.left(n)).isEmpty());

    // ID3
    CHECK(cover(id3(3, 0, frame("TIT2", 3, 0, "title") + frame("APIC", 3, 0, apic(3, jpeg)))) == jpeg);
    CHECK(cover(id3(4, 0, frame("APIC", 4, 0, apic(3, jpeg)) + zeros(50))) == jpeg);
    CHECK(cover(id3(4, 0, frame("APIC", 4, 1, safe(5) + apic(3, jpeg)))) == jpeg);
    CHECK(cover(id3(3, 0, frame("APIC", 3, 0, apic(4, other)) + frame("APIC", 3, 0, apic(3, jpeg)))) == jpeg);
    CHECK(cover(id3(3, 0, frame("APIC", 3, 0, apic(4, other)))) == other);
    const QByteArray wide = QByteArray("\1image/png\0\3\xff\xfe" "a\0\0\0", 18);
    CHECK(cover(id3(3, 0, frame("APIC", 3, 0, wide + jpeg))) == jpeg);
    const QByteArray pic = QByteArray("\0JPG\3\0", 6) + jpeg;
    CHECK(cover(id3(2, 0, QByteArray("PIC") + big(quint32(pic.size())).mid(1) + pic)) == jpeg);
    const QByteArray unsync = QByteArray("\xff\0\xe0\xff\0\0", 6); // stands for ff e0 ff 00
    CHECK(cover(id3(4, char(0x80), frame("APIC", 4, 2, apic(3, unsync)))) == QByteArray("\xff\xe0\xff\0", 4));
    CHECK(cover(id3(3, 0, frame("TIT2", 3, 0, "title"))).isEmpty());
    CHECK(cover(id3(3, 0, "APIC" + big(0xffffffffu) + zeros(2))).isEmpty());
    CHECK(cover("ID3").isEmpty());
    CHECK(cover("").isEmpty());

    // FLAC
    const QByteArray flac = big(3) + big(10) + "image/jpeg" + big(0) + zeros(16) + big(quint32(jpeg.size())) + jpeg;
    const QByteArray info = QByteArray("fLaC") + '\0' + big(34).mid(1) + zeros(34);
    CHECK(cover(info + char(0x86) + big(quint32(flac.size())).mid(1) + flac) == jpeg);
    CHECK(cover(info + char(0x86) + big(4).mid(1) + "\xff\xff\xff\xff").isEmpty());

    if (!failures)
        printf("all tests passed\n");
    return failures ? 1 : 0;
}
