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

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>

#include "WupPadSettingsDialog.h"
#include "EmuInstance.h"
#include "Config.h"

WupPadSettingsDialog* WupPadSettingsDialog::current = nullptr;

WupPadSettingsDialog* WupPadSettingsDialog::openDlg(QWidget* parent, EmuInstance* inst)
{
    if (current)
    {
        current->activateWindow();
        return current;
    }
    current = new WupPadSettingsDialog(parent, inst);
    current->open();
    return current;
}

WupPadSettingsDialog::WupPadSettingsDialog(QWidget* parent, EmuInstance* inst)
    : QDialog(parent), emuInstance(inst)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("GamePad settings - melonDS");
    connect(this, &QDialog::finished, this, [] { current = nullptr; });

    auto& cfg = emuInstance->getGlobalConfig();

    state = new QLabel(this);
    state->setWordWrap(true);

    sound = new QCheckBox("Play the sound on the GamePad", this);
    sound->setChecked(cfg.GetBool("WupPad.Sound"));
    mic = new QCheckBox("Use the GamePad's microphone", this);
    mic->setChecked(cfg.GetBool("WupPad.Mic"));
    layout = new QComboBox(this);
    layout->addItem("The bottom screen");
    layout->addItem("Both screens, side by side");
    layout->addItem("The bottom screen, filling the GamePad");
    int lay = cfg.GetInt("WupPad.Layout");
    layout->setCurrentIndex(lay >= 0 && lay <= 2 ? lay : 0);

    auto* form = new QFormLayout();
    form->addRow("Show:", layout);
    form->addRow(sound);
    form->addRow(mic);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &WupPadSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* help = new QLabel("Open melonDS on a Wii U GamePad running wup-homebrew, on the same network as this "
                            "computer. It connects by itself, and becomes the DS's touch screen.", this);
    help->setWordWrap(true);

    auto* box = new QVBoxLayout(this);
    box->addWidget(state);
    box->addLayout(form);
    box->addWidget(help);
    box->addWidget(buttons);

    poll = new QTimer(this);
    connect(poll, &QTimer::timeout, this, &WupPadSettingsDialog::showState);
    poll->start(500);
    showState();
}

void WupPadSettingsDialog::showState()
{
    bool on = emuInstance->wupConnected();
    state->setText(on ? "<b>GamePad connected</b>" : "<b>Looking for a GamePad...</b>");
}

void WupPadSettingsDialog::accept()
{
    auto& cfg = emuInstance->getGlobalConfig();
    cfg.SetBool("WupPad.Sound", sound->isChecked());
    cfg.SetBool("WupPad.Mic", mic->isChecked());
    cfg.SetInt("WupPad.Layout", layout->currentIndex());
    Config::Save();
    emuInstance->wupUpdateSettings();
    QDialog::accept();
}
