#include "PinDialog.h"
#include "core/BankService.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

namespace {
QLineEdit *makePinEdit(QWidget *parent)
{
    auto *edit = new QLineEdit(parent);
    edit->setEchoMode(QLineEdit::Password);
    edit->setMaxLength(4);
    edit->setPlaceholderText(QObject::tr("숫자 4자리"));
    edit->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\d{0,4}")), edit));
    return edit;
}
} // namespace

PinDialog::PinDialog(Mode mode, const QString &message, QWidget *parent)
    : QDialog(parent)
    , m_mode(mode)
{
    setWindowTitle(mode == Mode::Confirm ? tr("PIN 확인") : tr("PIN 변경"));
    setMinimumWidth(320);

    auto *text = new QLabel(message, this);
    text->setWordWrap(true);

    auto *form = new QFormLayout;
    m_current = makePinEdit(this);
    form->addRow(mode == Mode::Confirm ? tr("PIN") : tr("현재 PIN"), m_current);
    if (mode == Mode::Change) {
        m_new = makePinEdit(this);
        m_confirm = makePinEdit(this);
        form->addRow(tr("새 PIN"), m_new);
        form->addRow(tr("새 PIN 확인"), m_confirm);
    }

    m_error = new QLabel(this);
    m_error->setStyleSheet(QStringLiteral("color: #d64545;"));
    m_error->hide();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &PinDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PinDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(text);
    layout->addLayout(form);
    layout->addWidget(m_error);
    layout->addWidget(buttons);
}

QString PinDialog::currentPin() const { return m_current->text(); }
QString PinDialog::newPin() const { return m_new ? m_new->text() : QString(); }

void PinDialog::accept()
{
    QString err;
    if (currentPin().size() != 4)
        err = tr("PIN 4자리를 입력하세요.");
    else if (m_mode == Mode::Change) {
        err = BankService::validatePin(newPin());
        if (err.isEmpty() && newPin() != m_confirm->text())
            err = tr("새 PIN 확인이 일치하지 않습니다.");
    }
    if (!err.isEmpty()) {
        m_error->setText(err);
        m_error->show();
        return;
    }
    QDialog::accept();
}
