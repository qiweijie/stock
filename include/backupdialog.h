#ifndef BACKUPDIALOG_H
#define BACKUPDIALOG_H

#include <QDialog>
#include <QString>

namespace Ui {
class BackupDialog;
}

class BackupDialog : public QDialog
{
    Q_OBJECT

public:
    enum Mode {
        Backup,
        Restore
    };

    explicit BackupDialog(QWidget *parent = nullptr);
    ~BackupDialog();

    void setBackupMode(Mode mode);
    QString getBackupPath() const;

private slots:
    void onBrowseButtonClicked();
    void onButtonBox_accepted();
    void onButtonBox_rejected();

private:
    Ui::BackupDialog *ui;
    Mode m_mode;
    QString m_backupPath;
};

#endif // BACKUPDIALOG_H