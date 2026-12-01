#pragma once

#include <QDialog>

class QLineEdit;
class QLabel;

// PIN 확인(계좌 해지) / PIN 변경용 작은 다이얼로그
class PinDialog : public QDialog
{
    Q_OBJECT
public:
    enum class Mode { Confirm, Change };

    PinDialog(Mode mode, const QString &message, QWidget *parent = nullptr);

    QString currentPin() const;
    QString newPin() const;

protected:
    void accept() override;

private:
    Mode m_mode;
    QLineEdit *m_current = nullptr;
    QLineEdit *m_new = nullptr;
    QLineEdit *m_confirm = nullptr;
    QLabel *m_error = nullptr;
};
