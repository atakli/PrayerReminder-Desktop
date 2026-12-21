#include "prayertimesparser.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTextStream>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QDir>

extern QString evkatOnlinePath;
extern QString evkatOfflinePath;

extern const char* appName;

PrayerTimesParser::PrayerTimesParser(QObject* parent) : QObject(parent) {}

static QJsonArray okuDizi(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    return doc.isArray() ? doc.array() : QJsonArray{};      // Heroku'nun "No such app" HTML'i gibi bozuk icerik bos dizi olur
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
