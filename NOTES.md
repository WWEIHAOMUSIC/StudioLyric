# StudioLyric 迭代备忘录（待改天统一修改）

> 记录使用过程中的优化想法、参考资源与下一阶段规划，方便后续集中迭代。

---

## 一、UI 视觉与演唱体验优化（待改）

1. **增强「正在演唱行」的视觉聚焦与区分度**
   - **字号拉大**：进一步增大正在演唱行相对于上下预览句的字号比例（如切句时带柔和弹性缩放至上下文的 `1.35x ~ 1.5x`），拉开主次层级。
   - **颜色区隔**：让正在演唱行的基础文字颜色（未唱底色）与高亮扫色都和周围预览句产生明显区分（当前行更明亮鲜活、上下预览句适度降低饱和度与明度），让歌手余光也能一眼锁定主唱句。

---

## 二、参考工具与格式拓展

- **参考网站**：[歌词下载器 — 在线搜索并下载 LRC、TXT 和 SRT 歌词 | NotchMuse](https://notchmuse.com/zh/lyrics-downloader/)
  - 日常录音前可直接快速搜索下载 `.lrc` 歌词拖入 `StudioLyric`。
  - 后续可考虑为 `StudioLyric` 增加 **`.srt` 字幕格式导入/导出** 支持。

---

## 三、V2.1 规划待办

- **局域网无线提词屏（Wi-Fi Remote Display）**
  - 插件内嵌零依赖局域网 HTTP/SSE 服务 + 原生二维码弹窗；
  - 歌手在录音间用 iPad / 手机浏览器扫码即看 60fps 同步卡拉OK提词（零安装 App，支持无外网录音棚内网使用，与控制室主窗、独立副屏共用无锁状态快照）。

---

## 四、跨平台计划（Windows 版本）

> 基于 JUCE 8 + CMake 架构天然跨平台，后续只需补齐少量平台差异即可输出 Windows VST3（Studio One / Cubase Windows 版）与 Standalone `.exe`。

1. **CMake 构建配置适配（`CMakeLists.txt`）**
   - 区分 `if(APPLE)` 与 `elseif(WIN32)` 的 VST3 自动复制路径（Windows 标准目录为 `C:/Program Files/Common Files/VST3`，或提供本地输出目录免管理员权限冲突）。
   - 配置 MSVC 静态/动态运行时与 `/utf-8` 编译选项，确保中文字符串字面量无编码警告，支持 `x64`（可选 `ARM64`）。
2. **Windows 中文字体渲染（`Source/UI/LookAndFeel.h`）**
   - 新增 `#elif JUCE_WINDOWS` 分支，默认选用 `"Microsoft YaHei UI"`（微软雅黑 UI），配合 JUCE 8 Direct2D 硬件加速与高 DPI 缩放，保证中文歌词、标点与换气符号 `∨` 锐利清晰。
3. **GBK / GB18030 中文编码兜底（`Source/Model/LrcParser.cpp`）**
   - 新增 `#elif JUCE_WINDOWS` 分支，调用 Win32 `MultiByteToWideChar`（代码页 `54936` GB18030 / `936` GBK）自动转 UTF-8，避免旧版非 UTF-8 歌词文件乱码。
4. **编译与分发方式**
   - 可直接在本机 Windows（Visual Studio 2022 + CMake）编译，或配置 **GitHub Actions (`windows-latest`)** 实现 macOS 端写代码、云端自动构建 Windows `.vst3` / `.exe` 并用 Inno Setup 打包一键安装程序。
