#include "../include/transactionmanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QFile>
#include <QIODevice>
#include <QTextStream>
#include <algorithm>

TransactionManager::TransactionManager(DatabaseManager *dbManager, QObject *parent)
    : QObject(parent), m_dbManager(dbManager)
{
}

TransactionManager::~TransactionManager()
{
    // 清理资源
}

bool TransactionManager::checkSellQuantity(int stockId, int quantity)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    // 获取该股票的所有交易记录
    QList<Transaction> transactions = getTransactionsByStockId(stockId);

    // 计算当前持仓数量
    int holdingQuantity = 0;
    for (const Transaction& t : transactions) {
        QString tType = t.transactionType.toLower();
        if (tType.contains("买入") || tType.contains("buy")) {
            holdingQuantity += t.quantity;
        } else if (tType.contains("卖出") || tType.contains("sell")) {
            holdingQuantity -= t.quantity;
        }
    }

    // 确保持仓数量不为负数
    holdingQuantity = qMax(holdingQuantity, 0);

    // 检查卖出数量是否超过持仓数量
    if (quantity > holdingQuantity) {
        qWarning() << "卖出数量超过持仓数量: " << quantity << " > " << holdingQuantity;
        return false;
    }

    return true;
}

bool TransactionManager::addTransaction(const Transaction &transaction, QString &errorMessage)
{
    // 记录交易开始信息，包含股票代码和名称
    QString stockInfo = QString("股票ID=%1").arg(transaction.stockId);
    if (!transaction.stockCode.isEmpty()) {
        stockInfo += QString(", 股票代码=%1").arg(transaction.stockCode);
    }
    if (!transaction.stockName.isEmpty()) {
        stockInfo += QString(", 股票名称=%1").arg(transaction.stockName);
    }
    qDebug() << "开始添加交易记录: " << stockInfo << ", 交易类型=" << transaction.transactionType << ", 数量=" << transaction.quantity << ", 价格=" << transaction.price;
    
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "添加交易记录失败: 数据库未连接";
        errorMessage = "添加交易记录失败: 数据库未连接";
        return false;
    }

    // 获取该股票的所有交易记录
    QList<Transaction> transactions = getTransactionsByStockId(transaction.stockId);
    qDebug() << "获取到" << transactions.size() << "条该股票的历史交易记录";
    
    // 按交易日期升序排序，确保正确计算持仓
    std::sort(transactions.begin(), transactions.end(), [](const Transaction& a, const Transaction& b) {
        return a.transactionDate < b.transactionDate;
    });
    qDebug() << "交易记录已按日期升序排序";

    // 初始化持仓数量
    int holdingQuantity = 0;
    
    // 当交易类型为卖出时，检查持仓数量
    QString tradeType = transaction.transactionType.toLower();
    if (tradeType.contains("卖出") || tradeType.contains("sell")) {
        qDebug() << "执行卖出交易检查";
        // 计算当前持仓数量（只计算交易时间小于等于当前交易时间的交易）
        for (const Transaction& t : transactions) {
            // 只计算交易时间小于等于当前交易时间的记录
            if (t.transactionDate <= transaction.transactionDate) {
                QString tType = t.transactionType.toLower();
                if (tType.contains("买入") || tType.contains("buy")) {
                    holdingQuantity += t.quantity;
                } else if (tType.contains("卖出") || tType.contains("sell")) {
                    holdingQuantity -= t.quantity;
                }
            }
        }
        
        // 确保持仓数量不为负数
        holdingQuantity = qMax(holdingQuantity, 0);
        
        // 检查卖出数量是否超过持仓数量
        if (transaction.quantity > holdingQuantity) {
            qWarning() << "卖出数量超过持仓数量: " << transaction.quantity << " > " << holdingQuantity;
            qWarning() << "  交易详情: 股票ID=" << transaction.stockId << ", 交易日期=" << transaction.transactionDate.toString("yyyy-MM-dd HH:mm:ss");
            errorMessage = QString("卖出数量超过持仓数量！当前持仓: %1, 卖出数量: %2").arg(holdingQuantity).arg(transaction.quantity);
            return false;
        }
        qDebug() << "卖出交易检查通过: 当前持仓=" << holdingQuantity << ", 卖出数量=" << transaction.quantity;
    }

    QSqlQuery query(m_dbManager->database());
    // 计算当前持仓股数（所有小于等于当前交易时间的交易）
        holdingQuantity = 0; // 重新初始化持仓数量
        int buyCount = 0;
        int sellCount = 0;
        // 已经按日期升序排序过的transactions列表
        for (const Transaction& t : transactions) {
            // 只计算交易时间小于等于当前交易时间的记录
            if (t.transactionDate <= transaction.transactionDate) {
                QString tType = t.transactionType.toLower();
                if (tType.contains("买入") || tType.contains("buy")) {
                    holdingQuantity += t.quantity;
                    buyCount++;
                } else if (tType.contains("卖出") || tType.contains("sell")) {
                    holdingQuantity -= t.quantity;
                    sellCount++;
                }
            }
        }
        holdingQuantity = qMax(holdingQuantity, 0);
        qDebug() << "交易前持仓数量: " << holdingQuantity << " (基于" << buyCount << "条买入记录和" << sellCount << "条卖出记录计算)";

        // 计算本次交易后的持仓股数
        int newPosition = holdingQuantity;
        QString tType = transaction.transactionType.toLower();
        if (tType.contains("买入") || tType.contains("buy")) {
            newPosition += transaction.quantity;
            qDebug() << "买入交易: 持仓增加" << transaction.quantity << "股";
        } else if (tType.contains("卖出") || tType.contains("sell")) {
            newPosition -= transaction.quantity;
            qDebug() << "卖出交易: 持仓减少" << transaction.quantity << "股";
        }
        qDebug() << "交易后持仓数量(position): " << newPosition;

        // 准备SQL语句并绑定参数
        query.prepare("INSERT INTO `transaction` (stock_id, trade_type, trade_date, price, quantity, fee, total_amount, position, user_id, notes, reason, reflection) VALUES (:stockId, :type, :date, :price, :quantity, :fee, :totalAmount, :position, :userId, :notes, :reason, :reflection)");
        query.bindValue(":stockId", transaction.stockId);
        query.bindValue(":type", transaction.transactionType);
        query.bindValue(":date", transaction.transactionDate);
        query.bindValue(":price", transaction.price);
        query.bindValue(":quantity", transaction.quantity);
        query.bindValue(":fee", transaction.fee);
        query.bindValue(":totalAmount", transaction.totalAmount);
        query.bindValue(":position", newPosition);
        query.bindValue(":userId", 1); // 默认用户ID为1
        query.bindValue(":notes", transaction.notes);
        query.bindValue(":reason", transaction.reason);
        query.bindValue(":reflection", transaction.reflection);
        qDebug() << "准备插入交易记录，SQL: INSERT INTO transaction 包含12个字段和参数";
        qDebug() << "  核心交易参数: 价格=" << transaction.price << ", 数量=" << transaction.quantity << ", 费用=" << transaction.fee << ", 总金额=" << transaction.totalAmount;

    if (!query.exec()) {
        QString errorMsg = query.lastError().text();
        qWarning() << "Failed to add transaction:" << errorMsg;
        
        // 添加更详细的错误信息日志
        if (errorMsg.contains("Parameter count mismatch", Qt::CaseInsensitive)) {
            qWarning() << "错误详情: 参数数量不匹配 - 检查数据库表结构与SQL语句是否一致";
            qWarning() << "当前SQL语句: INSERT INTO `transaction` (stock_id, trade_type, trade_date, price, quantity, fee, total_amount, position, user_id, notes, reason, reflection) VALUES (:stockId, :type, :date, :price, :quantity, :fee, :totalAmount, :position, :userId, :notes, :reason, :reflection)";
            qWarning() << "绑定的参数数量: 12";
        }
        errorMessage = "添加交易记录失败: " + errorMsg;
        return false;
    }
    qDebug() << "交易记录添加成功，生成ID: " << query.lastInsertId().toInt();

    Transaction addedTransaction = transaction;
    addedTransaction.id = query.lastInsertId().toInt();

    // 获取股票代码和名称
    QSqlQuery stockQuery(m_dbManager->database());
    stockQuery.prepare("SELECT code, name FROM stock WHERE id = :id");
    stockQuery.bindValue(":id", transaction.stockId);
    if (stockQuery.exec() && stockQuery.next()) {
        addedTransaction.stockCode = stockQuery.value(0).toString();
        addedTransaction.stockName = stockQuery.value(1).toString();
    }

    emit transactionAdded(addedTransaction);
    emit dataUpdated();
    return true;
}

void TransactionManager::recalculateStockPositions(int stockId)
{
    qInfo() << "开始重新计算股票ID=" << stockId << "的所有交易记录持仓股数";
    
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "数据库未连接，无法重新计算持仓股数";
        return;
    }
    
    // 获取该股票的所有交易记录
    QList<Transaction> transactions = getTransactionsByStockId(stockId);
    
    // 按交易日期升序排序
    std::sort(transactions.begin(), transactions.end(), [](const Transaction& a, const Transaction& b) {
        return a.transactionDate < b.transactionDate;
    });
    
    qInfo() << "找到" << transactions.size() << "条交易记录，已按日期排序";
    
    // 开始事务
    m_dbManager->database().transaction();
    
    int currentPosition = 0;
    int updatedCount = 0;
    
    // 重新计算每条记录的持仓股数
    for (const Transaction& transaction : transactions) {
        // 先保存原始position值
        int originalPosition = transaction.position;
        
        // 根据交易类型更新当前持仓
        QString tType = transaction.transactionType.toLower();
        if (tType.contains("买入") || tType.contains("buy")) {
            currentPosition += transaction.quantity;
        } else if (tType.contains("卖出") || tType.contains("sell")) {
            currentPosition -= transaction.quantity;
            // 确保持仓数量不为负数
            currentPosition = qMax(currentPosition, 0);
        }
        
        // 如果持仓股数有变化，更新数据库
        if (currentPosition != originalPosition) {
            QSqlQuery query(m_dbManager->database());
            query.prepare("UPDATE `transaction` SET position = :position WHERE id = :id");
            query.bindValue(":position", currentPosition);
            query.bindValue(":id", transaction.id);
            
            if (query.exec()) {
                updatedCount++;
                qDebug() << "更新交易ID=" << transaction.id << "的持仓股数：" << originalPosition << "->" << currentPosition;
            } else {
                qWarning() << "无法更新交易ID=" << transaction.id << "的持仓股数：" << query.lastError().text();
            }
        }
    }
    
    // 提交事务
    if (m_dbManager->database().commit()) {
        qInfo() << "重新计算持仓股数完成，更新了" << updatedCount << "条交易记录";
    } else {
        qWarning() << "提交重新计算持仓股数的事务失败";
    }
}

bool TransactionManager::updateTransaction(int id, const Transaction &transaction)
{
    qDebug() << "开始更新交易记录: ID=" << id << ", 股票ID=" << transaction.stockId << ", 交易类型=" << transaction.transactionType;
    
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QSqlQuery query(m_dbManager->database());
    // 计算当前持仓股数（不包含当前要更新的交易，且只计算交易时间小于等于当前交易时间的交易）
        int holdingQuantity = 0;
        QList<Transaction> transactions = getTransactionsByStockId(transaction.stockId);
        qDebug() << "获取到" << transactions.size() << "条该股票的历史交易记录";
        
        // 按交易日期升序排序，确保正确计算持仓
        std::sort(transactions.begin(), transactions.end(), [](const Transaction& a, const Transaction& b) {
            return a.transactionDate < b.transactionDate;
        });
        qDebug() << "交易记录已按日期升序排序";
        
        for (const Transaction& t : transactions) {
            if (t.id == id) continue; // 跳过当前要更新的交易
            // 只计算交易时间小于等于当前交易时间的记录
            if (t.transactionDate <= transaction.transactionDate) {
                QString tType = t.transactionType.toLower();
                if (tType.contains("买入") || tType.contains("buy")) {
                    holdingQuantity += t.quantity;
                } else if (tType.contains("卖出") || tType.contains("sell")) {
                    holdingQuantity -= t.quantity;
                }
            }
        }
        holdingQuantity = qMax(holdingQuantity, 0);
        qDebug() << "更新前持仓数量(不包含当前交易): " << holdingQuantity;

        // 计算更新后交易的持仓股数
        int newPosition = holdingQuantity;
        QString tType = transaction.transactionType.toLower();
        if (tType.contains("买入") || tType.contains("buy")) {
            newPosition += transaction.quantity;
        } else if (tType.contains("卖出") || tType.contains("sell")) {
            newPosition -= transaction.quantity;
        }
        qDebug() << "更新后持仓数量(position): " << newPosition;

        query.prepare("UPDATE `transaction` SET stock_id = :stockId, trade_type = :type, trade_date = :date, price = :price, quantity = :quantity, fee = :fee, total_amount = :totalAmount, position = :position, user_id = :userId, notes = :notes, reason = :reason, reflection = :reflection WHERE id = :id");
        query.bindValue(":stockId", transaction.stockId);
        query.bindValue(":type", transaction.transactionType);
        query.bindValue(":date", transaction.transactionDate);
        query.bindValue(":price", transaction.price);
        query.bindValue(":quantity", transaction.quantity);
        query.bindValue(":fee", transaction.fee);
        query.bindValue(":totalAmount", transaction.totalAmount);
        query.bindValue(":position", newPosition);
        query.bindValue(":userId", 1); // 默认用户ID为1
        query.bindValue(":notes", transaction.notes);
        query.bindValue(":reason", transaction.reason);
        query.bindValue(":reflection", transaction.reflection);
        query.bindValue(":id", id);
        qDebug() << "准备更新交易记录，SQL: UPDATE transaction SET ... WHERE id =" << id;

    if (!query.exec()) {
        QString errorMsg = query.lastError().text();
        qWarning() << "Failed to update transaction:" << errorMsg;
        
        // 添加更详细的错误信息日志
        if (errorMsg.contains("Parameter count mismatch", Qt::CaseInsensitive)) {
            qWarning() << "错误详情: 参数数量不匹配 - 检查数据库表结构与SQL语句是否一致";
            qWarning() << "当前SQL语句: UPDATE `transaction` SET stock_id = :stockId, trade_type = :type, trade_date = :date, price = :price, quantity = :quantity, fee = :fee, total_amount = :totalAmount, position = :position, user_id = :userId, notes = :notes, reason = :reason, reflection = :reflection WHERE id = :id";
            qWarning() << "绑定的参数数量: 12";
        }
        return false;
    }
    qDebug() << "交易记录更新成功，ID: " << id;

    // Create a Transaction object for the signal
    Transaction updatedTransaction = transaction;
    updatedTransaction.id = id;

    // Get stock code and name if not already set
    if (updatedTransaction.stockCode.isEmpty() || updatedTransaction.stockName.isEmpty()) {
        QSqlQuery stockQuery(m_dbManager->database());
        stockQuery.prepare("SELECT code, name FROM stock WHERE id = :id");
        stockQuery.bindValue(":id", transaction.stockId);
        if (stockQuery.exec() && stockQuery.next()) {
            updatedTransaction.stockCode = stockQuery.value(0).toString();
            updatedTransaction.stockName = stockQuery.value(1).toString();
        }
    }

    emit transactionUpdated(updatedTransaction);
    emit dataUpdated();
    return true;
}

Transaction TransactionManager::getTransactionById(int id)
{
    Transaction transaction;
    transaction.id = -1; // Default to invalid ID

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transaction;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.id = :id");
    query.bindValue(":id", id);

    if (query.exec() && query.next()) {
        transaction.id = query.value("id").toInt();
        transaction.stockId = query.value("stock_id").toInt();
        transaction.stockCode = query.value("code").toString();
        transaction.stockName = query.value("name").toString();
        transaction.transactionType = query.value("trade_type").toString();
        // 读取交易日期并移除毫秒信息
        QDateTime dateTime = query.value("trade_date").toDateTime();
        dateTime.setTime(QTime(dateTime.time().hour(), dateTime.time().minute(), dateTime.time().second()));
        transaction.transactionDate = dateTime;
        transaction.price = query.value("price").toDouble();
        transaction.quantity = query.value("quantity").toInt();
        transaction.fee = query.value("fee").toDouble();
        transaction.totalAmount = query.value("total_amount").toDouble();
    transaction.position = query.value("position").toInt();
    transaction.notes = query.value("notes").toString();
    transaction.reason = query.value("reason").toString();
    transaction.reflection = query.value("reflection").toString();
    } else {
        qWarning() << "Failed to get transaction by ID:" << query.lastError().text();
    }

    return transaction;
}

bool TransactionManager::deleteTransaction(int transactionId)
{
    qDebug() << "开始删除交易记录: ID=" << transactionId;
    
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "删除交易记录失败: 数据库未连接";
        return false;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("DELETE FROM `transaction` WHERE id = :id");
    query.bindValue(":id", transactionId);
    qDebug() << "准备删除交易记录，SQL: DELETE FROM transaction WHERE id =" << transactionId;

    if (!query.exec()) {
        qWarning() << "删除交易记录失败: ID=" << transactionId << ", 错误: " << query.lastError().text();
        return false;
    }
    
    qDebug() << "交易记录删除成功: ID=" << transactionId;

    emit transactionDeleted(transactionId);
    emit dataUpdated();
    return true;
}

QSqlQueryModel* TransactionManager::getTransactionModel()
{
    QSqlQueryModel* model = new QSqlQueryModel(this);
    QSqlQuery query(m_dbManager->database());
    // 在SQL查询中格式化日期，只保留年月日和小时
    query.prepare("SELECT t.id, s.code, s.name, t.trade_type, strftime('%Y-%m-%d %H', t.trade_date, 'localtime') as formatted_date, t.price, t.quantity, t.fee, t.total_amount, t.position, t.reason, t.reflection FROM `transaction` t JOIN stock s ON t.stock_id = s.id ORDER BY t.trade_date DESC");
    query.exec();
    model->setQuery(query);
    return model;
}

QList<Transaction> TransactionManager::getAllTransactions()
{
    QList<Transaction> transactions;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transactions;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id ORDER BY t.trade_date DESC");
    query.exec();
    while (query.next()) {
        transactions.append(mapQueryToTransaction(query));
    }

    return transactions;
}

QList<Transaction> TransactionManager::getTransactionsByStockId(int stockId)
{
    QList<Transaction> transactions;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transactions;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.stock_id = :stockId ORDER BY t.trade_date DESC");
    query.bindValue(":stockId", stockId);

    if (query.exec()) {
        while (query.next()) {
            transactions.append(mapQueryToTransaction(query));
        }
        qDebug() << "查询成功，找到" << transactions.size() << "条记录";
    } else {
        qWarning() << "Failed to get transactions by stock ID:" << query.lastError().text();
    }

    return transactions;
}

QList<Transaction> TransactionManager::getTransactionsByDateRange(const QDateTime &startDate, const QDateTime &endDate)
{
    QList<Transaction> transactions;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transactions;
    }

    // 处理日期时间，移除毫秒信息，确保与mapQueryToTransaction方法中的处理一致
    QDateTime adjustedStartDate = startDate;
    adjustedStartDate.setTime(QTime(adjustedStartDate.time().hour(), adjustedStartDate.time().minute(), adjustedStartDate.time().second()));
    
    QDateTime adjustedEndDate = endDate;
    adjustedEndDate.setTime(QTime(adjustedEndDate.time().hour(), adjustedEndDate.time().minute(), adjustedEndDate.time().second()));

    // 使用DatabaseManager提供的数据库连接创建查询对象
    QSqlQuery query(m_dbManager->getDatabase());
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.trade_date BETWEEN :startDate AND :endDate ORDER BY t.trade_date DESC");
    query.bindValue(":startDate", adjustedStartDate);
    query.bindValue(":endDate", adjustedEndDate);

    if (query.exec()) {
        while (query.next()) {
            transactions.append(mapQueryToTransaction(query));
        }
        qDebug() << "查询成功，找到" << transactions.size() << "条记录";
    } else {
        qWarning() << "Failed to get transactions by date range:" << query.lastError().text();
    }

    return transactions;
}

QList<Transaction> TransactionManager::getTransactionsByType(const QString &type)
{
    QList<Transaction> transactions;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transactions;
    }

    // 使用DatabaseManager提供的数据库连接创建查询对象
    QSqlQuery query(m_dbManager->getDatabase());
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.trade_type = :type ORDER BY t.trade_date DESC");
    query.bindValue(":type", type);

    if (query.exec()) {
        while (query.next()) {
            transactions.append(mapQueryToTransaction(query));
        }
        qDebug() << "查询成功，找到" << transactions.size() << "条记录";
    } else {
        qWarning() << "Failed to get transactions by type:" << query.lastError().text();
    }

    return transactions;
}

QList<Transaction> TransactionManager::searchTransactions(const QString &keyword, int stockId)
{
    QList<Transaction> transactions;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transactions;
    }

    // 使用DatabaseManager提供的数据库连接创建查询对象
    QSqlQuery query(m_dbManager->getDatabase());
    QString sqlQuery;

    // 构建查询条件
    if (keyword.isEmpty() && stockId == -1) {
        // 查询所有交易记录
        sqlQuery = "SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id ORDER BY t.trade_date DESC";
        query.prepare(sqlQuery);
    } else if (!keyword.isEmpty() && stockId == -1) {
        // 仅按关键词搜索
        sqlQuery = "SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE s.code LIKE :keyword OR s.name LIKE :keyword ORDER BY t.trade_date DESC";
        query.prepare(sqlQuery);
        query.bindValue(":keyword", QString("%1%").arg(keyword));
    } else if (keyword.isEmpty() && stockId != -1) {
        // 仅按股票ID筛选
        sqlQuery = "SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.stock_id = :stockId ORDER BY t.trade_date DESC";
        query.prepare(sqlQuery);
        query.bindValue(":stockId", stockId);
    } else {
        // 同时按关键词和股票ID筛选
        sqlQuery = "SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.stock_id = :stockId AND (s.code LIKE :keyword OR s.name LIKE :keyword) ORDER BY t.trade_date DESC";
        query.prepare(sqlQuery);
        query.bindValue(":stockId", stockId);
        query.bindValue(":keyword", QString("%1%").arg(keyword));
    }

    qDebug() << "执行SQL查询: " << sqlQuery;
    if (keyword.isEmpty() && stockId == -1) {
        qDebug() << "查询所有交易记录";
    } else if (!keyword.isEmpty() && stockId == -1) {
        qDebug() << "搜索关键词: " << keyword;
    } else if (keyword.isEmpty() && stockId != -1) {
        qDebug() << "按股票ID筛选: " << stockId;
    } else {
        qDebug() << "搜索关键词: " << keyword << " 且 按股票ID筛选: " << stockId;
    }

    if (query.exec()) {
        while (query.next()) {
            transactions.append(mapQueryToTransaction(query));
        }
    } else {
        qWarning() << "Failed to search transactions:" << query.lastError().text();
    }

    return transactions;
}

Transaction TransactionManager::mapQueryToTransaction(const QSqlQuery &query)
{
    Transaction transaction;
    transaction.id = query.value("id").toInt();
    transaction.stockId = query.value("stock_id").toInt();
    transaction.stockCode = query.value("code").toString();
    transaction.stockName = query.value("name").toString();
    transaction.transactionType = query.value("trade_type").toString();
    // 读取交易日期并移除毫秒信息
    QDateTime dateTime = query.value("trade_date").toDateTime();
    dateTime.setTime(QTime(dateTime.time().hour(), dateTime.time().minute(), dateTime.time().second()));
    transaction.transactionDate = dateTime;
    transaction.price = query.value("price").toDouble();
    transaction.quantity = query.value("quantity").toInt();
    transaction.fee = query.value("fee").toDouble();
    transaction.position = query.value("position").toInt();
    transaction.totalAmount = query.value("total_amount").toDouble();
    transaction.notes = query.value("notes").toString();
    
    // 添加交易理由和交易反思
    transaction.reason = query.value("reason").toString();
    transaction.reflection = query.value("reflection").toString();

    return transaction;
}

bool TransactionManager::importTransactions(const QString &filePath)
{
    qInfo() << "开始导入交易记录，文件路径：" << filePath;
    
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "数据库未连接，无法导入交易记录";
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "无法打开导入文件：" << file.errorString();
        return false;
    }

    QTextStream in(&file);
    // Qt 6中QFile默认使用UTF-8编码，不需要额外设置
    
    QString header = in.readLine(); // 跳过表头
    qInfo() << "导入文件表头：" << header;
    if (header.isEmpty()) {
        qWarning() << "导入文件为空或缺少表头";
        file.close();
        return false;
    }

    bool success = true;
    int importedCount = 0;
    int lineNumber = 1; // 记录行号，方便定位错误

    // 创建一个临时列表来存储已经导入但尚未提交到数据库的交易记录
    // 这样可以在计算持仓股数时考虑到这些记录
    QList<Transaction> tempTransactions;
    
    // 创建一个列表来存储所有解析出的交易记录
    QList<Transaction> allTransactions;

    // 开始事务
    if (!m_dbManager->database().transaction()) {
        qWarning() << "无法开始数据库事务";
        file.close();
        return false;
    }
    qInfo() << "数据库事务已开始，准备导入数据";

    // 第一阶段：解析所有交易记录
    while (!in.atEnd()) {
        lineNumber++;
        QString line = in.readLine();
        QStringList fields = line.split(',');

        // 检查字段数量是否匹配
        if (fields.size() < 7) {
            qWarning() << "第" << lineNumber << "行格式无效：字段数量不足（至少需要7个字段）";
            qWarning() << "问题行内容：" << line;
            success = false;
            break;
        }

        // 创建交易记录
        Transaction transaction;
        transaction.stockCode = fields[0].trimmed();
        transaction.stockName = fields[1].trimmed();
        transaction.transactionType = fields[2].trimmed();
        
        // 尝试解析日期，支持多种格式
        QString dateStr = fields[3].trimmed();
        QDateTime dateTime = QDateTime::fromString(dateStr, "yyyy-MM-dd HH:mm:ss");
        if (!dateTime.isValid()) {
            // 尝试其他常见日期格式
            dateTime = QDateTime::fromString(dateStr, "yyyy-MM-dd");
            if (dateTime.isValid()) {
                // 如果只有日期，设置时间为00:00:00
                dateTime.setTime(QTime(0, 0, 0));
            } else {
                qWarning() << "第" << lineNumber << "行日期格式无效：" << dateStr;
                success = false;
                break;
            }
        }
        transaction.transactionDate = dateTime;
        
        // 检查并转换价格
        bool priceOk;
        double price = fields[4].trimmed().toDouble(&priceOk);
        if (!priceOk || price <= 0) {
            qWarning() << "第" << lineNumber << "行价格无效：" << fields[4].trimmed();
            success = false;
            break;
        }
        transaction.price = price;
        
        // 检查并转换数量
        bool quantityOk;
        int quantity = fields[5].trimmed().toInt(&quantityOk);
        if (!quantityOk || quantity <= 0) {
            qWarning() << "第" << lineNumber << "行数量无效：" << fields[5].trimmed();
            success = false;
            break;
        }
        transaction.quantity = quantity;
        
        // 检查并转换费用
        bool feeOk;
        double fee = fields[6].trimmed().toDouble(&feeOk);
        if (!feeOk || fee < 0) {
            qWarning() << "第" << lineNumber << "行费用无效：" << fields[6].trimmed();
            success = false;
            break;
        }
        transaction.fee = fee;
        
        transaction.totalAmount = transaction.price * transaction.quantity;

        // 初始化笔记字段为空
        transaction.notes = "";
        
        // 根据CSV文件结构，正确的字段顺序是：
        // 0:股票代码, 1:股票名称, 2:交易类型, 3:交易日期, 4:价格, 5:数量, 6:费用, 7:总金额, 8:交易理由, 9:交易反思
        
        // 如果CSV中包含交易理由列，从fields[8]读取
        if (fields.size() > 8) {
            transaction.reason = fields[8].trimmed();
        }
        // 如果CSV中包含交易反思列，从fields[9]读取
        if (fields.size() > 9) {
            transaction.reflection = fields[9].trimmed();
        }
        
        // 根据股票代码查找股票ID
        QSqlQuery stockQuery(m_dbManager->database());
        stockQuery.prepare("SELECT id FROM stock WHERE code = :code");
        stockQuery.bindValue(":code", transaction.stockCode);

        if (stockQuery.exec() && stockQuery.next()) {
            transaction.stockId = stockQuery.value(0).toInt();
            // 添加到所有交易记录列表
            allTransactions.append(transaction);
        } else {
            qWarning() << "在第" << lineNumber << "行找不到股票代码对应的股票：" << transaction.stockCode;
            success = false;
            break;
        }
    }

    // 如果解析过程中出错，直接返回
    if (!success) {
        file.close();
        return false;
    }

    // 按交易日期升序排序所有交易记录，确保按时间顺序处理
    std::sort(allTransactions.begin(), allTransactions.end(), [](const Transaction& a, const Transaction& b) {
        return a.transactionDate < b.transactionDate;
    });

    qInfo() << "已解析并排序" << allTransactions.size() << "条交易记录，开始添加到数据库";

    // 第二阶段：按时间顺序处理所有交易记录
    for (int i = 0; i < allTransactions.size(); i++) {
        Transaction transaction = allTransactions[i];
        importedCount++;
        
        // 首先检查是否为卖出交易，如果是则验证卖出数量是否合法
        QString tradeType = transaction.transactionType.toLower();
        if (tradeType.contains("卖出") || tradeType.contains("sell")) {
            qDebug() << "导入第" << importedCount << "条记录：卖出交易验证，股票代码=" << transaction.stockCode << "，数量=" << transaction.quantity;
            
            // 计算当前持仓数量（数据库中已有记录 + 临时列表中的记录）
            int holdingQuantity = 0;
            
            // 计算数据库中已有的持仓数量（只计算交易时间小于等于当前交易时间的交易）
            QList<Transaction> dbTransactions = getTransactionsByStockId(transaction.stockId);
            int dbHolding = 0;
            for (const Transaction& t : dbTransactions) {
                if (t.transactionDate <= transaction.transactionDate) {
                    QString tType = t.transactionType.toLower();
                    if (tType.contains("买入") || tType.contains("buy")) {
                        dbHolding += t.quantity;
                    } else if (tType.contains("卖出") || tType.contains("sell")) {
                        dbHolding -= t.quantity;
                    }
                }
            }
            holdingQuantity += dbHolding;
            qDebug() << "  数据库中已有的持仓数量: " << dbHolding;
            
            // 加上临时列表中已导入但未提交到数据库的交易记录
            int tempHolding = 0;
            for (const Transaction& t : tempTransactions) {
                if (t.stockId == transaction.stockId && t.transactionDate <= transaction.transactionDate) {
                    QString tType = t.transactionType.toLower();
                    if (tType.contains("买入") || tType.contains("buy")) {
                        tempHolding += t.quantity;
                    } else if (tType.contains("卖出") || tType.contains("sell")) {
                        tempHolding -= t.quantity;
                    }
                }
            }
            holdingQuantity += tempHolding;
            qDebug() << "  临时列表中的持仓数量变化: " << tempHolding;
            
            // 确保持仓数量不为负数
            holdingQuantity = qMax(holdingQuantity, 0);
            qDebug() << "  总持仓数量: " << holdingQuantity;
            
            // 检查卖出数量是否超过持仓数量
            if (transaction.quantity > holdingQuantity) {
                qWarning() << "卖出数量超过持仓数量: " << transaction.quantity << " > " << holdingQuantity;
                qWarning() << "  股票代码: " << transaction.stockCode << "，交易日期: " << transaction.transactionDate.toString("yyyy-MM-dd HH:mm:ss");
                success = false;
                break;
            } else {
                qDebug() << "  卖出数量验证通过";
            }
        }
        
        // 在添加到数据库之前，先计算当前的持仓股数
        // 1. 获取数据库中已有的该股票的交易记录
        QList<Transaction> dbTransactions = getTransactionsByStockId(transaction.stockId);
        
        // 2. 计算持仓股数（数据库中已有记录 + 临时列表中的记录）
        int holdingQuantity = 0;
        
        // 计算数据库中已有的持仓数量
        int dbHolding = 0;
        for (const Transaction& t : dbTransactions) {
            if (t.transactionDate <= transaction.transactionDate) {
                QString tType = t.transactionType.toLower();
                if (tType.contains("买入") || tType.contains("buy")) {
                    dbHolding += t.quantity;
                } else if (tType.contains("卖出") || tType.contains("sell")) {
                    dbHolding -= t.quantity;
                }
            }
        }
        holdingQuantity += dbHolding;
        qDebug() << "  数据库中已有的持仓数量: " << dbHolding;
        
        // 加上临时列表中已导入但未提交到数据库的交易记录
        int tempHolding = 0;
        for (const Transaction& t : tempTransactions) {
            if (t.stockId == transaction.stockId && t.transactionDate <= transaction.transactionDate) {
                QString tType = t.transactionType.toLower();
                if (tType.contains("买入") || tType.contains("buy")) {
                    tempHolding += t.quantity;
                } else if (tType.contains("卖出") || tType.contains("sell")) {
                    tempHolding -= t.quantity;
                }
            }
        }
        holdingQuantity += tempHolding;
        qDebug() << "  临时列表中的持仓数量变化: " << tempHolding;
        
        // 确保持仓数量不为负数
        holdingQuantity = qMax(holdingQuantity, 0);
        qDebug() << "  交易前总持仓数量: " << holdingQuantity;
        
        // 3. 计算本次交易后的持仓股数
        int newPosition = holdingQuantity;
        QString tType = transaction.transactionType.toLower();
        if (tType.contains("买入") || tType.contains("buy")) {
            newPosition += transaction.quantity;
        } else if (tType.contains("卖出") || tType.contains("sell")) {
            newPosition -= transaction.quantity;
        }
        
        // 设置交易记录的持仓股数
        transaction.position = newPosition;
        
        // 4. 直接添加交易记录到数据库，不通过addTransaction方法
        QSqlQuery query(m_dbManager->database());
        query.prepare("INSERT INTO `transaction` (stock_id, trade_type, trade_date, price, quantity, fee, total_amount, position, user_id, notes, reason, reflection) VALUES (:stockId, :type, :date, :price, :quantity, :fee, :totalAmount, :position, :userId, :notes, :reason, :reflection)");
        query.bindValue(":stockId", transaction.stockId);
        query.bindValue(":type", transaction.transactionType);
        query.bindValue(":date", transaction.transactionDate);
        query.bindValue(":price", transaction.price);
        query.bindValue(":quantity", transaction.quantity);
        query.bindValue(":fee", transaction.fee);
        query.bindValue(":totalAmount", transaction.totalAmount);
        query.bindValue(":position", newPosition);
        query.bindValue(":userId", 1); // 默认用户ID为1
        query.bindValue(":notes", transaction.notes);
        query.bindValue(":reason", transaction.reason);
        query.bindValue(":reflection", transaction.reflection);
        
        if (!query.exec()) {
            qWarning() << "无法添加第" << importedCount << "条交易记录：" << query.lastError().text();
            success = false;
            break;
        }
        
        // 记录交易ID
        transaction.id = query.lastInsertId().toInt();
        
        // 添加到临时列表
        tempTransactions.append(transaction);
        
        // 更新allTransactions中的交易记录，确保后续计算使用最新的持仓信息
        allTransactions[i] = transaction;
        
        qDebug() << "已成功导入第" << importedCount << "条记录，股票代码：" << transaction.stockCode << "，持仓股数：" << newPosition;
    }

    // 提交或回滚事务
    if (success) {
        if (m_dbManager->database().commit()) {
            qInfo() << "成功导入" << importedCount << "条交易记录";
            
            // 对于导入的股票，重新计算所有交易记录的持仓股数
            QSet<int> importedStockIds;
            for (const Transaction& t : tempTransactions) {
                importedStockIds.insert(t.stockId);
            }
            
            // 重新计算每个导入股票的所有交易记录的持仓股数
            for (int stockId : importedStockIds) {
                recalculateStockPositions(stockId);
            }
            
            // 发送数据更新信号
            emit dataUpdated();
            
            // 发送每条交易记录添加的信号
            for (const Transaction& t : tempTransactions) {
                emit transactionAdded(t);
            }
        } else {
            qWarning() << "提交数据库事务失败";
            success = false;
        }
    } else {
        m_dbManager->database().rollback();
        qWarning() << "导入失败，已回滚事务。在失败前处理了" << importedCount << "条交易记录";
    }

    file.close();
    qInfo() << "导入过程已完成，结果：" << (success ? "成功" : "失败");
    return success;
}

bool TransactionManager::exportTransactions(const QString &filePath)
{
    qInfo() << "开始导出交易记录，文件路径：" << filePath;
    
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "数据库未连接，无法导出交易记录";
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "无法打开导出文件：" << file.errorString();
        return false;
    }

    QTextStream out(&file);

    // 写入表头，包含新添加的交易理由和交易反思字段
    out << "股票代码,股票名称,交易类型,交易日期,价格,数量,费用,总金额,交易理由,交易反思\n";
    qInfo() << "已写入导出文件表头";

    // 获取所有交易记录
    QList<Transaction> transactions = getAllTransactions();
    qInfo() << "获取到" << transactions.size() << "条交易记录准备导出";

    int exportedCount = 0;
    // 写入交易记录，包含交易理由和交易反思字段
    for (const Transaction& transaction : transactions) {
        out << transaction.stockCode << ","
            << transaction.stockName << ","
            << transaction.transactionType << ","
            << transaction.transactionDate.toString("yyyy-MM-dd HH:mm:ss") << ","
            << QString::number(transaction.price, 'f', 2) << ","
            << QString::number(transaction.quantity) << ","
            << QString::number(transaction.fee, 'f', 2) << ","
            << QString::number(transaction.totalAmount, 'f', 2) << ","
            << transaction.reason << ","
            << transaction.reflection << "\n";
            
        exportedCount++;
        // 每导出100条记录记录一次日志
        if (exportedCount % 100 == 0) {
            qInfo() << "已导出" << exportedCount << "条交易记录";
        }
    }

    file.close();
    qInfo() << "成功导出" << transactions.size() << "条交易记录到文件";
    return true;
}