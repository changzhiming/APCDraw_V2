#ifndef PROJECTDB_H
#define PROJECTDB_H

#include <QSqlDatabase>
#include <QStringList>
#include <QVariantList>
#include <QVector>

//工程文件 (*.apc): 一个 SQLite 数据库, 保存配置, 图片, 备份版本, 历史数据和日志
class ProjectDb
{
public:
    //配置按类别保存, 每条记录为一段 JSON. 类别: page, device, tag, alarm, user
    struct Row {
        QString name;
        QString data;
    };

    ProjectDb();
    ~ProjectDb();

    bool open(const QString &path);     //不是工程文件时失败, 且不改动该文件
    bool create(const QString &path);   //覆盖已有文件
    void close();
    bool isOpen() const { return m_db.isOpen(); }
    QString path() const { return isOpen() ? m_db.databaseName() : QString(); }
    QSqlDatabase database() const { return m_db; }

    QVector<Row> read(const QString &kind) const;
    bool write(const QString &kind, const QVector<Row> &rows);   //整类替换
    QString meta(const QString &key) const;

    QByteArray asset(const QString &name) const;
    bool putAsset(const QString &name, const QByteArray &data);

    //配置的历史版本, 保留最近 50 份
    bool snapshot();
    QVariantList snapshots() const;     //[{id, time}], 新的在前
    bool restore(qint64 id);

    //另存: 复制配置, 图片和版本, 不含历史数据和日志
    bool copyTo(const QString &path) const;

private:
    bool connect(const QString &path);
    bool prepare();

    QString m_connection;
    QSqlDatabase m_db;

    Q_DISABLE_COPY(ProjectDb)
};

#endif // PROJECTDB_H
