#ifndef PROJECTDB_H
#define PROJECTDB_H

#include <QHash>
#include <QSqlDatabase>
#include <QStringList>
#include <QVariantList>
#include <QVector>

//工程文件 (*.apc): 一个 SQLite 数据库, 保存配置, 图片和备份版本. 历史数据另存在 historyPath()
class ProjectDb
{
public:
    //配置按类别保存, 每条记录为一段 JSON. 类别: page, device, tag, alarm, user, image
    struct Row {
        QString name;
        QString data;
    };

    ProjectDb();
    ~ProjectDb();

    //不是工程文件或由更新版本的软件保存时失败, 且不改动该文件; 旧版本格式自动升级
    bool open(const QString &path);
    bool create(const QString &path);   //覆盖已有文件; 原有的历史数据改名保留
    QString error() const { return m_error; }
    static QString historyPath(const QString &project);
    void close();
    bool isOpen() const { return m_db.isOpen(); }
    QString path() const { return isOpen() ? m_db.databaseName() : QString(); }
    QSqlDatabase database() const { return m_db; }

    QVector<Row> read(const QString &kind) const;
    //整类替换. 多个类别要么全部成功要么都不改
    bool write(const QHash<QString, QVector<Row>> &rows);
    bool write(const QString &kind, const QVector<Row> &rows) { return write({{kind, rows}}); }
    QString meta(const QString &key) const;

    QByteArray asset(const QString &name) const;
    bool putAsset(const QString &name, const QByteArray &data);

    //配置的历史版本, 保留最近 50 份
    bool snapshot();
    QVariantList snapshots() const;     //[{id, time}], 新的在前
    bool restore(qint64 id);

    //另存: 复制配置, 图片和版本
    bool copyTo(const QString &path) const;

private:
    bool connect(const QString &path);
    bool prepare();
    bool upgrade();

    QString m_connection;
    QSqlDatabase m_db;
    QString m_error;

    Q_DISABLE_COPY(ProjectDb)
};

#endif // PROJECTDB_H
