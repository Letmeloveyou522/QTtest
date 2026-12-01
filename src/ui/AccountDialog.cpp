#include "AccountDialog.h"
#include "core/BankService.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QVBoxLayout>

AccountDialog::AccountDialog(Mode mode, QWidget *parent)
    : QDialog(parent)
    , m_mode(mode)
{
    setWindowTitle(mode == Mode::Create ? tr("새 계좌 개설") : tr("고객 정보 수정"));
    setMinimumWidth(360);

    auto *form = new QFormLayout;

    m_name = new QLineEdit(this);
    m_name->setPlaceholderText(tr("홍길동"));
    m_name->setMaxLength(20);
    form->addRow(tr("예금주"), m_name);

    m_phone = new QLineEdit(this);
    m_phone->setPlaceholderText(tr("010-1234-5678"));
    m_phone->setMaxLength(13);
    m_phone->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-9-]{0,13}")), m_phone));
    form->addRow(tr("연락처"), m_phone);

    if (mode == Mode::Create) {
        auto *pinValidator = new QRegularExpressionValidator(
            QRegularExpression(QStringLiteral("\\d{0,4}")), this);

        m_pin = new QLineEdit(this);
        m_pin->setEchoMode(QLineEdit::Password);
        m_pin->setMaxLength(4);
        m_pin->setValidator(pinValidator);
        m_pin->setPlaceholderText(tr("숫자 4자리"));
        form->addRow(tr("PIN"), m_pin);

        m_pinConfirm = new QLineEdit(this);
        m_pinConfirm->setEchoMode(QLineEdit::Password);
        m_pinConfirm->setMaxLength(4);
        m_pinConfirm->setValidator(pinValidator);
        form->addRow(tr("PIN 확인"), m_pinConfirm);

        m_initialDeposit = new QSpinBox(this);
        m_initialDeposit->setRange(0, static_cast<int>(BankService::kMaxAmountPerTx));
        m_initialDeposit->setSingleStep(10000);
        m_initialDeposit->setSuffix(tr(" 원"));
        m_initialDeposit->setGroupSeparatorShown(true);
        form->addRow(tr("첫 입금액"), m_initialDeposit);
    }

    m_error = new QLabel(this);
    m_error->setStyleSheet(QStringLiteral("color: #d64545;"));
    m_error->setWordWrap(true);
    m_error->hide();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &AccountDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &AccountDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_error);
    layout->addWidget(buttons);
}

void AccountDialog::setCustomer(const QString &name, const QString &phone)
{
    m_name->setText(name);
    m_phone->setText(phone);
}

QString AccountDialog::name() const { return m_name->text().trimmed(); }
QString AccountDialog::phone() const { return BankService::normalizePhone(m_phone->text()); }
QString AccountDialog::pin() const { return m_pin ? m_pin->text() : QString(); }
qint64 AccountDialog::initialDeposit() const { return m_initialDeposit ? m_initialDeposit->value() : 0; }

void AccountDialog::accept()
{
    QString err = BankService::validateName(name());
    if (err.isEmpty())
        err = BankService::validatePhone(phone());
    if (err.isEmpty() && m_mode == Mode::Create) {
        err = BankService::validatePin(pin());
        if (err.isEmpty() && pin() != m_pinConfirm->text())
            err = tr("PIN 확인이 일치하지 않습니다.");
    }

    if (!err.isEmpty()) {
        m_error->setText(err);
        m_error->show();
        return;  // 창을 닫지 않고 그대로 둔다
    }
    QDialog::accept();
}
