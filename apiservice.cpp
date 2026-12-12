#include "apiservice.h"
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QDebug>
#include <QJsonArray>
#include <QNetworkReply>
#include <QJsonObject>

ApiService::ApiService(DatabaseManager *db, QObject *parent)
    : QObject(parent), database(db)
{
}

void ApiService::processQueue()
{
    auto items = database->getPendingQueue();

    for (auto &item : items)
    {
        QJsonDocument doc = QJsonDocument::fromJson(item.payload.toUtf8());
        QJsonObject json = doc.object();

        if (item.tipo == "colaborador")
        {
            sendColaborador(
                json["nome"].toString(),
                json["apelido"].toString(),
                json["data_nascimento"].toString(),
                std::vector<float>{},   // 🔥 CORRIGIDO
                json["uuid"].toString(),
                item.id
                );
        }

        if (item.tipo == "registo")
        {
            sendRegisto(
                json["uuid"].toString(),
                json["tipo"].toString(),
                json["colaborador_uuid"].toString(),
                item.id
                );
        }
    }
}
void ApiService::sendColaborador(const QString &nome,
                                 const QString &apelido,
                                 const QString &dataNasc,
                                 const std::vector<float> &embedding,
                                 const QString &uuid)
{
    QUrl url(baseUrl + "colaboradores");

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QJsonArray embArray;
    for (float v : embedding)
        embArray.append(v);

    QJsonObject json;
    json["nome"] = nome;
    json["apelido"] = apelido;
    json["data_nascimento"] = dataNasc;
    json["embedding"] = embArray;
    json["uuid"] = uuid;

    QNetworkReply *reply = manager.post(request, QJsonDocument(json).toJson());

    connect(reply, &QNetworkReply::finished, [=]() {

        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if (reply->error() != QNetworkReply::NoError || status != 200)
        {
            qDebug() << "❌ Falhou envio colaborador → vai para queue";

            QJsonObject payload;
            payload["nome"] = nome;
            payload["apelido"] = apelido;
            payload["data_nascimento"] = dataNasc;
            payload["uuid"] = uuid;

            database->insertSyncQueue("colaborador", QJsonDocument(payload).toJson());
        }

        reply->deleteLater();
    });
}
void ApiService::sendColaborador(const QString &nome,
                                 const QString &apelido,
                                 const QString &dataNasc,
                                 const std::vector<float> &embedding,
                                 const QString &uuid,
                                 int queueId)
{
    QUrl url(baseUrl + "colaboradores");

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QJsonArray embArray;
    for (float v : embedding)
        embArray.append(v);

    QJsonObject json;
    json["nome"] = nome;
    json["apelido"] = apelido;
    json["data_nascimento"] = dataNasc;
    json["embedding"] = embArray;
    json["uuid"] = uuid;

    QNetworkReply *reply = manager.post(request, QJsonDocument(json).toJson());

    connect(reply, &QNetworkReply::finished, [=]() {

        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if (reply->error() == QNetworkReply::NoError && status == 200)
        {
            qDebug() << "✔ Enviado colaborador";
            database->markAsSent(queueId);
        }
        else
        {
            qDebug() << "❌ Falhou envio colaborador";
        }

        reply->deleteLater();
    });
}

void ApiService::sendRegisto(const QString &uuid,
                             const QString &tipo,
                             const QString &colaborador_uuid,
                             int queueId)
{
    QUrl url(baseUrl + "registos");

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QJsonObject json;
    json["uuid"] = uuid;
    json["tipo"] = tipo.toLower(); // 🔥 garantir lowercase
    json["colaborador_uuid"] = colaborador_uuid;

    qDebug() << "📤 Enviar registo:" << QJsonDocument(json).toJson();

    QNetworkReply *reply = manager.post(
        request,
        QJsonDocument(json).toJson()
        );

    connect(reply, &QNetworkReply::finished, [=]() {

        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray response = reply->readAll();

        qDebug() << "📥 STATUS:" << status;
        qDebug() << "📥 RESPONSE:" << response;

        // ✅ sucesso OU duplicado (Laravel responde 200 também)
        if (reply->error() == QNetworkReply::NoError && status == 200)
        {
            qDebug() << "✔ Registo sincronizado";
            database->markAsSent(queueId);
        }
        else
        {
            qDebug() << "❌ Falhou envio registo:" << reply->errorString();
        }

        reply->deleteLater();
    });
}
void ApiService::fetchColaboradores()
{
    static bool syncing = false;

    if (syncing) {
        qDebug() << "⏳ Já está a sincronizar...";
        return;
    }

    syncing = true;

    QUrl url(baseUrl + "colaboradores/sync");
    QNetworkRequest request(url);

    QNetworkReply *reply = manager.get(request);

    connect(reply, &QNetworkReply::finished, [=]() {

        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray response = reply->readAll();

        qDebug() << "STATUS:" << status;
        qDebug() << "RAW:" << response;

        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "❌ NETWORK ERROR:" << reply->errorString();
            reply->deleteLater();
            syncing = false;
            return;
        }

        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(response, &error);

        if (error.error != QJsonParseError::NoError) {
            qDebug() << "❌ JSON ERROR:" << error.errorString();
            reply->deleteLater();
            syncing = false;
            return;
        }

        if (!doc.isArray()) {
            qDebug() << "❌ NÃO É ARRAY";
            reply->deleteLater();
            syncing = false;
            return;
        }

        QJsonArray array = doc.array();

        if (array.isEmpty()) {
            qDebug() << "✔ Sem dados para sincronizar";
            reply->deleteLater();
            syncing = false;
            return;
        }

        QSet<int> uniqueIds;

        for (const auto &item : array)
        {
            QJsonObject obj = item.toObject();
            QJsonObject payload = obj["payload"].toObject();

            database->upsertColaborador(
                payload["uuid"].toString(),
                payload["nome"].toString(),
                payload["apelido"].toString(),
                payload["data_nascimento"].toString()
                );

            int id = obj["id"].toInt();
            qDebug() << "ID recebido:" << id;

            if (id > 0) {
                uniqueIds.insert(id); // 🔥 evita duplicados
            }
        }

        qDebug() << "✔ Colaboradores sincronizados";

        // 🔥 CONFIRMAR NO LARAVEL
        if (!uniqueIds.isEmpty())
        {
            QJsonArray finalIds;
            for (int id : uniqueIds)
                finalIds.append(id);

            QJsonObject confirmJson;
            confirmJson["ids"] = finalIds;

            qDebug() << "A enviar confirmação:" << QJsonDocument(confirmJson).toJson();

            QNetworkRequest confirmReq(QUrl(baseUrl + "colaboradores/confirm"));
            confirmReq.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

            QNetworkReply *confirmReply = manager.post(
                confirmReq,
                QJsonDocument(confirmJson).toJson()
                );

            connect(confirmReply, &QNetworkReply::finished, [=]() {

                int status = confirmReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                QByteArray response = confirmReply->readAll();

                qDebug() << "CONFIRM STATUS:" << status;
                qDebug() << "CONFIRM RESPONSE:" << response;

                if (confirmReply->error() != QNetworkReply::NoError) {
                    qDebug() << "❌ ERRO CONFIRM:" << confirmReply->errorString();
                } else {
                    qDebug() << "✔ Sync confirmado no Laravel";
                }

                confirmReply->deleteLater();

                syncing = false; // 🔥 AQUI É QUE DEVE SER
            });
        }

        reply->deleteLater();

    });
}
