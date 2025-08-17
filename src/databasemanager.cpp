#include "include/databasemanager.h"
#include <QFileInfo>
#include <QMessageBox>
#include <QDebug>
#include <QFile>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QStandardPaths>

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent),
      m_connectionName("stock_trading_connection")
{
    // 设置数据库路径到用户文档文件夹，确保有写入权限
    m_databasePath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/stock_trading.db";
    qDebug() << "数据库路径: " << m_databasePath;
}

DatabaseManager::~DatabaseManager()
{
    if (m_database.isOpen()) {
        m_database.close();
    }
    // 安全移除数据库连接
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

QString DatabaseManager::getDatabasePath() const
{
    return m_databasePath;
}

QString DatabaseManager::getConnectionName() const
{
    return m_connectionName;
}

bool DatabaseManager::initialize()
{
    // 检查连接是否已存在，如果存在则先移除
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase existingDb = QSqlDatabase::database(m_connectionName);
        if (existingDb.isOpen()) {
            existingDb.close();
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }

    // 显式设置Qt插件路径（针对Windows）
    QString pluginPath = QCoreApplication::applicationDirPath() + "/plugins/sqldrivers";
    QCoreApplication::addLibraryPath(pluginPath);
    qDebug() << "设置插件路径: " << pluginPath;
    qDebug() << "可用的Qt插件路径: " << QCoreApplication::libraryPaths();

    // 检查SQLite驱动是否可用
    if (!QSqlDatabase::isDriverAvailable("QSQLITE")) {
        qCritical() << "SQLite驱动未加载!";
        qCritical() << "可用的数据库驱动: " << QSqlDatabase::drivers();
        return false;
    }

    // 添加SQLite数据库驱动并使用唯一连接名
    m_database = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    m_database.setDatabaseName(m_databasePath);

    // 打开数据库
    if (!m_database.open()) {
        qCritical() << "无法打开数据库: " << m_database.lastError().text();
        qCritical() << "数据库路径: " << m_databasePath;
        qCritical() << "可用的数据库驱动: " << QSqlDatabase::drivers();
        return false;
    }

    qDebug() << "数据库已成功打开!";
    qDebug() << "当前连接名称: " << m_connectionName;

    // 创建表
    if (!createTables()) {

        return false;
    }

    return true;
}

bool DatabaseManager::createTables()
{
    // 创建股票表
    QString createStockTable = "CREATE TABLE IF NOT EXISTS stock ("
                              "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                              "code TEXT NOT NULL UNIQUE, "
                              "name TEXT NOT NULL, "
                              "market TEXT, "
                              "sector TEXT, "
                              "industry TEXT, "
                              "current_price REAL DEFAULT 0.0, "
                              "create_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP, "
                              "update_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP "
                              ");";

    // 创建交易记录表
    // 添加position字段用于记录持仓股数
    QString createTransactionTable = "CREATE TABLE IF NOT EXISTS `transaction` ("
                                      "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                                      "stock_id INTEGER NOT NULL, "
                                      "trade_type TEXT NOT NULL, "
                                      "trade_date TEXT NOT NULL, "
                                      "price REAL NOT NULL, "
                                      "quantity INTEGER NOT NULL, "
                                      "fee REAL DEFAULT 0, "
                                      "total_amount REAL NOT NULL, "
                                      "position INTEGER DEFAULT 0, "
                                      "user_id INTEGER DEFAULT 1, "
                                      "notes TEXT DEFAULT '', "
                                      "reason TEXT DEFAULT '', "
                                      "reflection TEXT DEFAULT '', "
                                      "trade_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP, "
                                      "create_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP, "
                                      "update_time TIMESTAMP DEFAULT CURRENT_TIMESTAMP, "
                                      "FOREIGN KEY (stock_id) REFERENCES stock(id), "
                                      "FOREIGN KEY (user_id) REFERENCES user(id) "
                                      ");";

    // 创建用户表
    QString createUserTable = "CREATE TABLE IF NOT EXISTS user ("
                              "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                              "username TEXT NOT NULL UNIQUE, "
                              "password TEXT NOT NULL, "
                              "email TEXT, "
                              "create_time TEXT NOT NULL, "
                              "last_login_time TEXT "
                              ");";

    // 创建备份表
    QString createBackupTable = "CREATE TABLE IF NOT EXISTS backup ("
                               "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                               "backup_time TEXT NOT NULL, "
                               "backup_path TEXT NOT NULL, "
                               "backup_size INTEGER NOT NULL, "
                               "user_id INTEGER NOT NULL, "
                               "FOREIGN KEY (user_id) REFERENCES user(id) "
                               ");";

    // 执行创建表语句
    if (!executeQuery(createStockTable) ||
        !executeQuery(createTransactionTable) ||
        !executeQuery(createUserTable) ||
        !executeQuery(createBackupTable)) {
        return false;
    }

    // 数据库迁移: 为transaction表添加position字段(如果不存在)
    QSqlQuery query(m_database);
    query.exec("SELECT sql FROM sqlite_master WHERE type='table' AND name='transaction'");
    if (query.next()) {
        QString createStmt = query.value(0).toString();
        if (!createStmt.contains("position")) {
            qDebug() << "Adding position column to transaction table";
            if (!executeQuery("ALTER TABLE `transaction` ADD COLUMN position INTEGER DEFAULT 0")) {
                qWarning() << "Failed to add position column to transaction table";
                // 不阻止程序运行，但记录警告
            }
        }
    }

    // 检查是否有默认用户，如果没有则创建
    QSqlQuery userQuery(m_database);
    userQuery.exec("SELECT COUNT(*) FROM user");
    if (userQuery.next() && userQuery.value(0).toInt() == 0) {
        // 创建默认用户 admin/admin
        QString passwordHash = QString(QCryptographicHash::hash("admin", QCryptographicHash::Sha256).toHex());
        QString createTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

        userQuery.prepare("INSERT INTO user (username, password, email, create_time) VALUES (?, ?, ?, ?)");
        userQuery.addBindValue("admin");
        userQuery.addBindValue(passwordHash);
        userQuery.addBindValue("admin@example.com");
        userQuery.addBindValue(createTime);

        if (!userQuery.exec()) {
            qCritical() << "无法创建默认用户:" << userQuery.lastError().text();
            return false;
        }
    }

    return true;
}

bool DatabaseManager::addStock(const StockInfo &stock)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 使用我们创建的数据库连接创建查询
    QSqlQuery query(m_database);
    // 获取带时区的当前时间
    QDateTime currentDateTime = QDateTime::currentDateTime();
    QString timeWithZone = currentDateTime.toString("yyyy-MM-dd HH:mm:ss") + " " + currentDateTime.timeZoneAbbreviation();

    query.prepare("INSERT INTO stock (code, name, industry, market, sector, current_price, create_time, update_time) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
    query.addBindValue(stock.code);
    query.addBindValue(stock.name);
    query.addBindValue(stock.industry);
    query.addBindValue(stock.market);
    query.addBindValue(stock.concept); // 将concept值存入sector字段
    query.addBindValue(stock.currentPrice);
    query.addBindValue(timeWithZone);
    query.addBindValue(timeWithZone);

    if (!query.exec()) {
        qCritical() << "添加股票失败:" << query.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::updateStock(int id, const StockInfo &stock)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 使用我们创建的数据库连接创建查询
    QSqlQuery query(m_database);
    // 获取带时区的当前时间
    QDateTime currentDateTime = QDateTime::currentDateTime();
    QString timeWithZone = currentDateTime.toString("yyyy-MM-dd HH:mm:ss") + " " + currentDateTime.timeZoneAbbreviation();

    query.prepare("UPDATE stock SET code = ?, name = ?, industry = ?, market = ?, sector = ?, current_price = ?, update_time = ? WHERE id = ?");
    query.addBindValue(stock.code);
    query.addBindValue(stock.name);
    query.addBindValue(stock.industry);
    query.addBindValue(stock.market);
    query.addBindValue(stock.concept); // 将concept值存入sector字段
    query.addBindValue(stock.currentPrice);
    query.addBindValue(timeWithZone);
    query.addBindValue(id);

    if (!query.exec()) {
        qCritical() << "更新股票失败:" << query.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::deleteStock(int id)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 先删除相关的交易记录
    QSqlQuery transactionQuery(m_database);
    transactionQuery.prepare("DELETE FROM `transaction` WHERE stock_id = ?");
    transactionQuery.addBindValue(id);
    if (!transactionQuery.exec()) {
        qCritical() << "删除股票相关交易记录失败:" << transactionQuery.lastError().text();
        return false;
    }

    // 再删除股票
    QSqlQuery stockQuery(m_database);

    stockQuery.prepare("DELETE FROM stock WHERE id = ?");
    stockQuery.addBindValue(id);
    if (!stockQuery.exec()) {
        qCritical() << "删除股票失败:" << stockQuery.lastError().text();
        return false;
    }

    return true;
}

StockInfo DatabaseManager::getStockById(int id)
{
    StockInfo stock;
    stock.id = -1;

    if (!isDatabaseOpen()) {
        return stock;
    }

    QSqlQuery query(m_database);
    query.prepare("SELECT id, code, name, industry, sector, market, current_price FROM stock WHERE id = ?");
    query.addBindValue(id);

    if (query.exec() && query.next()) {
        stock.id = query.value(0).toInt();
        stock.code = query.value(1).toString();
        stock.name = query.value(2).toString();
        stock.industry = query.value(3).toString();
        stock.concept = query.value(4).toString(); // 将sector值赋给concept
        stock.market = query.value(5).toString();
        stock.currentPrice = query.value(6).toDouble();
    }

    return stock;
}

QVector<StockInfo> DatabaseManager::getAllStocks()
{
    QVector<StockInfo> stocks;

    if (!isDatabaseOpen()) {
        return stocks;
    }

    QSqlQuery query(m_database);
    if (query.exec("SELECT id, code, name, industry, sector, market, current_price FROM stock ORDER BY code ASC")) {
        while (query.next()) {
        StockInfo stock;
        stock.id = query.value(0).toInt();
        stock.code = query.value(1).toString();
        stock.name = query.value(2).toString();
        stock.industry = query.value(3).toString();
        stock.concept = query.value(4).toString();
        stock.market = query.value(5).toString();
        stock.currentPrice = query.value(6).toDouble();
        stocks.append(stock);
    }
    }

    return stocks;
}

bool DatabaseManager::addTransaction(const TransactionInfo &transaction)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare("INSERT INTO transaction (stock_id, trade_type, trade_date, price, quantity, fee, total_amount, user_id, notes, reason, reflection) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    query.addBindValue(transaction.stockId);
    query.addBindValue(transaction.tradeType);
    // 手动拼接年月日时分秒和时区信息，不使用toString
    QString formattedDate = QString("%1-%2-%3 %4:%5:%6 %7")
        .arg(transaction.tradeDate.date().year(), 4, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.date().month(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.date().day(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.time().hour(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.time().minute(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.time().second(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.timeZoneAbbreviation());
    query.addBindValue(formattedDate);
    query.addBindValue(transaction.price);
    query.addBindValue(transaction.quantity);
    query.addBindValue(transaction.fee);
    query.addBindValue(transaction.totalAmount);
    query.addBindValue(transaction.userId);
    query.addBindValue(transaction.notes);
    query.addBindValue(transaction.reason);
    query.addBindValue(transaction.reflection);

    if (!query.exec()) {
        qCritical() << "添加交易记录失败:" << query.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::updateTransaction(int id, const TransactionInfo &transaction)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare("UPDATE transaction SET stock_id = ?, trade_type = ?, trade_date = ?, price = ?, quantity = ?, fee = ?, total_amount = ?, user_id = ?, notes = ?, reason = ?, reflection = ? WHERE id = ?");
    query.addBindValue(transaction.stockId);
    query.addBindValue(transaction.tradeType);
    // 手动拼接年月日时分秒和时区信息，不使用toString
    QString formattedDate = QString("%1-%2-%3 %4:%5:%6 %7")
        .arg(transaction.tradeDate.date().year(), 4, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.date().month(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.date().day(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.time().hour(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.time().minute(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.time().second(), 2, 10, QLatin1Char('0'))
        .arg(transaction.tradeDate.timeZoneAbbreviation());
    query.addBindValue(formattedDate);
    query.addBindValue(transaction.price);
    query.addBindValue(transaction.quantity);
    query.addBindValue(transaction.fee);
    query.addBindValue(transaction.totalAmount);
    query.addBindValue(transaction.userId);
    query.addBindValue(transaction.notes);
    query.addBindValue(transaction.reason);
    query.addBindValue(transaction.reflection);
    query.addBindValue(id);

    if (!query.exec()) {
        qCritical() << "更新交易记录失败:" << query.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::deleteTransaction(int id)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare("DELETE FROM transaction WHERE id = ?");
    query.addBindValue(id);

    if (!query.exec()) {
        qCritical() << "删除交易记录失败:" << query.lastError().text();
        return false;
    }

    return true;
}

TransactionInfo DatabaseManager::getTransactionById(int id)
{
    TransactionInfo transaction;
    transaction.id = -1;

    if (!isDatabaseOpen()) {
        return transaction;
    }

    QSqlQuery query(m_database);
    query.prepare("SELECT id, stock_id, trade_type, trade_date, price, quantity, fee, total_amount, user_id FROM transaction WHERE id = ?");
    query.addBindValue(id);

    if (query.exec() && query.next()) {
        transaction.id = query.value(0).toInt();
        transaction.stockId = query.value(1).toInt();
        transaction.tradeType = query.value(2).toString();
        transaction.tradeDate = QDateTime::fromString(query.value(3).toString(), "yyyy-MM-dd HH:mm:ss");
        transaction.price = query.value(4).toDouble();
        transaction.quantity = query.value(5).toInt();
        transaction.fee = query.value(6).toDouble();
        transaction.totalAmount = query.value(7).toDouble();
        // transaction表中没有user_id列，设置为默认值-1
        transaction.userId = -1;
    }

    return transaction;
}

QVector<TransactionInfo> DatabaseManager::getAllTransactions()
{
    QVector<TransactionInfo> transactions;

    if (!isDatabaseOpen()) {
        return transactions;
    }

    QSqlQuery query(m_database);
    if (query.exec("SELECT id, stock_id, trade_type, trade_date, price, quantity, fee, total_amount, user_id FROM transaction ORDER BY trade_date DESC")) {
        while (query.next()) {
        TransactionInfo transaction;
        transaction.id = query.value(0).toInt();
        transaction.stockId = query.value(1).toInt();
        transaction.tradeType = query.value(2).toString();
        transaction.tradeDate = QDateTime::fromString(query.value(3).toString(), "yyyy-MM-dd HH:mm:ss");
        transaction.price = query.value(4).toDouble();
        transaction.quantity = query.value(5).toInt();
        transaction.fee = query.value(6).toDouble();
        transaction.totalAmount = query.value(7).toDouble();
        // transaction表中没有user_id列，设置为默认值-1
        transaction.userId = -1;
        transactions.append(transaction);
    }
    }

    return transactions;
}

QVector<TransactionInfo> DatabaseManager::getTransactionsByStockId(int stockId)
{
    QVector<TransactionInfo> transactions;

    // 确保数据库连接有效
    if (!isDatabaseOpen()) {
        qDebug() << "数据库未打开，无法获取交易记录";
        // 尝试重新打开数据库
        if (!initialize()) {
            qCritical() << "无法重新打开数据库: " << m_database.lastError().text();
            qCritical() << "数据库路径: " << m_databasePath;
            qCritical() << "可用的数据库驱动: " << QSqlDatabase::drivers();
            return transactions;
        }
        // 再次检查连接
        if (!isDatabaseOpen()) {
            qCritical() << "初始化后数据库仍未打开";
            qCritical() << "数据库错误: " << m_database.lastError().text();
            return transactions;
        } else {
            qDebug() << "初始化后数据库已成功打开";
            qDebug() << "数据库连接名称: " << m_connectionName;
            qDebug() << "数据库驱动: " << m_database.driverName();
        }
    } else {
        qDebug() << "数据库已打开，连接名称: " << m_connectionName;
        qDebug() << "数据库驱动: " << m_database.driverName();
    }

    // 验证数据库连接状态
    QSqlQuery testQuery(m_database);
    if (testQuery.exec("SELECT 1")) {
        qDebug() << "数据库连接测试成功";
    } else {
        qDebug() << "数据库连接测试失败: " << testQuery.lastError().text();
        // 尝试重新连接
        if (!initialize()) {
            qCritical() << "无法重新连接数据库";
            return transactions;
        }
    }

    // 定义查询SQL语句
    // 使用反引号包裹表名，因为transaction是SQLite保留关键字
    // 移除user_id列，因为transaction表中没有这个列
    QString sql = "SELECT id, stock_id, trade_type, trade_date, price, quantity, fee, total_amount FROM `transaction` WHERE stock_id = :stockId ORDER BY trade_date DESC";

    // 简化查询对象创建逻辑
    QSqlQuery query(m_database);
    query.setForwardOnly(true);

    // 准备查询语句
    if (!query.prepare(sql)) {
        qDebug() << "准备查询失败: " << query.lastError().text();
        return transactions;
    }

    // 绑定参数
    query.bindValue(":stockId", stockId);
    qDebug() << "执行查询: " << query.lastQuery() << "，参数: " << stockId;

    // 执行查询
    if (!query.exec()) {
        qDebug() << "查询失败: " << query.lastError().text();
        // 尝试重新执行查询
        if (!query.exec()) {
            qCritical() << "重新执行查询仍失败";
            return transactions;
        }
    }

    qDebug() << "查询成功，结果数量: " << query.size();
    while (query.next()) {
        TransactionInfo transaction;
        transaction.id = query.value(0).toInt();
        transaction.stockId = query.value(1).toInt();
        transaction.tradeType = query.value(2).toString();
        transaction.tradeDate = QDateTime::fromString(query.value(3).toString(), "yyyy-MM-dd HH:mm:ss");
        transaction.price = query.value(4).toDouble();
        transaction.quantity = query.value(5).toInt();
        transaction.fee = query.value(6).toDouble();
        transaction.totalAmount = query.value(7).toDouble();
        // transaction表中没有user_id列，设置为默认值-1
        transaction.userId = -1;
        transactions.append(transaction);
        qDebug() << "找到交易记录: ID=" << transaction.id << ", 类型=" << transaction.tradeType;
    }

    qDebug() << "返回交易记录数量: " << transactions.size();
    return transactions;
}

StatisticsData DatabaseManager::getStatisticsData()
{
    StatisticsData data;
    data.totalProfit = 0.0;
    data.averageProfitPerTrade = 0.0;
    data.totalTrades = 0;
    data.winRate = 0.0;

    if (!isDatabaseOpen()) {
        return data;
    }

    // 获取所有股票
    QVector<StockInfo> stocks = getAllStocks();

    // 计算每只股票的盈亏
    for (const StockInfo &stock : stocks) {
        QVector<TransactionInfo> transactions = getTransactionsByStockId(stock.id);
    qDebug() << "股票ID: " << stock.id << " 交易记录数量: " << transactions.size();
    // 添加额外调试信息
    if (transactions.isEmpty()) {
        qDebug() << "警告: 未找到股票ID=" << stock.id << "的交易记录";
        // 检查股票是否存在
        StockInfo retrievedStock = getStockById(stock.id);
        if (retrievedStock.id == -1) {
            qDebug() << "错误: 股票ID=" << stock.id << "不存在";
        } else {
            qDebug() << "股票存在: 代码=" << retrievedStock.code << ", 名称=" << retrievedStock.name;
        }
        continue;
    }

        // 计算持仓数量和成本
        int holdingQuantity = 0;
        double totalCost = 0.0;
        double totalRevenue = 0.0;

        for (const TransactionInfo &transaction : transactions) {
            if (transaction.tradeType == "买入") {
                holdingQuantity += transaction.quantity;
                totalCost += transaction.totalAmount + transaction.fee;
            } else if (transaction.tradeType == "卖出") {
                holdingQuantity -= transaction.quantity;
                totalRevenue += transaction.totalAmount - transaction.fee;
            }
        }

        // 计算盈亏（这里简化处理，未考虑未卖出的持仓）
        double profit = totalRevenue - totalCost;
        data.stockProfit.append(qMakePair(stock.name, profit));
        data.totalProfit += profit;
    }

    // 获取总交易次数
    QSqlQuery query(m_database);
    query.exec("SELECT COUNT(*) FROM transaction");

    if (query.next()) {
        data.totalTrades = query.value(0).toInt();
    }

    // 计算平均每笔交易盈亏
    if (data.totalTrades > 0) {
        data.averageProfitPerTrade = data.totalProfit / data.totalTrades;
    }

    // 计算胜率
    QSqlQuery winQuery(m_database);
    winQuery.exec("SELECT COUNT(*) FROM transaction WHERE trade_type = '卖出' AND total_amount > price * quantity");
    int winCount = 0;
    if (winQuery.next()) {
        winCount = winQuery.value(0).toInt();
    }

    QSqlQuery sellQuery(m_database);
    sellQuery.exec("SELECT COUNT(*) FROM transaction WHERE trade_type = '卖出'");
    int sellCount = 0;
    if (sellQuery.next()) {
        sellCount = sellQuery.value(0).toInt();
    }

    if (sellCount > 0) {
        data.winRate = static_cast<double>(winCount) / sellCount * 100;
    }

    return data;
}

bool DatabaseManager::backupDatabase(const QString &path)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 关闭数据库
    m_database.close();


    // 复制数据库文件
    QFile sourceFile(m_databasePath);
    bool success = sourceFile.copy(path);

    // 重新打开数据库
    if (!m_database.open()) {
        qCritical() << "备份数据库后无法打开数据库:" << m_database.lastError().text();
        return false;
    }

    if (!success) {
        qCritical() << "备份数据库失败" << sourceFile.errorString();
        return false;
    }

    // 记录备份信息
    QFileInfo fileInfo(path);
    qint64 size = fileInfo.size();
    QString backupTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

    QSqlQuery query(m_database);
    query.prepare("INSERT INTO backup (backup_time, backup_path, backup_size, user_id) VALUES (?, ?, ?, ?)");
    query.addBindValue(backupTime);
    query.addBindValue(path);
    query.addBindValue(size);
    query.addBindValue(1); // 默认为admin用户

    if (!query.exec()) {
        qCritical() << "记录备份信息失败:" << query.lastError().text();
    }

    return true;
}

bool DatabaseManager::restoreDatabase(const QString &path)
{
    if (m_database.isOpen()) {
        m_database.close();
    }

    // 复制备份文件到数据库路径
    QFile file(path);
    bool success = file.copy(m_databasePath);

    // 重新打开数据库
    if (!m_database.open()) {
        qCritical() << "恢复数据库后无法打开数据库:" << m_database.lastError().text();
        return false;
    }

    if (!success) {
        qCritical() << "恢复数据库失败" << file.errorString();
        return false;
    }

    return true;
}

bool DatabaseManager::addUser(const QString &username, const QString &password, const QString &email)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 加密密码
    QString passwordHash = QString(QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256).toHex());
    QString createTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

    QSqlQuery query(m_database);
    query.prepare("INSERT INTO user (username, password, email, create_time) VALUES (?, ?, ?, ?)");
    query.addBindValue(username);
    query.addBindValue(passwordHash);
    query.addBindValue(email);
    query.addBindValue(createTime);

    if (!query.exec()) {
        qCritical() << "添加用户失败:" << query.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::updateUser(int id, const QString &username, const QString &password, const QString &email)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    QSqlQuery query(m_database);

    if (!password.isEmpty()) {
        // 加密密码
        QString passwordHash = QString(QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256).toHex());

        query.prepare("UPDATE user SET username = ?, password = ?, email = ? WHERE id = ?");
        query.addBindValue(username);
        query.addBindValue(passwordHash);
        query.addBindValue(email);
        query.addBindValue(id);
    } else {
        query.prepare("UPDATE user SET username = ?, email = ? WHERE id = ?");
        query.addBindValue(username);
        query.addBindValue(email);
        query.addBindValue(id);
    }

    if (!query.exec()) {
        qCritical() << "更新用户失败:" << query.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::deleteUser(int id)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 先删除相关的交易记录和备份记录
    QSqlQuery transactionQuery(m_database);
    transactionQuery.prepare("DELETE FROM transaction WHERE user_id = ?");
    transactionQuery.addBindValue(id);
    if (!transactionQuery.exec()) {
        qCritical() << "删除用户相关交易记录失败:" << transactionQuery.lastError().text();
        return false;
    }

    QSqlQuery backupQuery(m_database);
    backupQuery.prepare("DELETE FROM backup WHERE user_id = ?");
    backupQuery.addBindValue(id);
    if (!backupQuery.exec()) {
        qCritical() << "删除用户相关备份记录失败:" << backupQuery.lastError().text();
        return false;
    }

    // 再删除用户
    QSqlQuery userQuery(m_database);
    userQuery.prepare("DELETE FROM user WHERE id = ?");
    userQuery.addBindValue(id);
    if (!userQuery.exec()) {
        qCritical() << "删除用户失败:" << userQuery.lastError().text();
        return false;
    }

    return true;
}

bool DatabaseManager::verifyUser(const QString &username, const QString &password)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 加密密码
    QString passwordHash = QString(QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256).toHex());

    QSqlQuery query(m_database);
    query.prepare("SELECT id FROM user WHERE username = ? AND password = ?");
    query.addBindValue(username);
    query.addBindValue(passwordHash);

    if (query.exec() && query.next()) {
        // 更新最后登录时间
        QString lastLoginTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
        QSqlQuery updateQuery(m_database);
        updateQuery.prepare("UPDATE user SET last_login_time = ? WHERE id = ?");
        updateQuery.addBindValue(lastLoginTime);
        updateQuery.addBindValue(query.value(0).toInt());
        updateQuery.exec();

        return true;
    }

    return false;
}

bool DatabaseManager::executeQuery(const QString &queryStr, const QVector<QVariant> &params)
{
    if (!isDatabaseOpen()) {
        return false;
    }

    // 使用我们创建的数据库连接创建查询
    QSqlQuery query(m_database);
    query.prepare(queryStr);

    // 添加参数
    for (const QVariant &param : params) {
        query.addBindValue(param);
    }

    if (!query.exec()) {
        qCritical() << "执行SQL失败:" << query.lastError().text() << "SQL:" << queryStr;
        return false;
    }

    return true;
}

bool DatabaseManager::isDatabaseOpen() const
{
    // 检查数据库是否打开且连接有效
    if (!m_database.isOpen()) {
        return false;
    }

    // 执行简单查询测试连接
    QSqlQuery testQuery(m_database);
    if (!testQuery.exec("SELECT 1")) {
        qCritical() << "数据库连接无效:" << testQuery.lastError().text();
        return false;
    }

    return true;
}

