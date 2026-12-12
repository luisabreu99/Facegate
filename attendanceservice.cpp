#include "attendanceservice.h"
#include <sqlite3.h>
#include <QDebug>
#include <QUuid>
#include <QString>
#include <QJsonObject>
#include <QJsonDocument>
AttendanceService::AttendanceService(DatabaseManager *db)
{
    database = db;
}



int AttendanceService::createColaborador(const QString &nome,
                                         const QString &apelido,
                                         const QString &dataNasc,
                                         QString &uuidOut)
{
    sqlite3 *db = database->getDB();

    // 🔥 gerar UUID
    QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    uuidOut = uuid;

    const char *sql =
        "INSERT INTO colaboradores (uuid, nome, apelido, data_nascimento) "
        "VALUES (?, ?, ?, ?)";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    sqlite3_bind_text(stmt, 1, uuid.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, nome.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, apelido.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, dataNasc.toStdString().c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);

    if (rc != SQLITE_DONE)
    {
        qDebug() << "❌ ERRO SQLITE criar colaborador:"
                 << sqlite3_errmsg(db);
        sqlite3_finalize(stmt);
        return -1;
    }

    sqlite3_finalize(stmt);
    return (int)sqlite3_last_insert_rowid(db);
}




bool AttendanceService::saveEmbedding(int colaboradorId,
                                      const std::vector<float> &embedding)
{
    sqlite3 *db = database->getDB();

    const char *sql =
        "INSERT INTO rostos (colaborador_id, encoding) VALUES (?, ?)";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    sqlite3_bind_int(stmt, 1, colaboradorId);
    sqlite3_bind_blob(stmt, 2, embedding.data(),
                      128*sizeof(float), SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);

    if (rc != SQLITE_DONE)
    {
        qDebug() << "❌ ERRO SQLITE guardar embedding:"
                 << sqlite3_errmsg(db);
        sqlite3_finalize(stmt);
        return false;
    }
    sqlite3_finalize(stmt);

    return rc;
}




void AttendanceService::insertRegister(int colaboradorId, const QString &tipo)
{
    sqlite3 *db = database->getDB(); // 🔥 FALTAVA ISTO

    // 🔥 UUID do registo
    QString registo_uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);

    // 🔥 UUID do colaborador
    QString colaborador_uuid = getUUID(colaboradorId);

    const char *sql =
        "INSERT INTO entradas_saidas (uuid, colaborador_id, colaborador_uuid, tipo, data_hora) "
        "VALUES (?, ?, ?, ?, datetime('now'))";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    sqlite3_bind_text(stmt, 1, registo_uuid.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, colaboradorId);
    sqlite3_bind_text(stmt, 3, colaborador_uuid.toStdString().c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, tipo.toStdString().c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);

    if (rc != SQLITE_DONE)
    {
        qDebug() << "❌ Erro ao inserir registo:" << sqlite3_errmsg(db);
    }

    sqlite3_finalize(stmt);

    // 🔥 guardar na queue para sync
    QJsonObject payload;
    payload["uuid"] = registo_uuid;
    payload["tipo"] = tipo;
    payload["colaborador_uuid"] = colaborador_uuid;

    database->insertSyncQueue("registo", QJsonDocument(payload).toJson());
}

int AttendanceService::createColaboradorWithEmbedding(
    const QString &nome,
    const QString &apelido,
    const QString &dataNasc,
    const std::vector<float> &embedding,
    QString &uuidOut)
{
    sqlite3 *db = database->getDB();

    sqlite3_exec(db, "BEGIN TRANSACTION;", nullptr, nullptr, nullptr);

    QString uuid;

    int id = createColaborador(nome, apelido, dataNasc, uuid);

    if (id == -1)
    {
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return -1;
    }

    if (!saveEmbedding(id, embedding))
    {
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return -1;
    }

    sqlite3_exec(db, "COMMIT;", nullptr, nullptr, nullptr);

    uuidOut = uuid; // 🔥 devolver UUID

    qDebug() << "✔ Colaborador criado com ID:" << id;
    qDebug() << "UUID:" << uuid;

    return id;
}



QString AttendanceService::getLastRegisterType(int colaboradorId)
{
    sqlite3 *db = database->getDB();

    const char *sql =
        "SELECT tipo FROM entradas_saidas "
        "WHERE colaborador_id = ? "
        "ORDER BY data_hora DESC LIMIT 1";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, colaboradorId);

    QString tipo = "";

    if (sqlite3_step(stmt) == SQLITE_ROW)
        tipo = QString(reinterpret_cast<const char*>(sqlite3_column_text(stmt,0)));

    sqlite3_finalize(stmt);
    return tipo;
}
QString AttendanceService::getUUID(int colaboradorId)
{
    sqlite3 *db = database->getDB();

    const char *sql =
        "SELECT uuid FROM colaboradores WHERE id = ?";

    sqlite3_stmt *stmt = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    sqlite3_bind_int(stmt, 1, colaboradorId);

    QString uuid;

    if (sqlite3_step(stmt) == SQLITE_ROW)
        uuid = QString(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));

    sqlite3_finalize(stmt);
    return uuid;
}
