#include "WueDialog.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "utils/MsgBox.h"

// ─── Windows User Experience Dialog ──────────────────────────────────
int showWueDialog(QWidget *parent, bool isWindows11, quint64 build, bool isWtg,
                          WueResult &result) {
    Q_UNUSED(isWtg);
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Windows User Experience"));
    dlg.setMinimumWidth(480);

    auto *layout = new QVBoxLayout(&dlg);
    auto *label = new QLabel(QObject::tr(
        "Customize Windows installation options.\n"
        "Hover over each option for details."));
    label->setWordWrap(true);
    layout->addWidget(label);

    struct Option {
        QString text;
        QString tooltip;
        bool *enabled;
    };
    QList<Option> opts;

    if (isWindows11) {
        opts << Option{
            QObject::tr("Bypass Secure Boot / TPM / 4GB+ RAM check"),
            QObject::tr("Disables compatibility checks during Windows 11 installation"),
            &result.bypassTpm
        };
        opts << Option{
            QObject::tr("Disable BitLocker automatic encryption"),
            QObject::tr("Prevents automatic device encryption"),
            &result.disableBitlocker
        };
    }
    if (build >= 22500) {
        opts << Option{
            QObject::tr("Disable online account requirement (BypassNRO)"),
            QObject::tr("Allows local account creation instead of Microsoft account"),
            &result.bypassNro
        };
    }
    opts << Option{
        QObject::tr("Create local user account"),
        QObject::tr("Creates a local user account during installation"),
        &result.setUser
    };
    opts << Option{
        QObject::tr("Disable data collection (privacy)"),
        QObject::tr("Sets privacy settings to minimum"),
        &result.noDataCollection
    };

    QList<QCheckBox *> checkboxes;
    QCheckBox *setUserCheckbox = nullptr;
    for (const auto &o : opts) {
        auto *cb = new QCheckBox(o.text);
        cb->setToolTip(o.tooltip);
        layout->addWidget(cb);
        checkboxes.append(cb);
        QObject::connect(cb, &QCheckBox::toggled, [o](bool checked) { *o.enabled = checked; });
        if (o.enabled == &result.setUser)
            setUserCheckbox = cb;
    }

    // Username field is always created but only usable when the local
    // account option is checked (the option list above is built before the
    // dialog runs, so a field gated on result.setUser would never appear).
    auto *userLayout = new QHBoxLayout;
    auto *userLabel = new QLabel(QObject::tr("Username:"));
    auto *userEdit = new QLineEdit;
    userEdit->setPlaceholderText(QObject::tr("Username"));
    userEdit->setEnabled(false);
    userLayout->addWidget(userLabel);
    userLayout->addWidget(userEdit);
    layout->addLayout(userLayout);
    QObject::connect(userEdit, &QLineEdit::textChanged, [&](const QString &t) { result.username = t; });
    if (setUserCheckbox) {
        QObject::connect(setUserCheckbox, &QCheckBox::toggled, userEdit, &QLineEdit::setEnabled);
    }

    layout->addStretch();
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    int ret = dlg.exec();

    // Validate: a local account requires a non-empty username.
    if (ret == QDialog::Accepted && result.setUser && result.username.trimmed().isEmpty()) {
        MsgBox::warning(&dlg, QObject::tr("Missing username"),
            QObject::tr("Please enter a username for the local user account."));
        return QDialog::Rejected;
    }

    return ret;
}
