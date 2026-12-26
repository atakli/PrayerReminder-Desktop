# PrayerReminder
Windows ve Linux için bir sonraki namaz vaktine kalan süreyi gösteren uygulama.<br>
Prayer Reminder app, on Windows and Linux. It shows the remaining time to the next prayer.

Derlemek için gereken bağımlılıklar:<br>
* Qt - 6.4.1 (daha düşük bir versiyonun da çalışma ihtimali var ama ben bununla derledim)
* SingleApplication kütüphanesi ve singleapplication.h başlık dosyası

Vakitler seçili ilçe (`~/.namazVaktiHatirlatici/ayarlar.ini`) için Diyanet'in sayfasından (namazvakitleri.diyanet.gov.tr) tek seferde yıl sonuna kadar indirilir;
30 günden az kalınca kendisi yeniler. Diyanet'e ulaşılamazsa yedek kaynaktan (ezanvakti.emushaf.net) bir aylık vakit alınır.
Online dosya yoksa/bozuksa/eskiyse offline (koordinatla hesaplanan) vakitlere geçilir ve bildirilir. Offline dosya da 3 günden az kalınca yeniden hesaplanır.

Linux'ta kurulum: son release'teki `.deb` dosyasını indirip `sudo apt install ./NamazVaktiHatirlatici.deb` (`/opt/prayer-reminder`'a kurulur).
Yönetici yetkisi olmadan `~/.local/opt/prayer-reminder`'a kurmak için: `./guncelle.sh kur` (son release'i indirir) ya da `./guncelle.sh kur paket.deb`.
Programdaki "Yeni sürüm var mı?" da aynı betiği kullanır; yalnızca yeni bir release yayımlanınca haber verir.
`.deb` derlemek için (Docker gerekir): `./paketle.sh`

TODO:<br>
* Uygulama güncellendiği sırada açıksa inno setup'taki sonlandır'a basınca sonlandırmıyor. Task Manager'dan kapatmak gerekiyor. 
* beş ve altmış dakika süreleri değiştirilebilir olsun
* enlem boylamı otomatik alacak özellik ekle
* görev çubuğuna da simge ekleme seçeneği sun

Paketleme öncesinde yapılacaklar:
* .exe'yi bir klasöre alıp windeployqt yap.
* namazVakitFiles'ın içindeki version.txt'yi güncelle.
* inno setup'taki versiyon bilgisini güncelle ve inno setup scriptini çalıştır
* `./paketle.sh` ile .deb'i derle. Release'e önce .deb'i, sonra .exe'yi yükle: 1.8.9 ve öncesi Windows sürümleri ikinci dosyayı indirir
