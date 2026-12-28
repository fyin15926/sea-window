#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app="build/海窗.app/Contents"
icons="build/Ocean.iconset"
mkdir -p "$app/MacOS" "$app/Resources" "$icons"
python3 -B bake.py "$@"
compile() { clang -arch arm64 -arch x86_64 -mmacosx-version-min=13.0 -O2 -Ibuild -Isea -Wall -Wextra -Wno-unused-parameter -Werror=implicit-function-declaration "$@"; }
compile -c ShoalClock.c -o build/ShoalClock.o
compile -c Music.c -o build/Music.o
compile -c MusicMode.c -o build/MusicMode.o
compile -fobjc-arc -c MusicInput.m -o build/MusicInput.o
compile -c Engine.c -o build/Engine.o
compile -fobjc-arc Artwork.m build/Engine.o -framework Cocoa -o build/art
build/art
for n in 16 32 128 256 512;do
    sips -Z "$n" build/mark.png --out "$icons/icon_$n"x"$n.png" >/dev/null
    sips -Z "$((n*2))" build/mark.png --out "$icons/icon_$n"x"$n@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$app/Resources/Ocean.icns"
cp Info.plist "$app/Info.plist"
ditto --norsrc --noextattr guide "$app/Resources/guide"
compile -fobjc-arc LetterWindow.m App.m build/Engine.o build/ShoalClock.o build/Music.o build/MusicMode.o build/MusicInput.o -framework CoreAudio -framework Cocoa -framework QuartzCore -framework WebKit -o "$app/MacOS/SeaWindow"
(
    cd link
    for arch in arm64 amd64; do
        CGO_ENABLED=0 GOOS=darwin GOARCH="$arch" go build -buildvcs=false -trimpath -ldflags="-s -w" -o "../build/SeaLink-$arch" .
    done
)
lipo -create build/SeaLink-{arm64,amd64} -output "$app/MacOS/SeaLink"
codesign --force --sign - "$app/MacOS/SeaLink"
codesign --force --sign - "build/海窗.app"
codesign --verify --strict --deep "build/海窗.app"
if [[ " $* " == *" --test "* ]];then
    compile MusicTests.c build/Music.o build/MusicMode.o build/Engine.o -framework CoreGraphics -o build/music-tests
    compile -DHOST SpeciesTests.c -framework CoreGraphics -o build/species-tests
    compile CrabTests.c -framework CoreGraphics -o build/crab-tests
    compile -fobjc-arc -DTESTING LetterWindow.m App.m build/Engine.o build/ShoalClock.o build/Music.o build/MusicMode.o build/MusicInput.o -framework CoreAudio -framework Cocoa -framework QuartzCore -framework WebKit -framework ImageIO -o build/test
fi
