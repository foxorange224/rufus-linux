#include "IsoHybridDialog.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

// ─── ISOHybrid Selection Dialog ──────────────────────────────────────
// Returns: 0 = ISO image mode, 1 = DD image mode, -1 = cancelled.
int showIsoHybridDialog(QWidget *parent) {
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("ISO image mode detected"));
    dlg.setMinimumWidth(500);

    auto *layout = new QVBoxLayout(&dlg);
    auto *label = new QLabel(QObject::tr(
        "The image you have selected is an ISOHybrid, which means it can be "
        "written in either ISO image mode (recommended) or DD image mode.\n\n"
        "Rufus recommends using ISO image mode so that you have full access "
        "to the drive in Windows after formatting.\n\n"
        "If you experience problems with ISO mode, you can try rewriting the "
        "image in DD image mode.\n\n"
        "Please select the mode you would like to use to write this image:"));
    label->setWordWrap(true);
    layout->addWidget(label);

    auto *isoRadio = new QRadioButton(
        QObject::tr("Write in ISO image mode (recommended if using Windows)"));
    auto *ddRadio = new QRadioButton(QObject::tr("Write in DD image mode"));
    isoRadio->setChecked(true);
    layout->addWidget(isoRadio);
    layout->addWidget(ddRadio);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    if (dlg.exec() == QDialog::Rejected)
        return -1;
    return ddRadio->isChecked() ? 1 : 0;
}
