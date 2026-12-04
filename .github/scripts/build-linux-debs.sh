#!/usr/bin/env bash
# Run inside the target distribution. /src is a read-only checkout; /out holds the pair.
set -euo pipefail
qt_source=${1:?expected apt5 or apt6}
suffix=${2:-}
bash .github/scripts/install-linux-dependencies.sh "$qt_source" qml
apt-get -o Acquire::Retries=3 install -y --no-install-recommends \
    cmake dpkg-dev file libspdlog-dev ninja-build python3
qt_selection=()
if [[ $qt_source == apt5 ]]; then qt_selection=(-DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON); fi
cmake -S . -B /tmp/build -G Ninja "${qt_selection[@]}" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DFLUENT_QT_BUILD_EXAMPLES=OFF -DFLUENT_QT_BUILD_GALLERY=ON \
    -DFLUENT_QT_BUILD_SPATIAL=ON -DFLUENT_QT_BUILD_QML_BRIDGE=ON \
    -DFLUENT_QT_INSTALL=ON -DFLUENT_QT_ENABLE_GALLERY_PACKAGING=ON
desktop-file-validate /tmp/build/app/*.desktop
cmake --build /tmp/build --target fluent_qt_gallery --parallel 3
cpack --config /tmp/build/CPackConfig.cmake -G DEB -B /tmp/packages
python3 .github/scripts/verify-linux-debs.py /tmp/packages "${qt_source#apt}"
for file in /tmp/packages/*.deb; do
    filename=${file##*/}
    cp "$file" "/out/${filename%.deb}${suffix:+-$suffix}.deb"
done
