#include "../include/statisticsdialog.h"
#include "ui_statisticsdialog.h"
#include "../include/databasemanager.h"
#include "../include/statisticsmanager.h"
#include <QDebug>
#include <QtCharts/QChart>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QValueAxis>
#include <QtCharts/QChartView>
#include <QStandardItemModel>
#include <QHeaderView>

StatisticsDialog::StatisticsDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::StatisticsDialog)
{
    ui->setupUi(this);
}

StatisticsDialog::~StatisticsDialog()
{
    delete ui;
}

void StatisticsDialog::setStatisticsData(const QVariant &data)
{
    // 将QVariant转换回ManagerStatisticsData
    StatisticsManager::ManagerStatisticsData statsData = StatisticsManager::ManagerStatisticsData::fromVariant(data);

    // 1. 更新交易统计图表
    QChart *chart = new QChart();
    chart->setTitle("股票盈亏统计");

    QBarSeries *series = new QBarSeries();
    QBarSet *set = new QBarSet("盈亏金额");

    QStringList categories;
    double maxProfit = 0;
    double minProfit = 0;

    // 添加数据到柱状图
    for (const auto &pair : statsData.stockProfit) {
        categories.append(pair.first);
        *set << pair.second;
        maxProfit = qMax(maxProfit, pair.second);
        minProfit = qMin(minProfit, pair.second);
    }

    series->append(set);
    chart->addSeries(series);

    // 设置X轴
    QBarCategoryAxis *axisX = new QBarCategoryAxis();
    axisX->append(categories);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    // 设置Y轴
    QValueAxis *axisY = new QValueAxis();
    // 设置Y轴范围，确保能显示所有数据
    double range = qMax(qAbs(maxProfit), qAbs(minProfit)) * 1.2;
    axisY->setRange(-range, range);
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    // 设置图表视图
    ui->chartView->setChart(chart);
    ui->chartView->setRenderHint(QPainter::Antialiasing);

    // 2. 更新股票分析表格
    QStandardItemModel *model = new QStandardItemModel();
    model->setHorizontalHeaderLabels({"股票代码", "盈亏金额"});

    for (const auto &pair : statsData.stockProfit) {
        QList<QStandardItem *> items;
        items.append(new QStandardItem(pair.first));
        items.append(new QStandardItem(QString::number(pair.second, 'f', 2)));
        model->appendRow(items);
    }

    ui->stockTableView->setModel(model);
    ui->stockTableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    // 3. 打印调试信息
    qDebug() << "总盈亏: " << statsData.totalProfit;
    qDebug() << "平均每笔交易盈亏: " << statsData.averageProfitPerTrade;
    qDebug() << "总交易次数: " << statsData.totalTrades;
    qDebug() << "胜率: " << statsData.winRate << "%";
}