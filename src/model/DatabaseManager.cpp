#include "DatabaseManager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QUuid>
#include <QDebug>

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent)
{
    m_connectionName = "aivision_" + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

DatabaseManager::~DatabaseManager()
{
    close();
}

bool DatabaseManager::open(const QString &dbPath)
{
    // 评分表7：数据库中心 - 步骤8：使用Qt SQL创建SQLite连接。
    if (m_db.isOpen()) close();

    m_db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    m_db.setDatabaseName(dbPath);

    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        qWarning() << "DatabaseManager::open failed:" << m_lastError;
        return false;
    }

    // 寮€鍚疻AL妯″紡锛堟彁鍗囧苟鍙戞€ц兘锛?
    QSqlQuery q(m_db);
    q.exec("PRAGMA journal_mode=WAL;");
    q.exec("PRAGMA synchronous=NORMAL;");
    q.exec("PRAGMA foreign_keys=ON;");

    qDebug() << "DatabaseManager: opened" << dbPath;
    return true;
}

void DatabaseManager::close()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool DatabaseManager::isOpen() const
{
    return m_db.isValid() && m_db.isOpen();
}

bool DatabaseManager::execute(const QString &sql)
{
    // 评分表7：数据库中心 - 步骤9：执行建表、插入等不返回结果集的SQL。
    if (!isOpen()) { m_lastError = "鏁版嵁搴撴湭杩炴帴"; return false; }
    QSqlQuery q(m_db);
    if (!q.exec(sql)) {
        m_lastError = q.lastError().text();
        qWarning() << "DatabaseManager::execute error:" << m_lastError
                   << "\nSQL:" << sql.left(200);
        return false;
    }
    return true;
}

std::tuple<QStringList, QList<QStringList>> DatabaseManager::query(const QString &sql)
{
    // 评分表7：数据库中心 - 步骤10：执行SELECT查询，并返回表头和所有数据行。
    QStringList headers;
    QList<QStringList> rows;

    if (!isOpen()) {
        m_lastError = "鏁版嵁搴撴湭杩炴帴";
        return {headers, rows};
    }

    QSqlQuery q(m_db);
    if (!q.exec(sql)) {
        m_lastError = q.lastError().text();
        qWarning() << "DatabaseManager::query error:" << m_lastError;
        return {headers, rows};
    }

    QSqlRecord rec = q.record();
    for (int i = 0; i < rec.count(); ++i) {
        headers << rec.fieldName(i);
    }

    while (q.next()) {
        QStringList row;
        for (int i = 0; i < rec.count(); ++i) {
            row << q.value(i).toString();
        }
        rows << row;
    }

    return {headers, rows};
}

QStringList DatabaseManager::tables() const
{
    if (!isOpen()) return {};
    return m_db.tables();
}

QString DatabaseManager::lastError() const
{
    return m_lastError;
}
