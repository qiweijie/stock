#ifndef TRANSACTIONMANAGER_H
#define TRANSACTIONMANAGER_H

#include <QObject>
#include <QList>
#include <QSqlTableModel>
#include "databasemanager.h"

// 交易记录结构体
struct Transaction {
    int id;
    int stockId;
    QString stockCode;
    QString stockName;
    QString transactionType; // '买入' 或 '卖出'
    QDateTime transactionDate;
    double price;
    int quantity;
    double fee;
    double totalAmount;
    int position;           // 持仓股数
    QString notes;
    QString reason;         // 交易理由（30字内）
    QString reflection;     // 交易反思（50字内）
};

class TransactionManager : public QObject
{
    Q_OBJECT

signals:
    void dataUpdated();

public:
    explicit TransactionManager(DatabaseManager *dbManager, QObject *parent = nullptr);
    ~TransactionManager();

    // 添加交易记录
    bool addTransaction(const Transaction &transaction, QString &errorMessage);

    // 检查卖出数量是否超过持仓数量
    bool checkSellQuantity(int stockId, int quantity);

    // 更新交易记录
    bool updateTransaction(int id, const Transaction &transaction);

    // 删除交易记录
    bool deleteTransaction(int transactionId);

    // 根据ID获取交易记录
    Transaction getTransactionById(int id);

    // 获取所有交易记录
    QList<Transaction> getAllTransactions();

    // 根据股票ID获取交易记录
    QList<Transaction> getTransactionsByStockId(int stockId);

    // 根据日期范围获取交易记录
    QList<Transaction> getTransactionsByDateRange(const QDateTime &startDate, const QDateTime &endDate);

    // 根据交易类型获取交易记录
    QList<Transaction> getTransactionsByType(const QString &type);

    // 获取交易数据模型
    QSqlQueryModel* getTransactionModel();

    // 搜索交易记录（支持关键词和股票ID筛选）
    QList<Transaction> searchTransactions(const QString &keyword, int stockId = -1);

    // 导入交易记录
    bool importTransactions(const QString &filePath);

    // 导出交易记录
    bool exportTransactions(const QString &filePath);

private:
    DatabaseManager *m_dbManager;

    // 将查询结果转换为Transaction结构体
    Transaction mapQueryToTransaction(const QSqlQuery &query);
    
    // 重新计算特定股票的所有交易记录的持仓股数
    void recalculateStockPositions(int stockId);

signals:
    // 交易记录变化信号
    void transactionAdded(const Transaction &transaction);
    void transactionUpdated(const Transaction &transaction);
    void transactionDeleted(int transactionId);
};

#endif // TRANSACTIONMANAGER_H