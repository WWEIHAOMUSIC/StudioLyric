# StudioLyric 迭代备忘录

> 记录使用过程中的优化想法、参考资源与跨平台规划。

---

## 一、UI 视觉与演唱体验优化（✅ 已于 V2.1 完成）

- [x] **增强「正在演唱行」的视觉聚焦与区分度**
  - **字号拉大**：当前演唱行放大至 `1.20x`（切句带弹性缩放），上下预览句收细至 `0.48x ~ 0.62x`，主次层级反差拉满；
  - **颜色区隔**：正在演唱行未唱底色采用高对比亮白/深炭黑并带柔和聚光底衬胶囊，上下预览句压暗降低饱和度，一眼锁定主唱句。

---

## 二、参考工具与格式拓展（✅ SRT 已于 V2.1 完成）

- **参考网站**：[歌词下载器 — 在线搜索并下载 LRC、TXT 和 SRT 歌词 | NotchMuse](https://notchmuse.com/zh/lyrics-downloader/)
- [x] 支持 `.srt` 字幕格式拖放/导入（保留每句精确 `endSeconds` 扫色区间）以及 `.srt` 导出保存。

---

## 三、V2.1 局域网无线同步投屏（✅ 已于 V2.1 完成）

- [x] 插件内嵌零依赖跨平台局域网 HTTP 服务（`RemoteSyncServer`，托管于音频处理器，关闭 DAW 插件窗口也不断连）+ 标准 ISO 二维码生成弹窗（`QrCodeGenerator` + `RemoteCastPopup`）；
- [x] 内嵌单文件 60fps 移动端/iPad 网页提词端（零外网依赖、免装 App、同步逐字扫色、当前行放大与颜色区隔、REC 红灯、拍点倒数、独立字号/镜像/双行 KTV 与防熄屏）。

---

## 四、后续待办：跨平台计划（Windows 版本，暂缓）

> 基于 JUCE 8 + CMake 架构天然跨平台，后续需要时只需补齐少量平台差异即可输出 Windows VST3（Studio One / Cubase Windows 版）与 Standalone `.exe`（无线投屏网络层已采用跨平台 `juce::StreamingSocket`，无需重写）。

- [ ] **CMake 构建配置适配（`CMakeLists.txt`）**：区分 `if(APPLE)` / `elseif(WIN32)` VST3 安装目录与 MSVC `/utf-8` 选项。
- [ ] **Windows 中文字体渲染（`Source/UI/LookAndFeel.h`）**：新增 `#elif JUCE_WINDOWS` 指定 `"Microsoft YaHei UI"` + Direct2D 高 DPI。
- [ ] **GBK / GB18030 中文编码兜底（`Source/Model/LrcParser.cpp`）**：新增 `#elif JUCE_WINDOWS` 调用 Win32 `MultiByteToWideChar(54936, ...)`。
- [ ] **编译与分发**：本机 Visual Studio 2022 编译，或配置 GitHub Actions (`windows-latest`) 云端自动构建与打包。
