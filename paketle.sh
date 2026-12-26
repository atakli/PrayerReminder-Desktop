#!/bin/bash
# .deb paketini derler: build/NamazVaktiHatirlatici.deb
# Ubuntu 22.04 kabında derlenir ki 22.04 ve sonrasında çalışsın.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

if [ "${1:-}" != --kapta ]; then
    docker build -q -t prayer-reminder-derleme - <<'D'
FROM ubuntu:22.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    build-essential dpkg-dev qt6-base-dev qmake6 libgl1-mesa-dev
D
    exec docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/kaynak" prayer-reminder-derleme /kaynak/paketle.sh --kapta
fi

surum=$(sed 's/^v//; s/-.*//' namazVakitFiles/version.txt)
rm -rf build/deb build/debian
mkdir -p build/deb/DEBIAN build/debian
(cd build && qmake6 ../linux.pro && make -j"$(nproc)")

p=build/deb/opt/prayer-reminder
mkdir -p "$p" build/deb/usr/share/applications build/deb/etc/xdg/autostart
cp -r namazVakitFiles/. icon.png "$p/"
echo "v$surum-Linux" > "$p/version.txt"
install -m755 -s build/prayerReminder "$p/"
install -m755 guncelle.sh "$p/"

cat > build/deb/usr/share/applications/prayer-reminder.desktop <<M
[Desktop Entry]
Type=Application
Name=Namaz Vakti Hatırlatıcı
Comment=Sıradaki namaz vaktine kalan dakika
Exec=/opt/prayer-reminder/prayerReminder
Icon=/opt/prayer-reminder/icon.png
Categories=Utility;
Terminal=false
M
{ cat build/deb/usr/share/applications/prayer-reminder.desktop; echo X-GNOME-Autostart-Delay=20; } > build/deb/etc/xdg/autostart/prayer-reminder.desktop

# Bağımlılıkları dosyanın kendisinden çıkar
printf 'Source: prayer-reminder\n\nPackage: prayer-reminder\nArchitecture: amd64\n' > build/debian/control
bagimlilik=$(cd build && dpkg-shlibdeps -O "deb/opt/prayer-reminder/prayerReminder" | sed -n 's/^shlibs:Depends=//p')
cat > build/deb/DEBIAN/control <<M
Package: prayer-reminder
Version: $surum
Architecture: amd64
Maintainer: Emre ATAKLI <atakli@users.noreply.github.com>
Section: utils
Priority: optional
Depends: $bagimlilik, curl
Recommends: libnotify-bin
Homepage: https://github.com/atakli/PrayerReminder-Desktop
Description: Namaz Vakti Hatırlatıcı
 Sıradaki namaz vaktine kalan süreyi sistem tepsisinde gösterir.
M
chmod -R u=rwX,go=rX build/deb
dpkg-deb --root-owner-group -b build/deb build/NamazVaktiHatirlatici.deb
