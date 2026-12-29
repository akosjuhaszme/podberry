# PodBerry

Native BlackBerry 10 (Cascades) player for podcasts and audiobooks. It subscribes to podcasts, downloads episodes, plays files that you copy to the phone, and remembers where you stopped in every file.

**A rooted BlackBerry 10 phone with Development Mode is required** to install the unsigned `.bar` (CI artifact `podberry-dev-bar`).

Status: **0.4.0 alpha**. Playback works on a BlackBerry Passport, also with the screen locked. The notifications for new episodes (new in 0.4.0) have not been tried on a phone yet.

<p>
  <img src="docs/screenshots/player.png" width="270" alt="Player with speed and sleep timer">
  <img src="docs/screenshots/audiobooks.png" width="270" alt="Audiobooks section">
  <img src="docs/screenshots/podcasts.png" width="270" alt="Podcasts section">
</p>

Cover pictures belong to their owners and are not covered by the MIT license.

- Three sections, grouped by folder:
  - **Audiobooks**: `documents/PodBerry/Audiobooks` (one folder for each book)
  - **Podcasts**: `documents/PodBerry/Podcasts`
  - **Music**: the `music` and `downloads` folders
- PodBerry creates the first two on the phone. The same folders on the memory card, and top-level `audiobooks`, `books` and `podcasts` folders, work too.
- Files play in natural order (chapter 2 before chapter 10), and the next one starts by itself. A file placed directly in an audiobook folder counts as a whole book, so playback stops at its end.
- Formats depend on the phone: MP3 and M4A/AAC are the safe choices. M4B (audiobook) files are listed too. Files with copy protection do not play.
- When you open a file again, it continues 30 seconds before the point where you stopped.
- **Continue listening** above the list follows the section: it offers the file you played last there.
- Shows the cover picture stored in M4B, M4A, MP3 and FLAC files, or `cover.jpg` / `folder.jpg` from the same folder.
- A file keeps its position when you move it to another folder.
- Sleep timer (15 to 60 minutes, or the end of the file) and playback speed (0.8 to 2 times).
- Keys: Space play or pause, N next file, P previous file, F forward 30 s, R back 30 s (in the player); S find podcasts, R check for new episodes, C continue listening (in the library); T top and B bottom in the lists.
- The Active Frame on the home screen shows the cover picture, the title and the position.
- Touch and hold a file to start it from the beginning or mark it as finished.
- **Log** in the menu shows what the player did. The same text is in `Documents/PodBerry/log.txt` (no file names).

## Podcasts
- **Find podcasts** searches Apple's public podcast directory (free, no account). You can also enter the address of an RSS feed (`feed://` links work too) or a link to a show on podcasts.apple.com.
- Tap an episode to download it, tap it again to play it. Episodes are saved in `documents/PodBerry/Podcasts/<show>`.
- Feeds are checked when you start the app, at most every 6 hours, or with **Check for new episodes**.
- New episodes also appear as notifications in the Hub while the app is closed: a small background program looks at the feeds every 6 hours (or every 3 hours, or not at all; see **Settings**). It reads only the beginning of each feed (256 KB), downloads no episodes, and the first check of a show reports nothing.
- You can search and check for new episodes while a download is running.
- Downloads continue after a lost connection when the server allows it.
- HTTPS goes through a bundled Mbed TLS, because the phone's own TLS is too old for many servers.
- Not supported: shows that exist only inside one service (for example Spotify exclusives) and feeds that need a password.

License: MIT.
