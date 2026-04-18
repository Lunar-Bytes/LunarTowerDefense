#!/bin/bash
set -e

echo "---------------------------------------"
echo "🚀 Lunar Tower Defense: Build Started"
echo "---------------------------------------"

# Clean and Build
make clean
make

if [ -f *.nro ]; then
    echo "---------------------------------------"
    echo "✅ SUCCESS! LunarTowerDefense.nro is ready."
    echo "---------------------------------------"
else
    echo "❌ Build failed."
    exit 1
fi