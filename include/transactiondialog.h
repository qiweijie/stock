#ifndef TRANSACTIONDIALOG_H
#define TRANSACTIONDIALOG_H

#include <QDialog>
#include <QDateTime>
#include "databasemanager.h"
#include "stockmanager.h"
#include "transactionmanager.h"

namespace Ui {
class TransactionDialog;
}

class TransactionDialog : public QDialog
{
    Q_OBJECT

public:
    // 构造函数，mode为true表示编辑模式，false表示添加模式
    explicit TransactionDialog(bool mode = false, int transactionId = -1, QWidget *parent = nullptr);
    ~TransactionDialog();

    // 设置交易记录信息（用于编辑模式）- TransactionInfo版本
    void setTransactionInfo(const TransactionInfo &transaction);

    // 设置交易记录信息（用于编辑模式）- Transaction版本
    void setTransactionInfo(const Transaction &transaction);

    // 获取交易记录信息（用于添加模式）
    TransactionInfo getTransactionInfo() const;

    // 设置股票管理器
    void setStockManager(StockManager *manager);

    // 设置交易管理器
    void setTransactionManager(TransactionManager *manager);

    // 设置股票列表
    void setStockList(const QVector<StockInfo> &stocks);

private slots:
    // 确认按钮点击事件
    void on_okButton_clicked();

    // 取消按钮点击事件
    void on_cancelButton_clicked();

    // 股票选择变化事件
    void on_stockComboBox_currentIndexChanged(int index);

    // 交易类型变化事件
    void on_tradeTypeComboBox_currentIndexChanged(int index);

    // 价格或数量变化事件
    void on_priceLineEdit_textChanged(const QString &arg1);
    void on_quantityLineEdit_textChanged(const QString &arg1);
    void on_feeLineEdit_textChanged(const QString &arg1);

private:
    Ui::TransactionDialog *ui;
    bool m_isEditMode;           // 是否为编辑模式
    int m_transactionId;         // 交易记录ID（编辑模式下有效）
    StockManager *m_stockManager; // 股票管理器
    TransactionManager *m_transactionManager; // 交易管理器
    int m_currentStockId;        // 当前选择的股票ID

    // 验证输入信息
    bool validateInput() const;

    // 计算总金额
    void calculateTotalAmount();
};

#endif // TRANSACTIONDIALOG_H