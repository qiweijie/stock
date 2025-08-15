#include "../include/transactionmanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QFile>
#include <QIODevice>
#include <QTextStream>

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

bool TransactionManager::addTransaction(const Transaction &transaction)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    // 当交易类型为卖出时，检查持仓数量
    QString tradeType = transaction.transactionType.toLower();
    if (tradeType.contains("卖出") || tradeType.contains("sell")) {
        // 获取该股票的所有交易记录
        QList<Transaction> transactions = getTransactionsByStockId(transaction.stockId);
        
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
        if (transaction.quantity > holdingQuantity) {
            qWarning() << "卖出数量超过持仓数量: " << transaction.quantity << " > " << holdingQuantity;
            return false;
        }
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("INSERT INTO `transaction` (stock_id, trade_type, trade_date, price, quantity, fee, total_amount) VALUES (:stockId, :type, :date, :price, :quantity, :fee, :totalAmount)");
    query.bindValue(":stockId", transaction.stockId);
    query.bindValue(":type", transaction.transactionType);
    query.bindValue(":date", transaction.transactionDate);
    query.bindValue(":price", transaction.price);
    query.bindValue(":quantity", transaction.quantity);
    query.bindValue(":fee", transaction.fee);
    query.bindValue(":totalAmount", transaction.totalAmount);

    if (!query.exec()) {
        qWarning() << "Failed to add transaction:" << query.lastError().text();
        return false;
    }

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

bool TransactionManager::updateTransaction(int id, const Transaction &transaction)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("UPDATE `transaction` SET stock_id = :stockId, trade_type = :type, trade_date = :date, price = :price, quantity = :quantity, fee = :fee, total_amount = :totalAmount WHERE id = :id");
    query.bindValue(":stockId", transaction.stockId);
    query.bindValue(":type", transaction.transactionType);
    query.bindValue(":date", transaction.transactionDate);
    query.bindValue(":price", transaction.price);
    query.bindValue(":quantity", transaction.quantity);
    query.bindValue(":fee", transaction.fee);
    query.bindValue(":totalAmount", transaction.totalAmount);
    query.bindValue(":id", id);

    if (!query.exec()) {
        qWarning() << "Failed to update transaction:" << query.lastError().text();
        return false;
    }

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
        transaction.transactionDate = query.value("trade_date").toDateTime();
        transaction.price = query.value("price").toDouble();
        transaction.quantity = query.value("quantity").toInt();
        transaction.fee = query.value("fee").toDouble();
        transaction.totalAmount = query.value("total_amount").toDouble();
        transaction.notes = query.value("notes").toString();
    } else {
        qWarning() << "Failed to get transaction by ID:" << query.lastError().text();
    }

    return transaction;
}

bool TransactionManager::deleteTransaction(int transactionId)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("DELETE FROM `transaction` WHERE id = :id");
    query.bindValue(":id", transactionId);

    if (!query.exec()) {
        qWarning() << "Failed to delete transaction:" << query.lastError().text();
        return false;
    }

    emit transactionDeleted(transactionId);
    emit dataUpdated();
    return true;
}

QSqlQueryModel* TransactionManager::getTransactionModel()
{
    QSqlQueryModel* model = new QSqlQueryModel(this);
    QSqlQuery query(m_dbManager->database());
    query.prepare("SELECT t.id, s.code, s.name, s.current_price, t.trade_type, t.trade_date, t.price, t.quantity, t.fee, t.total_amount FROM `transaction` t JOIN stock s ON t.stock_id = s.id ORDER BY t.trade_date DESC");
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

    // 使用DatabaseManager提供的数据库连接创建查询对象
    QSqlQuery query(m_dbManager->getDatabase());
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.trade_date BETWEEN :startDate AND :endDate ORDER BY t.trade_date DESC");
    query.bindValue(":startDate", startDate);
    query.bindValue(":endDate", endDate);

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
    transaction.transactionDate = query.value("trade_date").toDateTime();
    transaction.price = query.value("price").toDouble();
    transaction.quantity = query.value("quantity").toInt();
    transaction.fee = query.value("fee").toDouble();
    transaction.totalAmount = query.value("total_amount").toDouble();
    transaction.notes = ""; // 数据库中没有notes字段，设置为空字符串

    return transaction;
}

bool TransactionManager::importTransactions(const QString &filePath)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Failed to open file for import:" << file.errorString();
        return false;
    }

    QTextStream in(&file);
    QString header = in.readLine(); // 跳过表头
    QStringList headerFields = header.split(',');

    bool success = true;
    int importedCount = 0;

    // 开始事务
    m_dbManager->database().transaction();

    while (!in.atEnd()) {
        QString line = in.readLine();
        QStringList fields = line.split(',');

        // 检查字段数量是否匹配
        if (fields.size() < 7) {
            qWarning() << "Invalid line format:" << line;
            success = false;
            break;
        }

        // 创建交易记录
        Transaction transaction;
        transaction.stockCode = fields[0].trimmed();
        transaction.stockName = fields[1].trimmed();
        transaction.transactionType = fields[2].trimmed();
        transaction.transactionDate = QDateTime::fromString(fields[3].trimmed(), "yyyy-MM-dd HH:mm:ss");
        transaction.price = fields[4].trimmed().toDouble();
        transaction.quantity = fields[5].trimmed().toInt();
        transaction.fee = fields[6].trimmed().toDouble();
        transaction.totalAmount = transaction.price * transaction.quantity;

        // 根据股票代码查找股票ID
        QSqlQuery stockQuery(m_dbManager->database());
        stockQuery.prepare("SELECT id FROM stock WHERE code = :code");
        stockQuery.bindValue(":code", transaction.stockCode);

        if (stockQuery.exec() && stockQuery.next()) {
            transaction.stockId = stockQuery.value(0).toInt();

            // 添加交易记录
            if (!addTransaction(transaction)) {
                success = false;
                break;
            }
            importedCount++;
        } else {
            qWarning() << "Stock not found for code:" << transaction.stockCode;
            success = false;
            break;
        }
    }

    // 提交或回滚事务
    if (success) {
        m_dbManager->database().commit();
        qInfo() << "Imported" << importedCount << "transactions successfully";
    } else {
        m_dbManager->database().rollback();
        qWarning() << "Import failed, rolled back";
    }

    file.close();
    return success;
}

bool TransactionManager::exportTransactions(const QString &filePath)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "Failed to open file for export:" << file.errorString();
        return false;
    }

    QTextStream out(&file);

    // 写入表头
    out << "股票代码,股票名称,交易类型,交易日期,价格,数量,费用,总金额\n";

    // 获取所有交易记录
    QList<Transaction> transactions = getAllTransactions();

    // 写入交易记录
    for (const Transaction& transaction : transactions) {
        out << transaction.stockCode << ","
            << transaction.stockName << ","
            << transaction.transactionType << ","
            << transaction.transactionDate.toString("yyyy-MM-dd HH:mm:ss") << ","
            << QString::number(transaction.price, 'f', 2) << ","
            << QString::number(transaction.quantity) << ","
            << QString::number(transaction.fee, 'f', 2) << ","
            << QString::number(transaction.totalAmount, 'f', 2) << "\n";
    }

    file.close();
    qInfo() << "Exported" << transactions.size() << "transactions successfully";
    return true;
}