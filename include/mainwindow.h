#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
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
#include "statisticsmanager.h"
#include "backupmanager.h"
#include "usermanager.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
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

    // 核心管理器
    DatabaseManager *m_dbManager;
    StockManager *m_stockManager;
    TransactionManager *m_transactionManager;
    StatisticsManager *m_statisticsManager;
    BackupManager *m_backupManager;
    UserManager *m_userManager;

    // UI组件
    QTabWidget *m_tabWidget;
    QTableView *m_stockTableView;
    QTableView *m_transactionTableView;
    QWidget *m_statisticsWidget;
    QWidget *m_backupWidget;
    QWidget *m_userWidget;
    QChart *m_chart;
    QChartView *m_chartView;
    QGraphicsTextItem *m_noDataTextItem; // 临时存储无数据提示文本

    // 状态栏标签
    QLabel *m_statusLabel;
    QLabel *m_dateTimeLabel;

private slots:
    // 菜单相关槽函数
    void onNewStock();
    void onEditStock();
    void onDeleteStock();
    void onNewTransaction();
    void onEditTransaction();
    void onDeleteTransaction();
    void onViewStatistics();
    void onBackupData();
    void onRestoreData();
    void onUserSettings();
    void onExit();
    void onAbout();

    // 数据更新槽函数
    void onStockDataUpdated();
    void onTransactionDataUpdated();

    // 状态栏更新槽函数
    void updateDateTime();

    // 统计图表更新
    void updateStatisticsChart();

    // 事件过滤器
    bool eventFilter(QObject *watched, QEvent *event) override;
};

#endif // MAINWINDOW_H