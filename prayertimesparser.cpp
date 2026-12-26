#include "prayertimesparser.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTextStream>
#include <QDateTime>
#include <QDebug>
#include <QHash>
#include <QMap>
#include <QRegularExpression>
#include <QTextDocumentFragment>
#include <QFile>
#include <QDir>

extern QString evkatOnlinePath;
extern QString evkatOfflinePath;

extern const char* appName;

PrayerTimesParser::PrayerTimesParser(QObject* parent) : QObject(parent) {}

static QJsonArray okuDizi(const QString& path)
{
    // her saniye cagriliyor; yillik dosyayi yalnizca degistiginde yeniden ayristir
    struct Onbellek { QDateTime degisme; qint64 boyut = -1; QJsonArray dizi; };
    static QHash<QString, Onbellek> onbellek;

    const QFileInfo bilgi(path);
    Onbellek& o = onbellek[path];
    if (bilgi.exists() && o.boyut == bilgi.size() && o.degisme == bilgi.lastModified())
        return o.dizi;
    o = {};
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    o = {bilgi.lastModified(), bilgi.size(), doc.isArray() ? doc.array() : QJsonArray{}};   // Heroku'nun "No such app" HTML'i gibi bozuk icerik bos dizi olur
    return o.dizi;
}

QByteArray PrayerTimesParser::diyanetHtmldenJson(const QByteArray& html)
{
    static const QStringList aylar = {"Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran",
                                      "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık"};
    static const QStringList adlar = {"Imsak", "Gunes", "Ogle", "Ikindi", "Aksam", "Yatsi"};
    static const QRegularExpression satirRe("<tr[^>]*>(.*?)</tr>", QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression hucreRe("<td[^>]*>(.*?)</td>", QRegularExpression::DotMatchesEverythingOption);

    QMap<QDate, QJsonObject> gunler;    // haftalik, aylik ve yillik tablolar ayni gunleri icerir; tekrarlar elenir, sirali olur
    const QString sayfa = QString::fromUtf8(html);
    for (auto satir = satirRe.globalMatch(sayfa); satir.hasNext();)
    {
        const QString icerik = satir.next().captured(1);
        QStringList h;
        for (auto hucre = hucreRe.globalMatch(icerik); hucre.hasNext();)
            h << hucre.next().captured(1).trimmed();
        if (h.size() != 8)              // miladi tarih, hicri tarih, 6 vakit
            continue;
        // "24 Aralık 2026 Perşembe"; harfler HTML varligi (&#305;) olarak gelebiliyor
        const QStringList t = QTextDocumentFragment::fromHtml(h[0]).toPlainText().simplified().split(' ');
        if (t.size() < 3)
            continue;
        const QDate gun(t[2].toInt(), aylar.indexOf(t[1]) + 1, t[0].toInt());
        if (!gun.isValid())
            continue;
        QJsonObject o{{"MiladiTarihKisa", gun.toString("dd.MM.yyyy")}};
        bool gecerli = true;
        for (int i = 0; i < adlar.size(); ++i)
        {
            gecerli = gecerli && QTime::fromString(h[i + 2], "HH:mm").isValid();
            o.insert(adlar[i], h[i + 2]);
        }
        if (gecerli)
            gunler.insert(gun, o);
    }
    if (!gunler.contains(QDate::currentDate()))
        return {};
    QJsonArray dizi;
    for (const QJsonObject& o : std::as_const(gunler))
        dizi.append(o);
    return QJsonDocument(dizi).toJson(QJsonDocument::Compact);
}

bool PrayerTimesParser::gecerliVakitJson(const QByteArray& data)
{
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isArray() || doc.array().isEmpty())
        return false;
    const QJsonValue ilk = doc.array().first();
    return QDate::fromString(ilk["MiladiTarihKisa"].toString(), "dd.MM.yyyy").isValid()
        && QTime::fromString(ilk["Ogle"].toString(), "HH:mm").isValid();
}

std::optional<QDate> PrayerTimesParser::sonTarih(const QString& path)
{
    std::optional<QDate> enSon;
    for (const QJsonValue& v : okuDizi(path))
    {
        const QDate d = QDate::fromString(v["MiladiTarihKisa"].toString(), "dd.MM.yyyy");
        if (d.isValid() && (!enSon || d > *enSon))
            enSon = d;
    }
    return enSon;
}

template<typename InputIt, typename OutputIt, typename UnaryOperation, typename UnaryPredicate>
OutputIt transform_if(InputIt first, InputIt last, OutputIt dest, UnaryOperation op, UnaryPredicate pred)
{
    while (first != last)
    {
        const auto& val = *first;                                            // TODO: && olmasi dogru mu tam anlamadim ???
        if (pred(val))
            *dest++ = op(val);
        ++first;
    }
    return dest;
}
int PrayerTimesParser::kalan(QStringList&& list)
{
    auto toMinutes = [](const QString& vakit)
	{
        const auto time = QTime::fromString(vakit, "HH:mm");
        return time.hour() * 60 + time.minute();
	};
    const QTime time = QTime::currentTime();
	const int now_as_minutes = time.hour() * 60 + time.minute();

    QVector<int> listInt;

    auto f = [&toMinutes, &now_as_minutes](const QString& l){return toMinutes(l) >= now_as_minutes;};
    transform_if(list.begin(), list.end(), std::back_inserter(listInt), toMinutes, f);

    const int enUfagi = listInt.isEmpty() ? toMinutes(list.first()) : *std::min_element(listInt.begin(), listInt.end());
    const int sonuc = enUfagi - now_as_minutes;
    return sonuc < 0 ? sonuc + 60 * 24 : sonuc;
}

KalanVakit PrayerTimesParser::vakitleriCikar(const QJsonValue& value)
{
	const QString fajr = value["Imsak"].toString();
	const QString sunRise = value["Gunes"].toString();
	const QString zuhr = value["Ogle"].toString();
	const QString asr = value["Ikindi"].toString();
	const QString maghrib = value["Aksam"].toString();
	const QString isha = value["Yatsi"].toString();

    return kalan({fajr, sunRise, zuhr, asr, maghrib, isha});    // yuh. bunu && ile almisim. cahillik kotu bisey. edit: yanlis degilmis sanirim. life extension diye bisey varmis. edit: ama galiba performans açısından bisey degismiyor cunku &&'e bagladigimda life extension oluyor olmasi aslinda orda yeni bir nesne olustugu anlamina geliyor. edit: ismi de ogrenmistim aslinda: geçici nesne referansa baglandiginda temporary materialization oluyor.
}
std::optional<KalanVakit> PrayerTimesParser::dosyadanKalan(const QString& path)
{
    const QString bugun = QDate::currentDate().toString("dd.MM.yyyy");
    for (const QJsonValue& v : okuDizi(path))
    {
        if (v["MiladiTarihKisa"].toString() == bugun)
            return vakitleriCikar(v);
    }
    return std::nullopt;
}
std::variant<KalanVakit, JsonSuccess> PrayerTimesParser::kalanVakit()
{
    if (!QFileInfo::exists(evkatOnlinePath) && !QFileInfo::exists(evkatOfflinePath))
        return EvkatFilesDoesNotExist;

    // online dosya yok, bozuk ya da bugunu icermiyorsa offline'a dus
    if (const auto k = dosyadanKalan(evkatOnlinePath))
    {
        kaynak = VakitKaynagi::Online;
        return *k;
    }
    if (const auto k = dosyadanKalan(evkatOfflinePath))
    {
        kaynak = VakitKaynagi::Offline;
        return *k;
    }
    return OnlineJsonFileIsOutOfDate;
}
