#ifndef PRAYERTIMESPARSER_H
#define PRAYERTIMESPARSER_H

#include <QJsonDocument>
#include <QDate>

#include <optional>
#include <variant>

enum JsonSuccess {EvkatFilesDoesNotExist, OnlineJsonFileIsOutOfDate};
enum class VakitKaynagi {Online, Offline};
using KalanVakit = int;

class PrayerTimesParser : public QObject
{
    Q_OBJECT
public:
    PrayerTimesParser(QObject *parent = nullptr);
    std::variant<int, JsonSuccess> kalanVakit();
    VakitKaynagi sonKaynak() const { return kaynak; }          // son basarili hesapta kullanilan dosya
    static std::optional<QDate> sonTarih(const QString& path); // dosyadaki en son gun; dosya yok/bozuksa nullopt
    static bool gecerliVakitJson(const QByteArray& data);      // indirilen icerik gercekten vakit listesi mi
    static QByteArray diyanetHtmldenJson(const QByteArray& html); // Diyanet sayfasindaki tum gunler (yil sonuna kadar); bugun yoksa bos
private:
    std::optional<KalanVakit> dosyadanKalan(const QString& path);
    int vakitleriCikar(const QJsonValue& value);
    int kalan(QStringList&& list);
    VakitKaynagi kaynak = VakitKaynagi::Online;
};

#endif // PRAYERTIMESPARSER_H
