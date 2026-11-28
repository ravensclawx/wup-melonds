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

#ifndef WUPPAD_H
#define WUPPAD_H

// The Wii U GamePad as the DS's touch screen, over Wi-Fi: the melonDS app on a GamePad running wup-homebrew
// (github.com/ravensclawx/wup-homebrew) shows the bottom screen and sends back its controls and touches. It pairs
// with this program alone ("MLDS": wupstream/wupstream.h, wupstream_open_app).
//
// A thread of its own looks for the GamePad, and once found streams to it: the emulator's thread hands over each
// finished bottom screen (pushFrame) and reads the GamePad's buttons and touch (keyMask, touch) without waiting.

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "types.h"

class WupPad
{
public:
    WupPad();
    ~WupPad();

    void pushFrame(const void* bottom);         // the bottom screen: 256 x 192, 32 bits a pixel (B, G, R, x)
    melonDS::u32 keyMask() const;               // the DS's keys as the GamePad holds them: a bit clear for each held
    bool touch(melonDS::u16& x, melonDS::u16& y) const;   // the stylus, in the DS's bottom screen: false if not touched
    bool connected() const { return paired.load(); }

    static constexpr int Scale = 2;             // the bottom screen twice as big on the GamePad: 512 x 384, centred
    static constexpr int OutX = (854 - 256 * Scale) / 2, OutY = (480 - 192 * Scale) / 2;

private:
    void run();

    std::thread worker;
    std::atomic<bool> quit {false}, paired {false};
    std::atomic<melonDS::u32> keys {0xFFF};
    std::atomic<melonDS::u32> stylus {0};       // bit 31: touched; x in bits 0-15, y in bits 16-30

    std::mutex frameLock;
    std::condition_variable frameReady;
    melonDS::u32 frame[256 * 192];
    bool fresh = false;
};

#endif // WUPPAD_H
