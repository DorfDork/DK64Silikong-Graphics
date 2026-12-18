@echo off
setlocal
cd /d "%~dp0"

set "PATH=C:\msys64\ucrt64\bin;%PATH%"

if not exist build mkdir build

clang -O2 -w -I ..\n64graphics -c ..\n64graphics\n64graphics.c -o build\n64graphics.o || exit /b 1
clang -O2 -w -I ..\n64graphics -c ..\n64graphics\utils.c -o build\n64graphics_utils.o || exit /b 1

clang++ -std=c++17 -O2 -Wall -mno-ms-bitfields -D_LANGUAGE_C -DF3DEX_GBI_2 ^
    -I ..\..\dk64_decomp\include\2.0L -I ..\..\include -I ..\n64graphics ^
    build.cpp dynos.cpp gfx.cpp main.cpp model.cpp read.cpp rt64.cpp tex.cpp utils.cpp ^
    build\n64graphics.o build\n64graphics_utils.o ^
    -static -fuse-ld=lld -o dynos.exe || exit /b 1

echo Built tools\dynos\dynos.exe
