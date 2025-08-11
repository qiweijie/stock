#include "include/stockmanager.h"
#include <QFile>
#include <QTextStream>
#include <algorithm>
#include <QDebug>
#include <QDate>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDir>

StockManager::StockManager(DatabaseManager *dbManager, QObject *parent)
    : QObject(parent), m_dbManager(dbManager)
{
    // 初始化时确保数据库已连接
    if (!m_dbManager->initialize()) {
        qCritical() << "数据库初始化失败!";
    }
}

StockManager::~StockManager()
{
    // 析构函数不需要特别处理，DatabaseManager由外部管理
}

bool StockManager::addStock(const StockInfo &stock)
{
    // 验证股票代码是否已存在
    QVector<StockInfo> stocks = getAllStocks();
    for (const StockInfo &existingStock : stocks) {
        if (existingStock.code == stock.code) {
            qWarning() << "股票代码已存在" << stock.code;
            throw std::runtime_error(QString("股票代码 '%1' 已存在，请使用其他代码").arg(stock.code).toStdString());
        }
    }

    bool result = m_dbManager->addStock(stock);
    if (result) {
        emit dataUpdated();
    }
    return result;
}

bool StockManager::updateStock(int id, const StockInfo &stock)
{
    // 验证股票ID是否存在
    StockInfo existingStock = getStockById(id);
    if (existingStock.id == -1) {
        qWarning() << "找不到股票ID:" << id;
        return false;
    }

    // 验证新的股票代码是否已被其他股票使用
    QVector<StockInfo> stocks = getAllStocks();
    for (const StockInfo &s : stocks) {
        if (s.code == stock.code && s.id != id) {
            qWarning() << "股票代码已被其他股票使用:" << stock.code;
            throw std::runtime_error(QString("股票代码 '%1' 已被其他股票使用，请使用其他代码").arg(stock.code).toStdString());
        }
    }

    bool result = m_dbManager->updateStock(id, stock);
    if (result) {
        emit dataUpdated();
    }
    return result;
}

bool StockManager::deleteStock(int id)
{
    // 验证股票ID是否存在
    StockInfo existingStock = getStockById(id);
    if (existingStock.id == -1) {
        qWarning() << "找不到股票ID:" << id;
        return false;
    }

    // 检查是否有相关交易记录
    QVector<TransactionInfo> transactions = getTransactionsByStockId(id);
    if (!transactions.isEmpty()) {
        // 有交易记录，提示用户是否确认删除
        // 注意：在实际应用中，这里应该弹出确认对话框
        qInfo() << "股票" << existingStock.name << "有" << transactions.size() << "条交易记录，删除股票将同时删除这些记录";
    }

    bool result = m_dbManager->deleteStock(id);
    if (result) {
        emit dataUpdated();
    }
    return result;
}

StockInfo StockManager::getStockById(int id)
{
    return m_dbManager->getStockById(id);
}

QVector<StockInfo> StockManager::getAllStocks()
{
    return m_dbManager->getAllStocks();
}

QStandardItemModel* StockManager::getStockModel()
{
    // 查询股票数据
    QVector<StockInfo> stocks = getAllStocks();
    qDebug() << "股票数量: " << stocks.size();

    // 创建标准项模型
    QStandardItemModel* model = new QStandardItemModel(stocks.size(), 11, this);

    // 设置列标题
    model->setHeaderData(0, Qt::Horizontal, tr("ID"));
    model->setHeaderData(1, Qt::Horizontal, tr("代码"));
    model->setHeaderData(2, Qt::Horizontal, tr("名称"));
    model->setHeaderData(3, Qt::Horizontal, tr("市场"));
    model->setHeaderData(4, Qt::Horizontal, tr("板块"));
    model->setHeaderData(5, Qt::Horizontal, tr("行业"));
    model->setHeaderData(6, Qt::Horizontal, tr("概念"));
    model->setHeaderData(7, Qt::Horizontal, tr("股价"));
    model->setHeaderData(8, Qt::Horizontal, tr("持仓股数"));
    model->setHeaderData(9, Qt::Horizontal, tr("持仓平均成本"));
    model->setHeaderData(10, Qt::Horizontal, tr("盈亏金额"));

    // 填充模型数据
    qDebug() << "开始填充模型数据，共 " << stocks.size() << " 行";
    for (int row = 0; row < stocks.size(); ++row) {
        const StockInfo& stock = stocks[row];
        qDebug() << "处理行: " << row << "，股票ID: " << stock.id;

        // 设置股票基本信息
        model->setItem(row, 0, new QStandardItem(QString::number(stock.id)));
        model->setItem(row, 1, new QStandardItem(stock.code));
        model->setItem(row, 2, new QStandardItem(stock.name));
        model->setItem(row, 3, new QStandardItem(stock.market));
        model->setItem(row, 4, new QStandardItem("")); // StockInfo中没有sector成员，使用空字符串
        model->setItem(row, 5, new QStandardItem(stock.industry));
        model->setItem(row, 6, new QStandardItem(stock.concept));

        // 计算并设置持仓信息
        calculateAndSetHoldingInfo(model, row, stock.id, stock.currentPrice);
    }

    return model;
}

void StockManager::calculateAndSetHoldingInfo(QStandardItemModel* model, int row, int stockId, double currentPrice)
{
    // 参数验证
    if (!model) {
        qCritical() << "错误: model参数为nullptr!";
        return;
    }

    if (row < 0) {
        qCritical() << "错误: 无效的行索引: " << row;
        return;
    }

    if (stockId <= 0) {
        qCritical() << "错误: 无效的股票ID: " << stockId;
        return;
    }

    // 获取该股票的所有交易记录
    qDebug() << "开始获取股票ID=" << stockId << "的交易记录";
    QVector<TransactionInfo> transactions = getTransactionsByStockId(stockId);
    qDebug() << "股票ID: " << stockId << " 交易记录数量: " << transactions.size();
    
    // 检查交易记录是否为空但用户声称有交易记录
    if (transactions.isEmpty()) {
        qDebug() << "警告: 股票ID=" << stockId << "没有找到交易记录";
        // 检查股票是否存在
        StockInfo stock = getStockById(stockId);
        if (stock.id == -1) {
            qDebug() << "错误: 股票ID=" << stockId << "不存在";
        } else {
            qDebug() << "股票存在: 代码=" << stock.code << ", 名称=" << stock.name;
            // 尝试直接查询数据库，使用正确的数据库连接
            QSqlQuery query(m_dbManager->getDatabase());
            if (!query.isValid()) {
                qDebug() << "创建直接查询对象失败";
            } else {
                query.prepare("SELECT COUNT(*) FROM transaction WHERE stock_id = :stockId");
                query.bindValue(":stockId", stockId);
                if (query.exec()) {
                    if (query.next()) {
                        int count = query.value(0).toInt();
                        qDebug() << "数据库中实际交易记录数量: " << count;
                        if (count > 0) {
                            qDebug() << "错误: 数据库中有交易记录，但getTransactionsByStockId返回空";
                            // 尝试直接获取交易记录
                            QSqlQuery transactionQuery(m_dbManager->getDatabase());
                            transactionQuery.prepare("SELECT id, trade_type FROM transaction WHERE stock_id = :stockId LIMIT 1");
                            transactionQuery.bindValue(":stockId", stockId);
                            if (transactionQuery.exec() && transactionQuery.next()) {
                                qDebug() << "直接查询到交易记录ID: " << transactionQuery.value(0).toInt() << ", 类型: " << transactionQuery.value(1).toString();
                            }
                        }
                    } else {
                        qDebug() << "直接查询没有结果";
                    }
                } else {
                    qDebug() << "直接查询失败: " << query.lastError().text();
                }
            }
        }
    } else {
        qDebug() << "找到交易记录，第一条记录类型: " << transactions.first().tradeType;
    }

    // 如果没有交易记录，设置默认值并返回
    if (transactions.isEmpty()) {
        qDebug() << "没有找到交易记录，设置持仓信息为0";
        
        // 确保行和列有效
        if (row >= model->rowCount()) {
            qWarning() << "警告: 行索引超出范围: " << row << ", 模型行数: " << model->rowCount();
            return;
        }
        
        if (model->columnCount() <= 9) {
            qWarning() << "警告: 模型列数不足，需要至少10列，当前: " << model->columnCount();
            return;
        }

        model->setItem(row, 7, new QStandardItem(QString::number(currentPrice, 'f', 2)));
        model->setItem(row, 8, new QStandardItem("0"));
        model->setItem(row, 9, new QStandardItem("0.00"));
        model->setItem(row, 10, new QStandardItem("0.00"));
        return;
    }

    // 按交易日期排序，确保先买入后卖出的顺序正确
    std::sort(transactions.begin(), transactions.end(), [](const TransactionInfo& a, const TransactionInfo& b) {
        return a.tradeDate < b.tradeDate;
    });

    // 计算总买入成本和股数
    double totalBuyCost = 0.0;
    int totalBuyQuantity = 0;
    double totalSellRevenue = 0.0;
    int totalSellQuantity = 0;
    double realizedProfit = 0.0; // 已实现盈亏

    for (const TransactionInfo& transaction : transactions) {
        // 忽略大小写判断交易类型
        QString tradeType = transaction.tradeType.toLower();
        if (tradeType.contains("买入") || tradeType.contains("buy")) {
            totalBuyQuantity += transaction.quantity;
            totalBuyCost += transaction.totalAmount + transaction.fee;
            qDebug() << "买入: " << transaction.quantity << "股，价格: " << transaction.price << "，成本: " << transaction.totalAmount + transaction.fee;
        } else if (tradeType.contains("卖出") || tradeType.contains("sell")) {
            totalSellQuantity += transaction.quantity;
            double sellAmount = transaction.price * transaction.quantity;
            totalSellRevenue += sellAmount - transaction.fee;
            qDebug() << "卖出: " << transaction.quantity << "股，价格: " << transaction.price << "，收入: " << sellAmount - transaction.fee;
        } else {
            qDebug() << "未知交易类型: " << transaction.tradeType;
        }
    }

    // 计算持仓股数
    int holdingQuantity = totalBuyQuantity - totalSellQuantity;
    holdingQuantity = qMax(holdingQuantity, 0);

    // 计算平均成本
    double avgCost = 0.0;
    if (totalBuyQuantity > 0) {
        avgCost = totalBuyCost / totalBuyQuantity;
    }

    // 计算已实现盈亏（已卖出部分的盈亏）
    if (totalSellQuantity > 0) {
        double costOfSold = avgCost * totalSellQuantity;
        realizedProfit = totalSellRevenue - costOfSold;
    }

    // 计算未实现盈亏（当前持仓部分的盈亏）
    double unrealizedProfit = (currentPrice - avgCost) * holdingQuantity;

    // 总盈亏
    double totalProfitLoss = realizedProfit + unrealizedProfit;

    qDebug() << "持仓股数: " << holdingQuantity << "，平均成本: " << avgCost;
    qDebug() << "已实现盈亏: " << realizedProfit << "，未实现盈亏: " << unrealizedProfit;
    qDebug() << "当前股价: " << currentPrice << "，总盈亏金额: " << totalProfitLoss;

    // 设置计算结果到模型中
    model->setItem(row, 7, new QStandardItem(QString::number(currentPrice, 'f', 2)));
    model->setItem(row, 8, new QStandardItem(QString::number(holdingQuantity)));
    model->setItem(row, 9, new QStandardItem(QString::number(avgCost, 'f', 2)));
    model->setItem(row, 10, new QStandardItem(QString::number(totalProfitLoss, 'f', 2)));

    qDebug() << "设置持仓信息成功";
}

QVector<StockInfo> StockManager::searchStocks(const QString &keyword)
{
    QVector<StockInfo> allStocks = getAllStocks();
    QVector<StockInfo> result;

    QString lowerKeyword = keyword.toLower();
    for (const StockInfo &stock : allStocks) {
        if (stock.code.toLower().contains(lowerKeyword) ||
            stock.name.toLower().contains(lowerKeyword) ||
            stock.industry.toLower().contains(lowerKeyword) ||
            stock.concept.toLower().contains(lowerKeyword)) {
            result.append(stock);
        }
    }

    return result;
}

bool StockManager::addTransaction(const TransactionInfo &transaction)
{
    // 验证股票是否存在
    StockInfo stock = getStockById(transaction.stockId);
    if (stock.id == -1) {
        qWarning() << "找不到股票ID:" << transaction.stockId;
        return false;
    }

    // 验证交易数量是否为正数
    if (transaction.quantity <= 0) {
        qWarning() << "交易数量必须为正数";
        return false;
    }

    // 验证交易价格是否为正数
    if (transaction.price <= 0) {
        qWarning() << "交易价格必须为正数";
        return false;
    }

    // 验证交易费用是否合理
    if (transaction.fee < 0 || transaction.fee > transaction.price * transaction.quantity * 0.05) {
        qWarning() << "交易费用不合理";
        return false;
    }

    return m_dbManager->addTransaction(transaction);
}

bool StockManager::updateTransaction(int id, const TransactionInfo &transaction)
{
    // 验证交易记录是否存在
    TransactionInfo existingTransaction = getTransactionById(id);
    if (existingTransaction.id == -1) {
        qWarning() << "找不到交易记录ID:" << id;
        return false;
    }

    // 验证股票是否存在
    StockInfo stock = getStockById(transaction.stockId);
    if (stock.id == -1) {
        qWarning() << "找不到股票ID:" << transaction.stockId;
        return false;
    }

    // 验证交易数量是否为正数
    if (transaction.quantity <= 0) {
        qWarning() << "交易数量必须为正数";
        return false;
    }

    // 验证交易价格是否为正数
    if (transaction.price <= 0) {
        qWarning() << "交易价格必须为正数";
        return false;
    }

    return m_dbManager->updateTransaction(id, transaction);
}

bool StockManager::deleteTransaction(int id)
{
    // 验证交易记录是否存在
    TransactionInfo existingTransaction = getTransactionById(id);
    if (existingTransaction.id == -1) {
        qWarning() << "找不到交易记录ID:" << id;
        return false;
    }

    return m_dbManager->deleteTransaction(id);
}

TransactionInfo StockManager::getTransactionById(int id)
{
    return m_dbManager->getTransactionById(id);
}

QVector<TransactionInfo> StockManager::getAllTransactions()
{
    return m_dbManager->getAllTransactions();
}

QVector<TransactionInfo> StockManager::getTransactionsByStockId(int stockId)
{
    return m_dbManager->getTransactionsByStockId(stockId);
}

QVector<TransactionInfo> StockManager::getTransactionsByDateRange(const QDateTime &startDate, const QDateTime &endDate)
{
    QVector<TransactionInfo> allTransactions = getAllTransactions();
    QVector<TransactionInfo> result;

    for (const TransactionInfo &transaction : allTransactions) {
        if (transaction.tradeDate >= startDate && transaction.tradeDate <= endDate) {
            result.append(transaction);
        }
    }

    return result;
}

StatisticsData StockManager::getStatisticsData()
{
    return m_dbManager->getStatisticsData();
}

QVector<QPair<QString, double>> StockManager::getMonthlyProfit()
{
    QVector<QPair<QString, double>> result;

    // 获取所有交易记录
    QVector<TransactionInfo> transactions = getAllTransactions();
    if (transactions.isEmpty()) {
        return result;
    }

    // 按月份分组计算利润
    QMap<QString, double> monthlyProfitMap;

    for (const TransactionInfo &transaction : transactions) {
        if (transaction.tradeType == "卖出") {
            // 计算该笔交易的利润
            // 查找对应的买入记录来计算成本
            QVector<TransactionInfo> buyTransactions = getTransactionsByStockId(transaction.stockId);
            double cost = 0.0;
            int quantity = 0;

            for (const TransactionInfo &buyTransaction : buyTransactions) {
                if (buyTransaction.tradeType == "买入" && buyTransaction.tradeDate < transaction.tradeDate) {
                    cost += buyTransaction.totalAmount + buyTransaction.fee;
                    quantity += buyTransaction.quantity;
                }
            }

            if (quantity > 0) {
                // 计算平均成本
                double avgCost = cost / quantity;
                // 计算卖出利润
                double profit = (transaction.price - avgCost) * transaction.quantity - transaction.fee;

                // 获取交易月份
                QString month = transaction.tradeDate.toString("yyyy-MM");
                monthlyProfitMap[month] += profit;
            }
        }
    }

    // 转换为QVector并按月份排序
    QList<QString> months = monthlyProfitMap.keys();
    months.sort();

    for (const QString &month : months) {
        result.append(qMakePair(month, monthlyProfitMap[month]));
    }

    return result;
}

QVector<QPair<QString, int>> StockManager::getTradeVolumeByStock()
{
    QVector<QPair<QString, int>> result;

    // 获取所有股票
    QVector<StockInfo> stocks = getAllStocks();
    if (stocks.isEmpty()) {
        return result;
    }

    // 计算每只股票的交易次数
    QMap<QString, int> volumeMap;

    for (const StockInfo &stock : stocks) {
        QVector<TransactionInfo> transactions = getTransactionsByStockId(stock.id);
        volumeMap[stock.name] = transactions.size();
    }

    // 转换为QVector并按交易量排序（降序排列）
    QList<QString> stockNames = volumeMap.keys();
    std::sort(stockNames.begin(), stockNames.end(), [&volumeMap](const QString &a, const QString &b) {
        return volumeMap[a] > volumeMap[b];
    });

    for (const QString &name : stockNames) {
        result.append(qMakePair(name, volumeMap[name]));
    }

    return result;
}

bool StockManager::importTransactionsFromCsv(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qCritical() << "无法打开CSV文件:" << filePath;
        return false;
    }

    QTextStream in(&file);
    bool firstLine = true;
    int successCount = 0;
    int failCount = 0;

    while (!in.atEnd()) {
        QString line = in.readLine();
        if (firstLine) {
            // 跳过标题行
            firstLine = false;
            continue;
        }

        // 解析CSV数据
        QStringList fields = line.split(",");
        if (fields.size() < 7) {
            qWarning() << "CSV行格式不正确:" << line;
            failCount++;
            continue;
        }

        // 创建交易记录
        TransactionInfo transaction;

        // 查找股票ID（假设CSV中提供股票代码）
        QString stockCode = fields[0].trimmed();
        QVector<StockInfo> stocks = searchStocks(stockCode);
        if (stocks.isEmpty()) {
            qWarning() << "找不到股票" << stockCode;
            failCount++;
            continue;
        }
        transaction.stockId = stocks.first().id;

        // 设置交易类型
        transaction.tradeType = fields[1].trimmed();

        // 设置交易日期
        transaction.tradeDate = QDateTime::fromString(fields[2].trimmed(), "yyyy-MM-dd HH:mm:ss");
        if (!transaction.tradeDate.isValid()) {
            // 尝试其他日期格式
            transaction.tradeDate = QDateTime::fromString(fields[2].trimmed(), "yyyy-MM-dd");
            if (!transaction.tradeDate.isValid()) {
                qWarning() << "日期格式不正确" << fields[2].trimmed();
                failCount++;
                continue;
            }
        }

        // 设置交易价格
        transaction.price = fields[3].trimmed().toDouble();
        if (transaction.price <= 0) {
            qWarning() << "价格必须为正数" << fields[3].trimmed();
            failCount++;
            continue;
        }

        // 设置交易数量
        transaction.quantity = fields[4].trimmed().toInt();
        if (transaction.quantity <= 0) {
            qWarning() << "数量必须为正数" << fields[4].trimmed();
            failCount++;
            continue;
        }

        // 设置交易费用
        transaction.fee = fields[5].trimmed().toDouble();
        if (transaction.fee < 0) {
            qWarning() << "费用不能为负数" << fields[5].trimmed();
            failCount++;
            continue;
        }

        // 设置用户ID（默认为1，表示admin用户）
        transaction.userId = 1;

        // 计算总金额
        transaction.totalAmount = transaction.price * transaction.quantity;

        // 添加交易记录
        if (addTransaction(transaction)) {
            successCount++;
        } else {
            failCount++;
        }
    }

    file.close();

    qInfo() << "导入完成: 成功" << successCount << "条，失败" << failCount << "条";
    return successCount > 0;
}

bool StockManager::exportTransactionsToCsv(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCritical() << "无法创建CSV文件:" << filePath;
        return false;
    }

    QTextStream out(&file);
    // 写入标题行
    out << "股票代码,股票名称,交易类型,交易日期,价格,数量,费用,总金额\n";

    // 获取所有交易记录
    QVector<TransactionInfo> transactions = getAllTransactions();

    for (const TransactionInfo &transaction : transactions) {
        // 获取股票信息
        StockInfo stock = getStockById(transaction.stockId);

        // 写入交易记录
        out << stock.code << ",";
        out << stock.name << ",";
        out << transaction.tradeType << ",";
        out << transaction.tradeDate.toString("yyyy-MM-dd HH:mm:ss") << ",";
        out << QString::number(transaction.price, 'f', 2) << ",";
        out << QString::number(transaction.quantity) << ",";
        out << QString::number(transaction.fee, 'f', 2) << ",";
        out << QString::number(transaction.totalAmount, 'f', 2) << "\n";
    }

    file.close();

    qInfo() << "交易记录已导出到:" << filePath;
    return true;
}

bool StockManager::exportStatisticsToExcel(const QString &filePath)
{
    // 注意：这里简化实现，实际导出Excel需要使用第三方库如QAxObject或libxlsxwriter
    // 这里我们仅导出为CSV格式作为示例

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCritical() << "无法创建统计文件:" << filePath;
        return false;
    }

    QTextStream out(&file);

    // 写入统计信息
    StatisticsData data = getStatisticsData();

    out << "总利润 " << QString::number(data.totalProfit, 'f', 2) << "\n";
    out << "平均每笔交易利润: " << QString::number(data.averageProfitPerTrade, 'f', 2) << "\n";
    out << "总交易次数 " << QString::number(data.totalTrades) << "\n";
    out << "胜率: " << QString::number(data.winRate, 'f', 2) << "%\n\n";

    out << "股票盈亏情况:\n";
    out << "股票名称,盈亏\n";
    for (const auto &pair : data.stockProfit) {
        out << pair.first << "," << QString::number(pair.second, 'f', 2) << "\n";
    }

    out << "\n月度盈亏情况:\n";
    out << "月份,盈亏\n";
    QVector<QPair<QString, double>> monthlyProfit = getMonthlyProfit();
    for (const auto &pair : monthlyProfit) {
        out << pair.first << "," << QString::number(pair.second, 'f', 2) << "\n";
    }

    out << "\n股票交易活跃度\n";
    out << "股票名称,交易次数\n";
    QVector<QPair<QString, int>> tradeVolume = getTradeVolumeByStock();
    for (const auto &pair : tradeVolume) {
        out << pair.first << "," << QString::number(pair.second) << "\n";
    }

    file.close();

    qInfo() << "统计数据已导出到:" << filePath;
    return true;
}

bool StockManager::backupDatabase(const QString &path)
{
    return m_dbManager->backupDatabase(path);
}

bool StockManager::restoreDatabase(const QString &path)
{
    return m_dbManager->restoreDatabase(path);
}

bool StockManager::addUser(const QString &username, const QString &password, const QString &email)
{
    // 验证用户名是否已存在
    // 这里简化处理，实际应用中应该查询数据库
    Q_UNUSED(username)
    Q_UNUSED(password)
    Q_UNUSED(email)

    return m_dbManager->addUser(username, password, email);
}

bool StockManager::updateUser(int id, const QString &username, const QString &password, const QString &email)
{
    return m_dbManager->updateUser(id, username, password, email);
}

bool StockManager::deleteUser(int id)
{
    return m_dbManager->deleteUser(id);
}

bool StockManager::verifyUser(const QString &username, const QString &password)
{
    return m_dbManager->verifyUser(username, password);
}

