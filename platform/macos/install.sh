#!/bin/sh
# SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later

set -e
here="$(cd "$(dirname "$0")" && pwd)"
target="$HOME/Library/Input Methods"

mkdir -p "$target"
killall DauThanh 2>/dev/null || true
rm -rf "$target/DauThanh.app"
cp -R "$here/DauThanh.app" "$target/"
xattr -dr com.apple.quarantine "$target/DauThanh.app" 2>/dev/null || true
"$target/DauThanh.app/Contents/MacOS/DauThanh" --enable
echo "Xong. Chọn Dấu Thanh ở biểu tượng bàn phím trên thanh menu."
