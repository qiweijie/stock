#include "../include/backupmanager.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <QTimer>
#include <QDebug>

BackupManager::BackupManager(DatabaseManager *dbManager, QObject *parent)
    : QObject(parent), m_dbManager(dbManager), m_autoBackupInterval(24), m_autoBackupEnabled(false)
{
}

BackupManager::~BackupManager()
{
}

bool BackupManager::createBackup(const QString &backupPath)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QString backupFile = backupPath.isEmpty() ? generateBackupFileName() : backupPath;

    // 关闭数据库连接
    QSqlDatabase db = QSqlDatabase::database();
    bool wasOpen = db.isOpen();
    if (wasOpen) {
        db.close();
    }

    // 复制数据库文件
    QString dbPath = qgetenv("DATABASE_PATH");
    if (dbPath.isEmpty()) {
        dbPath = "stock_trading.db";
    }

    QFile sourceFile(dbPath);
    bool success = sourceFile.copy(backupFile);

    // 重新打开数据库连接
    if (wasOpen) {
        db.open();
    }

    if (success) {
        qInfo() << "Backup created successfully:" << backupFile;
    } else {
        qWarning() << "Failed to create backup:" << sourceFile.errorString();
    }

    return success;
}

bool BackupManager::restoreBackup(const QString &backupPath)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    if (!QFile::exists(backupPath)) {
        qWarning() << "Backup file does not exist:" << backupPath;
        return false;
    }

    // 关闭数据库连接
    QSqlDatabase db = QSqlDatabase::database();
    bool wasOpen = db.isOpen();
    if (wasOpen) {
        db.close();
    }

    // 复制备份文件到数据库路径
    QString dbPath = qgetenv("DATABASE_PATH");
    if (dbPath.isEmpty()) {
        dbPath = "stock_trading.db";
    }

    // 先删除原数据库文件
    QFile::remove(dbPath);

    // 复制备份文件
    QFile sourceFile(backupPath);
    bool success = sourceFile.copy(dbPath);

    // 重新打开数据库连接
    if (wasOpen) {
        db.open();
    }

    if (success) {
        qInfo() << "Backup restored successfully:" << backupPath;
    } else {
        qWarning() << "Failed to restore backup:" << sourceFile.errorString();
    }

    return success;
}

QStringList BackupManager::getBackupHistory()
{
    QStringList backups;

    // 获取当前目录下的所有备份文件
    QDir dir(QDir::currentPath());
    QStringList filters; filters << "backup_*.db";
    dir.setNameFilters(filters);
    dir.setSorting(QDir::Time | QDir::Reversed);

    foreach (const QString &fileName, dir.entryList()) {
        backups.append(dir.absoluteFilePath(fileName));
    }

    return backups;
}

bool BackupManager::deleteBackup(const QString &backupPath)
{
    QFile file(backupPath);
    if (!file.exists()) {
        qWarning() << "Backup file does not exist:" << backupPath;
        return false;
    }

    bool success = file.remove();
    if (success) {
        qInfo() << "Backup deleted successfully:" << backupPath;
    } else {
        qWarning() << "Failed to delete backup:" << file.errorString();
    }

    return success;
}

void BackupManager::setAutoBackupInterval(int hours)
{
    m_autoBackupInterval = hours;

    // 如果启用了自动备份，重启定时器
    if (m_autoBackupEnabled) {
        setAutoBackupEnabled(true);
    }
}

void BackupManager::setAutoBackupEnabled(bool enabled)
{
    m_autoBackupEnabled = enabled;

    static QTimer *timer = nullptr;

    if (enabled) {
        if (!timer) {
            timer = new QTimer(this);
            connect(timer, &QTimer::timeout, this, &BackupManager::autoBackup);
        }

        // 设置定时器间隔（小时转毫秒）
        timer->start(m_autoBackupInterval * 60 * 60 * 1000);
        qInfo() << "Auto backup enabled with interval:" << m_autoBackupInterval << "hours";
    } else if (timer) {
        timer->stop();
        qInfo() << "Auto backup disabled";
    }
}

QString BackupManager::generateBackupFileName()
{
    QDateTime now = QDateTime::currentDateTime();
    return QString("backup_%1.db").arg(now.toString("yyyyMMdd_HHmmss"));
}

void BackupManager::autoBackup()
{
    createBackup();
    qInfo() << "Auto backup completed";
}

bool BackupManager::restoreDatabase(const QString &backupPath)
{
    return restoreBackup(backupPath);
}