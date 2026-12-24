# PodBerry

Native BlackBerry 10 (Cascades) player for podcasts and audiobooks that you copy to the phone. It remembers where you stopped in every file.

**A rooted BlackBerry 10 phone with Development Mode is required** to install the unsigned `.bar` (CI artifact `podberry-dev-bar`).

Status: **0.1.4 alpha**. Playback works on a BlackBerry Passport, also with the screen locked.

- Three sections, grouped by folder:
  - **Audiobooks**: `documents/PodBerry/Audiobooks` (one folder for each book)
  - **Podcasts**: `documents/PodBerry/Podcasts`
  - **Music**: the `music` and `downloads` folders
- PodBerry creates the first two on the phone. The same folders on the memory card, and top-level `audiobooks`, `books` and `podcasts` folders, work too.
- Files play in natural order (chapter 2 before chapter 10), and the next one starts by itself.
- Formats depend on the phone: MP3 and M4A/AAC are the safe choices. M4B (audiobook) files are listed too. Files with copy protection do not play.
- When you open a file again, it continues 30 seconds before the point where you stopped.
- A file keeps its position when you move it to another folder.
- Touch and hold a file to start it from the beginning or mark it as finished.
- **Log** in the menu shows what the player did. The same text is in `Documents/PodBerry/log.txt` (no file names).

No feed subscriptions yet: download episodes on a computer and copy them over.

License: MIT.
