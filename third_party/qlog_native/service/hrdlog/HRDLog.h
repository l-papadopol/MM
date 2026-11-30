#ifndef QLOG_SERVICE_HRDLOG_HRDLOG_H
#define QLOG_SERVICE_HRDLOG_HRDLOG_H

#include <QObject>
#include <QSqlRecord>
#include "service/GenericQSOUploader.h"
#include "core/CredentialStore.h"

class QNetworkReply;
class QNetworkAccessManager;


class HRDLogBase : public SecureServiceBase<HRDLogBase>
{
protected:
    const static QString SECURE_STORAGE_KEY;

public:
    explicit HRDLogBase() {};
    virtual ~HRDLogBase() {};

    DECLARE_SECURE_SERVICE(HRDLogBase);

    static const QString getRegisteredCallsign();
    static const QString getUploadCode();
    static void saveUploadCode(const QString &newUsername, const QString &newPassword);
};

class HRDLogUploader : public GenericQSOUploader, private HRDLogBase
{
    Q_OBJECT

public:
    static QStringList uploadedFields;

    explicit HRDLogUploader(QObject *parent = nullptr);
    virtual ~HRDLogUploader();

    void uploadAdif(const QByteArray &data,
                    const QVariant &contactID,
                    bool update = false);
    void uploadContact(const QSqlRecord &record);
    virtual void uploadQSOList(const QList<QSqlRecord>& qsos, const QVariantMap &addlParams) override;

public slots:
    virtual void abortRequest() override;

protected:
    virtual void processReply(QNetworkReply* reply) override;

private:
    QNetworkReply *currentReply;
    QList<QSqlRecord> queuedContacts4Upload;
    bool cancelUpload;

    const QString API_LOG_UPLOAD_URL = "https://robot.hrdlog.net/NewEntry.aspx";
};

#endif // QLOG_SERVICE_HRDLOG_HRDLOG_H
