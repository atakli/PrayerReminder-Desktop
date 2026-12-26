#!/bin/bash
# Linux kurulumu ve güncellemesi. GitHub'daki son release'in .deb paketini kullanır.
#   guncelle.sh kontrol          yeni release var mı? (10: var, 0: güncel, diğer: hata)
#   guncelle.sh kur [paket.deb]  son release'i (ya da verilen paketi) kur, programı yeniden başlat
set -euo pipefail

API=${API:-https://api.github.com/repos/atakli/PrayerReminder-Desktop/releases/latest}
GUNLUK=$HOME/.namazVaktiHatirlatici/guncelleme.log
# Kurulu programın yanından çalışıyorsa orayı günceller, yoksa ev klasörüne kurar
burasi=$(dirname "$(readlink -f "$0")")
if [ -x "$burasi/prayerReminder" ]; then HEDEF=$burasi; else HEDEF=${HEDEF:-$HOME/.local/opt/prayer-reminder}; fi

release() { curl -fsSL --max-time 60 "$API"; }
# "v1.8.10-Linux" -> "1.8.10"
numara() { sed 's/^v//; s/-.*//' <<< "$1"; }

kontrol() {
    json=$(release)
    son=$(numara "$(sed -n 's/.*"tag_name": *"\([^"]*\)".*/\1/p' <<< "$json" | head -1)")
    [ -n "$son" ] || { echo "Release bilgisi okunamadı" >&2; exit 1; }
    kurulu=$(numara "$(cat "$HEDEF/version.txt" 2>/dev/null || echo 0)")
    [ "$son" != "$kurulu" ] || exit 0
    [ "$(printf '%s\n' "$son" "$kurulu" | sort -V | tail -1)" = "$son" ] || exit 0
    # .deb henüz yüklenmemişse haber verme
    grep -q '"browser_download_url": *"[^"]*\.deb"' <<< "$json" || exit 0
    exit 10
}

kur() {
    gecici=$(mktemp -d)
    trap 'rm -rf "$gecici"' EXIT
    paket=${1:-}
    if [ -z "$paket" ]; then
        json=$(release)
        adres=$(sed -n 's/.*"browser_download_url": *"\([^"]*\.deb\)".*/\1/p' <<< "$json" | head -1)
        [ -n "$adres" ] || { echo "Son release'te .deb yok"; return 1; }
        paket=$gecici/paket.deb
        curl -fSL --no-progress-meter --max-time 600 -o "$paket" "$adres"
    fi
    # paket bozuksa burada durur; kurulu sürüme dokunulmaz
    dpkg-deb -x "$paket" "$gecici/ic"
    ic=$gecici/ic/opt/prayer-reminder
    eksik=$(ldd "$ic/prayerReminder" | grep 'not found' || true)
    [ -z "$eksik" ] || { echo "Eksik kütüphane: $eksik"; return 1; }

    if [ "$HEDEF" = /opt/prayer-reminder ]; then
        # apt ile kurulmuş: paket yöneticisi güncellesin (parola sorar)
        chmod -R a+rX "$gecici"
        pkexec apt-get install -y "$(readlink -f "$paket")"
    else
        mkdir -p "$HEDEF"
        # çalışan dosyaların üzerine yazmamak için eskisi silinip konur
        cp -r --remove-destination "$ic/." "$HEDEF/"
    fi

    pkill -u "$USER" -x prayerReminder || true
    for _ in $(seq 50); do pgrep -u "$USER" -x prayerReminder >/dev/null || break; sleep 0.1; done
    setsid -f "$HEDEF/prayerReminder" </dev/null >/dev/null 2>&1
}

# Betik çalışırken kendi dosyası değişebilir; bash sonunu yeniden okumasın diye tek blokta biter
{
case "${1:-}" in
    kontrol) kontrol ;;
    kur)
        shift
        mkdir -p "$(dirname "$GUNLUK")"
        # Alt kabukta "set -e" geçerli kalsın diye "if kur" yerine durum ayrıca alınır
        set +e; (set -e; kur "$@") > "$GUNLUK" 2>&1; durum=$?; set -e
        if [ $durum -ne 0 ]; then
            tail -5 "$GUNLUK" >&2
            notify-send "Namaz Vakti Hatırlatıcı" "Güncelleme başarısız. Ayrıntı: $GUNLUK" 2>/dev/null || true
            exit 1
        fi
        notify-send "Namaz Vakti Hatırlatıcı" "Güncellendi: $(cat "$HEDEF/version.txt")" 2>/dev/null || true
        ;;
    *) sed -n '2,4p' "$0"; exit 2 ;;
esac
exit
}
