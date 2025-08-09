#include "../include/statisticsdialog.h"
#include "ui_statisticsdialog.h"
#include "../include/databasemanager.h"
#include <QDebug>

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
    // 将QVariant转换回StatisticsData
    StatisticsData statsData = StatisticsData::fromVariant(data);

    // 简化实现，使用现有UI元素
    qDebug() << "总盈亏: " << statsData.totalProfit;
    qDebug() << "平均每笔交易盈亏: " << statsData.averageProfitPerTrade;
    qDebug() << "总交易次数: " << statsData.totalTrades;
    qDebug() << "胜率: " << statsData.winRate << "%";

    // 打印各股票盈亏
    qDebug() << "各股票盈亏:";
    for (const auto &pair : statsData.stockProfit) {
        qDebug() << pair.first << ": " << pair.second;
    }

    // 实际项目中，应该根据UI设计使用正确的UI元素
    // 这里只是一个临时实现，避免编译错误
}