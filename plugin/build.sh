#!/bin/sh
# Build FourthCamFov.asi (x86_64-windows-gnu) with zig 0.15.2.
set -eu
cd "$(dirname "$0")"
ZIG="${ZIG_EXE:-$HOME/workspace/tools/zig-x86_64-linux-0.15.2/zig}"
mkdir -p bin
# VISE SDK header, pinned revision + hash (same pin as GTA6Wheel build.ps1)
if [ ! -f bin/vise.h ]; then
  curl -fsSL -o bin/vise.h https://raw.githubusercontent.com/letilav0/VISE/a34372794d21f3e139d93ed9d341376dbcc5f2fe/sdk/include/vise.h
fi
echo "8669890f759dc2559b02cbb01e8a62228d955c7c85ab8d541126af6f586e1f20  bin/vise.h" | sha256sum -c -
"$ZIG" cc -target x86_64-windows-gnu -std=c11 -Wall -Wextra -Werror -Ibin -O2 -shared fourth_cam_fov.c -o bin/FourthCamFov.dll -luser32
cp bin/FourthCamFov.dll bin/FourthCamFov.asi
echo "Built bin/FourthCamFov.asi"
