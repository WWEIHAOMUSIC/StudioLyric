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

## 四、跨平台计划（Windows 版本，✅ 已于 V2.3.0 完成移植与云端自动构建）

> 基于 JUCE 8 + CMake 架构天然跨平台，已于 V2.3.0 完成 Windows 10/11 (`x64` Beta) 全量代码适配与 GitHub Actions (`windows-latest`) 云端自动构建打包。

- [x] **CMake 构建配置适配（`CMakeLists.txt`）**：区分 `if(APPLE)` / `else()` VST3 安装逻辑与 MSVC `/utf-8` + `NOMINMAX` 选项。
- [x] **Windows 中文字体渲染（`Source/UI/LookAndFeel.h`）**：新增 `#elif JUCE_WINDOWS` 指定 `"Microsoft YaHei UI"`。
- [x] **GBK / GB18030 中文编码兜底（`Source/Model/LrcParser.cpp`）**：新增 `#elif JUCE_WINDOWS` 调用 Win32 `MultiByteToWideChar`（936 / 54936 / 950 / 1252）。
- [x] **编译与分发**：已配置 GitHub Actions (`.github/workflows/build-windows.yml`) 云端自动构建 `StudioLyric.vst3` + `StudioLyric.exe` 并附带 `一键安装VST3.bat` 自动上传至 GitHub Release。
