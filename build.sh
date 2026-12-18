#!/usr/bin/env bash
set -e
echo "Creating ./bin directory..."
mkdir -p ./bin

echo "Running RecompModTool..."
./RecompModTool ./build/mod.toml ./bin

echo "Zipping output file into ./bin..."
zip -j ./bin/dk64_silikong_graphics.zip ./bin/dk64_silikong_graphics.nrm

echo "Complete"
