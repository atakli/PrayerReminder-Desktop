#!/bin/bash
# Linux kurulumu ve güncellemesi.
#   guncelle.sh kontrol      depoda yeni sürüm var mı? (10: var, 0: güncel, diğer: hata)
#   guncelle.sh kur          son sürümü çek, derle, kur, programı yeniden başlat
#   guncelle.sh kur --yerel  çekmeden, eldeki kaynağı derleyip kur
set -euo pipefail

DAL=linux
HEDEF=${HEDEF:-$HOME/.local/opt/prayer-reminder}
GUNLUK=$HOME/.namazVaktiHatirlatici/guncelleme.log
burasi=$(dirname "$(readlink -f "$0")")
if [ -f "$burasi/linux.pro" ]; then KAYNAK=$burasi; else KAYNAK=$(cat "$burasi/kaynak.txt"); fi
cd "$KAYNAK"

cek() { GIT_TERMINAL_PROMPT=0 timeout 60 git fetch -q origin "+refs/heads/$DAL:refs/remotes/origin/$DAL"; }

kontrol() {
    cek
    kurulu=$(cat "$HEDEF/commit.txt" 2>/dev/null || echo yok)
    # depodaki son commit kurulu olanda zaten varsa güncel
    git merge-base --is-ancestor "origin/$DAL" "$kurulu" 2>/dev/null || exit 10
}

kur() {
    if [ "${1:-}" != --yerel ]; then
        cek
        [ "$(git branch --show-current)" = "$DAL" ] || { echo "Depo '$DAL' dalında değil: $KAYNAK"; return 1; }
        git merge -q --ff-only "origin/$DAL"
    fi
    mkdir -p build "$HEDEF"
    (cd build && qmake6 ../linux.pro && make -j"$(nproc)")
    # buraya ancak derleme başarılıysa gelinir; çalışan sürüm o ana kadar değişmez
    cp -r namazVakitFiles/. icon.png "$HEDEF/"
    sed -i 's/-Windows/-Linux/' "$HEDEF/version.txt"
    install -m755 build/prayerReminder guncelle.sh "$HEDEF/"
    echo "$KAYNAK" > "$HEDEF/kaynak.txt"
    git rev-parse HEAD > "$HEDEF/commit.txt"

    pkill -u "$USER" -x prayerReminder || true
    for _ in $(seq 50); do pgrep -u "$USER" -x prayerReminder >/dev/null || break; sleep 0.1; done
    setsid -f "$HEDEF/prayerReminder" </dev/null >/dev/null 2>&1
}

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
    *) sed -n '2,5p' "$0"; exit 2 ;;
esac
