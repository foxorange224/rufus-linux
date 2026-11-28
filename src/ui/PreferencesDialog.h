#ifndef PREFERENCESDIALOG_H
#define PREFERENCESDIALOG_H

#include <QDialog>

class QCheckBox;
class QComboBox;

// Preferences window: Qt style (theme) selection. Changes apply immediately;
// there is no Apply/Cancel, only a Close button. The "Use system style"
// checkbox follows the desktop style and disables the theme selector.
class PreferencesDialog : public QDialog {
    Q_OBJECT
public:
    explicit PreferencesDialog(QWidget *parent = nullptr);

private slots:
    void applyStyle();

private:
    QCheckBox *m_useSystemStyleCheck = nullptr;
    QComboBox *m_styleCombo = nullptr;
};

#endif // PREFERENCESDIALOG_H