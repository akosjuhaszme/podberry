# PodBerry

Native BlackBerry 10 (Cascades) player for podcasts and audiobooks that you copy to the phone. It remembers where you stopped in every file.

**A rooted BlackBerry 10 phone with Development Mode is required** to install the unsigned `.bar` (CI artifact `podberry-dev-bar`).

Status: **0.1.1 alpha**. Playback works on a BlackBerry Passport, also with the screen locked.

- Finds audio files in the `podcasts`, `audiobooks`, `music`, `downloads` and `books` folders of the phone and the memory card, grouped by folder.
- Files play in natural order (chapter 2 before chapter 10), and the next one starts by itself.
- Formats depend on the phone: MP3 and M4A/AAC are the safe choices. M4B (audiobook) files are listed too. Files with copy protection do not play.
- Touch and hold a file to start it from the beginning or mark it as finished.
- **Log** in the menu shows what the player did. The same text is in `Documents/PodBerry/log.txt` (no file names).

No feed subscriptions yet: download episodes on a computer and copy them over.

License: MIT.
