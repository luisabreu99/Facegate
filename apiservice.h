#ifndef APISERVICE_H
#define APISERVICE_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QJsonObject>
#include <vector>
#include "databasemanager.h"
class ApiService : public QObject
{
    Q_OBJECT
public:
    explicit ApiService(DatabaseManager *db, QObject *parent = nullptr);

    void sendColaborador(const QString &nome,
                         const QString &apelido,
                         const QString &dataNasc,
                         const std::vector<float> &embedding,
                         const QString &uuid,
                         int queueId);

    void sendRegisto(const QString &uuid,
                     const QString &tipo,
                     const QString &colaborador_uuid,
                     int queueId);
    void sendColaborador(const QString &nome,
                         const QString &apelido,
                         const QString &dataNasc,
                         const std::vector<float> &embedding,
                         const QString &uuid);
    DatabaseManager *database;
    void processQueue();
    void fetchColaboradores();
private:
    QNetworkAccessManager manager;
    QString baseUrl = "https://facegate.pt/api/";
};

#endif
