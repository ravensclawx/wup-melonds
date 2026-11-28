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

#ifndef WUPPAD_H
#define WUPPAD_H

// The Wii U GamePad as the DS's touch screen, over Wi-Fi: the melonDS app on a GamePad running wup-homebrew
// (github.com/ravensclawx/wup-homebrew) shows the bottom screen (or both) and plays the sound, and sends back its
// controls, touches and microphone. It pairs with this program alone ("MLDS": wupstream/wupstream.h).
//
// A thread of its own looks for the GamePad, and once found streams to it. The emulator's threads hand over what
// they make (pushFrame, pushAudio) and read the GamePad's controls (keyMask, touch, homeHeld) without waiting.

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "types.h"

class WupPad
{
public:
    enum Layout { Layout_BottomOnly = 0, Layout_Horizontal = 1 };   // (as melonDS's own Screen layout names them)

    WupPad();
    ~WupPad();

    // settings (GamePad settings: Config "WupPad.*")
    enum SoundOutput { Sound_GamePad = 0, Sound_Computer = 1, Sound_Both = 2 };
    void setSoundOutput(int s) { soundOut = (s >= Sound_GamePad && s <= Sound_Both) ? s : Sound_GamePad; }
    void setMic(bool on) { micOn = on; }               // the GamePad's microphone as the DS's
    void setLayout(int l) { layout = l == Layout_Horizontal ? l : Layout_BottomOnly; }
    void setIntegerScaling(bool on) { integer = on; }  // whole multiples only (sharp, even pixels)
    void setFilter(bool on) { filter = on; }           // smooth when scaled by a fraction

    void pushFrame(const void* top, const void* bottom);   // the screens: 256 x 192, 32 bits a pixel (B, G, R, x)
    void pushAudio(const melonDS::s16* lr, int frames, int rate);   // the DS's sound as the computer would play it
    bool soundHere() const { return paired && soundOut != Sound_Computer; }   // the sound goes to the GamePad
    bool soundOnlyHere() const { return paired && soundOut == Sound_GamePad; } // ... and the computer stays quiet

    void setMicWanted(bool want) { micWanted = want; }  // the game listens (Mic_Start / Mic_Stop)
    void setMicSink(std::function<void(const melonDS::s16*, int)> f) { micSink = std::move(f); }   // 48 kHz mono
    bool micHere() const { return paired && micOn; }
    void rumble(bool on) { rumbleOn = on; }
    void setGameActive(bool on) { gameActive = on; }   // a game runs (or is paused): else melonDS's splash

    melonDS::u32 keyMask() const;               // the DS's keys as the GamePad holds them: a bit clear for each held
    bool touch(melonDS::u16& x, melonDS::u16& y) const;   // the stylus, in the DS's bottom screen: false if not touched
    bool homeHeld() const { return home.load(); }
    bool connected() const { return paired.load(); }

private:
    void run();
    void compose(std::vector<melonDS::u32>& canvas, const melonDS::u32* top, const melonDS::u32* bottom, int lay);
    void splash(std::vector<melonDS::u32>& canvas);

    std::thread worker;
    std::atomic<bool> quit {false}, paired {false}, home {false};
    std::atomic<bool> micOn {true}, micWanted {false}, rumbleOn {false}, gameActive {false};
    std::atomic<int> soundOut {Sound_GamePad};
    std::atomic<int> layout {Layout_BottomOnly};
    std::atomic<bool> integer {false}, filter {false};   // (the default: as large as fits, sharp)
    std::atomic<melonDS::u32> keys {0xFFF};
    std::atomic<melonDS::u32> stylus {0};       // bit 31: touched; x in bits 0-15, y in bits 16-30
    std::function<void(const melonDS::s16*, int)> micSink;

    std::mutex frameLock;
    std::condition_variable frameReady;
    melonDS::u32 frame[2][256 * 192];           // top, bottom
    bool fresh = false;

    std::mutex audioLock;
    std::vector<melonDS::s16> audio;            // stereo, 48 kHz, waiting for the stream
    double audioPos = 0;                        // (resampling to 48 kHz: where the next output sample falls)
    melonDS::s16 audioLast[2] = {0, 0};
};

#endif // WUPPAD_H
