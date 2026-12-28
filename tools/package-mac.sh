#!/bin/zsh
# Builds Lumen Home for release and wraps it, with Lumen Agent (from lumen-server), in a signed,
# notarized installer package.
#
#   tools/package-mac.sh [notary-profile]
#
# Needs the "Developer ID Application" and "Developer ID Installer" certificates in the keychain.
# With a notarytool keychain profile (xcrun notarytool store-credentials <name>), the package is
# also notarized and stapled; without one it's signed only, and Gatekeeper will warn on other Macs.
set -euo pipefail

ROOT=${0:A:h:h}
QT=${QT:-$HOME/Qt/6.7.2/macos}
BUILD=$ROOT/build-release
OUT=$ROOT/dist
PROFILE=${1:-${LUMEN_NOTARY_PROFILE:-}}
MIN_MACOS=13.0

identity() { security find-identity -v -p basic | sed -n "s/.*\"\(Developer ID $1: .*\)\"/\1/p" | head -1; }
APP_ID=$(identity Application)
PKG_ID=$(identity Installer)
[[ -n $APP_ID && -n $PKG_ID ]] || { echo "Developer ID Application and Installer certificates are needed." >&2; exit 1; }

VERSION=$(sed -n 's/^project(Lumen VERSION \([0-9.]*\).*/\1/p' $ROOT/CMakeLists.txt)
# Every installer carries its build number. Bump tools/build_number.macos and commit it before
# packaging a release; the number goes into the package's name and the app's CFBundleVersion.
BUILD_NUMBER=$(tr -d '[:space:]' < $ROOT/tools/build_number.macos)
[[ $BUILD_NUMBER == <-> ]] || { echo "tools/build_number.macos doesn't hold a number." >&2; exit 1; }
echo "Lumen $VERSION build $BUILD_NUMBER, signed as $APP_ID"

# Release build.
export PATH=$HOME/Qt/Tools/Ninja:$PATH
cmake -S $ROOT -B $BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$QT \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=$MIN_MACOS -DLUMEN_BUILD=$BUILD_NUMBER >/dev/null
cmake --build $BUILD --target lumen

# Copy the app, bundle Qt into it, and sign everything inside with the hardened runtime.
STAGE=$BUILD/stage
rm -rf $STAGE && mkdir -p $STAGE
cp -R "$BUILD/app/Lumen Home.app" $STAGE/
APP="$STAGE/Lumen Home.app"
$QT/bin/macdeployqt $APP -qmldir=$ROOT/app/qml

# The DDS Security plugins, when the app is built against a Nexus other than the installed one: its own
# libnexus_security.dylib goes in the bundle, where Lumen Home looks first (HubLink), because the plugin
# library must be from the same Nexus as the libnexus.a linked in. LUMEN_SECURITY_PLUGIN names the file.
# Without it, such an app loads /usr/local/lib's plugin and crashes as it joins the hub (build 28, 2026-12-28).
NEXUS_USED=$(sed -n 's/^nexus_DIR:[A-Z]*=//p' $BUILD/CMakeCache.txt)
if [[ $NEXUS_USED != /usr/local/* && -z ${LUMEN_SECURITY_PLUGIN:-} ]]; then
    echo "This build uses the Nexus in $NEXUS_USED, not the installed one: set LUMEN_SECURITY_PLUGIN to" >&2
    echo "that Nexus's libnexus_security.dylib." >&2
    exit 1
fi
if [[ -n ${LUMEN_SECURITY_PLUGIN:-} ]]; then
    cp $LUMEN_SECURITY_PLUGIN $APP/Contents/Frameworks/libnexus_security.dylib
    echo "Carries the security plugin from $LUMEN_SECURITY_PLUGIN"
fi

# macdeployqt copies whole import trees. Lumen uses the Basic style and none of 3D, PDF, the
# virtual keyboard, particles or timelines, so drop those, debug symbols, and then every Qt
# framework nothing left links to.
Q=$APP/Contents/Resources/qml/QtQuick
rm -rf $Q/{Particles,Pdf,Scene2D,Scene3D,VirtualKeyboard,Timeline,LocalStorage,Dialogs,tooling,NativeStyle} \
       $Q/Controls/{Fusion,Imagine,Material,Universal,iOS,macOS,Windows} \
       $APP/Contents/PlugIns/{geometryloaders,sceneparsers,renderers,sqldrivers,platforminputcontexts}
find $APP -name '*.dSYM' -prune -exec rm -rf {} +
python3 - $APP <<'EOF'
import pathlib, re, shutil, subprocess, sys
app = pathlib.Path(sys.argv[1])
frameworks = app / 'Contents/Frameworks'
# QML plugins live in PlugIns/quick, linked from their import folders: drop the ones left unlinked.
linked = {p.resolve() for p in (app / 'Contents/Resources/qml').rglob('*.dylib')}
for p in (app / 'Contents/PlugIns/quick').glob('*.dylib'):
    if p.resolve() not in linked:
        p.unlink()
def links(binary):
    out = subprocess.run(['otool', '-L', str(binary)], capture_output=True, text=True).stdout
    return set(re.findall(r'@rpath/(\w+)\.framework', out))
roots = [app / 'Contents/MacOS/Lumen Home'] + [p for p in app.rglob('*.dylib') if frameworks not in p.parents]
needed, todo = set(), set().union(*(links(b) for b in roots))
while todo:
    name = todo.pop()
    if name not in needed:
        needed.add(name)
        todo |= links(frameworks / f'{name}.framework/{name}')
for fw in frameworks.glob('*.framework'):
    if fw.stem not in needed:
        shutil.rmtree(fw)
EOF

# Sign from the inside out with the hardened runtime, then the app with its entitlements.
SIGN=(codesign --force --options runtime --timestamp --sign "$APP_ID")
find $APP/Contents -name '*.dylib' -type f -print0 | xargs -0 -n 20 $SIGN
for fw in $APP/Contents/Frameworks/*.framework; do $SIGN $fw; done
$SIGN --entitlements $ROOT/app/Lumen.entitlements $APP
codesign --verify --deep --strict $APP

# An installer that puts Lumen in /Applications, always there (not wherever a copy happens to be).
mkdir -p $OUT
COMPONENTS=$BUILD/components.plist
pkgbuild --analyze --root $STAGE $COMPONENTS >/dev/null
python3 - $COMPONENTS <<'EOF'
import plistlib, sys
with open(sys.argv[1], 'rb') as f:
    components = plistlib.load(f)
for c in components:
    c['BundleIsRelocatable'] = False
with open(sys.argv[1], 'wb') as f:
    plistlib.dump(components, f)
EOF
PKG=$OUT/Lumen-Home-$VERSION-build$BUILD_NUMBER.pkg
# Before it: Lumen.app, as Lumen Home was called before build 17, goes, so there's one app, not two,
# and an open Lumen Home quits; after it, the new one opens again for whoever had it open.
APP_SCRIPTS=$BUILD/app-scripts
rm -rf $APP_SCRIPTS && mkdir -p $APP_SCRIPTS
cat > $APP_SCRIPTS/preinstall <<'PREINSTALL'
#!/bin/sh
# Lumen Home was Lumen.app until build 17: remove that one (the same bundle id) if it's there.
OLD=/Applications/Lumen.app
if [ -d "$OLD" ] && [ "$(defaults read "$OLD/Contents/Info" CFBundleIdentifier 2>/dev/null)" = com.federateddesigns.lumen ]; then
    pkill -x Lumen 2>/dev/null || true
    rm -rf "$OLD"
fi
# A Lumen Home that's open would go on running the old build: ask it to quit (as a Quit from its menu
# would), give it 10 s, then end it, and note who had it open so postinstall opens the new one for them.
MARK=/private/tmp/com.federateddesigns.lumen.reopen
rm -f "$MARK"
for pid in $(pgrep -x "Lumen Home"); do
    user=$(ps -o user= -p "$pid" | tr -d ' ')
    uid=$(id -u "$user" 2>/dev/null) || continue
    echo "$user" >> "$MARK"
    launchctl asuser "$uid" sudo -u "$user" osascript -e 'tell application id "com.federateddesigns.lumen" to quit' \
        >/dev/null 2>&1 || true
done
n=0
while pgrep -x "Lumen Home" >/dev/null && [ $n -lt 20 ]; do sleep 0.5; n=$((n + 1)); done
pkill -x "Lumen Home" 2>/dev/null || true
exit 0
PREINSTALL
cat > $APP_SCRIPTS/postinstall <<'POSTINSTALL'
#!/bin/sh
# Open the new Lumen Home for whoever had the old one open when the install began (see preinstall).
MARK=/private/tmp/com.federateddesigns.lumen.reopen
if [ -f "$MARK" ]; then
    for user in $(sort -u "$MARK"); do
        uid=$(id -u "$user" 2>/dev/null) || continue
        launchctl asuser "$uid" sudo -u "$user" open -a "/Applications/Lumen Home.app" >/dev/null 2>&1 || true
    done
    rm -f "$MARK"
fi
exit 0
POSTINSTALL
chmod 755 $APP_SCRIPTS/preinstall $APP_SCRIPTS/postinstall
pkgbuild --root $STAGE --component-plist $COMPONENTS --identifier com.federateddesigns.lumen.pkg \
         --version $VERSION.$BUILD_NUMBER --install-location /Applications --scripts $APP_SCRIPTS \
         $BUILD/Lumen-component.pkg

# Lumen Agent: this Mac as one of the home's computers, reported to Lumen Hub from boot on. Built
# from the hub's repository (LUMEN_SERVER, default ../lumen-server) with cJSON linked in, and
# installed with its launchd daemon and scripts from there (packaging/macos).
SERVER=${LUMEN_SERVER:-${ROOT:h}/lumen-server}
AGENT_BUILD=$BUILD/agent
AGENT_NUMBER=$(tr -d '[:space:]' < $SERVER/packaging/agent_build_number.linux)
[[ $AGENT_NUMBER == <-> ]] || { echo "$SERVER/packaging/agent_build_number.linux doesn't hold a number." >&2; exit 1; }
AGENT_VERSION=$(sed -n 's/^project(lumen_hub VERSION \([0-9.]*\).*/\1/p' $SERVER/CMakeLists.txt)
echo "Lumen Agent $AGENT_VERSION build $AGENT_NUMBER"
cmake -S $SERVER -B $AGENT_BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=$MIN_MACOS \
      -DLUMEN_AGENT_STANDALONE=ON -DLUMEN_BUILD=$AGENT_NUMBER >/dev/null
cmake --build $AGENT_BUILD --target lumen-agent
if otool -L $AGENT_BUILD/lumen-agent | grep -qE '/opt/homebrew|/usr/local/(lib|opt)'; then
    echo "lumen-agent still links a library from Homebrew or /usr/local:" >&2
    otool -L $AGENT_BUILD/lumen-agent >&2
    exit 1
fi
AGENT_ROOT=$BUILD/agent-root
AGENT_SCRIPTS=$BUILD/agent-scripts
rm -rf $AGENT_ROOT $AGENT_SCRIPTS
mkdir -p $AGENT_ROOT/usr/local/libexec $AGENT_ROOT/Library/LaunchDaemons $AGENT_SCRIPTS
cp $AGENT_BUILD/lumen-agent $AGENT_ROOT/usr/local/libexec/
cp $SERVER/packaging/macos/com.federateddesigns.lumen-agent.plist $AGENT_ROOT/Library/LaunchDaemons/
cp $SERVER/packaging/macos/{preinstall,postinstall} $AGENT_SCRIPTS/
$SIGN --identifier com.federateddesigns.lumen-agent $AGENT_ROOT/usr/local/libexec/lumen-agent
pkgbuild --root $AGENT_ROOT --scripts $AGENT_SCRIPTS --identifier com.federateddesigns.lumen-agent.pkg \
         --version $AGENT_VERSION.$AGENT_NUMBER --install-location / --ownership recommended \
         $BUILD/LumenAgent-component.pkg

productbuild --package $BUILD/Lumen-component.pkg --package $BUILD/LumenAgent-component.pkg \
             --sign "$PKG_ID" --timestamp $PKG
rm $BUILD/Lumen-component.pkg $BUILD/LumenAgent-component.pkg

if [[ -n $PROFILE ]]; then
    xcrun notarytool submit $PKG --keychain-profile "$PROFILE" --wait
    xcrun stapler staple $PKG
    spctl --assess --type install -vv $PKG
else
    echo "Not notarized: pass a notarytool keychain profile to notarize."
fi
echo "Package: $PKG"
