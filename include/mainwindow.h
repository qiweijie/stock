#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "ui_mainwindow.h"
#include <QTabWidget>
#include <QTableView>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QStatusBar>
#include <QLabel>
#include <QChart>
#include <QChartView>

#include "stockmanager.h"
#include "transactionmanager.h"
#include "databasemanager.h"
#include "backupmanager.h"
// 统计管理器头文件已移除


namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    Ui::MainWindow *ui;

    // 初始化UI组件
    void initUI();
    // 初始化菜单栏
    void initMenuBar();
    // 初始化状态栏
    void initStatusBar();
    // 初始化信号槽连接
    void initConnections();
    // 加载数据
    void loadData();
    // 初始化股票下拉框
    void initStockComboBox();
    // 加载股票数据
    void loadStockData();
    // 加载交易数据
    void loadTransactionData();
    // 搜索交易记录
    void onSearchTransaction();
    // 搜索股票
    void onSearchStock();

    // 核心管理器
    DatabaseManager *m_dbManager;
    StockManager *m_stockManager;
    TransactionManager *m_transactionManager;
    BackupManager *m_backupManager;
    // StatisticsManager *m_statisticsManager; // 已移除

    // UI组件
    QChart *m_chart;
    QChartView *m_chartView;
    QGraphicsSimpleTextItem *m_noDataTextItem; // 临时存储无数据提示文本

    // 状态栏标签
    QLabel *m_statusLabel;
    QLabel *m_dateTimeLabel;

private slots:
    // 菜单相关槽函数
    void onNewStock();
    void onBackupNow();
    void onRestoreData();
    void onEditStock();
    void onDeleteStock();
    void onNewTransaction();
    void onEditTransaction();
    void onDeleteTransaction();
    void onImportTransactions();
    void onExportTransactions();
    // void onViewStatistics(); // 已移除
    void onExit();
    void onAbout();

    // 数据更新槽函数
    void onStockDataUpdated();
    void onTransactionDataUpdated();

    // 状态栏更新槽函数
    void updateDateTime();

    // 交易记录表格双击事件处理
    void onTransactionTableDoubleClicked(const QModelIndex &index);

    // 统计图表更新
    // void updateStatisticsChart(); // 已移除

    // 事件过滤器
    bool eventFilter(QObject *watched, QEvent *event) override;
};

#endif // MAINWINDOW_H