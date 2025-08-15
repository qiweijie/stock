#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QVariant>
#include <QVector>
#include <QDateTime>

// 股票信息结构体
struct StockInfo {
    int id;             // 股票ID
    QString code;       // 股票代码
    QString name;       // 股票名称
    QString industry;   // 行业
    QString concept;    // 概念
    QString market;     // 市场（沪市/深市/港股/美股等）
    double currentPrice; // 当前股价
};

// 交易记录结构体
struct TransactionInfo {
    int id;                 // 交易ID
    int stockId;            // 股票ID
    QString tradeType;      // 交易类型（买入/卖出）
    QDateTime tradeDate;    // 交易日期
    double price;           // 交易价格
    int quantity;           // 交易数量
    double fee;             // 交易费用
    double totalAmount;     // 交易总金额
    int userId;             // 用户ID
    QString notes;          // 交易备注
    QString reason;         // 交易理由（30字内）
    QString reflection;     // 交易反思（50字内）
};

// 统计数据结构体
struct StatisticsData {
    double totalProfit;             // 总盈亏
    double averageProfitPerTrade;   // 平均每笔交易盈亏
    int totalTrades;                // 总交易次数
    double winRate;                 // 胜率
    QVector<QPair<QString, double>> stockProfit; // 各股票盈亏

    // 转换为QVariant的方法
    QVariant toVariant() const {
        QVariantMap map;
        map["totalProfit"] = totalProfit;
        map["averageProfitPerTrade"] = averageProfitPerTrade;
        map["totalTrades"] = totalTrades;
        map["winRate"] = winRate;

        QVariantList stockProfitList;
        for (const auto &pair : stockProfit) {
            QVariantMap stockMap;
            stockMap["code"] = pair.first;
            stockMap["profit"] = pair.second;
            stockProfitList.append(stockMap);
        }
        map["stockProfit"] = stockProfitList;

        return map;
    }

    // 从QVariant创建的静态方法
    static StatisticsData fromVariant(const QVariant &variant) {
        StatisticsData data;
        QVariantMap map = variant.toMap();

        data.totalProfit = map["totalProfit"].toDouble();
        data.averageProfitPerTrade = map["averageProfitPerTrade"].toDouble();
        data.totalTrades = map["totalTrades"].toInt();
        data.winRate = map["winRate"].toDouble();

        QVariantList stockProfitList = map["stockProfit"].toList();
        for (const auto &item : stockProfitList) {
            QVariantMap stockMap = item.toMap();
            data.stockProfit.append(qMakePair(
                stockMap["code"].toString(),
                stockMap["profit"].toDouble()
            ));
        }

        return data;
    }
};

class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager();

    // 初始化数据库
    bool initialize();

    // 获取数据库连接
    QSqlDatabase getDatabase() const { return m_database; }

    // 股票相关操作
    bool addStock(const StockInfo &stock);
    bool updateStock(int id, const StockInfo &stock);
    bool deleteStock(int id);
    StockInfo getStockById(int id);
    QVector<StockInfo> getAllStocks();

    // 交易相关操作
    bool addTransaction(const TransactionInfo &transaction);
    bool updateTransaction(int id, const TransactionInfo &transaction);
    bool deleteTransaction(int id);
    TransactionInfo getTransactionById(int id);
    QVector<TransactionInfo> getAllTransactions();
    QVector<TransactionInfo> getTransactionsByStockId(int stockId);

    // 统计相关操作
    StatisticsData getStatisticsData();

    // 备份和恢复操作
    bool backupDatabase(const QString &path);
    bool restoreDatabase(const QString &path);

    // 用户相关操作
    bool addUser(const QString &username, const QString &password, const QString &email);
    bool updateUser(int id, const QString &username, const QString &password, const QString &email);
    bool deleteUser(int id);
    bool verifyUser(const QString &username, const QString &password);

private:
    // 创建数据库表
    bool createTables();

    // 数据库连接
    QSqlDatabase m_database;
    QString m_databasePath;
    QString m_connectionName;

    // 执行SQL查询
    bool executeQuery(const QString &queryStr, const QVector<QVariant> &params = {});

public:
    // 获取数据库连接
    QSqlDatabase database() const { return m_database; }

    // 检查数据库是否打开
    bool isDatabaseOpen() const;

    // 获取数据库路径
    QString getDatabasePath() const;

    // 获取数据库连接名
    QString getConnectionName() const;
};

#endif // DATABASEMANAGER_H