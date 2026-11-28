#include "PreferencesDialog.h"
#include "utils/Settings.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QStyleFactory>
#include <QVBoxLayout>

PreferencesDialog::PreferencesDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Preferences"));
    setModal(true);

    auto *layout = new QVBoxLayout(this);

    auto *group = new QGroupBox(tr("Preferences"), this);
    auto *groupLayout = new QVBoxLayout(group);

    m_useSystemStyleCheck = new QCheckBox(tr("Use system style"), group);
    groupLayout->addWidget(m_useSystemStyleCheck);

    groupLayout->addWidget(new QLabel(tr("Interface theme:"), group));

    m_styleCombo = new QComboBox(group);
    // Fusion is the default: it is predictable and avoids the platform
    // theme quirks, so it is listed first.
    m_styleCombo->addItem(QStringLiteral("Fusion"), QStringLiteral("fusion"));
    const QStringList styles = QStyleFactory::keys();
    for (const QString &name : styles) {
        if (name.compare(QStringLiteral("Fusion"), Qt::CaseInsensitive) == 0)
            continue; // already added first
        // Qt style names come back case-insensitively unique (e.g.
        // "Windows"); normalize to lowercase for the stored preference.
        m_styleCombo->addItem(name, name.toLower());
    }
    groupLayout->addWidget(m_styleCombo);

    layout->addWidget(group);

    auto *closeBtn = new QPushButton(tr("Close"));
    layout->addWidget(closeBtn, 0, Qt::AlignRight);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    // Restore the saved state before wiring the signals so the initial
    // values don't trigger a spurious style change.
    const QString saved = Settings::instance().style();
    const bool useSystem = Settings::instance().useSystemStyle();
    m_useSystemStyleCheck->blockSignals(true);
    m_styleCombo->blockSignals(true);
    m_useSystemStyleCheck->setChecked(useSystem);
    int idx = m_styleCombo->findData(saved);
    m_styleCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    m_styleCombo->setEnabled(!useSystem);
    m_useSystemStyleCheck->blockSignals(false);
    m_styleCombo->blockSignals(false);

    // Immediate apply: changing any option takes effect at once.
    connect(m_useSystemStyleCheck, &QCheckBox::toggled,
            this, &PreferencesDialog::applyStyle);
    connect(m_styleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PreferencesDialog::applyStyle);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
}

void PreferencesDialog::applyStyle() {
    const bool useSystem = m_useSystemStyleCheck->isChecked();
    m_styleCombo->setEnabled(!useSystem);
    Settings::instance().setUseSystemStyle(useSystem);

    if (useSystem) {
        // Restore the style the platform theme picked at startup.
        QString systemName = Settings::systemStyleName();
        if (systemName.isEmpty())
            systemName = QStringLiteral("fusion");
        QStyle *style = QStyleFactory::create(systemName);
        if (style)
            QApplication::setStyle(style);
    } else {
        const QString styleName = m_styleCombo->currentData().toString();
        QStyle *style = QStyleFactory::create(styleName);
        if (style)
            QApplication::setStyle(style);
        Settings::instance().setStyle(styleName);
    }
    Settings::instance().sync();
}
