#!/bin/sh

set -eu

ARCH=$(uname -m)

echo "Installing package dependencies..."
echo "---------------------------------------------------------------"
pacman -Syu --noconfirm --needed \
	base-devel clang lld ccache cmake ninja pkgconf git curl wget file patchelf python tar gzip \
	strace xorg-server-xvfb zsync desktop-file-utils \
	qt6-base qt6-declarative qt6-svg qt6-wayland qt6-multimedia qt6-multimedia-ffmpeg qt6-tools \
	qt6ct kvantum lxqt-qtplugin \
	openssl tor

echo "Checking Qt version..."
echo "---------------------------------------------------------------"
QT_VERSION=$(qmake6 -query QT_VERSION)
case "$QT_VERSION" in
	6.12.*) ;;
	*)
		echo "Qt 6.12.x is required; found $QT_VERSION" >&2
		exit 1
		;;
esac

echo "Building Moodboost with Clang and lld..."
echo "---------------------------------------------------------------"
git config --global --add safe.directory '*'
CC=clang CXX=clang++ cmake -S . -B build -G Ninja \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_C_COMPILER=clang \
	-DCMAKE_CXX_COMPILER=clang++ \
	-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld \
	-DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld \
	-DCMAKE_MODULE_LINKER_FLAGS=-fuse-ld=lld \
	-DMOODBOOST_ENABLE_CCACHE=ON \
	-DMOODBOOST_VERSION="${APP_VERSION:-1.0}" \
	-DCMAKE_INSTALL_PREFIX=/usr
cmake --build build --parallel "$(nproc)"
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure -V
python3 tools/check_architecture.py

echo "Installing Moodboost to /usr..."
echo "---------------------------------------------------------------"
install -Dm755 build/moodboost /usr/bin/moodboost
install -Dm755 build/libmoodboost_qml_module.so /usr/lib/libmoodboost_qml_module.so
install -Dm755 build/libcompanion_qml_module.so /usr/lib/libcompanion_qml_module.so
install -d /usr/lib/qt6/qml/Moodboost /usr/lib/qt6/qml/App/Companion
cp -a build/qml/Moodboost/. /usr/lib/qt6/qml/Moodboost/
cp -a build/qml/App/Companion/. /usr/lib/qt6/qml/App/Companion/
# Strip first-party binaries (tests already ran against the unstripped build
# tree). System/Qt libraries are left to their packagers / debloated pkgs.
if command -v llvm-strip >/dev/null 2>&1; then
	llvm-strip --strip-unneeded /usr/bin/moodboost \
		/usr/lib/libmoodboost_qml_module.so \
		/usr/lib/libcompanion_qml_module.so \
		/usr/lib/qt6/qml/Moodboost/libmoodboost_qml_moduleplugin.so \
		/usr/lib/qt6/qml/App/Companion/libcompanion_qml_moduleplugin.so
else
	strip --strip-unneeded /usr/bin/moodboost \
		/usr/lib/libmoodboost_qml_module.so \
		/usr/lib/libcompanion_qml_module.so \
		/usr/lib/qt6/qml/Moodboost/libmoodboost_qml_moduleplugin.so \
		/usr/lib/qt6/qml/App/Companion/libcompanion_qml_moduleplugin.so
fi
ldconfig
install -Dm644 packaging/linux/io.moodboost.Moodboost.desktop \
	/usr/share/applications/io.moodboost.Moodboost.desktop
install -Dm644 resources/icons/app_logo.png \
	/usr/share/icons/hicolor/256x256/apps/moodboost.png
install -Dm644 packaging/linux/io.moodboost.Moodboost.metainfo.xml \
	/usr/share/metainfo/io.moodboost.Moodboost.metainfo.xml

echo "Installing debloated packages..."
echo "---------------------------------------------------------------"
get-debloated-pkgs --add-common --prefer-nano

# Write version to ~/version so appimagetool reads it automatically (per Anylinux AGENTS.md)
printf '%s\n' "${APP_VERSION:-1.0}" > ~/version
