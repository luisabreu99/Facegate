#ifndef ATTENDANCESERVICE_H
#define ATTENDANCESERVICE_H

#include <QString>
#include <vector>
#include "databasemanager.h"

class AttendanceService
{
public:
    AttendanceService(DatabaseManager *db);

    // 🔥 ALTERADO — agora devolve UUID
    int createColaborador(const QString &nome,
                          const QString &apelido,
                          const QString &dataNasc,
                          QString &uuidOut);

    bool saveEmbedding(int colaboradorId,
                       const std::vector<float> &embedding);

    // 🔥 ALTERADO — agora devolve UUID
    int createColaboradorWithEmbedding(
        const QString &nome,
        const QString &apelido,
        const QString &dataNasc,
        const std::vector<float> &embedding,
        QString &uuidOut);

    QString getLastRegisterType(int colaboradorId);
    QString getUUID(int colaboradorId);

    void insertRegister(int colaboradorId, const QString &tipo);

private:
    DatabaseManager *database;
};

#endif
