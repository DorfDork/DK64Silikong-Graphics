@echo off
setlocal
cd /d "%~dp0"

set "PATH=C:\msys64\ucrt64\bin;%PATH%"
where clang >nul 2>nul && where ld.lld >nul 2>nul || (
    echo clang and ld.lld weren't found. Install them from the MSYS2 UCRT64 shell.
    echo     pacman -S mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld
    goto :failed
)

if not exist tools\dynos\dynos.exe (
    call tools\dynos\build.bat || goto :failed
)

tools\dynos\dynos.exe || goto :failed

set "PACKAGE_DIR=build\package"
if not exist "%PACKAGE_DIR%" mkdir "%PACKAGE_DIR%"
del /q "%PACKAGE_DIR%\*" 2>nul
.\RecompModTool.exe build\mod.toml "%PACKAGE_DIR%" || goto :failed

if not exist config.ini echo mods_dir=>config.ini
set "MODS_DIR="
for /f "usebackq tokens=1,* delims==" %%a in ("config.ini") do if /i "%%a"=="mods_dir" set "MODS_DIR=%%b"
if not defined MODS_DIR set "MODS_DIR=%CD%"
if not exist "%MODS_DIR%" (
    echo %MODS_DIR% doesn't exist. Fix the mods_dir line in config.ini
    goto :failed
)
copy /y "%PACKAGE_DIR%\*.nrm" "%MODS_DIR%\" >nul || goto :failed

echo.
echo Installed into %MODS_DIR%
exit /b 0

:failed
echo.
echo Build failed. Check the errors above.
pause
exit /b 1
