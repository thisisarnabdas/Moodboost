#!/bin/sh

set -eu

ARCH=$(uname -m)
export ARCH
export OUTPATH=./dist
export OUTNAME="Moodboost-${APP_VERSION:-2.0.2}-anylinux-${ARCH}.AppImage"
export ADD_HOOKS="self-updater.hook"
export UPINFO="gh-releases-zsync|${GITHUB_REPOSITORY%/*}|${GITHUB_REPOSITORY#*/}|latest|*${ARCH}.AppImage.zsync"
export ICON=/usr/share/icons/hicolor/256x256/apps/moodboost.png
export DESKTOP=/usr/share/applications/io.moodboost.Moodboost.desktop
export MAIN_BIN=moodboost
export DEPLOY_OPENGL=1

# Deploy Moodboost, native Qt 6 Wayland + SVG plugins, and bundled Tor binary + GeoIP data via sharun.
# The AI runtime (MNN) is static-linked into libcompanion_qml_module.so, so
# there are no AI backend libraries to deploy.
# Qt loads several plugins by dlopen at runtime (TLS backend for HTTPS/Tor
# TLS, FFmpeg media backend for the Library player, xcb as the documented
# QT_QPA_PLATFORM fallback, xdg-desktop-portal for native dialogs/tray,
# network-information for companion download reachability, JPEG/GIF/WebP
# for Internet Archive thumbnails). None of those are DT_NEEDED of the
# binary, so dependency tracing alone does not bundle them; list them
# explicitly, skipping any that this build system does not provide.
set -- \
	/usr/bin/moodboost \
	/usr/bin/tor \
	/usr/share/tor \
	/usr/lib/qt6/qml \
	/usr/lib/qt6/plugins/iconengines \
	/usr/lib/qt6/plugins/imageformats/libqsvg.so \
	/usr/lib/qt6/plugins/platforms/libqwayland*.so \
	/usr/lib/qt6/plugins/wayland-shell-integration \
	/usr/lib/qt6/plugins/wayland-decoration-client \
	/usr/lib/qt6/plugins/wayland-graphics-integration-client
for _mb_payload in \
	/usr/lib/qt6/plugins/tls/libqopensslbackend.so \
	/usr/lib/qt6/plugins/multimedia/libffmpegmediaplugin.so \
	/usr/lib/qt6/plugins/platforms/libqxcb.so \
	/usr/lib/qt6/plugins/platformthemes/libqxdgdesktopportal.so \
	/usr/lib/qt6/plugins/networkinformation/libqnetworkmanager.so \
	/usr/lib/qt6/plugins/networkinformation/libqglib.so \
	/usr/lib/qt6/plugins/imageformats/libqjpeg.so \
	/usr/lib/qt6/plugins/imageformats/libqgif.so \
	/usr/lib/qt6/plugins/imageformats/libqwebp.so
do
	if [ -e "$_mb_payload" ]; then
		set -- "$@" "$_mb_payload"
	else
		echo "WARNING: optional Qt plugin not present, not deploying: $_mb_payload" >&2
	fi
done
quick-sharun "$@"

# Verify native Wayland + SVG QPA/icon plugins were bundled into AppDir
if ! find ./AppDir -name 'libqwayland*.so' | grep -q .; then
	echo "ERROR: Native Qt 6 Wayland platform plugin (libqwayland*.so) missing from AppDir!" >&2
	exit 1
fi
if ! find ./AppDir -name 'libqsvgicon.so' | grep -q .; then
	echo "ERROR: Qt 6 SVG icon plugin (libqsvgicon.so) missing from AppDir!" >&2
	exit 1
fi
echo "Verified native Qt 6 Wayland & SVG plugins in AppDir:"
find ./AppDir \( -name '*wayland*.so' -o -name '*svg*.so' \) | sort
# Warn (do not fail yet) if a dlopen-only plugin still did not land in the
# AppDir; promote to ERROR once a CI run confirms they bundle cleanly.
for _mb_plugin in libqopensslbackend.so libffmpegmediaplugin.so libqxcb.so; do
	if ! find ./AppDir -name "$_mb_plugin" | grep -q .; then
		echo "WARNING: $_mb_plugin missing from AppDir; the matching feature (TLS/media/xcb fallback) will not work in the AppImage" >&2
	fi
done

# Turn AppDir into DwarFS + uruntime portable Anylinux AppImage
quick-sharun --make-appimage

# Smoke-test the produced AppImage inside xvfb-run
quick-sharun --test ./dist/*.AppImage

ls -lh ./dist
(
	cd ./dist
	sha256sum "$OUTNAME" > "${OUTNAME}.sha256"
)
