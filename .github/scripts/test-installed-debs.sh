#!/usr/bin/env bash
# Each invocation starts in a fresh image with the built artifacts mounted at /packages.
set -euo pipefail
mode=${1:?expected sdk, gallery or upgrade}
apt=(apt-get -o Acquire::Retries=3)
"${apt[@]}" update
sdk=(/packages/Fluent-Qt-UILib-*.deb)
gallery=(/packages/Fluent-Qt-Gallery-*.deb)
version=$(dpkg-deb -f "${sdk[0]}" Version)
if [[ $mode == sdk ]]; then
    "${apt[@]}" install -y --no-install-recommends "${sdk[0]}"
    test ! -e /usr/bin/fluent_qt_gallery
    dpkg-query -S /usr/include/FluentQt/FluentQt.h | grep -F 'fluent-qt-dev:'
    "${apt[@]}" install -y --no-install-recommends g++ cmake ninja-build
    cmake -S .github/integration -B /tmp/consumer -G Ninja \
        -DFLUENT_QT_INTEGRATION_MODE=INSTALLED -DCMAKE_BUILD_TYPE=Release
    cmake --build /tmp/consumer --parallel 2
    QT_QPA_PLATFORM=offscreen /tmp/consumer/fluentqt_external_integration
    exit
fi

if [[ $mode == upgrade ]]; then
    "${apt[@]}" install -y --no-install-recommends /legacy/*.deb
    test "$(dpkg-query -W -f='${Version}' fluent-qt-gallery)" = 1.13.0
    dpkg-query -S /usr/include/FluentQt/FluentQt.h | grep -F 'fluent-qt-gallery:'
elif [[ $mode != gallery ]]; then
    exit 2
fi

# Index only the two files from this build. Ask APT for Gallery alone so that
# its dependency and dpkg's handover of files are exercised in a real transaction.
"${apt[@]}" install -y --no-install-recommends apt-utils
mkdir -p /tmp/fluentqt-repo
cp "${sdk[0]}" "${gallery[0]}" /tmp/fluentqt-repo/
(cd /tmp/fluentqt-repo && apt-ftparchive packages . > Packages)
echo 'deb [trusted=yes] file:/tmp/fluentqt-repo ./' > /etc/apt/sources.list.d/fluentqt-ci.list
"${apt[@]}" update
"${apt[@]}" install -y --no-install-recommends "fluent-qt-gallery=$version"
for package in fluent-qt-dev fluent-qt-gallery; do
    test "$(dpkg-query -W -f='${Status} ${Version}' "$package")" = "install ok installed $version"
done
dpkg-query -S /usr/include/FluentQt/FluentQt.h | grep -F 'fluent-qt-dev:'
dpkg-query -S /usr/bin/fluent_qt_gallery | grep -F 'fluent-qt-gallery:'
test -s /usr/share/applications/com.fluentqt.gallery.desktop
test -s /usr/share/icons/hicolor/1024x1024/apps/com.fluentqt.gallery.png
if [[ $mode == gallery ]]; then
    kde_icons=libkf5iconthemes-bin
    if apt-cache show libkf6iconthemes-bin >/dev/null 2>&1; then kde_icons=libkf6iconthemes-bin; fi
    "${apt[@]}" install -y --no-install-recommends python3 xvfb xauth xdotool \
        imagemagick fonts-dejavu-core tesseract-ocr tesseract-ocr-eng python3-gi gir1.2-gtk-3.0 "$kde_icons"
    useradd --create-home viewer
    install -d -o viewer -g viewer /evidence/gui
    runuser -u viewer -- xvfb-run -a -s '-screen 0 1440x1000x24' \
        bash .github/scripts/verify-linux-gallery.sh /evidence/gui
fi
