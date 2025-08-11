#include "../include/transactionmanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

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

    QSqlQuery query;
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.trade_date BETWEEN :startDate AND :endDate ORDER BY t.trade_date DESC");
    query.bindValue(":startDate", startDate);
    query.bindValue(":endDate", endDate);

    if (query.exec()) {
        while (query.next()) {
            transactions.append(mapQueryToTransaction(query));
        }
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

    QSqlQuery query;
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE t.trade_type = :type ORDER BY t.trade_date DESC");
    query.bindValue(":type", type);

    if (query.exec()) {
        while (query.next()) {
            transactions.append(mapQueryToTransaction(query));
        }
    } else {
        qWarning() << "Failed to get transactions by type:" << query.lastError().text();
    }

    return transactions;
}

QList<Transaction> TransactionManager::searchTransactions(const QString &keyword)
{
    QList<Transaction> transactions;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transactions;
    }

    QSqlQuery query;
    query.prepare("SELECT t.*, s.code, s.name FROM `transaction` t JOIN stock s ON t.stock_id = s.id WHERE s.code LIKE :keyword OR s.name LIKE :keyword ORDER BY t.trade_date DESC");
    query.bindValue(":keyword", QString("%1%").arg(keyword));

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