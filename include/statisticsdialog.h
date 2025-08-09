#ifndef STATISTICSDIALOG_H
#define STATISTICSDIALOG_H

#include <QDialog>
#include "databasemanager.h"

namespace Ui {
class StatisticsDialog;
}

class StatisticsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit StatisticsDialog(QWidget *parent = nullptr);
    ~StatisticsDialog();

    // 接受QVariant类型参数
void setStatisticsData(const QVariant &data);

private:
    Ui::StatisticsDialog *ui;
};

#endif // STATISTICSDIALOG_H