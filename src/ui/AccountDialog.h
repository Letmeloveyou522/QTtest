#pragma once

#include <QDialog>

class QLineEdit;
class QSpinBox;
class QLabel;

// 계좌 개설 / 고객 정보 수정 겸용 다이얼로그
class AccountDialog : public QDialog
{
    Q_OBJECT
public:
    enum class Mode { Create, Edit };

    explicit AccountDialog(Mode mode, QWidget *parent = nullptr);

    void setCustomer(const QString &name, const QString &phone);

    QString name() const;
    QString phone() const;
    QString pin() const;
    qint64 initialDeposit() const;

protected:
    void accept() override;  // 확인 버튼을 누르면 먼저 입력값 검증

private:
    Mode m_mode;
    QLineEdit *m_name = nullptr;
    QLineEdit *m_phone = nullptr;
    QLineEdit *m_pin = nullptr;
    QLineEdit *m_pinConfirm = nullptr;
    QSpinBox *m_initialDeposit = nullptr;
    QLabel *m_error = nullptr;
};
