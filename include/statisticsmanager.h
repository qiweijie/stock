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

    // 获取统计数据（股票盈亏）
    struct ManagerStatisticsData {
        double totalProfit = 0.0;
        double averageProfitPerTrade = 0.0;
        int totalTrades = 0;
        double winRate = 0.0;
        QList<QPair<QString, double>> stockProfit;

        // 转换方法
        QVariant toVariant() const {
            QVariantMap map;
            map["totalProfit"] = totalProfit;
            map["averageProfitPerTrade"] = averageProfitPerTrade;
            map["totalTrades"] = totalTrades;
            map["winRate"] = winRate;
            QVariantList profitList;
            for (const auto &pair : stockProfit) {
                QVariantMap item;
                item["name"] = pair.first;
                item["profit"] = pair.second;
                profitList.append(item);
            }
            map["stockProfit"] = profitList;
            return map;
        }

        static ManagerStatisticsData fromVariant(const QVariant &variant) {
            ManagerStatisticsData data;
            QVariantMap map = variant.toMap();
            data.totalProfit = map["totalProfit"].toDouble();
            data.averageProfitPerTrade = map["averageProfitPerTrade"].toDouble();
            data.totalTrades = map["totalTrades"].toInt();
            data.winRate = map["winRate"].toDouble();
            QVariantList profitList = map["stockProfit"].toList();
            for (const auto &item : profitList) {
                QVariantMap profitItem = item.toMap();
                QString name = profitItem["name"].toString();
                double profit = profitItem["profit"].toDouble();
                data.stockProfit.append(qMakePair(name, profit));
            }
            return data;
        }
    };

    ManagerStatisticsData getStatisticsData();

private:
    DatabaseManager *m_dbManager;
};

#endif // STATISTICSMANAGER_H