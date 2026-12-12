#include "databasemanager.h"
#include <QDebug>

DatabaseManager::DatabaseManager() {}

DatabaseManager::~DatabaseManager()
{
    if (db)
        sqlite3_close(db);
}

bool DatabaseManager::open(const QString &path)
{
    if (sqlite3_open(path.toStdString().c_str(), &db) != SQLITE_OK)
    {
        qDebug() << "Erro ao abrir base de dados";
        return false;
    }
      sqlite3_exec(db, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);

    qDebug() << "Base de dados aberta com sucesso";
    return true;
}
void DatabaseManager::insertSyncQueue(const QString &tipo, const QString &payload)
{
    const char *sql =
        "INSERT INTO sync_queue (tipo, payload, status) VALUES (?, ?, 'pending')";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    sqlite3_bind_text(stmt, 1, tipo.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, payload.toStdString().c_str(), -1, SQLITE_TRANSIENT);

    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}


void DatabaseManager::markAsSent(int id)
{
    const char *sql =
        "UPDATE sync_queue SET status = 'sent' WHERE id = ?";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    sqlite3_bind_int(stmt, 1, id);

    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}
QVector<DatabaseManager::SyncItem> DatabaseManager::getPendingQueue()
{
    QVector<SyncItem> items;

    const char *sql =
        "SELECT id, tipo, payload FROM sync_queue WHERE status = 'pending'";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        SyncItem item;

        item.id = sqlite3_column_int(stmt, 0);
        item.tipo = QString(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1)));
        item.payload = QString(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2)));

        items.append(item);
    }

    sqlite3_finalize(stmt);

    return items;
}
sqlite3* DatabaseManager::getDB()
{
    return db;
}
void DatabaseManager::upsertColaborador(const QString &uuid,
                                        const QString &nome,
                                        const QString &apelido,
                                        const QString &dataNasc)
{
    const char *sql =
        "INSERT INTO colaboradores (uuid, nome, apelido, data_nascimento) "
        "VALUES (?, ?, ?, ?) "
        "ON CONFLICT(uuid) DO UPDATE SET "
        "nome = excluded.nome, "
        "apelido = excluded.apelido, "
        "data_nascimento = excluded.data_nascimento;";

    sqlite3_stmt *stmt = nullptr;

    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    if (rc != SQLITE_OK) {
        qDebug() << "❌ PREPARE ERROR:" << sqlite3_errmsg(db);
        return;
    }

    sqlite3_bind_text(stmt, 1, uuid.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, nome.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, apelido.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, dataNasc.toStdString().c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);

    if (rc != SQLITE_DONE) {
        qDebug() << "❌ INSERT ERROR:" << sqlite3_errmsg(db);
    } else {
        qDebug() << "✔ UPSERT OK:" << uuid;
    }

    sqlite3_finalize(stmt);
}
