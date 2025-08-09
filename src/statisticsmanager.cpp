#include "../include/statisticsmanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QDate>

StatisticsManager::StatisticsManager(DatabaseManager *dbManager, QObject *parent)
    : QObject(parent), m_dbManager(dbManager)
{
}

StatisticsManager::~StatisticsManager()
{
}

QList<MonthlyProfit> StatisticsManager::calculateMonthlyProfit()
{
    QList<MonthlyProfit> result;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return result;
    }

    // 获取所有交易记录并按月份分组
    QSqlQuery query(
        "SELECT strftime('%Y-%m', transaction_date) as month, "
        "SUM(CASE WHEN transaction_type = '买入' THEN total_amount ELSE 0 END) as buy_amount, "
        "SUM(CASE WHEN transaction_type = '卖出' THEN total_amount ELSE 0 END) as sell_amount "
        "FROM transactions "
        "GROUP BY month "
        "ORDER BY month DESC"
    );

    while (query.next()) {
        MonthlyProfit mp;
        mp.month = query.value("month").toString();
        mp.totalBuyAmount = query.value("buy_amount").toDouble();
        mp.totalSellAmount = query.value("sell_amount").toDouble();
        mp.profit = mp.totalSellAmount - mp.totalBuyAmount;
        mp.profitRate = mp.totalBuyAmount > 0 ? (mp.profit / mp.totalBuyAmount) * 100 : 0;

        result.append(mp);
    }

    return result;
}

double StatisticsManager::calculateAnnualProfit(int year)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return 0;
    }

    QString yearStr = QString::number(year);

    QSqlQuery query(
        QString("SELECT "
        "SUM(CASE WHEN transaction_type = '买入' THEN total_amount ELSE 0 END) as buy_amount, "
        "SUM(CASE WHEN transaction_type = '卖出' THEN total_amount ELSE 0 END) as sell_amount "
        "FROM transactions "
        "WHERE transaction_date LIKE '%1%'")
        .arg(yearStr)
    );

    if (query.exec() && query.next()) {
        double buyAmount = query.value("buy_amount").toDouble();
        double sellAmount = query.value("sell_amount").toDouble();
        return sellAmount - buyAmount;
    }

    return 0;
}

QList<StockActivity> StatisticsManager::getStockActivity()
{
    QList<StockActivity> result;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return result;
    }

    QSqlQuery query(
        "SELECT s.code, s.name, COUNT(t.id) as count, SUM(t.total_amount) as total_amount "
        "FROM transactions t JOIN stocks s ON t.stock_id = s.id "
        "GROUP BY t.stock_id "
        "ORDER BY count DESC"
    );

    while (query.next()) {
        StockActivity sa;
        sa.stockCode = query.value("code").toString();
        sa.stockName = query.value("name").toString();
        sa.transactionCount = query.value("count").toInt();
        sa.totalAmount = query.value("total_amount").toDouble();

        result.append(sa);
    }

    return result;
}

QMap<int, int> StatisticsManager::getStockHoldings()
{
    QMap<int, int> result;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return result;
    }

    // 计算每个股票的净持仓
    QSqlQuery query(
        "SELECT stock_id, "
        "SUM(CASE WHEN transaction_type = '买入' THEN quantity ELSE -quantity END) as holding "
        "FROM transactions "
        "GROUP BY stock_id "
        "HAVING holding > 0"
    );

    while (query.next()) {
        int stockId = query.value("stock_id").toInt();
        int holding = query.value("holding").toInt();
        result[stockId] = holding;
    }

    return result;
}

double StatisticsManager::calculateTotalProfitRate()
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return 0;
    }

    // 计算总买入金额和总卖出金额
    QSqlQuery query(
        "SELECT "
        "SUM(CASE WHEN transaction_type = '买入' THEN total_amount ELSE 0 END) as total_buy, "
        "SUM(CASE WHEN transaction_type = '卖出' THEN total_amount ELSE 0 END) as total_sell "
        "FROM transactions"
    );

    if (query.exec() && query.next()) {
        double totalBuy = query.value("total_buy").toDouble();
        double totalSell = query.value("total_sell").toDouble();

        if (totalBuy == 0) {
            return 0;
        }

        return ((totalSell - totalBuy) / totalBuy) * 100;
    }

    return 0;
}

double StatisticsManager::calculateStockProfitRate(int stockId)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return 0;
    }

    // 计算特定股票的总买入金额和总卖出金额
    QSqlQuery query;
    query.prepare(
        "SELECT "
        "SUM(CASE WHEN transaction_type = '买入' THEN total_amount ELSE 0 END) as total_buy, "
        "SUM(CASE WHEN transaction_type = '卖出' THEN total_amount ELSE 0 END) as total_sell "
        "FROM transactions "
        "WHERE stock_id = :stockId"
    );
    query.bindValue(":stockId", stockId);

    if (query.exec() && query.next()) {
        double totalBuy = query.value("total_buy").toDouble();
        double totalSell = query.value("total_sell").toDouble();

        if (totalBuy == 0) {
            return 0;
        }

        return ((totalSell - totalBuy) / totalBuy) * 100;
    }

    return 0;
}

StatisticsData StatisticsManager::getStatisticsData()
{
    StatisticsData data;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return data;
    }

    // 计算总盈亏
    QSqlQuery profitQuery(
        "SELECT "
        "SUM(CASE WHEN transaction_type = '买入' THEN total_amount ELSE 0 END) as total_buy, "
        "SUM(CASE WHEN transaction_type = '卖出' THEN total_amount ELSE 0 END) as total_sell "
        "FROM transactions"
    );

    if (profitQuery.exec() && profitQuery.next()) {
        double totalBuy = profitQuery.value("total_buy").toDouble();
        double totalSell = profitQuery.value("total_sell").toDouble();
        data.totalProfit = totalSell - totalBuy;
    }

    // 计算总交易次数
    QSqlQuery countQuery("SELECT COUNT(*) as total FROM transactions");
    if (countQuery.exec() && countQuery.next()) {
        data.totalTrades = countQuery.value("total").toInt();
    }

    // 计算平均每笔交易盈亏
    if (data.totalTrades > 0) {
        data.averageProfitPerTrade = data.totalProfit / data.totalTrades;
    }

    // 计算胜率
    QSqlQuery winQuery;
    winQuery.prepare(
        "SELECT COUNT(*) as winning_trades "
        "FROM ("
        "    SELECT t1.stock_id, t1.transaction_date, t1.price as buy_price, "
        "           (SELECT MIN(t2.price) FROM transactions t2 "
        "            WHERE t2.stock_id = t1.stock_id AND t2.transaction_date > t1.transaction_date "
        "            AND t2.transaction_type = '卖出') as sell_price "
        "    FROM transactions t1 "
        "    WHERE t1.transaction_type = '买入'"
        ") as trades "
        "WHERE sell_price > buy_price"
    );

    if (winQuery.exec() && winQuery.next()) {
        int winningTrades = winQuery.value("winning_trades").toInt();
        if (data.totalTrades > 0) {
            data.winRate = static_cast<double>(winningTrades) / data.totalTrades * 100;
        }
    }

    // 计算各股票盈亏
    QSqlQuery stockProfitQuery;
    stockProfitQuery.prepare(
        "SELECT s.code, "
        "       SUM(CASE WHEN t.transaction_type = '买入' THEN -t.total_amount ELSE t.total_amount END) as profit "
        "FROM transactions t "
        "JOIN stocks s ON t.stock_id = s.id "
        "GROUP BY t.stock_id"
    );

    if (stockProfitQuery.exec()) {
        while (stockProfitQuery.next()) {
            QString stockCode = stockProfitQuery.value(0).toString();
            double profit = stockProfitQuery.value(1).toDouble();
            data.stockProfit.append(qMakePair(stockCode, profit));
        }
    }

    return data;
}