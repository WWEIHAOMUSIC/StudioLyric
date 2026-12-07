@echo off
chcp 65001 >nul
setlocal

echo ============================================================
echo   StudioLyric VST3 Installer (Windows x64)
echo   Weihao-music / 青岛伟豪音乐
echo ============================================================
echo.

:: Check Administrator privilege and elevate if needed
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Requesting Administrator permission to install into Common Files\VST3...
    echo 正在请求管理员权限以安装至系统 VST3 目录...
    powershell -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

set "SRC=%~dp0StudioLyric.vst3"
set "DEST=C:\Program Files\Common Files\VST3\StudioLyric.vst3"

if not exist "%SRC%" (
    echo [ERROR] StudioLyric.vst3 not found next to this script!
    echo [错误] 未在当前目录找到 StudioLyric.vst3，请先完整解压压缩包再运行。
    pause
    exit /b 1
)

if not exist "C:\Program Files\Common Files\VST3" (
    mkdir "C:\Program Files\Common Files\VST3"
)

if exist "%DEST%" (
    rmdir /s /q "%DEST%"
)

xcopy /E /I /Y "%SRC%" "%DEST%" >nul
if %errorlevel% equ 0 (
    echo [OK] Installed successfully to:
    echo      %DEST%
    echo.
    echo [成功] 已安装到系统 VST3 目录！
    echo 请重新打开 Studio One / Cubase 并扫描插件即可加载 StudioLyric。
) else (
    echo [ERROR] Copy failed. You can manually copy StudioLyric.vst3 into:
    echo         C:\Program Files\Common Files\VST3\
)

echo.
pause
