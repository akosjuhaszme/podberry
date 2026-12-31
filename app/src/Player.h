// SPDX-License-Identifier: MIT
// Lists audio files in the shared folders and plays them, remembering the
// position of every file.
#ifndef PLAYER_H
#define PLAYER_H

#include "Shuffle.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QVariantList>
#include <bb/multimedia/MediaError>
#include <bb/multimedia/MediaState>

namespace bb { namespace multimedia { class MediaPlayer; class NowPlayingConnection; } }

class Player : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList folders READ folders NOTIFY foldersChanged)
    // 0 audiobooks, 1 podcasts, 2 music and downloads; folders lists only this one.
    Q_PROPERTY(int section READ section WRITE setSection NOTIFY foldersChanged)
    // The file played last in the chosen section, "" if there is none.
    Q_PROPERTY(QString continuePath READ continuePath NOTIFY continueChanged)
    Q_PROPERTY(QString continueTitle READ continueTitle NOTIFY continueChanged)
    // Address of the picture stored in the file or next to it, empty if there is none.
    Q_PROPERTY(QString continueCover READ continueCover NOTIFY continueChanged)
    Q_PROPERTY(QString cover READ cover NOTIFY currentChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY foldersChanged)
    Q_PROPERTY(bool hasCurrent READ hasCurrent NOTIFY currentChanged)
    Q_PROPERTY(QString title READ title NOTIFY currentChanged)
    Q_PROPERTY(QString folderName READ folderName NOTIFY currentChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(int position READ position NOTIFY positionChanged)
    Q_PROPERTY(int duration READ duration NOTIFY positionChanged)
    Q_PROPERTY(QString positionText READ positionText NOTIFY positionChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY positionChanged)
    // Chosen sleep time in minutes, 0 = off, -1 = at the end of the file.
    Q_PROPERTY(int sleepChoice READ sleepChoice WRITE setSleepChoice NOTIFY sleepChanged)
    Q_PROPERTY(QString sleepText READ sleepText NOTIFY sleepChanged)
    Q_PROPERTY(int speedPercent READ speedPercent WRITE setSpeedPercent NOTIFY speedChanged)
    // For the section of the current file; audiobooks are never shuffled.
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(bool canShuffle READ canShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY logChanged)

public:
    explicit Player(QObject *parent = 0);

    QVariantList folders() const;
    int section() const { return m_section; }
    void setSection(int section);
    QString continuePath() const;
    QString continueTitle() const;
    QString continueCover() { return coverOf(continuePath()); }
    QString cover() { return coverOf(m_path); }
    QString currentPath() const { return m_path; }
    bool scanning() const { return m_scanning; }
    bool hasCurrent() const { return !m_path.isEmpty(); }
    QString title() const;
    QString folderName() const;
    bool playing() const { return m_playing; }
    int position() const { return int(m_pos); }
    int duration() const { return int(m_dur); }
    QString positionText() const;
    QString durationText() const;
    int sleepChoice() const { return m_sleepChoice; }
    void setSleepChoice(int minutes);
    QString sleepText() const;
    int speedPercent() const { return m_speed; }
    void setSpeedPercent(int percent);
    bool shuffle() const;
    void setShuffle(bool on);
    bool canShuffle() const;
    QString status() const { return m_status; }
    // Newest line first. Also written to Documents/PodBerry/log.txt.
    QString logText() const { return m_log.join("\n"); }

    static bool isFinished(const QString &path);
    // "Finished", "12:00 of 45:00", or "" for a file that was not started.
    static QString progressText(const QString &path);

    // Files of one folder: { path, title, description }.
    Q_INVOKABLE QVariantList files(const QString &folder) const;
    // Opens a file at its remembered position and starts it. Does nothing
    // more than resume when it is already the current file.
    Q_INVOKABLE void open(const QString &path);
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void skip(int ms);
    Q_INVOKABLE void seekTo(int ms);
    Q_INVOKABLE void nextFile();
    Q_INVOKABLE void previousFile();
    // Forgets the position of a file.
    Q_INVOKABLE void startOver(const QString &path);
    Q_INVOKABLE void setFinished(const QString &path);

public Q_SLOTS:
    void rescan();
    void showAudiobooks(); // after an import
    void log(const QString &text);

Q_SIGNALS:
    void foldersChanged();
    void continueChanged();
    void filesChanged();
    void currentChanged();
    void playingChanged();
    void positionChanged();
    void statusChanged();
    void sleepChanged();
    void speedChanged();
    void shuffleChanged();
    void logChanged();

private Q_SLOTS:
    void scan();
    void play();
    void pause();
    void onAcquired();
    void onPosition(unsigned int ms);
    void onDuration(unsigned int ms);
    void onState(bb::multimedia::MediaState::Type state);
    void onError(bb::multimedia::MediaError::Type error, unsigned int position);
    void onCompleted();
    void save();

private:
    void load(const QString &path, bool start);
    void startPlayback();
    bool prepareSource();
    void closeSource();
    void step(int direction, bool start = true);
    void shuffleStep(int direction, bool start, bool byUser);
    QStringList shuffleFiles();
    void applySpeed();
    bool sleepTimeOver() const;
    bool stillResuming(unsigned ms);
    void setStatus(const QString &text);
    void setPlaying(bool on);
    void updateSystemInfo();
    QStringList paths(const QString &folder) const;
    QString coverOf(const QString &path);
    static QString key(const QString &path);

    bb::multimedia::MediaPlayer *m_media;
    bb::multimedia::NowPlayingConnection *m_system;
    QVariantList m_allFolders;
    int m_section;
    bool m_scanning;
    QString m_path;       // current file
    QString m_key;        // its settings key
    QString m_status;
    bool m_playing;       // what the user wants to hear, not the engine's state
    bool m_prepared;      // the engine has the current file open
    bool m_opening;       // inside prepareSource()
    bool m_viaLink;       // .m4b opened through a link named .m4a
    unsigned m_pos;       // last trusted position
    bool m_moved;         // m_pos is newer than the saved position
    unsigned m_dur;
    unsigned m_resume;    // still has to jump here; 0 = done
    int m_resumeTries;    // seeks sent since playback started
    QTime m_seekTime;     // when the last of them was sent
    QStringList m_log;
    QTime m_lastSave;
    int m_sleepChoice;
    QDateTime m_sleepAt;  // for a choice in minutes
    int m_speed;          // percent
    Shuffle m_order;
    QString m_shuffleScope;     // folder the shuffled files come from
    QStringList m_shuffleFiles; // all of them, read once
    QHash<QString, QString> m_covers; // by path, also the files without one
};

#endif
