# Changelog

All notable changes to **StudioLyric** by **Weihao-music (青岛伟豪音乐)** are documented in this file.

## [2.3.0] - 2026-12-07
### Added
- **Full Bilingual UI (English / 简体中文)**: Added `Source/Model/Localization.h` with automatic OS language detection on first launch (`AppLanguage::Auto`) and instant one-click switching (`EN / 中文`) in the sidebar footer and Appearance drawer.
- Localized all desktop UI surfaces (top toolbar, sidebar, karaoke stage, empty states, countdown lamps, HUD, appearance panel, smart paste overlay, Tap-to-Sync workbench, lyric editor table, detached Booth Window, Wireless Cast popover, and About & Support panel).
- **Bilingual Wireless iPad Web Client**: Synchronizes language with the DAW plugin automatically (even when the plugin UI window is closed) and adds an independent `EN / 中文` toggle in the mobile control bar.
- **Afdian (爱发电) Support Channel**: Integrated `https://ifdian.net/a/weihaomusic` into the About & Support popup, `.github/FUNDING.yml`, Issue templates, and bilingual READMEs alongside Ko-fi (`https://ko-fi.com/weihaomusic`).
- **Windows 10/11 (`x64` Beta) Cross-Platform Port & CI**: Added MSVC `/utf-8` CMake configuration, `"Microsoft YaHei UI"` font support, Win32 `MultiByteToWideChar` GBK/GB18030/Big5 fallback decoding, Windows LAN IP prioritization, one-click `一键安装VST3.bat`, and automated GitHub Actions (`windows-latest`) release packaging.

## [2.2.1] - 2026-12-07
### Added
- Official open-source release under **GNU AGPLv3** with bilingual documentation (`README.md` / `README_CN.md`), GitHub Issue templates, and native `.github/FUNDING.yml` (Ko-fi & GitHub Sponsors).
- Centralized brand and link configuration in `Source/AppConfig.h` (`Weihao-music` / `青岛伟豪音乐`).
- Subtle **"About & Support"** (`关于与支持 ☕`) entry at the bottom of the collapsible sidebar (completely hidden in Clean Mode and Booth Window), presenting an embedded offline WeChat Official Account QR code (`青岛伟豪唱片`), Ko-fi link, and GitHub Releases checker.

### Changed
- Updated CMake project metadata (`VERSION 2.2.1`, `COMPANY_NAME "Weihao-music"`, `BUNDLE_ID "com.weihaomusic.studiolyric"`).

## [2.2.0] - 2026-12-06
### Added
- **Whole-Line Highlight Mode (`整行`)**: Lights up the active line cleanly without word-by-word sweep jitter.
- **Smart Paste Auto-Formatter (`Cmd+V`)**: Cleans raw pasted lyrics, strips numbering/extra spaces, detects section markers & singer roles, extracts parenthetical vocal cues, and optionally splits long lines at punctuation.
- **Tap-to-Sync Workbench (`敲点`)**: One-pass live lyric timing for original songs with `-150ms` human reaction compensation, `E` phrase-end marking, and undo.
- **Manual Line Stepping**: Arrow keys (`↑`/`↓`) and mouse wheel control for untimed lyrics, synchronized to the detached booth window and iPad wireless client.

### Fixed
- Refined pre-count and interlude countdown engine so countdown lamps only trigger before intro entry (`>= 2.0s`) and after genuine silent interludes (`>= 4.0s` after phrase end), never mid-phrase.

## [2.1.0] - 2026-12-06
### Added
- **Zero-Dependency LAN QR Wireless Casting**: Built-in `RemoteSyncServer` hosted in the audio processor (stays connected even when the plugin UI closes), pure C++ ISO QR generator, and offline 60fps mobile/iPad browser client.
- **Active-Line Spotlight & Zoom**: Scales the currently singing line (`1.20x`) with a subtle spotlight backdrop and crisp contrast against desaturated preview lines.
- **SubRip `.srt` Support**: Drag-and-drop import (preserving exact `endSeconds`) and `.srt` export.

## [2.0.0] - 2026-12-06
### Added
- Complete dark studio UI overhaul with collapsible sidebar, section navigator, and 5 studio color presets.
- Enhanced Word-by-Word LRC (`<mm:ss.xx>`) & NetEase YRC parser with UTF-8 / GB18030 / GBK / Big5 encoding detection.
- DAW REC ON AIR pulsing border, beat-locked countdown lamps, singer group badges, breath mark (`∨`) highlights, detached Booth Window, and horizontal teleprompter mirror flip.
