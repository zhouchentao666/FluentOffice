@echo off
rem FluentOffice 一键构建脚本（Qt 6.12 mingw_64 + CMake + Ninja）
set QT_DIR=C:\Qt\6.12.0\mingw_64
set TOOLS=C:\Qt\Tools
set PATH=%TOOLS%\mingw1310_64\bin;%TOOLS%\CMake_64\bin;%TOOLS%\Ninja;%QT_DIR%\bin;%PATH%

cd /d "%~dp0"

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_DIR%" -DCMAKE_MAKE_PROGRAM="%TOOLS%\Ninja\ninja.exe"
if errorlevel 1 exit /b 1

cmake --build build
if errorlevel 1 exit /b 1

rem 部署 Qt 运行时（首次构建后执行一次即可）
if not exist "build\Qt6Widgets.dll" (
    %QT_DIR%\bin\windeployqt.exe --no-translations --no-system-d3d-compiler --no-opengl-sw build\FluentOffice.exe
)

echo.
echo Build OK: build\FluentOffice.exe
