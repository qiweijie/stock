#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "../include/stockdialog.h"
#include "../include/transactiondialog.h"
// #include "../include/statisticsdialog.h" // 统计对话框头文件已移除

#include <QMessageBox>
#include <QDateTime>
#include <QFileDialog>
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
      ui(new Ui::MainWindow),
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
    m_backupManager = new BackupManager(m_dbManager);
    // m_statisticsManager = new StatisticsManager(m_dbManager); // 已移除

    // 初始化UI
    ui->setupUi(this);
    initStatusBar();
    initConnections();

    // 加载数据
    loadData();

    // 设置时间选择器默认值为最近半年
    QDate endDate = QDate::currentDate();
    QDate startDate = endDate.addMonths(-6);
    ui->startDateEdit->setDate(startDate);
    ui->endDateEdit->setDate(endDate);

    // 设置窗口属性
    setWindowTitle("股票交易记录软件");
    showMaximized(); // 默认全屏显示

    // 默认显示交易记录页面
    ui->contentStackedWidget->setCurrentWidget(ui->transactionPage);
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
    delete ui;
    // 清理图表资源
    delete m_chartView;
    delete m_chart;
    delete m_noDataTextItem; // 清理无数据提示文本
    
    // 清理其他管理器
    delete m_stockManager;
    delete m_transactionManager;
    delete m_backupManager;
    // delete m_statisticsManager; // 已移除
    delete m_dbManager;
}

// 已移除initMenuBar()方法，菜单现在由ui->setupUi()自动创建
// void MainWindow::initMenuBar()
// {
//     // 创建菜单栏
//     QMenuBar *menuBar = this->menuBar();
// 
//     // 文件菜单
//     QMenu *fileMenu = menuBar->addMenu("文件");
//     QAction *newStockAction = new QAction("新建股票", this);
//     QAction *newTransactionAction = new QAction("新建交易", this);
//     QAction *exitAction = new QAction("退出", this);
// 
//     connect(newStockAction, &QAction::triggered, this, &MainWindow::onNewStock);
//     connect(newTransactionAction, &QAction::triggered, this, &MainWindow::onNewTransaction);
//     connect(exitAction, &QAction::triggered, this, &MainWindow::onExit);
// 
//     fileMenu->addAction(newStockAction);
//     fileMenu->addAction(newTransactionAction);
//     fileMenu->addSeparator();
//     fileMenu->addAction(exitAction);
// 
//     // 编辑菜单
//     QMenu *editMenu = menuBar->addMenu("编辑");
//     QAction *editStockAction = new QAction("编辑股票", this);
//     QAction *deleteStockAction = new QAction("删除股票", this);
//     QAction *editTransactionAction = new QAction("编辑交易", this);
//     QAction *deleteTransactionAction = new QAction("删除交易", this);
// 
//     connect(editStockAction, &QAction::triggered, this, &MainWindow::onEditStock);
//     connect(deleteStockAction, &QAction::triggered, this, &MainWindow::onDeleteStock);
//     connect(editTransactionAction, &QAction::triggered, this, &MainWindow::onEditTransaction);
//     connect(deleteTransactionAction, &QAction::triggered, this, &MainWindow::onDeleteTransaction);
// 
//     editMenu->addAction(editStockAction);
//     editMenu->addAction(deleteStockAction);
//     editMenu->addSeparator();
//     editMenu->addAction(editTransactionAction);
//     editMenu->addAction(deleteTransactionAction);
// 
//     // 视图菜单已移除
//     // QMenu *viewMenu = menuBar->addMenu("视图");
//     // QAction *statisticsAction = new QAction("统计分析", this);
//     // connect(statisticsAction, &QAction::triggered, this, &MainWindow::onViewStatistics);
//     // viewMenu->addAction(statisticsAction);
// 
//     // 帮助菜单
//     QMenu *helpMenu = menuBar->addMenu("帮助");
//     QAction *aboutAction = new QAction("关于", this);
//     connect(aboutAction, &QAction::triggered, this, &MainWindow::onAbout);
//     helpMenu->addAction(aboutAction);
// }

void MainWindow::initConnections()
{
    // 连接导航按钮点击事件
    connect(ui->transactionNavButton, &QPushButton::clicked, this, [this]() {
        ui->contentStackedWidget->setCurrentWidget(ui->transactionPage);
        ui->transactionNavButton->setChecked(true);
        ui->stockNavButton->setChecked(false);
        // 重新加载交易数据并正确格式化日期
        loadTransactionData();
    });
    
    // 确保初始加载交易数据时也能正确格式化日期
    loadTransactionData();

    connect(ui->stockNavButton, &QPushButton::clicked, this, [this]() {
        ui->contentStackedWidget->setCurrentWidget(ui->stockPage);
        ui->transactionNavButton->setChecked(false);
        ui->stockNavButton->setChecked(true);
        loadStockData();
    });

    // 统计导航按钮连接已移除
    // connect(ui->statisticsNavButton, &QPushButton::clicked, this, [this]() {
    //     ui->contentStackedWidget->setCurrentWidget(ui->statisticsPage);
    //     ui->transactionNavButton->setChecked(false);
    //     ui->stockNavButton->setChecked(false);
    //     ui->statisticsNavButton->setChecked(true);
    //     // updateStatisticsChart(); // 已移除的方法
    // });

    // 连接交易记录操作按钮
    connect(ui->addTransactionButton, &QPushButton::clicked, this, &MainWindow::onNewTransaction);
    connect(ui->editTransactionButton, &QPushButton::clicked, this, &MainWindow::onEditTransaction);
    connect(ui->deleteTransactionButton, &QPushButton::clicked, this, &MainWindow::onDeleteTransaction);
    connect(ui->searchButton, &QPushButton::clicked, this, &MainWindow::onSearchTransaction);

    // 连接股票管理操作按钮
    connect(ui->addStockButton, &QPushButton::clicked, this, &MainWindow::onNewStock);
    connect(ui->editStockButton, &QPushButton::clicked, this, &MainWindow::onEditStock);
    connect(ui->deleteStockButton, &QPushButton::clicked, this, &MainWindow::onDeleteStock);
    connect(ui->stockSearchButton, &QPushButton::clicked, this, &MainWindow::onSearchStock);

    // 连接数据更新信号
    connect(m_stockManager, &StockManager::dataUpdated, this, &MainWindow::onStockDataUpdated);
    connect(m_transactionManager, &TransactionManager::dataUpdated, this, &MainWindow::onTransactionDataUpdated);

    // 连接表格双击事件
    connect(ui->transactionTableView, &QTableView::doubleClicked, this, &MainWindow::onTransactionTableDoubleClicked);

    // 连接备份和恢复操作
    connect(ui->actionBackup_Now, &QAction::triggered, this, &MainWindow::onBackupNow);
    connect(ui->actionRestore_Data, &QAction::triggered, this, &MainWindow::onRestoreData);

    // 连接工具栏操作
    connect(ui->actionNew_Transaction, &QAction::triggered, this, &MainWindow::onNewTransaction);
    connect(ui->actionAdd_Stock, &QAction::triggered, this, &MainWindow::onNewStock);
    // 连接导入导出交易记录操作
    connect(ui->actionImport_Transactions, &QAction::triggered, this, &MainWindow::onImportTransactions);
    connect(ui->actionExport_Transactions, &QAction::triggered, this, &MainWindow::onExportTransactions);
    // 连接交易页面上的导入导出按钮
    connect(ui->importButton, &QPushButton::clicked, this, &MainWindow::onImportTransactions);
    connect(ui->exportButton, &QPushButton::clicked, this, &MainWindow::onExportTransactions);
    
    // 连接退出动作
    connect(ui->actionExit, &QAction::triggered, this, &MainWindow::close);
    // 统计图表更新连接已移除
    // connect(m_transactionManager, &TransactionManager::dataUpdated, this, &MainWindow::updateStatisticsChart);
    // // 股票数据更新时也更新统计图表
    // connect(m_stockManager, &StockManager::dataUpdated, this, &MainWindow::updateStatisticsChart);
    // 股票数据更新时也更新交易记录
    connect(m_stockManager, &StockManager::dataUpdated, this, &MainWindow::onTransactionDataUpdated);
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

// void MainWindow::updateStatisticsChart()
// {
//     // 初始化图表（如果不存在）
//     if (!m_chart) {
//         m_chart = new QChart();
//     }
//     if (!m_chartView) {
//         m_chartView = new QChartView(m_chart);
//         m_chartView->setRenderHint(QPainter::Antialiasing);
//
//         // 将图表视图添加到UI
//         QVBoxLayout *layout = new QVBoxLayout(ui->profitChartView);
//         layout->addWidget(m_chartView);
//     }
//
//     // 清除旧图表数据并释放内存
//     while (!m_chart->series().isEmpty()) {
//         QAbstractSeries *series = m_chart->series().takeFirst();
//         m_chart->removeSeries(series);
//         delete series;
//     }
//     // 安全移除坐标轴并释放内存
//     if (m_chart->axisX()) {
//         QAbstractAxis *axisX = m_chart->axisX();
//         m_chart->removeAxis(axisX);
//         delete axisX;
//     }
//     if (m_chart->axisY()) {
//         QAbstractAxis *axisY = m_chart->axisY();
//         m_chart->removeAxis(axisY);
//         delete axisY;
//     }
//
//     // 检查数据库连接
//     if (!m_dbManager->isDatabaseOpen()) {
//         QMessageBox::warning(this, "数据库错误", "数据库连接已关闭");
//         return;
//     }
//
//     // 从统计管理器获取月度利润数据
//     QList<MonthlyProfit> monthlyProfits = m_statisticsManager->calculateMonthlyProfit();
//     bool hasData = !monthlyProfits.isEmpty();
//
//     // 转换为图表需要的格式
//     QMap<QString, double> profitByMonth;
//     for (const auto &item : monthlyProfits) {
//         profitByMonth[item.month] = item.profit;
//     }
//
//     // 如果没有数据，显示提示信息
//     if (!hasData) {
//         // 清理现有的无数据提示文本
//         if (m_noDataTextItem) {
//             if (m_chart->scene() && m_chart->scene()->items().contains(m_noDataTextItem)) {
//                 m_chart->scene()->removeItem(m_noDataTextItem);
//             }
//             delete m_noDataTextItem;
//             m_noDataTextItem = nullptr;
//         }
//
//         // 创建无数据提示文本
//         m_noDataTextItem = new QGraphicsSimpleTextItem("暂无交易数据");
//         if (m_noDataTextItem) {
//             QFont font = m_noDataTextItem->font();
//             font.setPointSize(16);
//             m_noDataTextItem->setFont(font);
//
//             // 如果scene已存在，直接添加文本项
//             if (m_chart->scene()) {
//                 // 添加文本项并居中
//                 m_noDataTextItem->setPos(m_chart->scene()->sceneRect().center() - m_noDataTextItem->boundingRect().center());
//                 m_chart->scene()->addItem(m_noDataTextItem);
//             } else {
//                 // 如果scene不存在，安装事件过滤器等待scene创建
//                 m_chart->installEventFilter(this);
//             }
//         }
//
//         m_chart->setTitle("月度利润统计");
//         return;
//     }
//
//     // 删除无数据提示
//     if (m_noDataTextItem) {
//         if (m_chart->scene() && m_chart->scene()->items().contains(m_noDataTextItem)) {
//             m_chart->scene()->removeItem(m_noDataTextItem);
//         }
//         delete m_noDataTextItem;
//         m_noDataTextItem = nullptr;
//     }
//
//     // 创建柱状图
//     QBarSet *set = new QBarSet("月度利润");
//     QBarSeries *series = new QBarSeries();
//     series->append(set);
//     m_chart->addSeries(series);
//
//     // 设置分类轴
//     QBarCategoryAxis *axisX = new QBarCategoryAxis();
//     m_chart->addAxis(axisX, Qt::AlignBottom);
//     series->attachAxis(axisX);
//
//     // 设置值轴
//     QValueAxis *axisY = new QValueAxis();
//     m_chart->addAxis(axisY, Qt::AlignLeft);
//     series->attachAxis(axisY);
//
//     // 填充数据
//     double maxProfit = 0;
//     double minProfit = 0;
//     for (auto it = profitByMonth.begin(); it != profitByMonth.end(); ++it) {
//         const QString &month = it.key();
//         double profit = it.value();
//
//         set->append(profit);
//         axisX->append(month);
//
//         maxProfit = qMax(maxProfit, profit);
//         minProfit = qMin(minProfit, profit);
//     }
//
//     // 设置Y轴范围
//     double range = qMax(qAbs(maxProfit), qAbs(minProfit)) * 1.2;
//     axisY->setRange(-range, range);
//
//     // 设置图表标题
//     m_chart->setTitle("月度利润统计");
// } // 已移除

void MainWindow::loadData()
{
    // 加载交易数据
    loadTransactionData();
    // 初始化股票下拉框
    initStockComboBox();
}

void MainWindow::initStockComboBox()
{
    // 清空下拉框
    ui->stockComboBox->clear();
    ui->stockComboBox->setPlaceholderText("选择股票");

    // 添加"全部股票"选项
    ui->stockComboBox->addItem("全部股票", -1);

    // 从股票管理器获取所有股票
    QVector<StockInfo> stocks = m_stockManager->getAllStocks();
    if (stocks.isEmpty()) {
        qDebug() << "没有找到股票数据";
        return;
    }

    // 添加股票到下拉框
    for (const StockInfo &stock : stocks) {
        ui->stockComboBox->addItem(stock.code + " - " + stock.name, stock.id);
    }

    // 默认选择"全部股票"
    ui->stockComboBox->setCurrentIndex(0);

    qDebug() << "已初始化股票下拉框，加载了" << stocks.size() << "支股票";
}

void MainWindow::loadStockData()
{
    // 加载股票数据
    QStandardItemModel *stockModel = m_stockManager->getStockModel();
    ui->stockTableView->setModel(stockModel);

    // 调整股票表格列宽，确保所有列都能显示
    for (int i = 0; i < stockModel->columnCount(); ++i) {
        ui->stockTableView->resizeColumnToContents(i);
    }
}

void MainWindow::loadTransactionData()
{
    // 从交易管理器获取所有交易记录
    QList<Transaction> transactions = m_transactionManager->getAllTransactions();

    // 创建标准项目模型，包含ID列和持仓股数列
    QStandardItemModel *model = new QStandardItemModel(transactions.size(), 12, this);
    model->setHorizontalHeaderLabels({"ID", "股票代码", "股票名称", "交易类型", "交易日期", "价格", "数量", "手续费", "总金额", "持仓股数", "交易理由", "交易反思"});

    // 填充数据
    for (int row = 0; row < transactions.size(); ++row) {
        const Transaction &t = transactions[row];
        model->setItem(row, 0, new QStandardItem(QString::number(t.id)));
        model->setItem(row, 1, new QStandardItem(t.stockCode));
        model->setItem(row, 2, new QStandardItem(t.stockName));
        model->setItem(row, 3, new QStandardItem(t.transactionType));
        // 确保交易日期正确格式化显示，无毫秒，空格分隔
        QDateTime dateTime = t.transactionDate;
        // 移除毫秒信息
        dateTime.setTime(QTime(dateTime.time().hour(), dateTime.time().minute(), dateTime.time().second()));
        // 手动拼接年月日小时，不使用toString
        QString formattedDate = QString("%1-%2-%3 %4")
            .arg(dateTime.date().year(), 4, 10, QLatin1Char('0'))
            .arg(dateTime.date().month(), 2, 10, QLatin1Char('0'))
            .arg(dateTime.date().day(), 2, 10, QLatin1Char('0'))
            .arg(dateTime.time().hour(), 2, 10, QLatin1Char('0'));
        model->setItem(row, 4, new QStandardItem(formattedDate));
        model->setItem(row, 5, new QStandardItem(QString::number(t.price, 'f', 2)));
        model->setItem(row, 6, new QStandardItem(QString::number(t.quantity)));
        model->setItem(row, 7, new QStandardItem(QString::number(t.fee, 'f', 2)));
        model->setItem(row, 8, new QStandardItem(QString::number(t.totalAmount, 'f', 2)));
        model->setItem(row, 9, new QStandardItem(QString::number(t.position)));
        model->setItem(row, 10, new QStandardItem(t.reason));
        model->setItem(row, 11, new QStandardItem(t.reflection));
    }

    // 先断开旧模型的连接，避免内存泄漏
    if (ui->transactionTableView->model()) {
        disconnect(ui->transactionTableView->model(), nullptr, ui->transactionTableView, nullptr);
    }

    ui->transactionTableView->setModel(model);

    // 禁用文本省略，确保完整显示
    ui->transactionTableView->setTextElideMode(Qt::ElideNone);
    
    // 设置交易理由和交易反思列为固定宽度模式，并限制最大宽度
    ui->transactionTableView->horizontalHeader()->setSectionResizeMode(10, QHeaderView::Fixed);
    ui->transactionTableView->horizontalHeader()->setSectionResizeMode(11, QHeaderView::Fixed);
    
    // 为交易理由和交易反思列设置固定宽度（限制最大宽度），并启用自动换行
    ui->transactionTableView->setColumnWidth(10, 200);  // 交易理由列，限制宽度为200px
    ui->transactionTableView->setColumnWidth(11, 250); // 交易反思列，限制宽度为250px
    
    // 设置表格单元格自动换行
    ui->transactionTableView->setWordWrap(true);
    
    // 设置表格行高自适应内容
    ui->transactionTableView->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    
    // 对其他列设置为根据内容调整模式
    for (int i = 0; i < model->columnCount(); ++i) {
        if (i != 10 && i != 11) {
            ui->transactionTableView->horizontalHeader()->setSectionResizeMode(i, QHeaderView::ResizeToContents);
        }
    }

    // 连接搜索框信号
    // 仅在点击搜索按钮时触发搜索，避免文本变化时频繁搜索
// connect(ui->searchLineEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTransaction);
}

void MainWindow::onSearchTransaction()
{
    QString keyword = ui->searchLineEdit->text();
    int selectedStockId = -1;

    // 获取选中的股票ID
    if (ui->stockComboBox->currentIndex() != -1) {
        selectedStockId = ui->stockComboBox->currentData().toInt();
    }

    // 获取时间范围
    QDate startDate = ui->startDateEdit->date();
    QDate endDate = ui->endDateEdit->date();
    QDateTime startDateTime(startDate, QTime(0, 0, 0));
    QDateTime endDateTime(endDate, QTime(23, 59, 59));

    // 先按时间范围筛选
    QList<Transaction> transactions = m_transactionManager->getTransactionsByDateRange(startDateTime, endDateTime);

    // 然后应用关键词和股票ID筛选
    if (!keyword.isEmpty() || selectedStockId != -1) {
        QList<Transaction> filteredTransactions;
        for (const Transaction &t : transactions) {
            bool keywordMatch = keyword.isEmpty() || t.stockCode.contains(keyword, Qt::CaseInsensitive) || t.stockName.contains(keyword, Qt::CaseInsensitive);
            bool stockIdMatch = (selectedStockId == -1) || (t.stockId == selectedStockId);
            
            if (keywordMatch && stockIdMatch) {
                filteredTransactions.append(t);
            }
        }
        transactions = filteredTransactions;
    }

    // 创建模型并设置表头，包含ID列和持仓股数列
    QStandardItemModel *model = new QStandardItemModel(transactions.size(), 12, this);
    model->setHorizontalHeaderLabels({"ID", "股票代码", "股票名称", "交易类型", "交易日期", "价格", "数量", "手续费", "总金额", "持仓股数", "交易理由", "交易反思"});

    // 填充数据
    for (int row = 0; row < transactions.size(); ++row) {
        const Transaction &t = transactions[row];
        model->setItem(row, 0, new QStandardItem(QString::number(t.id)));
        model->setItem(row, 1, new QStandardItem(t.stockCode));
        model->setItem(row, 2, new QStandardItem(t.stockName));
        model->setItem(row, 3, new QStandardItem(t.transactionType));
        // 确保交易日期正确格式化显示，无毫秒，空格分隔
        QDateTime dateTime = t.transactionDate;
        // 移除毫秒信息
        dateTime.setTime(QTime(dateTime.time().hour(), dateTime.time().minute(), dateTime.time().second()));
        // 手动拼接年月日小时，不使用toString
        QString formattedDate = QString("%1-%2-%3 %4")
            .arg(dateTime.date().year(), 4, 10, QLatin1Char('0'))
            .arg(dateTime.date().month(), 2, 10, QLatin1Char('0'))
            .arg(dateTime.date().day(), 2, 10, QLatin1Char('0'))
            .arg(dateTime.time().hour(), 2, 10, QLatin1Char('0'));
        model->setItem(row, 4, new QStandardItem(formattedDate));
        model->setItem(row, 5, new QStandardItem(QString::number(t.price, 'f', 2)));
        model->setItem(row, 6, new QStandardItem(QString::number(t.quantity)));
        model->setItem(row, 7, new QStandardItem(QString::number(t.fee, 'f', 2)));
        model->setItem(row, 8, new QStandardItem(QString::number(t.totalAmount, 'f', 2)));
        model->setItem(row, 9, new QStandardItem(QString::number(t.position)));
        model->setItem(row, 10, new QStandardItem(t.reason));
        model->setItem(row, 11, new QStandardItem(t.reflection));
    }

    // 先断开旧模型的连接，避免内存泄漏
    if (ui->transactionTableView->model()) {
        disconnect(ui->transactionTableView->model(), nullptr, ui->transactionTableView, nullptr);
    }

    ui->transactionTableView->setModel(model);
    
    // 禁用文本省略，确保完整显示
    ui->transactionTableView->setTextElideMode(Qt::ElideNone);
    
    // 设置交易理由和交易反思列为固定宽度模式，并限制最大宽度
    ui->transactionTableView->horizontalHeader()->setSectionResizeMode(10, QHeaderView::Fixed);
    ui->transactionTableView->horizontalHeader()->setSectionResizeMode(11, QHeaderView::Fixed);
    
    // 为交易理由和交易反思列设置固定宽度（限制最大宽度），并启用自动换行
    ui->transactionTableView->setColumnWidth(10, 200);  // 交易理由列，限制宽度为200px
    ui->transactionTableView->setColumnWidth(11, 250); // 交易反思列，限制宽度为250px
    
    // 设置表格单元格自动换行
    ui->transactionTableView->setWordWrap(true);
    
    // 设置表格行高自适应内容
    ui->transactionTableView->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    
    // 对其他列设置为根据内容调整模式
    for (int i = 0; i < model->columnCount(); ++i) {
        if (i != 10 && i != 11) {
            ui->transactionTableView->horizontalHeader()->setSectionResizeMode(i, QHeaderView::ResizeToContents);
        }
    }
    ui->transactionTableView->reset(); // 重置视图以确保数据正确显示

    // 调试信息
    qDebug() << "搜索关键词: " << keyword;
    qDebug() << "找到交易记录数: " << transactions.size();
}

void MainWindow::onSearchStock()
{
    QString keyword = ui->stockSearchLineEdit->text();
    // 实现搜索功能
    QVector<StockInfo> stocks = m_stockManager->searchStocks(keyword);

    // 创建模型并设置表头
    QStandardItemModel *model = new QStandardItemModel(stocks.size(), 5, this);
    model->setHorizontalHeaderLabels({"ID", "股票代码", "股票名称", "当前价格", "行业"});

    // 填充数据
    for (int row = 0; row < stocks.size(); ++row) {
        const StockInfo &s = stocks[row];
        model->setItem(row, 0, new QStandardItem(QString::number(s.id)));
        model->setItem(row, 1, new QStandardItem(s.code));
        model->setItem(row, 2, new QStandardItem(s.name));
        model->setItem(row, 3, new QStandardItem(QString::number(s.currentPrice, 'f', 2)));
        model->setItem(row, 4, new QStandardItem(s.industry));
    }

    ui->stockTableView->setModel(model);
    ui->stockTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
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
    QModelIndexList indexes = ui->stockTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要编辑的股票");
        return;
    }

    int row = indexes.first().row();
    int id = ui->stockTableView->model()->data(ui->stockTableView->model()->index(row, 0)).toInt();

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
    QModelIndexList indexes = ui->stockTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要删除的股票");
        return;
    }

    int row = indexes.first().row();
    int id = ui->stockTableView->model()->data(ui->stockTableView->model()->index(row, 0)).toInt();
    QString name = ui->stockTableView->model()->data(ui->stockTableView->model()->index(row, 2)).toString();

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
        transaction.reason = info.reason;
        transaction.reflection = info.reflection;
        
        // position字段将在addTransaction方法中计算，这里不需要设置

        QString errorMessage;
        bool success = m_transactionManager->addTransaction(transaction, errorMessage);
        if (success) {
            // 刷新交易列表
            loadTransactionData();
        } else {
            // 显示错误消息
            QMessageBox::warning(this, "添加交易失败", errorMessage);
        }
    }
}

void MainWindow::onEditTransaction()
{
    QModelIndexList indexes = ui->transactionTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要编辑的交易记录");
        return;
    }

    int row = indexes.first().row();
    int id = -1;
    
    // 尝试通过交易管理器获取交易记录，避免从表格模型获取ID的问题
    QList<Transaction> transactions = m_transactionManager->getAllTransactions();
    
    if (row >= 0 && row < transactions.size()) {
        // 直接从交易管理器获取的交易记录中获取ID
        id = transactions[row].id;
    } else {
        // 备用方案：从表格模型获取
        id = ui->transactionTableView->model()->data(ui->transactionTableView->model()->index(row, 0)).toInt();
    }
    
    // 添加验证，确保ID有效
    if (id <= 0) {
        QMessageBox::warning(this, "编辑失败", "无法获取有效的交易记录ID");
        return;
    }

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
        updatedTransaction.reason = info.reason;
        updatedTransaction.reflection = info.reflection;
        // 保留原始交易的position字段值，避免更新时丢失
        updatedTransaction.position = transaction.position;

        m_transactionManager->updateTransaction(id, updatedTransaction);
    }
}

void MainWindow::onDeleteTransaction()
{
    QModelIndexList indexes = ui->transactionTableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) {
        QMessageBox::information(this, "提示", "请先选择要删除的交易记录");
        return;
    }

    int row = indexes.first().row();
    int id = -1;
    QString stockName;
    
    // 尝试通过交易管理器获取交易记录，避免从表格模型获取ID的问题
    QList<Transaction> transactions = m_transactionManager->getAllTransactions();
    
    if (row >= 0 && row < transactions.size()) {
        // 直接从交易管理器获取的交易记录中获取ID和股票名称
        id = transactions[row].id;
        stockName = transactions[row].stockName;
    } else {
        // 备用方案：从表格模型获取
        id = ui->transactionTableView->model()->data(ui->transactionTableView->model()->index(row, 0)).toInt();
        stockName = ui->transactionTableView->model()->data(ui->transactionTableView->model()->index(row, 2)).toString();
    }
    
    // 添加验证，确保ID有效
    if (id <= 0) {
        QMessageBox::warning(this, "删除失败", "无法获取有效的交易记录ID");
        return;
    }

    if (QMessageBox::question(this, "确认", QString("确定要删除'%1' 的交易记录吗?").arg(stockName)) == QMessageBox::Yes) {
        if (m_transactionManager->deleteTransaction(id)) {
            QMessageBox::information(this, "删除成功", QString("交易记录(ID:%1)已成功删除").arg(id));
        } else {
            QMessageBox::warning(this, "删除失败", QString("删除交易记录(ID:%1)时发生错误").arg(id));
        }
    }
}

// void MainWindow::onViewStatistics()
// {
//     StatisticsDialog dialog(this);
//     // 使用toVariant()方法将ManagerStatisticsData转换为QVariant
//     StatisticsManager::ManagerStatisticsData statsData = m_statisticsManager->getStatisticsData();
//     dialog.setStatisticsData(statsData.toVariant());
//     dialog.exec();
// } // 已移除



void MainWindow::onImportTransactions()
{
    // 打开文件对话框选择导入文件
    QString filePath = QFileDialog::getOpenFileName(
        this, "选择导入文件", QDir::homePath(), "CSV文件 (*.csv);;所有文件 (*.*)");

    if (filePath.isEmpty()) {
        return; // 用户取消了操作
    }

    // 实现导入逻辑
    bool success = m_transactionManager->importTransactions(filePath);
    if (success) {
        QMessageBox::information(this, "导入成功", "交易记录已成功导入！");
        // 重新加载交易数据
        loadTransactionData();
    } else {
        QMessageBox::warning(this, "导入失败", "导入交易记录时发生错误！");
    }
}

void MainWindow::onExportTransactions()
{
    // 打开文件对话框选择导出文件
    QString filePath = QFileDialog::getSaveFileName(
        this, "保存导出文件", QDir::homePath() + "/transactions_export_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".csv", 
        "CSV文件 (*.csv);;所有文件 (*.*)");

    if (filePath.isEmpty()) {
        return; // 用户取消了操作
    }

    // 实现导出逻辑
    bool success = m_transactionManager->exportTransactions(filePath);
    if (success) {
        QMessageBox::information(this, "导出成功", "交易记录已成功导出！\n路径: " + filePath);
    } else {
        QMessageBox::warning(this, "导出失败", "导出交易记录时发生错误！");
    }
}

void MainWindow::onExit()
{
    close();
}

void MainWindow::onAbout()
{
    QMessageBox::about(this, "关于", "股票交易记录软件 v1.0.0\n\n基于Qt框架开发的股票交易记录管理工具\n\n版权所有© 2023");
}

void MainWindow::onBackupNow()
{
    // 打开文件对话框让用户选择备份路径和文件名
    QString backupPath = QFileDialog::getSaveFileName(
        this, "保存备份文件", QDir::homePath() + "/backup_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".db", 
        "备份文件 (*.db *.bak);;所有文件 (*.*)");

    if (backupPath.isEmpty()) {
        return; // 用户取消了操作
    }

    // 创建数据库备份
    bool success = m_backupManager->createBackup(backupPath);
    if (success) {
        QMessageBox::information(this, "备份成功", "数据库备份已成功创建！\n路径: " + backupPath);
    } else {
        QMessageBox::warning(this, "备份失败", "创建数据库备份时发生错误！");
    }
}

void MainWindow::onRestoreData()
{
    // 打开文件对话框选择备份文件
    QString backupPath = QFileDialog::getOpenFileName(
        this, "选择备份文件", QDir::homePath(), "备份文件 (*.db *.bak);;所有文件 (*.*)");

    if (backupPath.isEmpty()) {
        return; // 用户取消了操作
    }

    // 确认是否恢复
    if (QMessageBox::question(this, "确认恢复", "确定要恢复数据吗？这将覆盖当前所有数据！") == QMessageBox::Yes) {
        bool success = m_backupManager->restoreBackup(backupPath);
        if (success) {
            QMessageBox::information(this, "恢复成功", "数据已成功恢复！");
            // 重新加载数据
            loadData();
        } else {
            QMessageBox::warning(this, "恢复失败", "恢复数据时发生错误！");
        }
    }
}

void MainWindow::onStockDataUpdated()
{
    // 重新加载股票数据
    loadStockData();
    // 重新初始化股票下拉框，确保新增股票能够显示
    initStockComboBox();

    m_statusLabel->setText("股票数据已更新");

    // 5秒后恢复状态栏
    QTimer::singleShot(5000, this, [this]() {
        m_statusLabel->setText("就绪");
    });
}

void MainWindow::onTransactionDataUpdated()
{
    // 重新加载交易数据
    loadTransactionData();

    // 更新统计图表
    // updateStatisticsChart(); // 已移除的方法

    // 交易数据更新后，也需要更新股票持仓信息
    onStockDataUpdated();

    m_statusLabel->setText("交易数据已更新");

    // 5秒后恢复状态栏
    QTimer::singleShot(5000, this, [this]() {
        m_statusLabel->setText("就绪");
    });
}

void MainWindow::updateDateTime()
{
    QDateTime currentDateTime = QDateTime::currentDateTime();
    // 手动拼接年月日时分秒，不使用toString
    QString formattedDateTime = QString("%1-%2-%3 %4:%5:%6")
        .arg(currentDateTime.date().year(), 4, 10, QLatin1Char('0'))
        .arg(currentDateTime.date().month(), 2, 10, QLatin1Char('0'))
        .arg(currentDateTime.date().day(), 2, 10, QLatin1Char('0'))
        .arg(currentDateTime.time().hour(), 2, 10, QLatin1Char('0'))
        .arg(currentDateTime.time().minute(), 2, 10, QLatin1Char('0'))
        .arg(currentDateTime.time().second(), 2, 10, QLatin1Char('0'));
    m_dateTimeLabel->setText(formattedDateTime);
}

void MainWindow::onTransactionTableDoubleClicked(const QModelIndex &index)
{
    if (index.isValid()) {
        // 获取双击行的行索引
        int row = index.row();
        
        // 直接从交易管理器获取所有交易记录，然后根据行索引获取交易ID
        QList<Transaction> transactions = m_transactionManager->getAllTransactions();
        if (row >= 0 && row < transactions.size()) {
            int id = transactions[row].id;

            // 调用编辑交易记录方法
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
                updatedTransaction.reason = info.reason;
                updatedTransaction.reflection = info.reflection;

                m_transactionManager->updateTransaction(id, updatedTransaction);
            }
        }
    }
}

