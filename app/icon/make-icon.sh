#!/bin/sh
# Regenerates the app icons from lumen.svg: lumen.icns (macOS bundle) and lumen.png (window icon
# elsewhere); and the menu bar icon from menubar.svg. Needs rsvg-convert (Homebrew: librsvg) and, for the .icns, macOS's iconutil.
set -e
cd "$(dirname "$0")"
set_dir=$(mktemp -d)/lumen.iconset
mkdir -p "$set_dir"
for size in 16 32 128 256 512; do
    rsvg-convert -w $size -h $size lumen.svg -o "$set_dir/icon_${size}x${size}.png"
    rsvg-convert -w $((size * 2)) -h $((size * 2)) lumen.svg -o "$set_dir/icon_${size}x${size}@2x.png"
done
iconutil -c icns "$set_dir" -o lumen.icns
rsvg-convert -w 256 -h 256 lumen.svg -o lumen.png
rsvg-convert -w 18 -h 18 menubar.svg -o menubar.png
rsvg-convert -w 36 -h 36 menubar.svg -o menubar@2x.png
rm -rf "$(dirname "$set_dir")"
# iPad: one 1024 px square, the tile alone and opaque, without its edge line (iPadOS rounds the corners itself).
sed -e 's/viewBox="0 0 1024 1024"/viewBox="100 100 824 824"/' -e '/stroke="#ffffff"/d' lumen.svg \
    | rsvg-convert -w 1024 -h 1024 -b '#0c0e14' -o ../ios/Assets.xcassets/AppIcon.appiconset/icon-1024.png
