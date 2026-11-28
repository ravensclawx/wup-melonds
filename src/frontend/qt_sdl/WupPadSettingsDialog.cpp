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

#include <QTimer>

#include "WupPadSettingsDialog.h"
#include "ui_WupPadSettingsDialog.h"
#include "EmuInstance.h"
#include "Config.h"

WupPadSettingsDialog* WupPadSettingsDialog::currentDlg = nullptr;

WupPadSettingsDialog::WupPadSettingsDialog(QWidget* parent, EmuInstance* inst)
    : QDialog(parent), ui(new Ui::WupPadSettingsDialog), emuInstance(inst)
{
    ui->setupUi(this);
    setAttribute(Qt::WA_DeleteOnClose);

    auto& cfg = emuInstance->getGlobalConfig();

    // (as melonDS's own Screen layout menu names them)
    ui->cbScreenLayout->addItem("Bottom only");
    ui->cbScreenLayout->addItem("Horizontal");
    int layout = cfg.GetInt("WupPad.Layout");
    ui->cbScreenLayout->setCurrentIndex(layout == 1 ? 1 : 0);

    ui->cbIntegerScaling->setChecked(cfg.GetBool("WupPad.IntegerScaling"));
    ui->cbScreenFiltering->setChecked(cfg.GetBool("WupPad.Filter"));
    ui->cbScreenFiltering->setEnabled(!ui->cbIntegerScaling->isChecked());
    ui->cbSoundOutput->addItem("GamePad");
    ui->cbSoundOutput->addItem("Computer");
    ui->cbSoundOutput->addItem("Both");
    int out = cfg.GetInt("WupPad.SoundOutput");
    ui->cbSoundOutput->setCurrentIndex(out >= 0 && out <= 2 ? out : 0);
    ui->cbMic->setChecked(cfg.GetBool("WupPad.Mic"));

    poll = new QTimer(this);
    connect(poll, &QTimer::timeout, this, &WupPadSettingsDialog::showStatus);
    poll->start(500);
    showStatus();
}

WupPadSettingsDialog::~WupPadSettingsDialog()
{
    delete ui;
}

void WupPadSettingsDialog::showStatus()
{
    ui->lblStatus->setText(emuInstance->wupConnected() ? "GamePad: connected" : "GamePad: not connected");
}

void WupPadSettingsDialog::on_cbIntegerScaling_toggled(bool on)
{
    ui->cbScreenFiltering->setEnabled(!on);
}

void WupPadSettingsDialog::done(int r)
{
    if (r == QDialog::Accepted)
    {
        auto& cfg = emuInstance->getGlobalConfig();
        cfg.SetInt("WupPad.Layout", ui->cbScreenLayout->currentIndex());
        cfg.SetBool("WupPad.IntegerScaling", ui->cbIntegerScaling->isChecked());
        cfg.SetBool("WupPad.Filter", ui->cbScreenFiltering->isChecked());
        cfg.SetInt("WupPad.SoundOutput", ui->cbSoundOutput->currentIndex());
        cfg.SetBool("WupPad.Mic", ui->cbMic->isChecked());
        Config::Save();
        emuInstance->wupUpdateSettings();
    }

    QDialog::done(r);
    closeDlg();
}
