@echo off
setlocal
cd /d "%~dp0"
set "WEBVIEW=%CD%\.build\webview2\1.0.3537.50"
set "NEEDSDK="
if not exist ".build\c\um\x64\User32.Lib" set NEEDSDK=1
if not exist "%WEBVIEW%\WebView2LoaderStatic.lib" set NEEDSDK=1
if defined NEEDSDK (
 powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0sdk.ps1"
 if errorlevel 1 exit /b 1
)
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH (echo MSVC C++ Build Tools are required. & exit /b 1)
set /p VCT=<"%VSPATH%\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt"
set "VC=%VSPATH%\VC\Tools\MSVC\%VCT%"
set "SDK=%CD%\.build\c"
set "INC=%SDK%\Include\10.0.22621.0"
set "PATH=%VC%\bin\Hostx64\x64;%SDK%\bin\10.0.22621.0\x64;%PATH%"
set "INCLUDE=%VC%\include;%INC%\ucrt;%INC%\shared;%INC%\um;%INC%\winrt;%WEBVIEW%"
set "LIB=%VC%\lib\x64;%SDK%\ucrt\x64;%SDK%\um\x64;%WEBVIEW%"
if not defined DRAWDREY_BUILD set "DRAWDREY_BUILD=0"
rc.exe /nologo /i src /d DRAWDREY_BUILD=%DRAWDREY_BUILD% /fo.build\drawdrey.res src\drawdrey.rc || exit /b 1
set "PROGRAM=Drawdrey.exe"
if /i "%~1"=="stage" set "PROGRAM=.build\Drawdrey.exe"
cl.exe /nologo /DDRAWDREY_BUILD=%DRAWDREY_BUILD% /utf-8 /std:c++17 /permissive- /W4 /EHsc /O2 /MT /DNDEBUG /DUNICODE /D_UNICODE /Fo.build\main.obj /Fe"%PROGRAM%" src\main.cpp .build\drawdrey.res /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /OPT:REF /OPT:ICF user32.lib gdi32.lib ole32.lib d2d1.lib dwrite.lib windowscodecs.lib comdlg32.lib shell32.lib uuid.lib dwmapi.lib bcrypt.lib winhttp.lib advapi32.lib || exit /b 1
