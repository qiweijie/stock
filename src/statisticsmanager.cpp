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

StatisticsManager::ManagerStatisticsData StatisticsManager::getStatisticsData()
{
    ManagerStatisticsData result;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return result;
    }

    // 查询总买入和总卖出金额计算已实现盈亏（含交易费用）
    QSqlQuery profitQuery(m_dbManager->database());
    profitQuery.exec(
        "SELECT \
                SUM(CASE WHEN trade_type = '买入' THEN price * quantity + fee ELSE 0 END) as total_buy, \
                SUM(CASE WHEN trade_type = '卖出' THEN price * quantity - fee ELSE 0 END) as total_sell \
         FROM `transaction`"
    );

    double realizedProfit = 0.0;
    if (profitQuery.next()) {
        double totalBuy = profitQuery.value("total_buy").toDouble();
        double totalSell = profitQuery.value("total_sell").toDouble();
        realizedProfit = totalSell - totalBuy;
    }

    // 计算未实现盈亏（基于当前股价）
    double unrealizedProfit = 0.0;
    
    // 查询所有股票
    QSqlQuery stockQuery(m_dbManager->database());
    stockQuery.exec("SELECT id, code, name, current_price FROM stock");
    
    while (stockQuery.next()) {
        int stockId = stockQuery.value("id").toInt();
        QString stockCode = stockQuery.value("code").toString();
        QString stockName = stockQuery.value("name").toString();
        double currentPrice = stockQuery.value("current_price").toDouble();
        
        // 计算该股票的总买入成本和股数
        QSqlQuery costQuery(m_dbManager->database());
        costQuery.prepare(
            "SELECT \
                    SUM(CASE WHEN trade_type = '买入' THEN price * quantity + fee ELSE 0 END) as total_buy_cost, \
                    SUM(CASE WHEN trade_type = '买入' THEN quantity ELSE 0 END) as total_buy_quantity, \
                    SUM(CASE WHEN trade_type = '卖出' THEN quantity ELSE 0 END) as total_sell_quantity \
             FROM `transaction` \
             WHERE stock_id = :stockId"
        );
        costQuery.bindValue(":stockId", stockId);
        
        if (costQuery.exec() && costQuery.next()) {
            double totalBuyCost = costQuery.value("total_buy_cost").toDouble();
            int totalBuyQuantity = costQuery.value("total_buy_quantity").toInt();
            int totalSellQuantity = costQuery.value("total_sell_quantity").toInt();
            
            // 计算持仓股数
            int holdingQuantity = totalBuyQuantity - totalSellQuantity;
            holdingQuantity = qMax(holdingQuantity, 0);
            
            // 计算平均成本
            double avgCost = 0.0;
            if (totalBuyQuantity > 0) {
                avgCost = totalBuyCost / totalBuyQuantity;
            }
            
            // 计算该股票的未实现盈亏
            double stockUnrealizedProfit = (currentPrice - avgCost) * holdingQuantity;
            unrealizedProfit += stockUnrealizedProfit;
            
            // 保存每只股票的总盈亏（已实现+未实现）
            // 先查询该股票的已实现盈亏（含交易费用）
            QSqlQuery stockRealizedQuery(m_dbManager->database());
            stockRealizedQuery.prepare(
                "SELECT \
                        SUM(CASE WHEN trade_type = '买入' THEN price * quantity + fee ELSE 0 END) as stock_buy, \
                        SUM(CASE WHEN trade_type = '卖出' THEN price * quantity - fee ELSE 0 END) as stock_sell \
                 FROM `transaction` \
                 WHERE stock_id = :stockId"
            );
            stockRealizedQuery.bindValue(":stockId", stockId);
            
            double stockRealizedProfit = 0.0;
            if (stockRealizedQuery.exec() && stockRealizedQuery.next()) {
                double stockBuy = stockRealizedQuery.value("stock_buy").toDouble();
                double stockSell = stockRealizedQuery.value("stock_sell").toDouble();
                stockRealizedProfit = stockSell - stockBuy;
            }
            
            double stockTotalProfit = stockRealizedProfit + stockUnrealizedProfit;
            result.stockProfit.append(qMakePair(stockName, stockTotalProfit));
        }
    }
    
    // 总盈亏 = 已实现盈亏 + 未实现盈亏
    result.totalProfit = realizedProfit + unrealizedProfit;

    // 计算总交易次数
    QSqlQuery countQuery(m_dbManager->database());
    if (countQuery.exec("SELECT COUNT(*) as total FROM `transaction`") && countQuery.next()) {
        result.totalTrades = countQuery.value("total").toInt();
    }

    // 计算平均每笔交易盈亏
    if (result.totalTrades > 0) {
        result.averageProfitPerTrade = result.totalProfit / result.totalTrades;
    }

    // 计算胜率
    QSqlQuery winQuery(m_dbManager->database());
    winQuery.prepare(
        "SELECT COUNT(*) as winning_trades \
         FROM (\
             SELECT t1.stock_id, t1.trade_date, t1.price as buy_price, \
                    (SELECT MIN(t2.price) FROM `transaction` t2 \
                     WHERE t2.stock_id = t1.stock_id AND t2.trade_date > t1.trade_date \
                     AND t2.trade_type = '卖出') as sell_price \
             FROM `transaction` t1 \
             WHERE t1.trade_type = '买入'\
         ) as trades \
         WHERE sell_price > buy_price"
    );

    if (winQuery.exec() && winQuery.next()) {
        int winningTrades = winQuery.value("winning_trades").toInt();
        if (result.totalTrades > 0) {
            result.winRate = static_cast<double>(winningTrades) / result.totalTrades * 100;
        }
    }

    // 股票盈亏数据已在前面计算未实现盈亏时添加
    // 按盈亏金额降序排序
    std::sort(result.stockProfit.begin(), result.stockProfit.end(), [](const QPair<QString, double>& a, const QPair<QString, double>& b) {
        return a.second > b.second;
    });

    return result;
}

QList<MonthlyProfit> StatisticsManager::calculateMonthlyProfit()
{
    QList<MonthlyProfit> result;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return result;
    }

    // 获取所有交易记录并按月份分组
    QSqlQuery query(m_dbManager->database());
    query.exec(
        "SELECT strftime('%Y-%m', trade_date) as month, "
        "SUM(CASE WHEN trade_type = '买入' THEN price * quantity + fee ELSE 0 END) as buy_amount, "
        "SUM(CASE WHEN trade_type = '卖出' THEN price * quantity - fee ELSE 0 END) as sell_amount "
        "FROM `transaction` "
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

    QSqlQuery query(m_dbManager->database());
    if (query.exec(
        QString("SELECT "
        "SUM(CASE WHEN trade_type = '买入' THEN price * quantity + fee ELSE 0 END) as buy_amount, "
        "SUM(CASE WHEN trade_type = '卖出' THEN price * quantity - fee ELSE 0 END) as sell_amount "
        "FROM `transaction` "
        "WHERE trade_date LIKE '%1%'").arg(yearStr)
    ) && query.next()) {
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

    QSqlQuery query(m_dbManager->database());
    query.exec(
        "SELECT s.code, s.name, COUNT(t.id) as count, SUM(t.price * t.quantity) as total_amount "
        "FROM `transaction` t JOIN stock s ON t.stock_id = s.id "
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
    QSqlQuery query(m_dbManager->database());
    query.exec(
        "SELECT stock_id, "
        "SUM(CASE WHEN trade_type = '买入' THEN quantity ELSE -quantity END) as holding "
        "FROM `transaction` "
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
    QSqlQuery query(m_dbManager->database());
    if (query.exec(
        "SELECT "
        "SUM(CASE WHEN trade_type = '买入' THEN price * quantity + fee ELSE 0 END) as total_buy, "
        "SUM(CASE WHEN trade_type = '卖出' THEN price * quantity - fee ELSE 0 END) as total_sell "
        "FROM `transaction`"
    ) && query.next()) {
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
    QSqlQuery query(m_dbManager->database());
    query.prepare(
        "SELECT "
        "SUM(CASE WHEN trade_type = '买入' THEN price * quantity + fee ELSE 0 END) as total_buy, "
        "SUM(CASE WHEN trade_type = '卖出' THEN price * quantity - fee ELSE 0 END) as total_sell "
        "FROM `transaction` "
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