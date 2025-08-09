#ifndef STOCKDIALOG_H
#define STOCKDIALOG_H

#include <QDialog>
#include "databasemanager.h"

namespace Ui {
class StockDialog;
}

class StockDialog : public QDialog
{
    Q_OBJECT

public:
    // 构造函数，mode为true表示编辑模式，false表示添加模式
    explicit StockDialog(bool mode = false, int stockId = -1, QWidget *parent = nullptr);
    ~StockDialog();

    // 设置股票信息（用于编辑模式）
    void setStockInfo(const StockInfo &stock);

    // 获取股票信息（用于添加模式）
    StockInfo getStockInfo() const;

private slots:
    // 确认按钮点击事件
    void on_okButton_clicked();

    // 取消按钮点击事件
    void on_cancelButton_clicked();

private:
    Ui::StockDialog *ui;
    bool m_isEditMode;  // 是否为编辑模式
    int m_stockId;      // 股票ID（编辑模式下有效）

    // 验证输入信息
    bool validateInput() const;
};

#endif // STOCKDIALOG_H