#include "../include/mainwindow.h"
#include "../include/stockdialog.h"
#include "../include/transactiondialog.h"
#include "../include/statisticsdialog.h"
#include "../include/backupdialog.h"
#include "../include/userdialog.h"

#include <QMessageBox>
#include <QDateTime>
#include <QTimer>
#include <QHeaderView>
#include <QSqlTableModel>
#include <QSqlQueryModel>
#include <QStandardItemModel>
#include <QChartView>
#include <QBarSeries>
#include <QBarSet>
#include <QBarCategoryAxis>
#include <QValueAxis>
#include <QChart>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_noDataTextItem(nullptr)
{
    // 初始化数据库管理器
    m_dbManager = new DatabaseManager();
    if (!m_dbManager->initialize()) {
        QMessageBox::critical(this, "数据库错误", "无法初始化数据库");
        exit(1);
    }

    // 初始化其他管理器
    m_stockManager = new StockManager(m_dbManager);
    m_transactionManager = new TransactionManager(m_dbManager);
    m_statisticsManager = new StatisticsManager(m_dbManager);
    m_backupManager = new BackupManager(m_dbManager);
    m_userManager = new UserManager(m_dbManager);

    // 初始化UI
    initUI();
    initMenuBar();
    initStatusBar();
    initConnections();

    // 加载数据
    loadData();

    // 设置窗口属性
    setWindowTitle("股票交易记录软件");
    resize(1024, 768);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_chart && m_noDataTextItem && m_chart->scene()) {
        // 确保文本项存在且没有被添加过
        if (m_noDataTextItem && !m_chart->scene()->items().contains(m_noDataTextItem)) {
            // 添加文本项并居中
            m_noDataTextItem->setPos(m_chart->scene()->sceneRect().center() - m_noDataTextItem->boundingRect().center());
            m_chart->scene()->addItem(m_noDataTextItem);
        }
        m_chart->removeEventFilter(this); // 完成后移除事件过滤器
    }
    return QMainWindow::eventFilter(watched, event);
}

MainWindow::~MainWindow()
{
    // 清理图表资源
    delete m_chartView;
    delete m_chart;
    delete m_noDataTextItem; // 清理无数据提示文本
    
    // 清理其他管理器
    delete m_stockManager;
    delete m_transactionManager;
    delete m_statisticsManager;
    delete m_backupManager;
    delete m_userManager;
    delete m_dbManager;
}

void MainWindow::initUI()
{
    // 创建主布局
    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);

    // 创建标签页控件
    m_tabWidget = new QTabWidget(this);
    mainLayout->addWidget(m_tabWidget);

    // 股票信息标签页
    QWidget *stockWidget = new QWidget(this);
    QVBoxLayout *stockLayout = new QVBoxLayout(stockWidget);

    // 股票表格视图
    m_stockTableView = new QTableView(this);
    m_stockTableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_stockTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_stockTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    stockLayout->addWidget(m_stockTableView);

    // 股票操作按钮
    QHBoxLayout *stockBtnLayout = new QHBoxLayout();
    QPushButton *newStockBtn = new QPushButton("添加股票");
    QPushButton *editStockBtn = new QPushButton("编辑股票");
    QPushButton *deleteStockBtn = new QPushButton("删除股票");

    connect(newStockBtn, &QPushButton::clicked, this, &MainWindow::onNewStock);
    connect(editStockBtn, &QPushButton::clicked, this, &MainWindow::onEditStock);
    connect(deleteStockBtn, &QPushButton::clicked, this, &MainWindow::onDeleteStock);

    stockBtnLayout->addWidget(newStockBtn);
    stockBtnLayout->addWidget(editStockBtn);
    stockBtnLayout->addWidget(deleteStockBtn);
    stockBtnLayout->addStretch();
    stockLayout->addLayout(stockBtnLayout);

    m_tabWidget->addTab(stockWidget, "股票信息");

    // 交易记录标签页
    QWidget *transactionWidget = new QWidget(this);
    QVBoxLayout *transactionLayout = new QVBoxLayout(transactionWidget);

    // 交易表格视图
    m_transactionTableView = new QTableView(this);
    m_transactionTableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_transactionTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_transactionTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    transactionLayout->addWidget(m_transactionTableView);

    // 交易操作按钮
    QHBoxLayout *transactionBtnLayout = new QHBoxLayout();
    QPushButton *newTransactionBtn = new QPushButton("添加交易");
    QPushButton *editTransactionBtn = new QPushButton("编辑交易");
    QPushButton *deleteTransactionBtn = new QPushButton("删除交易");

    connect(newTransactionBtn, &QPushButton::clicked, this, &MainWindow::onNewTransaction);
    connect(editTransactionBtn, &QPushButton::clicked, this, &MainWindow::onEditTransaction);
    connect(deleteTransactionBtn, &QPushButton::clicked, this, &MainWindow::onDeleteTransaction);

    transactionBtnLayout->addWidget(newTransactionBtn);
    transactionBtnLayout->addWidget(editTransactionBtn);
    transactionBtnLayout->addWidget(deleteTransactionBtn);
    transactionBtnLayout->addStretch();
    transactionLayout->addLayout(transactionBtnLayout);

    m_tabWidget->addTab(transactionWidget, "交易记录");

    // 统计分析标签页
    m_statisticsWidget = new QWidget(this);
    QVBoxLayout *statisticsLayout = new QVBoxLayout(m_statisticsWidget);

    // 创建图表视图
    m_chart = new QChart();
    m_chartView = new QChartView(m_chart);
    m_chartView->setRenderHint(QPainter::Antialiasing);
    statisticsLayout->addWidget(m_chartView);

    // 统计按钮
    QPushButton *viewStatisticsBtn = new QPushButton("详细统计");
    connect(viewStatisticsBtn, &QPushButton::clicked, this, &MainWindow::onViewStatistics);
    statisticsLayout->addWidget(viewStatisticsBtn);

    m_tabWidget->addTab(m_statisticsWidget, "统计分析");

    // 初始化统计图表数据
    updateStatisticsChart();

    // 数据备份标签页
    m_backupWidget = new QWidget(this);
    QVBoxLayout *backupLayout = new QVBoxLayout(m_backupWidget);

    QPushButton *backupBtn = new QPushButton("备份数据");
    QPushButton *restoreBtn = new QPushButton("恢复数据");

    connect(backupBtn, &QPushButton::clicked, this, &MainWindow::onBackupData);
    connect(restoreBtn, &QPushButton::clicked, this, &MainWindow::onRestoreData);

    backupLayout->addWidget(backupBtn);
    backupLayout->addWidget(restoreBtn);
    backupLayout->addStretch();

    m_tabWidget->addTab(m_backupWidget, "数据备份");

    // 用户设置标签页
    m_userWidget = new QWidget(this);
    QVBoxLayout *userLayout = new QVBoxLayout(m_userWidget);

    QPushButton *userSettingsBtn = new QPushButton("用户设置");
    connect(userSettingsBtn, &QPushButton::clicked, this, &MainWindow::onUserSettings);

    userLayout->addWidget(userSettingsBtn);
    userLayout->addStretch();

    m_tabWidget->addTab(m_userWidget, "用户设置");

    // 隐藏统计分析标签页
    m_tabWidget->tabBar()->setTabVisible(2, false);
}

void MainWindow::initMenuBar()
{
    // 创建菜单栏
    QMenuBar *menuBar = this->menuBar();

    // 文件菜单
    QMenu *fileMenu = menuBar->addMenu("文件");
    QAction *newStockAction = new QAction("新建股票", this);
    QAction *newTransactionAction = new QAction("新建交易", this);
    QAction *backupAction = new QAction("备份数据", this);
    QAction *restoreAction = new QAction("恢复数据", this);
    QAction *exitAction = new QAction("退出", this);

    connect(newStockAction, &QAction::triggered, this, &MainWindow::onNewStock);
    connect(newTransactionAction, &QAction::triggered, this, &MainWindow::onNewTransaction);
    connect(backupAction, &QAction::triggered, this, &MainWindow::onBackupData);
    connect(restoreAction, &QAction::triggered, this, &MainWindow::onRestoreData);
    connect(exitAction, &QAction::triggered, this, &MainWindow::onExit);

    fileMenu->addAction(newStockAction);
    fileMenu->addAction(newTransactionAction);
    fileMenu->addSeparator();
    fileMenu->addAction(backupAction);
    fileMenu->addAction(restoreAction);
    fileMenu->addSeparator();
    fileMenu->addAction(exitAction);

    // 编辑菜单
    QMenu *editMenu = menuBar->addMenu("编辑");
    QAction *editStockAction = new QAction("编辑股票", this);
    QAction *deleteStockAction = new QAction("删除股票", this);
    QAction *editTransactionAction = new QAction("编辑交易", this);
    QAction *deleteTransactionAction = new QAction("删除交易", this);
    QAction *userSettingsAction = new QAction("用户设置", this);

    connect(editStockAction, &QAction::triggered, this, &MainWindow::onEditStock);
    connect(deleteStockAction, &QAction::triggered, this, &MainWindow::onDeleteStock);
    connect(editTransactionAction, &QAction::triggered, this, &MainWindow::onEditTransaction);
    connect(deleteTransactionAction, &QAction::triggered, this, &MainWindow::onDeleteTransaction);
    connect(userSettingsAction, &QAction::triggered, this, &MainWindow::onUserSettings);

    editMenu->addAction(editStockAction);
    editMenu->addAction(deleteStockAction);
    editMenu->addSeparator();
    editMenu->addAction(editTransactionAction);
    editMenu->addAction(deleteTransactionAction);
    editMenu->addSeparator();
    editMenu->addAction(userSettingsAction);

    // 视图菜单
    QMenu *viewMenu = menuBar->addMenu("视图");
    QAction *statisticsAction = new QAction("统计分析", this);
    statisticsAction->setEnabled(false); // 禁用统计分析菜单项
    connect(statisticsAction, &QAction::triggered, this, &MainWindow::onViewStatistics);
    viewMenu->addAction(statisticsAction);

    // 帮助菜单
    QMenu *helpMenu = menuBar->addMenu("帮助");
    QAction *aboutAction = new QAction("关于", this);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::onAbout);
    helpMenu->addAction(aboutAction);
}

void MainWindow::initStatusBar()
{
    // 创建状态栏
    QStatusBar *statusBar = this->statusBar();

    // 状态标签
    m_statusLabel = new QLabel("就绪", this);
    statusBar->addWidget(m_statusLabel);

    // 日期时间标签
    m_dateTimeLabel = new QLabel(this);
    statusBar->addPermanentWidget(m_dateTimeLabel);

    // 更新日期时间
    updateDateTime();

    // 创建定时器定期更新日期时间
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::updateDateTime);
    timer->start(1000); // 每秒更新一次
}

void MainWindow::initConnections()
{
    // 连接信号槽，当交易记录变化时更新统计图表
    connect(m_transactionManager, &TransactionManager::dataUpdated, this, &MainWindow::updateStatisticsChart);
    // 股票数据更新时也更新统计图表
    connect(m_stockManager, &StockManager::dataUpdated, this, &MainWindow::updateStatisticsChart);

    // 连接数据更新信号
    connect(m_stockManager, &StockManager::dataUpdated, this, &MainWindow::onStockDataUpdated);
    // 股票数据更新时也更新交易记录
    connect(m_stockManager, &StockManager::dataUpdated, this, &MainWindow::onTransactionDataUpdated);
    connect(m_transactionManager, &TransactionManager::dataUpdated, this, &MainWindow::onTransactionDataUpdated);
}

void MainWindow::updateStatisticsChart()
{
    // 清除旧图表数据并释放内存
    while (!m_chart->series().isEmpty()) {
        QAbstractSeries *series = m_chart->series().takeFirst();
        m_chart->removeSeries(series);
        delete series;
    }
    // 安全移除坐标轴并释放内存
    if (m_chart->axisX()) {
        QAbstractAxis *axisX = m_chart->axisX();
        m_chart->removeAxis(axisX);
        delete axisX;
    }
    if (m_chart->axisY()) {
        QAbstractAxis *axisY = m_chart->axisY();
        m_chart->removeAxis(axisY);
        delete axisY;
    }

    // 检查数据库连接
    if (!m_dbManager->isDatabaseOpen()) {
        QMessageBox::warning(this, "数据库错误", "数据库连接已关闭");
        return;
    }

    // 从统计管理器获取股票盈亏数据
    StatisticsManager::ManagerStatisticsData statsData = m_statisticsManager->getStatisticsData();

    // 创建柱状图
    QBarSet *set = new QBarSet("股票盈亏");
    QStringList categories;
    bool hasData = false;

    // 填充数据
    if (!statsData.stockProfit.isEmpty()) {
        for (const auto &stockProfit : statsData.stockProfit) {
            *set << stockProfit.second;
            categories << stockProfit.first;
            hasData = true;
        }
    }

    // 如果没有数据，显示提示信息
    if (!hasData) {
        delete set; // 释放内存
        
        // 清理现有图表资源
        while (!m_chart->series().isEmpty()) {
            QAbstractSeries *series = m_chart->series().takeFirst();
            m_chart->removeSeries(series);
            delete series;
        }
        if (m_chart->axisX()) {
            QAbstractAxis *axisX = m_chart->axisX();
            m_chart->removeAxis(axisX);
            delete axisX;
        }
        if (m_chart->axisY()) {
            QAbstractAxis *axisY = m_chart->axisY();
            m_chart->removeAxis(axisY);
            delete axisY;
        }

        // 确保m_chart有效
        if (!m_chart) {
            qWarning() << "警告: m_chart为空，无法更新统计图表";
            return;
        }

        // 清理现有的无数据提示文本
        if (m_noDataTextItem) {
            if (m_chart->scene() && m_chart->scene()->items().contains(m_noDataTextItem)) {
                m_chart->scene()->removeItem(m_noDataTextItem);
            }
            delete m_noDataTextItem;
            m_noDataTextItem = nullptr;
        }
        m_chart->setTitle("股票盈亏统计");
        return;
    }

    QBarSeries *series = new QBarSeries();
    series->append(set);
    
    // 检查series是否有效且包含数据
    if (series->count() > 0 && set->count() > 0) {
        m_chart->addSeries(series);
    } else {
        delete series;
        delete set;
        qWarning() << "警告: 图表数据无效，未添加到图表";

        // 创建无数据提示文本
        m_noDataTextItem = new QGraphicsTextItem("没有可用的交易数据");
        if (!m_noDataTextItem) {
            qWarning() << "警告: 无法创建无数据提示文本";
            return;
        }

        QFont font = m_noDataTextItem->font();
        font.setPointSize(12);
        m_noDataTextItem->setFont(font);
        m_noDataTextItem->setData(0, QVariant::fromValue(true)); // 标记为特殊项

        // 如果scene已存在，直接添加文本项
        if (m_chart->scene()) {
            // 添加文本项并居中
            m_noDataTextItem->setPos(m_chart->scene()->sceneRect().center() - m_noDataTextItem->boundingRect().center());
            m_chart->scene()->addItem(m_noDataTextItem);
        } else {
            // 如果scene不存在，安装事件过滤器等待scene创建
            m_chart->installEventFilter(this);
        }
        return;
    }

    // 设置坐标轴
    if (categories.isEmpty()) {
        qWarning() << "警告: 分类数据为空，无法设置X轴";        
        delete series;
        delete set;
        return;
    }

    QBarCategoryAxis *axisX = new QBarCategoryAxis();
    axisX->append(categories);
    m_chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    QValueAxis *axisY = new QValueAxis();
    m_chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    // 设置图表标题
    m_chart->setTitle("股票盈亏统计");
}

void MainWindow::loadData()
{
    // 加载股票数据
    QStandardItemModel *stockModel = m_stockManager->getStockModel();
    m_stockTableView->setModel(stockModel);

    // 调整股票表格列宽，确保所有列都能显示
    for (int i = 0; i < stockModel->columnCount(); ++i) {
        m_stockTableView->resizeColumnToContents(i);
    }

    // 加载交易数据
    QSqlQueryModel *transactionModel = m_transactionManager->getTransactionModel();
    m_transactionTableView->setModel(transactionModel);

    // 设置列标题
    transactionModel->setHeaderData(0, Qt::Horizontal, "ID");
    transactionModel->setHeaderData(1, Qt::Horizontal, "股票代码");
    transactionModel->setHeaderData(2, Qt::Horizontal, "股票名称");
    transactionModel->setHeaderData(3, Qt::Horizontal, "股价");
    transactionModel->setHeaderData(4, Qt::Horizontal, "交易类型");
    transactionModel->setHeaderData(5, Qt::Horizontal, "交易日期");
    transactionModel->setHeaderData(6, Qt::Horizontal, "价格");
    transactionModel->setHeaderData(7, Qt::Horizontal, "数量");
    transactionModel->setHeaderData(8, Qt::Horizontal, "费用");
    transactionModel->setHeaderData(9, Qt::Horizontal, "总金额");

    // 调整交易表格列宽
    for (int i = 0; i < transactionModel->columnCount(); ++i) {
        m_transactionTableView->resizeColumnToContents(i);
    }
}

void MainWindow::onNewStock()
{
    StockDialog dialog(false, -1, this);
    if (dialog.exec() == QDialog::Accepted) {
        try {
            m_stockManager->addStock(dialog.getStockInfo());
        } catch (const std::exception &e) {
            QMessageBox::warning(this, "添加失败", e.what());
        }
    }
}

void MainWindow::onEditStock()
{
    QModelIndexList indexes = m_stockTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要编辑的股票");
        return;
    }

    int row = indexes.first().row();
    int id = m_stockTableView->model()->data(m_stockTableView->model()->index(row, 0)).toInt();

    StockInfo stock = m_stockManager->getStockById(id);
    StockDialog dialog(true, id, this);
    dialog.setStockInfo(stock);

    if (dialog.exec() == QDialog::Accepted) {
        try {
            m_stockManager->updateStock(id, dialog.getStockInfo());
        } catch (const std::exception &e) {
            QMessageBox::warning(this, "编辑失败", e.what());
        }
    }
}

void MainWindow::onDeleteStock()
{
    QModelIndexList indexes = m_stockTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要删除的股票");
        return;
    }

    int row = indexes.first().row();
    int id = m_stockTableView->model()->data(m_stockTableView->model()->index(row, 0)).toInt();
    QString name = m_stockTableView->model()->data(m_stockTableView->model()->index(row, 2)).toString();

    if (QMessageBox::question(this, "确认", QString("确定要删除股票'%1'吗?").arg(name)) == QMessageBox::Yes) {
        m_stockManager->deleteStock(id);
    }
}

void MainWindow::onNewTransaction()
{
    TransactionDialog dialog(this);
    dialog.setStockList(m_stockManager->getAllStocks());
    dialog.setStockManager(m_stockManager);
    dialog.setTransactionManager(m_transactionManager);
    if (dialog.exec() == QDialog::Accepted) {
        // 将TransactionInfo转换为Transaction
        TransactionInfo info = dialog.getTransactionInfo();
        Transaction transaction;
        transaction.id = info.id;
        transaction.stockId = info.stockId;
        transaction.transactionType = info.tradeType;
        transaction.transactionDate = info.tradeDate;
        transaction.price = info.price;
        transaction.quantity = info.quantity;
        transaction.fee = info.fee;
        transaction.totalAmount = info.price * info.quantity;
        transaction.notes = info.notes;

        m_transactionManager->addTransaction(transaction);
    }
}

void MainWindow::onEditTransaction()
{
    QModelIndexList indexes = m_transactionTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要编辑的交易记录");
        return;
    }

    int row = indexes.first().row();
    int id = m_transactionTableView->model()->data(m_transactionTableView->model()->index(row, 0)).toInt();

    Transaction transaction = m_transactionManager->getTransactionById(id);
    TransactionDialog dialog(true, id, this);  // 使用编辑模式
    dialog.setStockManager(m_stockManager);
    dialog.setTransactionManager(m_transactionManager);
    dialog.setTransactionInfo(transaction);

    if (dialog.exec() == QDialog::Accepted) {
        // 将TransactionInfo转换为Transaction
        TransactionInfo info = dialog.getTransactionInfo();
        Transaction updatedTransaction;
        updatedTransaction.id = info.id;
        updatedTransaction.stockId = info.stockId;
        updatedTransaction.transactionType = info.tradeType;
        updatedTransaction.transactionDate = info.tradeDate;
        updatedTransaction.price = info.price;
        updatedTransaction.quantity = info.quantity;
        updatedTransaction.fee = info.fee;
        updatedTransaction.totalAmount = info.price * info.quantity;
        updatedTransaction.notes = info.notes;

        m_transactionManager->updateTransaction(id, updatedTransaction);
    }
}

void MainWindow::onDeleteTransaction()
{
    QModelIndexList indexes = m_transactionTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要删除的交易记录");
        return;
    }

    int row = indexes.first().row();
    int id = m_transactionTableView->model()->data(m_transactionTableView->model()->index(row, 0)).toInt();
    QString stockName = m_transactionTableView->model()->data(m_transactionTableView->model()->index(row, 2)).toString();

    if (QMessageBox::question(this, "确认", QString("确定要删除'%1' 的交易记录吗?").arg(stockName)) == QMessageBox::Yes) {
        m_transactionManager->deleteTransaction(id);
    }
}

void MainWindow::onViewStatistics()
{
    StatisticsDialog dialog(this);
    // 使用toVariant()方法将ManagerStatisticsData转换为QVariant
    StatisticsManager::ManagerStatisticsData statsData = m_statisticsManager->getStatisticsData();
    dialog.setStatisticsData(statsData.toVariant());
    dialog.exec();
}

void MainWindow::onBackupData()
{
    BackupDialog dialog(this);
    dialog.setBackupMode(BackupDialog::Backup);
    if (dialog.exec() == QDialog::Accepted) {
        QString path = dialog.getBackupPath();
        if (m_backupManager->backupDatabase(path)) {
            QMessageBox::information(this, "成功", "数据备份成功");
        } else {
            QMessageBox::critical(this, "失败", "数据备份失败");
        }
    }
}

void MainWindow::onRestoreData()
{
    BackupDialog dialog(this);
    dialog.setBackupMode(BackupDialog::Restore);
    if (dialog.exec() == QDialog::Accepted) {
        QString path = dialog.getBackupPath();
        if (m_backupManager->restoreDatabase(path)) {
            QMessageBox::information(this, "成功", "数据恢复成功");
            // 重新加载数据
            loadData();
        } else {
            QMessageBox::critical(this, "失败", "数据恢复失败");
        }
    }
}

void MainWindow::onUserSettings()
{
    UserDialog dialog(this);
    dialog.exec();
}

void MainWindow::onExit()
{
    close();
}

void MainWindow::onAbout()
{
    QMessageBox::about(this, "关于", "股票交易记录软件 v1.0.0\n\n基于Qt框架开发的股票交易记录管理工具\n\n版权所有© 2023");
}

void MainWindow::onStockDataUpdated()
{
    // 重新加载股票数据
    QStandardItemModel *stockModel = m_stockManager->getStockModel();
    m_stockTableView->setModel(stockModel);

    // 调整股票表格列宽，确保所有列都能显示
    for (int i = 0; i < stockModel->columnCount(); ++i) {
        m_stockTableView->resizeColumnToContents(i);
    }

    m_statusLabel->setText("股票数据已更新");

    // 5秒后恢复状态栏
    QTimer::singleShot(5000, this, [this]() {
        m_statusLabel->setText("就绪");
    });
}

void MainWindow::onTransactionDataUpdated()
{
    // 重新加载交易数据
    QSqlQueryModel *transactionModel = m_transactionManager->getTransactionModel();
    
    // 更新统计图表
    updateStatisticsChart();
    
    // 先设置模型
    m_transactionTableView->setModel(transactionModel);
    
    // 设置列标题
    transactionModel->setHeaderData(0, Qt::Horizontal, "ID");
    transactionModel->setHeaderData(1, Qt::Horizontal, "股票代码");
    transactionModel->setHeaderData(2, Qt::Horizontal, "股票名称");
    transactionModel->setHeaderData(3, Qt::Horizontal, "交易类型");
    transactionModel->setHeaderData(4, Qt::Horizontal, "交易日期");
    transactionModel->setHeaderData(5, Qt::Horizontal, "价格");
    transactionModel->setHeaderData(6, Qt::Horizontal, "数量");
    transactionModel->setHeaderData(7, Qt::Horizontal, "费用");
    transactionModel->setHeaderData(8, Qt::Horizontal, "总金额");
    
    // 为日期列设置格式化显示
    for (int row = 0; row < transactionModel->rowCount(); ++row) {
        QModelIndex index = transactionModel->index(row, 4); // 交易日期列
        QDateTime dateTime = transactionModel->data(index).toDateTime();
        if (dateTime.isValid()) {
            transactionModel->setData(index, dateTime.toString("yyyy-MM-dd HH:mm:ss"));
        }
    }
    
    // 格式化交易类型显示
    for (int row = 0; row < transactionModel->rowCount(); ++row) {
        QModelIndex index = transactionModel->index(row, 3); // 交易类型列
        QString tradeType = transactionModel->data(index).toString();
        // 确保交易类型正确显示
        if (tradeType != "买入" && tradeType != "卖出") {
            // 如果交易类型不是"买入"或"卖出"，尝试从数据库重新获取
            QSqlQuery query(m_dbManager->database());
            int transactionId = transactionModel->data(transactionModel->index(row, 0)).toInt();
            query.prepare("SELECT trade_type FROM `transaction` WHERE id = :id");
            query.bindValue(":id", transactionId);
            if (query.exec() && query.next()) {
                QString actualTradeType = query.value(0).toString();
                transactionModel->setData(index, actualTradeType);
            } else {
                transactionModel->setData(index, "未知");
            }
        }
    }
    
    // 优化显示
    m_transactionTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    
    // 交易数据更新后，也需要更新股票持仓信息
    onStockDataUpdated();

    // 调整交易表格列宽
    for (int i = 0; i < transactionModel->columnCount(); ++i) {
        m_transactionTableView->resizeColumnToContents(i);
    }
    
    m_statusLabel->setText("交易数据已更新");

    // 5秒后恢复状态栏
    QTimer::singleShot(5000, this, [this]() {
        m_statusLabel->setText("就绪");
    });
}

void MainWindow::updateDateTime()
{
    m_dateTimeLabel->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
}

