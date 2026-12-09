@echo off
setlocal
set "VSLANG=1033"
cd /d "%~dp0"
if not defined QT_ROOT set "QT_ROOT=D:\QT\6.8.3\msvc2022_64"
if not exist "%QT_ROOT%\bin\qmake.exe" (echo Set QT_ROOT to the Qt MSVC x64 directory. & exit /b 2)
if not defined VSROOT if exist "D:\Program Files\VS\VC\Auxiliary\Build\vcvars64.bat" set "VSROOT=D:\Program Files\VS"
if not defined VSROOT for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT set "VSROOT=D:\Program Files\VS"
if not defined VSCMD_VER call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set "PATH=%QT_ROOT%\bin;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
if not defined DP_BUILD set "DP_BUILD=%CD%\build"
cmake -S . -B "%DP_BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_ROOT%" -DBUILD_TESTING=ON || exit /b 1
pwsh.exe -NoProfile -NonInteractive -File "%CD%\service\build.ps1" -Output "%DP_BUILD%" || exit /b 1
cmake --build "%DP_BUILD%" --parallel 6 || exit /b 1
"%QT_ROOT%\bin\windeployqt.exe" --release --no-translations --no-compiler-runtime --no-opengl-sw --qmldir "%CD%\qml" "%DP_BUILD%\DPcool.exe" || exit /b 1
copy /y "%QT_ROOT%\plugins\platforms\qoffscreen.dll" "%DP_BUILD%\platforms\qoffscreen.dll" >nul || exit /b 1
copy /y "%QT_ROOT%\bin\Qt6Test.dll" "%DP_BUILD%\Qt6Test.dll" >nul || exit /b 1
ctest --test-dir "%DP_BUILD%" --output-on-failure || exit /b 1
if not defined DP_PACKAGE_CACHE set "DP_PACKAGE_CACHE=%DP_BUILD%\nuget-cache"
if /i not "%1"=="deploy" exit /b 0
if not defined DP_DIST set "DP_DIST=%CD%\dist\DPcool"
if not exist "%DP_DIST%" mkdir "%DP_DIST%"
copy /y "%DP_BUILD%\DPcool.exe" "%DP_DIST%\DPcool.exe" >nul || exit /b 1
"%QT_ROOT%\bin\windeployqt.exe" --release --no-translations --no-compiler-runtime --qmldir "%CD%\qml" "%DP_DIST%\DPcool.exe" || exit /b 1
copy /y "%QT_ROOT%\plugins\platforms\qoffscreen.dll" "%DP_DIST%\platforms\qoffscreen.dll" >nul || exit /b 1
copy /y "%CD%\README.md" "%DP_DIST%\README.md" >nul || exit /b 1
if exist "%QT_ROOT%\..\Src\qtbase\LICENSES\LGPL-3.0-only.txt" (
  if not exist "%DP_DIST%\licenses" mkdir "%DP_DIST%\licenses"
  copy /y "%QT_ROOT%\..\Src\qtbase\LICENSES\*.txt" "%DP_DIST%\licenses\" >nul
)
pwsh.exe -NoProfile -NonInteractive -File "%CD%\service\build.ps1" -Output "%DP_DIST%" -Deploy || exit /b 1
echo Ready: "%DP_DIST%\DPcool.exe"
