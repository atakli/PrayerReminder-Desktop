# PrayerReminder
Windows ve Linux için bir sonraki namaz vaktine kalan süreyi gösteren uygulama.<br>
Prayer Reminder app, on Windows and Linux. It shows the remaining time to the next prayer.

Derlemek için gereken bağımlılıklar:<br>
* Qt - 6.4.1 (daha düşük bir versiyonun da çalışma ihtimali var ama ben bununla derledim)
* UpdateController kütüphanesi ve updatecontroller.h başlık dosyası
* SingleApplication kütüphanesi ve singleapplication.h başlık dosyası

Vakitler seçili ilçe (`~/.namazVaktiHatirlatici/ayarlar.ini`) için Diyanet'in sayfasından (namazvakitleri.diyanet.gov.tr) tek seferde yıl sonuna kadar indirilir;
30 günden az kalınca kendisi yeniler. Diyanet'e ulaşılamazsa yedek kaynaktan (ezanvakti.emushaf.net) bir aylık vakit alınır.
Online dosya yoksa/bozuksa/eskiyse offline (koordinatla hesaplanan) vakitlere geçilir ve bildirilir. Offline dosya da 3 günden az kalınca yeniden hesaplanır.

Linux'ta kurulum: `sudo apt install qt6-base-dev qmake6 libgl1-mesa-dev`, sonra `./guncelle.sh kur`. Programdaki "Yeni sürüm var mı?" da aynı betiği kullanır (`linux` dalını çeker, derler, kurar, yeniden başlatır).

TODO:<br>
* Uygulama güncellendiği sırada açıksa inno setup'taki sonlandır'a basınca sonlandırmıyor. Task Manager'dan kapatmak gerekiyor. 
* beş ve altmış dakika süreleri değiştirilebilir olsun
* enlem boylamı otomatik alacak özellik ekle
* görev çubuğuna da simge ekleme seçeneği sun

Paketleme öncesinde yapılacaklar:
* .exe'yi bir klasöre alıp windeployqt yap.
* namazVakitFiles'ın içindeki version.txt'yi güncelle.
* inno setup'taki versiyon bilgisini güncelle ve inno setup scriptini çalıştır
