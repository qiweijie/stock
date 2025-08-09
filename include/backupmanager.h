#ifndef BACKUPMANAGER_H
#define BACKUPMANAGER_H

#include <QObject>
#include <QString>
#include "databasemanager.h"

class BackupManager : public QObject
{
    Q_OBJECT

public:
    explicit BackupManager(DatabaseManager *dbManager, QObject *parent = nullptr);
    ~BackupManager();

    // 创建数据库备份
    bool createBackup(const QString &backupPath = QString());

    // 恢复数据库备份
    bool restoreBackup(const QString &backupPath);

    // 备份数据库（兼容方法）
    bool backupDatabase(const QString &backupPath) {
        return createBackup(backupPath);
    }

    // 恢复数据库（兼容方法）
    bool restoreDatabase(const QString &backupPath);

    // 获取备份历史
    QStringList getBackupHistory();

    // 删除指定备份
    bool deleteBackup(const QString &backupPath);

    // 设置自动备份间隔（小时）
    void setAutoBackupInterval(int hours);

    // 启用/禁用自动备份
    void setAutoBackupEnabled(bool enabled);

private:
    DatabaseManager *m_dbManager;
    int m_autoBackupInterval; // 自动备份间隔（小时）
    bool m_autoBackupEnabled; // 是否启用自动备份

    // 生成备份文件名
    QString generateBackupFileName();

    // 自动备份定时器回调
    void autoBackup();
};

#endif // BACKUPMANAGER_H