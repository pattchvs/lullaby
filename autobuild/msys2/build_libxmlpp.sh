#!/usr/bin/env bash
# MSYS2 no longer ships libxml++ 2.6, which Synfig requires: build it once and
# install it into the MinGW prefix.
set -e

VERSION=2.42.3
SHA256=74b95302e24dbebc56e97048e86ad0a4121fc82a43e58d381fbe1d380e8eba04

if pkg-config --exists libxml++-2.6; then
	exit 0
fi

echo " ======================= Compiling libxml++ ${VERSION} ======================= "
pacman -S --needed --noconfirm "${MINGW_PACKAGE_PREFIX}-meson"

workdir=$(mktemp -d)
cd "${workdir}"
wget "https://download.gnome.org/sources/libxml++/2.42/libxml++-${VERSION}.tar.xz"
echo "${SHA256}  libxml++-${VERSION}.tar.xz" | sha256sum -c -
tar xJf "libxml++-${VERSION}.tar.xz"

meson setup build "libxml++-${VERSION}" --prefix="${MINGW_PREFIX}" --buildtype=release \
	-Dmaintainer-mode=false -Dbuild-documentation=false \
	-Dbuild-examples=false -Dbuild-tests=false
meson install -C build
