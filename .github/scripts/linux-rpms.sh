#!/usr/bin/env bash
# Run from the checkout in a clean native Fedora or openSUSE build or test image.
set -euo pipefail
mode=${1:?expected build, sdk or gallery}
version=${2:?expected the CMake project version}
release=${3:?expected the distribution RPM release}
source /etc/os-release
case "$ID" in
    fedora)
        dist=fc$VERSION_ID
        install=(dnf -y --setopt=install_weak_deps=False install)
        local_install=(dnf -y --setopt=install_weak_deps=False --setopt=localpkg_gpgcheck=False install)
        repos=/etc/yum.repos.d
        gui=(xorg-x11-server-Xvfb xorg-x11-xauth dejavu-sans-fonts tesseract tesseract-langpack-eng shadow-utils
             python3-gobject gobject-introspection gtk3 kf6-kiconthemes)
        ninja=ninja-build
        ;;
    opensuse-leap)
        dist=lp${VERSION_ID//./}
        install=(zypper --non-interactive install --no-recommends)
        local_install=("${install[@]}" --allow-unsigned-rpm)
        repos=/etc/zypp/repos.d
        gui=(xorg-x11-server-Xvfb xvfb-run xauth dejavu-fonts tesseract-ocr tesseract-ocr-traineddata-eng shadow
             python3-gobject typelib-1_0-Gtk-3_0 kf6-kiconthemes-devel)
        ninja=ninja
        ;;
    *) echo "Unsupported RPM build image: $PRETTY_NAME" >&2; exit 2 ;;
esac
test "${release#*.}" = "$dist"
test "$(uname -m)" = x86_64
evr="$version-$release"
sdk="fluent-qt-devel-$evr.x86_64.rpm"
gallery="fluent-qt-gallery-$evr.x86_64.rpm"
echo "$PRETTY_NAME, $(uname -m), $mode, $evr"

if [[ $mode == build ]]; then
    "${install[@]}" rpm-build createrepo_c
    spec=/tmp/fluent-qt.spec
    sed -e "s/@VERSION@/$version/g" -e "s/@RELEASE@/$release/g" packaging/rpm/fluent-qt.spec.in > "$spec"
    # Only BuildRequires are queried before Qt is installed. Pin the actual Qt
    # version in the binary SDK once the distribution has resolved those packages.
    rpmspec --define 'fluentqt_qt_version 6.2' -q --buildrequires "$spec" > /tmp/build-requires
    mapfile -t requirements < /tmp/build-requires
    "${install[@]}" "${requirements[@]}"
    qt_version=$(rpm -q --whatprovides 'cmake(Qt6Widgets)' --qf '%{VERSION}')
    CMAKE_BUILD_PARALLEL_LEVEL=3 rpmbuild -bb "$spec" --define '_topdir /tmp/rpmbuild' \
        --define '_sourcedir /source' --define "fluentqt_qt_version $qt_version"
    files=(/tmp/rpmbuild/RPMS/*/*.rpm)
    test "${#files[@]}" -eq 2
    for filename in "$sdk" "$gallery"; do
        file="/tmp/rpmbuild/RPMS/x86_64/$filename"
        test "$(rpm -qp --qf '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}.rpm' "$file")" = "$filename"
        cp "$file" /out/
    done
    rpm -qp --requires "/out/$gallery" > /evidence/gallery-requires.txt
    grep -Fx "fluent-qt-devel$(rpm --eval '%{?_isa}') = $evr" /evidence/gallery-requires.txt
    grep -Fx 'hicolor-icon-theme' /evidence/gallery-requires.txt
    rpm -qp --requires "/out/$sdk" | grep -Fx "cmake(Qt6Widgets) >= $qt_version"
    (cd /out && sha256sum "$sdk" "$gallery") > /evidence/RPM_SHA256SUMS.txt
    createrepo_c /out
    exit
fi

cd /packages
sha256sum -c /evidence/RPM_SHA256SUMS.txt
cd /src
if [[ $mode == sdk ]]; then
    "${local_install[@]}" "/packages/$sdk"
    test ! -e /usr/bin/fluent_qt_gallery
    if rpm -q fluent-qt-gallery; then exit 1; fi
    libdir=$(rpm --eval '%{_libdir}')
    for path in /usr/include/FluentQt/FluentQt.h "$libdir/libFluentQt.a" "$libdir/cmake/FluentQt/FluentQtConfig.cmake"; do
        test "$(rpm -qf --qf '%{NAME}' "$path")" = fluent-qt-devel
    done
    "${install[@]}" binutils cmake gcc-c++ "$ninja"
    readelf --wide --section-headers "$libdir"/libFluentQt*.a > /tmp/sdk-sections
    if grep -Eq '[[:space:]]\.z?debug_info(\.dwo)?[[:space:]]' /tmp/sdk-sections; then
        echo "Installed release archives contain compiler debug information." >&2
        exit 1
    fi
    cmake -S .github/integration -B /tmp/consumer -G Ninja \
        -DFLUENT_QT_INTEGRATION_MODE=INSTALLED -DCMAKE_BUILD_TYPE=Release
    cmake --build /tmp/consumer --parallel 2
    QT_QPA_PLATFORM=offscreen /tmp/consumer/fluentqt_external_integration
elif [[ $mode == gallery ]]; then
    # Only the temporary file repository contains the two locally built RPMs.
    cat > "$repos/fluentqt-ci.repo" <<'REPO'
[fluentqt-ci]
name=FluentQt package verification
baseurl=file:///packages
enabled=1
gpgcheck=0
REPO
    "${install[@]}" fluent-qt-gallery
    for package in fluent-qt-devel fluent-qt-gallery; do
        test "$(rpm -q --qf '%{VERSION}-%{RELEASE}.%{ARCH}' "$package")" = "$evr.x86_64"
    done
    rpm -qf /usr/bin/fluent_qt_gallery /usr/share/applications/com.fluentqt.gallery.desktop \
        /usr/share/icons/hicolor/1024x1024/apps/com.fluentqt.gallery.png
    rpm -V fluent-qt-devel fluent-qt-gallery
    "${install[@]}" "${gui[@]}" python3 xdotool ImageMagick util-linux
    useradd --create-home viewer
    install -d -o viewer -g "$(id -gn viewer)" /evidence/gui
    runuser -u viewer -- xvfb-run -a -s '-screen 0 1440x1000x24' \
        bash .github/scripts/verify-linux-gallery.sh /evidence/gui
else
    echo "Unknown verification mode: $mode" >&2
    exit 2
fi
