/*
    Copyright 2026 ravensclawx (melonDS-wup)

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

class QCheckBox;
class QComboBox;
class QLabel;
class QTimer;
class EmuInstance;

// Config > GamePad settings: the Wii U GamePad (WupPad.h): the sound and the microphone on it, the screens it
// shows, and whether one is connected now
class WupPadSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    static WupPadSettingsDialog* openDlg(QWidget* parent, EmuInstance* inst);

private:
    WupPadSettingsDialog(QWidget* parent, EmuInstance* inst);
    void showState();
    void accept() override;

    static WupPadSettingsDialog* current;
    EmuInstance* emuInstance;
    QLabel* state;
    QCheckBox* sound;
    QCheckBox* mic;
    QComboBox* layout;
    QTimer* poll;
};

#endif // WUPPADSETTINGSDIALOG_H
