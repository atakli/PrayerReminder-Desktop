#include "window.h"
#include "calcTimes.h"
#include "ui_sehirSecwindow.h"

#ifndef QT_NO_SYSTEMTRAYICON

#include <QDir>
#include <QFile>
#include <QMenu>
#include <QTimer>
#include <QDebug>
#include <QAction>
#include <QPainter>
#include <QFuture>
#include <QProcess>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QSettings>
#include <QMessageBox>
#include <QStyleFactory>
#include <QCoreApplication>

extern QString exePath;

const char* appName = "Namaz Vakti Hatırlatıcı";

template <typename T>   // sirf tatbik etmis olmak icin universal reference yaptim
static QString readFile(T&& fileName, QIODevice::OpenModeFlag flag = QIODevice::ReadOnly)
{
    QFile file(fileName);
    if (!file.open(flag | QIODevice::Text))
    {
        qCritical() << "cannot read " << fileName;
        return "";							// TODO: buraya girerse ne olcak?
    }
    return file.readAll();
}

QString evkatOnlinePath = "evkatOnline.json";
static const QString diyanetUrl = "https://namazvakitleri.diyanet.gov.tr/tr-TR/";   // tek sayfada yil sonuna kadarki butun gunler
static const QString yedekUrl = "https://ezanvakti.emushaf.net/vakitler/"; // yalniz bir aylik; https://github.com/furkantektas/EzanVaktiAPI#heroku-servisi-g%C3%BCncellemesi
constexpr int kalanGunEsigi = 30;           // dosyada bundan az gun kaldiysa gunde bir yenilemeyi dene
constexpr int acilGunEsigi = 3;             // bundan az kaldiysa yenidenDenemeDakika arayla dene
constexpr int yenidenDenemeDakika = 10;     // basarisiz indirmeden sonra bekleme
static QVariant ayarOku(const QString& anahtar)   // ayarlar.ini calisma dizininde: ~/.namazVaktiHatirlatici
{
    return QSettings("ayarlar.ini", QSettings::IniFormat).value(anahtar);
}
static void ayarYaz(const QString& anahtar, const QVariant& deger)
{
    QSettings("ayarlar.ini", QSettings::IniFormat).setValue(anahtar, deger);
}
static void bilgiVer(QMessageBox::Icon icon, const QString& metin)   // modal olmayan; acikken timer bloklanmasin
{
    auto* m = new QMessageBox(icon, appName, metin);
    m->setAttribute(Qt::WA_DeleteOnClose);
    m->setWindowModality(Qt::NonModal);
    m->show();
}
extern QString evkatOfflinePath;

Window::Window(QWidget* parent) : QWidget(parent), ui(std::make_shared<Ui::Window>())
{
	ui->setupUi(this);

#ifdef Q_OS_LINUX
    this->setMaximumHeight(200);
#endif
//    setWindowIcon(QIcon{"icon.png"});
    QFile::remove("version.txt");
    QFile::copy(exePath + "/version.txt", "version.txt");

    ulkeKodu = "2";		// Türkiye
    sehirKodu = "551";	// Kocaeli
    executeFileNames();

    createActions();
    createTrayIcon();

    if (!QFileInfo::exists(evkatOnlinePath) && !QFileInfo::exists(evkatOfflinePath))
        bolgeSec();

    update.setParameters("https://api.github.com/repos/atakli/PrayerReminder-Desktop/releases/latest", appName, "NamazVaktiHatirlatici.exe");
    surumKontrol(false);

    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &Window::showTime);
    timer->start(1000);

    // vakit dosyalarini aylik elle yenileme derdi olmasin: acilista ve saatte bir kontrol et
    QTimer *tazeleTimer = new QTimer(this);
    connect(tazeleTimer, &QTimer::timeout, this, &Window::vakitleriTazele);
    tazeleTimer->start(60 * 60 * 1000);
    QTimer::singleShot(0, this, &Window::vakitleriTazele);

    ui->koordinatGroupBox->setChecked(false);
	connect(ui->hesaplaButton, &QAbstractButton::clicked, this, &Window::downloadEvkat);
	connect(ui->ulke, SIGNAL(currentIndexChanged(int)), SLOT(fillCities(int)));
	connect(ui->sehir, SIGNAL(currentIndexChanged(int)), SLOT(fillTown(int)));
    connect(ui->ilce, SIGNAL(currentIndexChanged(int)), SLOT(executeIlceKodu(int)));
    connect(ui->quitButton, &QAbstractButton::clicked, []{exit(EXIT_SUCCESS);});
    connect(ui->updateButton, &QAbstractButton::clicked, this, [this]{surumKontrol(true);});
#ifdef Q_OS_WIN
    connect(ui->infoButton, &QAbstractButton::clicked, this, &Window::on_infoButtonClicked);
#elif defined(Q_OS_LINUX)
    ui->infoButton->setHidden(true);
#endif

	setWindowTitle(tr("Şehir Seçimi"));
	resize(400, 300);
}

void Window::on_infoButtonClicked()
{
    QMessageBox msgBox(QMessageBox::Question, appName, "Namaz Vakti Hatırlatıcısının simgesinin sağ alt köşedeki bildirim alanında görünür olmasını isterseniz Tamam'a basıp açılan pencereden \"Görev çubuğunda hangi simgelerin görüneceğini seçin.\" (\"Select which icons appear on the taskbar.\") yazısına tıklayıp prayerReminder.exe'yi etkinleştirin.", QMessageBox::Ok | QMessageBox::Abort);
    msgBox.setButtonText(QMessageBox::Ok, "Tamam");
    msgBox.setButtonText(QMessageBox::Abort, "Kapat");
    if (msgBox.exec() == QMessageBox::Ok)
    {
        std::system("start ms-settings:taskbar");
    }
}

void Window::on_instanceOpen(quint32 /*instanceId*/, QByteArray /*message*/)
{
    bolgeSec();
}
void Window::executeFileNames()
{
    ulkeFile =  exePath + "/ulkeler.txt";
    sehirFile = exePath + "/sehirler/" + ulkeKodu + ".txt";   // rastgele azerbaycani secmistim, cannot read sehirler/11639.txt falan dedi.
    ilceFile =  exePath + "/sehirler/" + sehirKodu + ".txt";
    // ayrica bi yeri sectikten sonra pencereyi kapatip tekrar acinca soyle oluyor, mesela: bermuda -> kocaeli -> gebze. yani ilki ayni kaliyor, diger ikisi degisiyor.
}

void Window::setIcon(std::variant<int, VakitStatus> kalanVakit) // bu fonsiyonun bir kisminin her saniye set edilmesi gereksiz sanki. o kisimlari static omurlu olabilir.
{
#ifdef Q_OS_LINUX                // TODO: hoş olmadı. zaten sıkıntı başka yerde sanırım, ubuntuyla ilgili bişey. bazen de (çoğu zaman) ikon ve message box'lar küçük çıkıyo
    QPixmap pixmap(25,25);
#else
    QPixmap pixmap(16,16);
#endif
    pixmap.fill(Qt::yellow);
    QPainter painter(&pixmap);
//    const QString string =  kalanVakit ? QString::number(kalanVakit.value()) : "X";
    const QString string = [&kalanVakit]
    {
        try {
            return QString::number(std::get<int>(kalanVakit));
        } catch (const std::bad_variant_access&) {
            return QString("X");
        }
    }();
    painter.drawText(pixmap.rect(), Qt::TextDontClip | Qt::AlignCenter, string);
    trayIcon->setIcon(pixmap);  // QIcon(pixmap) desen de oluyor
}

void Window::showMessage()
{
    static QMessageBox qmbox;
    [[maybe_unused]] static auto _ = []
    {
        qmbox.setWindowTitle("حي على الصلاة");
        qmbox.setText("5 dk'dan az kaldı!");
        qmbox.setWindowModality(Qt::NonModal);
        return 0;
    }();
    qmbox.show();
}
void Window::createActions()
{
	quitAction = new QAction(tr("&Çıkış"), this);
    connect(quitAction, &QAction::triggered, qApp, &QCoreApplication::quit);    // exit(0)'den farkli mi, hangisi daha iyi bak.
	sehirSecimiAction = new QAction(tr("&Şehir seç"), this);
	updateAction = new QAction(tr("&Yeni sürüm var mı?"), this);
    emailAction = new QAction(tr("&Gelistiriciye Yaz"), this);
//	connect(sehirSecimiAction, &QAction::triggered, this, &Window::bolgeSec);
	connect(sehirSecimiAction, SIGNAL(triggered()), this, SLOT(bolgeSec()));	// sanırım this'i kaldırınca da aynı mana
    connect(updateAction, &QAction::triggered, this, [this]{surumKontrol(true);});
	connect(this, &Window::son5Dk, this, &Window::showMessage);
}
void Window::ilkBolgeSecimi()
{
    fillCities(0);
    ui->sehir->setCurrentText("KOCAELİ");
    fillTown(51);
    ui->ilce->setCurrentText("GEBZE");
    executeIlceKodu(4);
}
void Window::fillCities(int ulkeIndex)
{
	executeFileNames();
    ulkeKodu = readFile(ulkeFile).split('\n').at(ulkeIndex).split("_").last();

	executeFileNames();
    const QStringList sehirler = readFile(sehirFile).split('\n');

	ui->sehir->clear();
    for (const auto& sehir : sehirler)
    {
        ui->sehir->addItem(sehir.split('_').at(0));
    }
}
void Window::fillTown(int sehirIndex)
{
    if(sehirIndex == -1)    // bu ne zaman -1 oluyo ya yazmaliydim bak hatirlamiyorum simdi. asagidaki fonksiyondaki hakeza
		return;
	executeFileNames();
    sehirKodu = readFile(sehirFile).split('\n').at(sehirIndex).split("_").last(); // 551
	executeFileNames();
    const QStringList ilceler = readFile(ilceFile).split('\n');

	ui->ilce->clear();
    for(const auto& ilce : ilceler)
	{
		ui->ilce->addItem(ilce.split('_').at(0));
	}
}
void Window::executeIlceKodu(int ilceIndex)
{
	if(ilceIndex == -1)
		return;
	executeFileNames();
    ilceKodu = readFile(ilceFile).split('\n').at(ilceIndex).split("_").last(); // 551
}
void Window::downloadEvkat()
{
    QString hasOfflineDownloaded = "";
    if (ui->koordinatGroupBox->isChecked() && !ui->boylamLineEdit->text().isEmpty() && !ui->enlemLineEdit->text().isEmpty())    // girilen sayiların gecerli olup olmadigi kontrolu
    {
        const double boylam = ui->boylamLineEdit->text().toDouble();
        const double enlem = ui->enlemLineEdit->text().toDouble();
        CalcTimes::offlineVakitleriHesapla(boylam, enlem);
        ayarYaz("boylam", boylam);
        ayarYaz("enlem", enlem);
        hasOfflineDownloaded = " ve offline vakitler hesaplandı";
    }
    ayarYaz("ilceKodu", ilceKodu);   // otomatik yenileme ayni ilceyi kullansin
    ui->textLabel->setText(ui->ilce->currentText() + " için vakitler indiriliyor" + hasOfflineDownloaded);
    vakitleriIndir(ilceKodu, true);
}
void Window::vakitleriIndir(const QString& ilce, bool elle, bool yedekKaynak)
{
    if (indiriliyor || ilce.isEmpty())
        return;
    indiriliyor = true;
    sonIndirmeDenemesi = QDateTime::currentDateTime();
    QNetworkRequest istek(QUrl((yedekKaynak ? yedekUrl : diyanetUrl) + ilce));
    istek.setTransferTimeout(30000);
    QNetworkReply* reply = nam.get(istek);
    connect(reply, &QNetworkReply::finished, this, [this, reply, ilce, elle, yedekKaynak]
    {
        reply->deleteLater();
        indiriliyor = false;
        const QByteArray cevap = reply->readAll();
        const QByteArray data = yedekKaynak ? cevap : PrayerTimesParser::diyanetHtmldenJson(cevap);
        QString hata;
        if (reply->error() != QNetworkReply::NoError)
            hata = reply->errorString();
        else if (!PrayerTimesParser::gecerliVakitJson(data))
            hata = "sunucudan gelen cevap vakit listesi degil";    // eskiden bu durumda HTML dosyaya yaziliyordu

        if (!hata.isEmpty() && !yedekKaynak)
        {
            qDebug() << "Diyanet'ten indirilemedi, yedek kaynak deneniyor:" << hata;
            vakitleriIndir(ilce, elle, true);
            return;
        }
        // yedek kaynak yalniz bir aylik verir; ayni ilcenin hala gecerli dosyasini onunla kisaltma
        const auto eldekiSon = PrayerTimesParser::sonTarih(evkatOnlinePath);
        const bool eldekiYeter = yedekKaynak && ayarOku("vakitIlcesi").toString() == ilce
            && eldekiSon && *eldekiSon >= QDate::currentDate().addDays(acilGunEsigi);
        if (hata.isEmpty() && !eldekiYeter)
        {
            QSaveFile f(evkatOnlinePath);   // yarim kalan yazma eski dosyayi bozmasin
            if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
                hata = "yazilamadi: " + evkatOnlinePath;
            else
                ayarYaz("vakitIlcesi", ilce);
        }
        sonIndirmeBasarisiz = !hata.isEmpty();
        if (sonIndirmeBasarisiz)
            qDebug() << "vakit indirme hatasi:" << hata;
        else
            isInformationDialogClosed = false;  // tekrar bozulursa yine haber ver
        if (elle)
        {
            const auto son = PrayerTimesParser::sonTarih(evkatOnlinePath);
            ui->textLabel->setText(sonIndirmeBasarisiz ? "Vakitler indirilemedi: " + hata
                : ui->ilce->currentText() + " için vakitler indirildi (son gün: " + (son ? son->toString("dd.MM.yyyy") : "?") + ")");
        }
    });
}
void Window::surumKontrol(bool elle)
{
#ifdef Q_OS_LINUX
    // Linux'ta hazir paket yok: guncelle.sh depodaki linux dalina bakar, istenirse derleyip kurar ve programi yeniden baslatir
    const QString betik = exePath + "/guncelle.sh";
    if (!QFileInfo::exists(betik))
    {
        if (elle)
            bilgiVer(QMessageBox::Warning, betik + " bulunamadı. Programı depodaki guncelle.sh ile kurun.");
        return;
    }
    auto* p = new QProcess(this);
    connect(p, &QProcess::finished, this, [p, betik, elle](int kod, QProcess::ExitStatus durum)
    {
        p->deleteLater();
        if (durum == QProcess::NormalExit && kod == 10)     // 10: yeni surum var
        {
            auto* m = new QMessageBox(QMessageBox::Question, appName, "Yeni sürüm bulundu.\nİndirilip kurulsun mu? Bitince program yeniden başlar.",
                                      QMessageBox::No | QMessageBox::Yes);
            m->setAttribute(Qt::WA_DeleteOnClose);
            connect(m, &QMessageBox::finished, m, [betik](int cevap)
            {
                if (cevap == QMessageBox::Yes)
                    QProcess::startDetached(betik, {"kur"});
            });
            m->show();
        }
        else if (kod != 0 || durum != QProcess::NormalExit)
        {
            const QString hata = QString::fromUtf8(p->readAllStandardError()).trimmed();
            qDebug() << "surum kontrolu basarisiz:" << hata;
            if (elle)
                bilgiVer(QMessageBox::Warning, "Yeni sürüm kontrol edilemedi:\n" + hata);
        }
        else if (elle)
            bilgiVer(QMessageBox::Information, "Program güncel");
    });
    p->start(betik, {"kontrol"});
#else
    update.isNewVersionAvailable(elle);
#endif
}
void Window::vakitleriTazele()
{
    const QDate bugun = QDate::currentDate();
    const QDate esik = bugun.addDays(acilGunEsigi);

    const auto onlineSon = PrayerTimesParser::sonTarih(evkatOnlinePath);
    const QString ilce = ayarOku("ilceKodu").toString();
    // dosya baska ilceye aitse (ya da eski surumden kalma bir aylik dosyaysa) hemen yenile
    const bool acil = !onlineSon || *onlineSon < esik || ayarOku("vakitIlcesi").toString() != ilce;
    const bool azaldi = acil || *onlineSon < bugun.addDays(kalanGunEsigi);
    const bool beklemeBitti = !sonIndirmeDenemesi.isValid()
        || sonIndirmeDenemesi.secsTo(QDateTime::currentDateTime()) >= (acil ? yenidenDenemeDakika : 24 * 60) * 60;
    if (azaldi && beklemeBitti)
        vakitleriIndir(ilce, false);

    // offline dosya daha once olusturulduysa (koordinat girildiyse) internet hic olmasa da gecerli kalsin
    const auto offlineSon = PrayerTimesParser::sonTarih(evkatOfflinePath);
    if (QFileInfo::exists(evkatOfflinePath) && (!offlineSon || *offlineSon < esik))
    {
        const QVariant boylam = ayarOku("boylam"), enlem = ayarOku("enlem");
        if (boylam.isValid() && enlem.isValid())
            CalcTimes::offlineVakitleriHesapla(boylam.toDouble(), enlem.toDouble());
        else
            CalcTimes::offlineVakitleriHesapla();   // varsayilan: Gebze
    }
}
void Window::bolgeSec()
{
    QStringList ulkeler = readFile(ulkeFile).split('\n');
	for(const QString& ulke : ulkeler)
	{
		ui->ulke->addItem(ulke.split('_').at(0));
	}
	ilkBolgeSecimi();
    show();
}

void Window::createTrayIcon()
{
    trayIconMenu = new QMenu(this);
	trayIconMenu->addAction(sehirSecimiAction);
	trayIconMenu->addSeparator();
	trayIconMenu->addAction(updateAction);
//	trayIconMenu->addAction(emailAction);
    trayIconMenu->addAction(quitAction);
//	trayIconMenu->addAction(aboutAction);   // su yaziyi koy uygun bi yere: Icon by dDara on freeicons.io (credits: diyerek)

    trayIcon = new QSystemTrayIcon(this);
    trayIcon->setContextMenu(trayIconMenu);
}

void Window::showTime()
{
    const auto result = ptp.kalanVakit();   // TODO: ayni isler her saniye yapiliyor! duzelt

    if (const int* kalanVakitPtr = std::get_if<int>(&result))
    {
        const int kalanVakit = *kalanVakitPtr;
        const bool offline = ptp.sonKaynak() == VakitKaynagi::Offline;
        trayIcon->setToolTip(QString(appName) + (offline ? " (offline vakitler)" : ""));
        if (offline && !offlineBildirildi)
        {
            offlineBildirildi = true;
            bilgiVer(QMessageBox::Information, "Online namaz vakitleri alınamadı. Koordinatla hesaplanan offline vakitlerden devam ediliyor.");
            vakitleriTazele();
        }
        else if (!offline)
            offlineBildirildi = false;

        if(kalanVakit <= 60)		// 60 dk'dan az kalmadıysa gösterme. bi de zaten ikiden fazla basamak göstermeye uygun değil ve gerek de yok
        {
            trayIcon->setVisible(true);
            setIcon(kalanVakit);
            if((kalanVakit <= 5) && (!kalanVakitBesOldu))
            {
                kalanVakitBesOldu = true;
                emit son5Dk();
            }
        }
        else
            trayIcon->setVisible(false);
        if(kalanVakit > 5)
            kalanVakitBesOldu = false;
        return;
    }

    setIcon(VakitError);
    trayIcon->setVisible(true);
    const JsonSuccess durum = std::get<JsonSuccess>(result);
    if (durum == EvkatFilesDoesNotExist && !bolgeSecShowed)
    {
        bolgeSecShowed = true;
        bolgeSec();
    }
    else if (durum == OnlineJsonFileIsOutOfDate)
    {
        vakitleriTazele();                  // once kendimiz yenilemeyi deneyelim (bekleme suresi icinde ise bir sey yapmaz)
        const bool ilceVar = !ayarOku("ilceKodu").toString().isEmpty();
        if (!isInformationDialogClosed && !indiriliyor && (sonIndirmeBasarisiz || !ilceVar))
        {
            isInformationDialogClosed = true;   // dialog acikken timer tekrar buraya girmesin
            bilgiVer(QMessageBox::Warning, "Namaz vakitleri güncellenemedi (internet yok veya bölge seçilmemiş).\n"
                "Bölge seçip Hesapla'ya basabilirsiniz; program ayrıca 10 dakikada bir kendisi deneyecek.");
            bolgeSec();
        }
    }
}

#endif
