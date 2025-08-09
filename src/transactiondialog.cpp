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
      m_currentStockId(-1)
{
    ui->setupUi(this);

    // 根据模式设置窗口标题
    if (m_isEditMode) {
        setWindowTitle("编辑交易记录");
    } else {
        setWindowTitle("添加交易记录");
    }

    // 设置交易类型下拉�?    ui->tradeTypeComboBox->addItem("买入");
    ui->tradeTypeComboBox->addItem("卖出");

    // 设置日期时间为当前时�?    ui->dateTimeEdit->setDateTime(QDateTime::currentDateTime());

    // 设置费用默认�?    ui->feeLineEdit->setText("0.00");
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

    // 计算总金�?    calculateTotalAmount();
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

    return transaction;
}

void TransactionDialog::setStockList(const QVector<StockInfo> &stocks)
{
    ui->stockComboBox->clear();
    for (const StockInfo &stock : stocks) {
        ui->stockComboBox->addItem(stock.code + " - " + stock.name, stock.id);
    }
}

void TransactionDialog::setStockManager(StockManager *manager)
{
    m_stockManager = manager;

    // 加载股票列表
    if (m_stockManager) {
        QVector<StockInfo> stocks = m_stockManager->getAllStocks();
        setStockList(stocks);

        // 如果是编辑模式且已有股票ID，选择对应的股票
        if (m_isEditMode && m_currentStockId != -1) {
            for (int i = 0; i < ui->stockComboBox->count(); ++i) {
                if (ui->stockComboBox->itemData(i).toInt() == m_currentStockId) {
                    ui->stockComboBox->setCurrentIndex(i);
                    break;
                }
            }
        }
    }
}

bool TransactionDialog::validateInput() const
{
    // 验证股票选择
    if (m_currentStockId == -1) {
        QMessageBox::warning(const_cast<TransactionDialog*>(this), "输入错误", "请选择股票");
        return false;
    }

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

    return true;
}

void TransactionDialog::calculateTotalAmount()
{
    bool priceOk, quantityOk;
    double price = ui->priceLineEdit->text().toDouble(&priceOk);
    int quantity = ui->quantityLineEdit->text().toInt(&quantityOk);

    if (priceOk && quantityOk && price > 0 && quantity > 0) {
        double totalAmount = price * quantity;
        ui->totalAmountLabel->setText(QString::number(totalAmount, 'f', 2));
    } else {
        ui->totalAmountLabel->setText("0.00");
    }
}

void TransactionDialog::on_okButton_clicked()
{
    if (validateInput()) {
        accept();
    }
}

void TransactionDialog::on_cancelButton_clicked()
{
    reject();
}

void TransactionDialog::on_stockComboBox_currentIndexChanged(int index)
{
    if (index >= 0 && m_stockManager) {
        m_currentStockId = ui->stockComboBox->itemData(index).toInt();
    } else {
        m_currentStockId = -1;
    }
}

void TransactionDialog::on_tradeTypeComboBox_currentIndexChanged(const QString &arg1)
{
    Q_UNUSED(arg1)
    // 交易类型变化时无需特别处理
}

void TransactionDialog::on_priceLineEdit_textChanged(const QString &arg1)
{
    Q_UNUSED(arg1)
    calculateTotalAmount();
}

// End of file}

void TransactionDialog::on_quantityLineEdit_textChanged(const QString &arg1)
{
    Q_UNUSED(arg1)
    calculateTotalAmount();
}

