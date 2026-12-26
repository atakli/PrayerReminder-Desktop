#include "updatecontroller.h"
#include "httpmanager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFileInfo>
#include <QMessageBox>
#include <fstream>
#include <QFile>

UpdateController::UpdateController() : httpManager(std::make_unique<HttpManager>())	{}
UpdateController::~UpdateController() = default;

void UpdateController::setParameters(const QString &apiUrl, const QString &appName, const QString &downloadFileName, const QString& versionFileFullPath)
{
    this->apiUrl = apiUrl;
    this->appName = appName;
    this->downloadFileName = downloadFileName;
    this->versionFileFullPath = versionFileFullPath;
    isParametersSet = true;
}

void UpdateController::downloadFile(const QString& fileName, const QString& urlSpec)
{
    httpManager->downloadSynchronous(fileName, urlSpec);
}

QString UpdateController::readFile(const QString& fileName, QIODevice::OpenModeFlag flag)
{
	QFile file(fileName);
    if (!file.open(flag | QIODevice::Text))
    {
        QMessageBox::warning(nullptr, tr(appName.toStdString().c_str()), fileName + " açılamadı. Dosyayı kontrol edin. Güncelleme aracından çıkılıyor...");
        return "";
    }
    return file.readAll();
}
bool UpdateController::compareTagVersion(const QString& tagAtGithub, const QString& currentTag) // TODO: .'lar arasında birden fazla basamak olursa da çalışmalı
{
    osName = currentTag.contains("-") ? currentTag.split("-").last().trimmed() : "";
    auto parse = [](const QString& str){return str.mid(1).split("-").at(0).split(".");};
    auto makeIntVector = [parse](const QString& str)
    {
        std::vector<int> ivec;
        for (const auto& s : parse(str))
            ivec.emplace_back(s.toInt());
        return ivec;
    };

    return makeIntVector(tagAtGithub) > makeIntVector(currentTag);
}

void UpdateController::isNewVersionAvailable(bool tellIsUptodate)
{
    const QString apiPath = std::tmpnam(nullptr);
    const QString versionFileName = versionFileFullPath.isEmpty() ? "version.txt" : versionFileFullPath;
    if (!isParametersSet)
    {
		QMessageBox::warning(nullptr, tr(appName.toStdString().c_str()), "Güncelleme Kontrolcüsüne parametreler geçilmemiş\nGüncelleme olup olmadığını kontrol edebilmek için gerekli parametreleri geçip tekrar deneyin");
        return;
    }
    httpManager->downloadSynchronous(apiPath, apiUrl);
	if (httpManager->hasError)
		return;
    const QString saveData = readFile(apiPath);
    if (saveData.isEmpty()) return;
//	QJsonDocument loadDoc = QJsonDocument::fromVariant(saveData);
    const QJsonDocument loadDoc = QJsonDocument::fromJson(QByteArray::fromStdString(saveData.toStdString()));

	const QString currentTag = readFile(versionFileName);
    if (currentTag.isEmpty()) return;
    if(compareTagVersion(loadDoc["tag_name"].toString(), currentTag))               // TODO: version.txt'deki ile api.json'daki aynı olmasina ragmen yeni surum bulundu diyo
    {
        if (QMessageBox(QMessageBox::Question, appName, "Yeni sürüm bulundu\nİndirilelim mi?", QMessageBox::No | QMessageBox::Yes).exec() == QMessageBox::No)
		{
			return;
		}
//            https://github.com/atakli/EtkinlikKayit/releases/latest/download/EtkinlikKayit.zip
        // Release'te her sistemin paketi var (.exe, .deb); sıraya değil uzantıya bakılır
        const QString uzanti = "." + QFileInfo(downloadFileName).suffix();
        QString url;
        for (const auto& dosya : loadDoc["assets"].toArray())
        {
            const QString adres = dosya.toObject()["browser_download_url"].toString();
            if (adres.endsWith(uzanti, Qt::CaseInsensitive))
            {
                url = adres;
                break;
            }
        }
        qDebug() << "download url:" << url;
        if (url.isEmpty())
        {
            QMessageBox::warning(nullptr, appName, "Yeni sürümde bu sistem için paket (" + uzanti + ") bulunamadı.");
            return;
        }
        httpManager->downloadSynchronous(downloadFileName, url, true); // ismi PrayerReminder.zip'dan başka bişey olursa diye // TODO: 0'da sıkıntı olabilir
//        QString url = "https://github.com/atakli/PrayerReminder-Desktop/releases/latest/download/PrayerReminder-" + osName + ".zip";
    }
    else if (tellIsUptodate)
    {
        QMessageBox::information(nullptr, tr(appName.toStdString().c_str()), "Program güncel");
    }
}
