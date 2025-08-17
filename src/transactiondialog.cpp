#include "include/transactiondialog.h"
#include "ui_transactiondialog.h"
#include <QMessageBox>
#include <QDebug>

TransactionDialog::TransactionDialog(bool mode, int transactionId, QWidget *parent)
    : QDialog(parent),
      ui(new Ui::TransactionDialog),
      m_isEditMode(mode),
      m_transactionId(transactionId),
      m_stockManager(nullptr),
      m_transactionManager(nullptr),
      m_currentStockId(-1)
{
    ui->setupUi(this);

    // 连接信号槽
    connect(ui->feeLineEdit, &QLineEdit::textChanged, this, &TransactionDialog::on_feeLineEdit_textChanged);

    // 根据模式设置窗口标题
    if (m_isEditMode) {
        setWindowTitle("编辑交易记录");
    } else {
        setWindowTitle("添加交易记录");
    }

    // 设置交易类型下拉框
    ui->tradeTypeComboBox->addItem("买入");
    ui->tradeTypeComboBox->addItem("卖出");

    // 设置日期时间为当前时间
    ui->dateTimeEdit->setDateTime(QDateTime::currentDateTime());

    // 设置费用默认值
    ui->feeLineEdit->setText("5.00");

    qDebug() << "TransactionDialog构造函数: 模式=" << (m_isEditMode ? "编辑" : "添加") << ", 交易ID=" << m_transactionId;
}

TransactionDialog::~TransactionDialog()
{
    delete ui;
}

void TransactionDialog::setTransactionInfo(const TransactionInfo &transaction)
{
    if (!m_stockManager) {
        qWarning() << "股票管理器未设置";
        return;
    }

    // 保存交易ID
    m_transactionId = transaction.id;

    // 设置股票
    m_currentStockId = transaction.stockId;
    StockInfo stock = m_stockManager->getStockById(m_currentStockId);
    if (stock.id != -1) {
        // 查找股票在下拉框中的索引
        int index = ui->stockComboBox->findText(stock.code + " - " + stock.name);
        if (index != -1) {
            ui->stockComboBox->setCurrentIndex(index);
        }
    }

    // 设置交易类型
    int tradeTypeIndex = ui->tradeTypeComboBox->findText(transaction.tradeType);
    if (tradeTypeIndex != -1) {
        ui->tradeTypeComboBox->setCurrentIndex(tradeTypeIndex);
    }

    // 设置交易日期
    ui->dateTimeEdit->setDateTime(transaction.tradeDate);

    // 设置价格、数量和费用
    ui->priceLineEdit->setText(QString::number(transaction.price, 'f', 2));
    ui->quantityLineEdit->setText(QString::number(transaction.quantity));
    ui->feeLineEdit->setText(QString::number(transaction.fee, 'f', 2));

    // 计算总金额
    calculateTotalAmount();
}

TransactionInfo TransactionDialog::getTransactionInfo() const
{
    TransactionInfo transaction;
    transaction.id = m_transactionId;
    transaction.stockId = m_currentStockId;
    transaction.tradeType = ui->tradeTypeComboBox->currentText();
    transaction.tradeDate = ui->dateTimeEdit->dateTime();
    transaction.price = ui->priceLineEdit->text().toDouble();
    transaction.quantity = ui->quantityLineEdit->text().toInt();
    transaction.fee = ui->feeLineEdit->text().toDouble();
    transaction.totalAmount = transaction.price * transaction.quantity;
    transaction.userId = 1; // 默认为admin用户
    
    // 添加交易理由和交易反思
    if (ui->reasonLineEdit) {
        transaction.reason = ui->reasonLineEdit->text();
    }
    if (ui->reflectionTextEdit) {
        transaction.reflection = ui->reflectionTextEdit->toPlainText();
    }

    return transaction;
}

void TransactionDialog::setStockList(const QVector<StockInfo> &stocks)
{
    ui->stockComboBox->clear();
    m_currentStockId = -1; // 重置当前股票ID

    for (const StockInfo &stock : stocks) {
        ui->stockComboBox->addItem(stock.code + " - " + stock.name, stock.id);
    }

    // 如果列表不为空且非编辑模式，自动选择第一个股票
    if (!stocks.isEmpty() && !m_isEditMode) {
        ui->stockComboBox->setCurrentIndex(0);
        m_currentStockId = ui->stockComboBox->itemData(0).toInt();
        qDebug() << "自动选择股票ID: " << m_currentStockId;

        // 自动填充当前股价
        if (m_stockManager) {
            StockInfo stock = m_stockManager->getStockById(m_currentStockId);
            if (stock.id != -1) {
                ui->priceLineEdit->setText(QString::number(stock.currentPrice, 'f', 2));
                qDebug() << "自动填充股价: " << stock.currentPrice;
                calculateTotalAmount(); // 重新计算总金额
            }
        }
    }
    // 如果是编辑模式但没有选中的股票，尝试选择第一个
    else if (m_isEditMode && !stocks.isEmpty() && m_currentStockId == -1) {
        ui->stockComboBox->setCurrentIndex(0);
        m_currentStockId = ui->stockComboBox->itemData(0).toInt();
    }
}

void TransactionDialog::setStockManager(StockManager *manager)
{
    m_stockManager = manager;
    qDebug() << "设置股票管理器: " << (m_stockManager ? "有效" : "无效");

    // 加载股票列表
    if (m_stockManager) {
        QVector<StockInfo> stocks = m_stockManager->getAllStocks();
        qDebug() << "加载股票数量: " << stocks.size();
        setStockList(stocks);

        // 如果是编辑模式且已有股票ID，选择对应的股票
        if (m_isEditMode && m_currentStockId != -1) {
            qDebug() << "编辑模式，尝试选择股票ID: " << m_currentStockId;
            bool found = false;
            for (int i = 0; i < ui->stockComboBox->count(); ++i) {
                if (ui->stockComboBox->itemData(i).toInt() == m_currentStockId) {
                    ui->stockComboBox->setCurrentIndex(i);
                    found = true;
                    qDebug() << "找到并选择股票ID: " << m_currentStockId;
                    break;
                }
            }
            if (!found) {
                qDebug() << "未找到股票ID: " << m_currentStockId;
            }
        }
    }
}

void TransactionDialog::setTransactionInfo(const Transaction &transaction)
{
    if (!m_stockManager) {
        qWarning() << "股票管理器未设置";
        return;
    }

    // 保存交易ID
    m_transactionId = transaction.id;

    // 设置股票
    m_currentStockId = transaction.stockId;
    StockInfo stock = m_stockManager->getStockById(m_currentStockId);
    if (stock.id != -1) {
        // 查找股票在下拉框中的索引
        int index = ui->stockComboBox->findText(stock.code + " - " + stock.name);
        if (index != -1) {
            ui->stockComboBox->setCurrentIndex(index);
        }
    }

    // 设置交易类型
    int tradeTypeIndex = ui->tradeTypeComboBox->findText(transaction.transactionType);
    if (tradeTypeIndex != -1) {
        ui->tradeTypeComboBox->setCurrentIndex(tradeTypeIndex);
    }

    // 设置交易日期
    ui->dateTimeEdit->setDateTime(transaction.transactionDate);

    // 设置价格、数量和费用
    ui->priceLineEdit->setText(QString::number(transaction.price, 'f', 2));
    ui->quantityLineEdit->setText(QString::number(transaction.quantity));
    ui->feeLineEdit->setText(QString::number(transaction.fee, 'f', 2));

    // 设置交易理由和交易反思
    if (ui->reasonLineEdit) {
        ui->reasonLineEdit->setText(transaction.reason);
    }
    if (ui->reflectionTextEdit) {
        ui->reflectionTextEdit->setPlainText(transaction.reflection);
    }

    // 计算总金额
    calculateTotalAmount();
}

void TransactionDialog::setTransactionManager(TransactionManager *manager)
{
    m_transactionManager = manager;
    qDebug() << "设置交易管理器: " << (m_transactionManager ? "有效" : "无效");
}

bool TransactionDialog::validateInput() const
{
    // 验证股票选择
    qDebug() << "验证输入: 当前股票ID=" << m_currentStockId;
    if (m_currentStockId == -1) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "请选择股票");
        qDebug() << "验证失败: 未选择股票";
        return false;
    }
    qDebug() << "验证成功: 股票已选择";

    // 验证价格
    bool priceOk;
    double price = ui->priceLineEdit->text().toDouble(&priceOk);
    if (!priceOk || price <= 0) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "请输入有效的价格");
        return false;
    }

    // 验证数量
    bool quantityOk;
    int quantity = ui->quantityLineEdit->text().toInt(&quantityOk);
    if (!quantityOk || quantity <= 0) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "请输入有效的数量");
        return false;
    }

    // 验证费用
    bool feeOk;
    double fee = ui->feeLineEdit->text().toDouble(&feeOk);
    if (!feeOk || fee < 0) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "请输入有效的费用");
        return false;
    }

    // 计算交易总金额
    double totalAmount = price * quantity;

    // 验证费用是否合理（不超过交易金额5%）
    if (fee > totalAmount * 0.05) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "费用过高，请检查");
        return false;
    }

    // 验证交易理由字数（30字内）
    if (ui->reasonLineEdit && ui->reasonLineEdit->text().length() > 30) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "交易理由不能超过30个字");
        return false;
    }

    // 验证交易反思字数（50字内）
    if (ui->reflectionTextEdit && ui->reflectionTextEdit->toPlainText().length() > 50) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "交易反思不能超过50个字");
        return false;
    }

    return true;
}

void TransactionDialog::calculateTotalAmount()
{
    bool priceOk, quantityOk, feeOk;
    double price = ui->priceLineEdit->text().toDouble(&priceOk);
    int quantity = ui->quantityLineEdit->text().toInt(&quantityOk);
    double fee = ui->feeLineEdit->text().toDouble(&feeOk);

    if (priceOk && quantityOk && price > 0 && quantity > 0) {
        double totalAmount = price * quantity;
        // 考虑交易费用
        if (feeOk && fee >= 0) {
            QString tradeType = ui->tradeTypeComboBox->currentText();
            if (tradeType == "买入") {
                totalAmount += fee;  // 买入时，费用加入总金额
            } else if (tradeType == "卖出") {
                totalAmount -= fee;  // 卖出时，费用从总金额扣除
            }
        }
        ui->totalAmountValueLabel->setText(QString::number(totalAmount, 'f', 2));
    } else {
        ui->totalAmountValueLabel->setText("0.00");
    }
}

void TransactionDialog::on_okButton_clicked()
{
    if (!validateInput()) {
        return; // 验证失败，不关闭窗口
    }

    // 如果是卖出交易，检查持仓数量（仅在非编辑模式下检查）
    QString tradeType = ui->tradeTypeComboBox->currentText();
    if (tradeType == "卖出" && m_transactionManager && !m_isEditMode) {
        int quantity = ui->quantityLineEdit->text().toInt();
        int stockId = m_currentStockId;

        // 检查卖出数量是否超过持仓数量
        bool canSell = m_transactionManager->checkSellQuantity(stockId, quantity);
        if (!canSell) {
            // 创建模态警告对话框
            QMessageBox::warning(this, "卖出失败", "卖出数量超过持仓数量！\n请减少卖出数量或选择其他股票。");
            return; // 不关闭对话框，允许用户修改卖出数量
        }
    }

    accept(); // 所有验证通过，关闭窗口并返回接受
}

void TransactionDialog::on_cancelButton_clicked()
{
    reject();
}

void TransactionDialog::on_stockComboBox_currentIndexChanged(int index)
{
    if (index >= 0) {
        m_currentStockId = ui->stockComboBox->itemData(index).toInt();
        qDebug() << "股票选择变化，当前ID: " << m_currentStockId;

        // 自动填充当前股价
        if (m_stockManager) {
            StockInfo stock = m_stockManager->getStockById(m_currentStockId);
            if (stock.id != -1) {
                ui->priceLineEdit->setText(QString::number(stock.currentPrice, 'f', 2));
                qDebug() << "自动填充股价: " << stock.currentPrice;
                calculateTotalAmount(); // 重新计算总金额
            }
        }
    } else {
        m_currentStockId = -1;
        qDebug() << "未选择股票";
    }
}

void TransactionDialog::on_tradeTypeComboBox_currentIndexChanged(int index)
{
    Q_UNUSED(index)
    // 交易类型变化时无需特别处理
}

void TransactionDialog::on_priceLineEdit_textChanged(const QString &arg1)
{
    Q_UNUSED(arg1)
    calculateTotalAmount();
}

void TransactionDialog::on_quantityLineEdit_textChanged(const QString &arg1)
{
    Q_UNUSED(arg1)
    calculateTotalAmount();
}

void TransactionDialog::on_feeLineEdit_textChanged(const QString &arg1)
{
    Q_UNUSED(arg1)
    calculateTotalAmount();
}

// End of file

