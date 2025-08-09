#ifndef STATISTICSMANAGER_H
#define STATISTICSMANAGER_H

#include <QObject>
#include <QList>
#include <QMap>
#include "databasemanager.h"

// 统计数据结构体
struct MonthlyProfit {
    QString month;
    double totalBuyAmount;
    double totalSellAmount;
    double profit;
    double profitRate;
};

struct StockActivity {
    QString stockCode;
    QString stockName;
    int transactionCount;
    double totalAmount;
};

class StatisticsManager : public QObject
{
    Q_OBJECT

public:
    explicit StatisticsManager(DatabaseManager *dbManager, QObject *parent = nullptr);
    ~StatisticsManager();

    // 计算月度利润
    QList<MonthlyProfit> calculateMonthlyProfit();

    // 计算年度利润
    double calculateAnnualProfit(int year);

    // 统计股票交易活跃度
    QList<StockActivity> getStockActivity();

    // 计算持仓情况
    QMap<int, int> getStockHoldings();

    // 计算总投资收益率
    double calculateTotalProfitRate();

    // 计算特定股票的投资收益率
    double calculateStockProfitRate(int stockId);

    // 获取统计数据
    StatisticsData getStatisticsData();

private:
    DatabaseManager *m_dbManager;
};

#endif // STATISTICSMANAGER_H