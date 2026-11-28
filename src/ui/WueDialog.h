#pragma once

#include <QString>

class QWidget;

// Options collected by the "Windows User Experience" dialog.
struct WueResult {
    bool bypassTpm = false;
    bool bypassNro = false;
    bool setUser = false;
    bool noDataCollection = false;
    bool disableBitlocker = false;
    QString username;
};

// Shows the Windows User Experience customisation dialog and fills
// `result` with the checked options.
// Returns QDialog::Accepted / QDialog::Rejected.
int showWueDialog(QWidget *parent, bool isWindows11, quint64 build, bool isWtg,
                  WueResult &result);
