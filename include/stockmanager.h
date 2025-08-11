#ifndef STOCKMANAGER_H
#define STOCKMANAGER_H

#include <QObject>
#include <QVector>
#include <QString>
#include <QDateTime>
#include <QSqlTableModel>
#include <QStandardItemModel>
#include "databasemanager.h"

class StockManager : public QObject
{
    Q_OBJECT

signals:
    void dataUpdated();

public:
    explicit StockManager(DatabaseManager *dbManager, QObject *parent = nullptr);
    ~StockManager();

    // 股票管理功能
    bool addStock(const StockInfo &stock);
    bool updateStock(int id, const StockInfo &stock);
    bool deleteStock(int id);
    StockInfo getStockById(int id);
    QVector<StockInfo> getAllStocks();
    QVector<StockInfo> searchStocks(const QString &keyword);

    // 获取股票数据模型
    QStandardItemModel* getStockModel();

    // 交易记录管理功能
    bool addTransaction(const TransactionInfo &transaction);
    bool updateTransaction(int id, const TransactionInfo &transaction);
    bool deleteTransaction(int id);
    TransactionInfo getTransactionById(int id);
    QVector<TransactionInfo> getAllTransactions();
    QVector<TransactionInfo> getTransactionsByStockId(int stockId);
    QVector<TransactionInfo> getTransactionsByDateRange(const QDateTime &startDate, const QDateTime &endDate);

    // 统计分析功能
    StatisticsData getStatisticsData();
    QVector<QPair<QString, double>> getMonthlyProfit();
    QVector<QPair<QString, int>> getTradeVolumeByStock();

    // 数据导入导出功能
    bool importTransactionsFromCsv(const QString &filePath);
    bool exportTransactionsToCsv(const QString &filePath);
    bool exportStatisticsToExcel(const QString &filePath);

    // 数据备份恢复功能
    bool backupDatabase(const QString &path);
    bool restoreDatabase(const QString &path);

    // 用户管理功能
    bool addUser(const QString &username, const QString &password, const QString &email);
    bool updateUser(int id, const QString &username, const QString &password, const QString &email);
    bool deleteUser(int id);
    bool verifyUser(const QString &username, const QString &password);

private:
    DatabaseManager *m_dbManager;
    void calculateAndSetHoldingInfo(QStandardItemModel* model, int row, int stockId, double currentPrice);
};

#endif // STOCKMANAGER_H