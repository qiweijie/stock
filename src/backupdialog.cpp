#include "../include/backupdialog.h"
#include "ui_backupdialog.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>

BackupDialog::BackupDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::BackupDialog),
    m_mode(Backup),
    m_backupPath("")
{
    ui->setupUi(this);
    connect(ui->browseButton, &QPushButton::clicked, this, &BackupDialog::onBrowseButtonClicked);
}

BackupDialog::~BackupDialog()
{
    delete ui;
}

void BackupDialog::setBackupMode(Mode mode)
{
    m_mode = mode;
    if (mode == Backup) {
        setWindowTitle("数据备份");
        ui->buttonBox->setStandardButtons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    } else {
        setWindowTitle("数据恢复");
        ui->buttonBox->setStandardButtons(QDialogButtonBox::Open | QDialogButtonBox::Cancel);
    }
}

QString BackupDialog::getBackupPath() const
{
    return m_backupPath;
}

void BackupDialog::onBrowseButtonClicked()
{
    QString defaultPath = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".db";
    if (m_mode == Backup) {
        m_backupPath = QFileDialog::getSaveFileName(this, "选择备份文件", defaultPath, "数据库文件 (*.db)");
    } else {
        m_backupPath = QFileDialog::getOpenFileName(this, "选择备份文件", "/", "数据库文件 (*.db)");
    }

    if (!m_backupPath.isEmpty()) {
        ui->pathLineEdit->setText(m_backupPath);
    }
}