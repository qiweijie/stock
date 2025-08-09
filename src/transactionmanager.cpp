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
}

bool TransactionManager::addTransaction(const Transaction &transaction)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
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

bool TransactionManager::updateTransaction(int id, const TransactionInfo &transactionInfo)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("UPDATE `transaction` SET stock_id = :stockId, trade_type = :type, trade_date = :date, price = :price, quantity = :quantity, fee = :fee, total_amount = :totalAmount WHERE id = :id");
    query.bindValue(":stockId", transactionInfo.stockId);
    query.bindValue(":type", transactionInfo.tradeType);
    query.bindValue(":date", transactionInfo.tradeDate);
    query.bindValue(":price", transactionInfo.price);
    query.bindValue(":quantity", transactionInfo.quantity);
    query.bindValue(":fee", transactionInfo.fee);
    query.bindValue(":totalAmount", transactionInfo.totalAmount);
    query.bindValue(":id", id);

    if (!query.exec()) {
        qWarning() << "Failed to update transaction:" << query.lastError().text();
        return false;
    }

    // Create a Transaction object for the signal
    Transaction transaction;
    transaction.id = id;
    transaction.stockId = transactionInfo.stockId;
    transaction.transactionType = transactionInfo.tradeType;
    transaction.transactionDate = transactionInfo.tradeDate;
    transaction.price = transactionInfo.price;
    transaction.quantity = transactionInfo.quantity;
    transaction.fee = transactionInfo.fee;
    transaction.totalAmount = transactionInfo.totalAmount;
    transaction.notes = transactionInfo.notes;

    // Get stock code and name
    QSqlQuery stockQuery(m_dbManager->database());
    stockQuery.prepare("SELECT code, name FROM stock WHERE id = :id");
    stockQuery.bindValue(":id", transactionInfo.stockId);
    if (stockQuery.exec() && stockQuery.next()) {
        transaction.stockCode = stockQuery.value(0).toString();
        transaction.stockName = stockQuery.value(1).toString();
    }

    emit transactionUpdated(transaction);
    emit dataUpdated();
    return true;
}

TransactionInfo TransactionManager::getTransactionById(int id)
{
    TransactionInfo transactionInfo;
    transactionInfo.id = -1; // Default to invalid ID

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return transactionInfo;
    }

    QSqlQuery query(m_dbManager->database());
    query.prepare("SELECT * FROM `transaction` WHERE id = :id");
    query.bindValue(":id", id);

    if (query.exec() && query.next()) {
        transactionInfo.id = query.value("id").toInt();
        transactionInfo.stockId = query.value("stock_id").toInt();
        transactionInfo.tradeType = query.value("trade_type").toString();
        transactionInfo.tradeDate = query.value("trade_date").toDateTime();
        transactionInfo.price = query.value("price").toDouble();
        transactionInfo.quantity = query.value("quantity").toInt();
        transactionInfo.fee = query.value("fee").toDouble();
        transactionInfo.totalAmount = query.value("total_amount").toDouble();
        transactionInfo.userId = query.value("user_id").toInt();
        transactionInfo.notes = query.value("notes").toString();
    } else {
        qWarning() << "Failed to get transaction by ID:" << query.lastError().text();
    }

    return transactionInfo;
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

QSqlTableModel* TransactionManager::getTransactionModel()
{
    QSqlTableModel* model = new QSqlTableModel(this, m_dbManager->database());
    model->setTable("transaction");
    model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    model->select();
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
    query.prepare("SELECT t.*, s.code, s.name FROM transactions t JOIN stocks s ON t.stock_id = s.id WHERE t.transaction_date BETWEEN :startDate AND :endDate ORDER BY t.transaction_date DESC");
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
    query.prepare("SELECT t.*, s.code, s.name FROM transactions t JOIN stocks s ON t.stock_id = s.id WHERE t.transaction_type = :type ORDER BY t.transaction_date DESC");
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
    query.prepare("SELECT t.*, s.code, s.name FROM transactions t JOIN stocks s ON t.stock_id = s.id WHERE s.code LIKE :keyword OR s.name LIKE :keyword OR t.notes LIKE :keyword ORDER BY t.transaction_date DESC");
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
    transaction.transactionType = query.value("transaction_type").toString();
    transaction.transactionDate = query.value("transaction_date").toDateTime();
    transaction.price = query.value("price").toDouble();
    transaction.quantity = query.value("quantity").toInt();
    transaction.fee = query.value("fee").toDouble();
    transaction.totalAmount = query.value("total_amount").toDouble();
    transaction.notes = query.value("notes").toString();

    return transaction;
}