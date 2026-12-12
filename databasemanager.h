#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QString>
#include <sqlite3.h>
#include <QVector>
class DatabaseManager
{
public:
    DatabaseManager();
    ~DatabaseManager();

    bool open(const QString &path);
    sqlite3* getDB();
    void insertSyncQueue(const QString &tipo, const QString &payload);

    struct SyncItem {
        int id;
        QString tipo;
        QString payload;
    };

    QVector<SyncItem> getPendingQueue();

    void markAsSent(int id);
    void upsertColaborador(const QString &uuid,
                           const QString &nome,
                           const QString &apelido,
                           const QString &dataNasc);
private:
    sqlite3 *db = nullptr;
};

#endif
