/*
    Copyright 2026 ravensclawx (wup-melonds)

    This file is part of melonDS.

    melonDS is free software: you can redistribute it and/or modify it under
    the terms of the GNU General Public License as published by the Free
    Software Foundation, either version 3 of the License, or (at your option)
    any later version.

    melonDS is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
    FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with melonDS. If not, see http://www.gnu.org/licenses/.
*/

#ifndef WUPPADSETTINGSDIALOG_H
#define WUPPADSETTINGSDIALOG_H

#include <QDialog>

namespace Ui { class WupPadSettingsDialog; }
class WupPadSettingsDialog;

class EmuInstance;
class QTimer;

// Config > GamePad settings: the Wii U GamePad (WupPad.h): what its screen shows, and the sound and the
// microphone on it
class WupPadSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit WupPadSettingsDialog(QWidget* parent, EmuInstance* inst);
    ~WupPadSettingsDialog();

    static WupPadSettingsDialog* currentDlg;
    static WupPadSettingsDialog* openDlg(QWidget* parent, EmuInstance* inst)
    {
        if (currentDlg)
        {
            currentDlg->activateWindow();
            return currentDlg;
        }

        currentDlg = new WupPadSettingsDialog(parent, inst);
        currentDlg->open();
        return currentDlg;
    }
    static void closeDlg()
    {
        currentDlg = nullptr;
    }

private slots:
    void done(int r);
    void on_cbIntegerScaling_toggled(bool on);

private:
    void showStatus();

    Ui::WupPadSettingsDialog* ui;
    EmuInstance* emuInstance;
    QTimer* poll;
};

#endif // WUPPADSETTINGSDIALOG_H
