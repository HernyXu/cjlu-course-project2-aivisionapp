#pragma once
#include <QObject>
#include <QSqlDatabase>
#include <QStringList>
#include <QVector>
#include <tuple>

class DatabaseManager : public QObject
{
public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager();

    bool open(const QString &dbPath);
    void close();
    bool isOpen() const;

    bool execute(const QString &sql);
    // 返回 (列名列表, 数据行列表)
    std::tuple<QStringList, QList<QStringList>> query(const QString &sql);

    QStringList tables() const;
    QString lastError() const;

private:
    QSqlDatabase m_db;
    QString      m_connectionName;
    QString      m_lastError;
};
