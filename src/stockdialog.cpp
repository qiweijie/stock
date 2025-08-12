#include "include/stockdialog.h"
#include "ui_stockdialog.h"
#include <QMessageBox>
#include <QDebug>

StockDialog::StockDialog(bool mode, int stockId, QWidget *parent)
    : QDialog(parent),
      ui(new Ui::StockDialog),
      m_isEditMode(mode),
      m_stockId(stockId)
{
    ui->setupUi(this);

    // 手动连接信号槽
    connect(ui->okButton, &QPushButton::clicked, this, &StockDialog::on_okButton_clicked);
    connect(ui->cancelButton, &QPushButton::clicked, this, &StockDialog::on_cancelButton_clicked);

    // 根据模式设置窗口标题
    if (m_isEditMode) {
        setWindowTitle("编辑股票");
    } else {
        setWindowTitle("添加股票");
    }

    // 设置市场类型下拉框    ui->marketComboBox->addItem("上海A股");
    ui->marketComboBox->addItem("深圳A股");
    ui->marketComboBox->addItem("创业板");
    ui->marketComboBox->addItem("科创板");
    ui->marketComboBox->addItem("港股");
    ui->marketComboBox->addItem("美股");
}

StockDialog::~StockDialog()
{
    delete ui;
}

void StockDialog::setStockInfo(const StockInfo &stock)
{
    // 填充表单
    ui->codeLineEdit->setText(stock.code);
    ui->nameLineEdit->setText(stock.name);
    ui->industryLineEdit->setText(stock.industry);
    ui->conceptLineEdit->setText(stock.concept);

    // 设置市场类型
    int marketIndex = ui->marketComboBox->findText(stock.market);
    if (marketIndex != -1) {
        ui->marketComboBox->setCurrentIndex(marketIndex);
    }

    // 设置股价
    ui->priceLineEdit->setText(QString::number(stock.currentPrice));

    // 在编辑模式下，股票代码不可编辑
    if (m_isEditMode) {
        ui->codeLineEdit->setReadOnly(true);
    }
}

StockInfo StockDialog::getStockInfo() const
{
    StockInfo stock;
    stock.id = m_stockId;
    stock.code = ui->codeLineEdit->text().trimmed();
    stock.name = ui->nameLineEdit->text().trimmed();
    stock.industry = ui->industryLineEdit->text().trimmed();
    stock.concept = ui->conceptLineEdit->text().trimmed();
    stock.market = ui->marketComboBox->currentText();
    stock.currentPrice = ui->priceLineEdit->text().toDouble();

    return stock;
}

bool StockDialog::validateInput() const
{
    // 验证股票代码
    QString code = ui->codeLineEdit->text().trimmed();
    if (code.isEmpty()) {
        QMessageBox::warning(const_cast<StockDialog*>(this), "输入错误", "股票代码不能为空");
        return false;
    }

    // 验证股票名称
    QString name = ui->nameLineEdit->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(const_cast<StockDialog*>(this), "输入错误", "股票名称不能为空");
        return false;
    }

    // 验证股价
    QString priceText = ui->priceLineEdit->text().trimmed();
    if (priceText.isEmpty()) {
        QMessageBox::warning(const_cast<StockDialog*>(this), "输入错误", "股价不能为空");
        return false;
    }

    bool ok;
    double price = priceText.toDouble(&ok);
    if (!ok || price <= 0) {
        QMessageBox::warning(const_cast<StockDialog*>(this), "输入错误", "请输入有效的股价");
        return false;
    }

    return true;
}

void StockDialog::on_okButton_clicked()
{
    if (validateInput()) {
        accept();
    }
}

void StockDialog::on_cancelButton_clicked()
{
    reject();
}

