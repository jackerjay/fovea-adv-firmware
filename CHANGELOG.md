# Fovea ADV Firmware changelog

[Product overview](README.md) · [Published releases](https://github.com/jackerjay/fovea-adv-firmware/releases) · [Mac app history](https://github.com/jackerjay/fovea-adv-mac/blob/codex/main/CHANGELOG.md)

The version describes the feature set. The device compares build numbers when installing signed updates. Earlier development builds are included here for reference.

## 0.4.14 · Build 2026122107

- See how many tasks are running or waiting on your companion screen. Press **Fn + Enter**, then **Right** to browse agents. Press **Enter** to open a task list, then again for recent activity. Press **Esc** to go back one level.
- Move between rows, keys and menus with a consistent highlight. Claude Code now uses the orange starburst in both icon sizes.
- Use Mac build 56 or later for task grouping. Codex is the supported live source. Respond to requests in Codex.
- USB upgrade, Codex navigation and motion were checked on device with build **2026122106**. Build **2026122107** uses the same firmware code with a distinct build number for GitHub Actions.
- [Controls and verification in Chinese](firmware/notes/0.4.14.md)

## 0.4.13 · Local build 2026122104

- Choose Balanced, Saver or Always on in Settings → Display. Balanced dims after 30 seconds and turns off the backlight after two minutes. Typing or holding G0 wakes the display immediately.
- Set deep sleep to 30, 60 or 120 minutes, or turn it off. The default is 60 minutes. Always on suspends the timer.
- Deep sleep disconnects the device. Press and release G0 to reconnect. Wait for voice to be ready before holding G0 to dictate. A previously connected Wi-Fi network gets one background reconnection attempt.
- [Controls and offline verification in Chinese](firmware/notes/0.4.13.md)

## 0.4.12 · Local build 2026122103

- Hold G0 to see your companion and a pair of thin lines respond to the microphone level. The colors follow the current theme.
- Choose Flow, Pulse or Thin bars in Settings → Waveform. Enter saves the preference on the device. Esc cancels the change.
- The waveform settles after release without delaying the next keystroke. Screen sharing stays paused through the last recording frame.
- [Waveform controls and verification in Chinese](firmware/notes/0.4.12.md)

## 0.4.11 · Build 2026122102

- Keep the companion clock running when the Mac disconnects. Mac build 53 or later sends UTC and the local offset. Older senders can still set the time of day.
- After a power loss, reconnect to the Mac or join Wi-Fi to retrieve UTC. The device remembers the last local offset and shows `--:--` until both values are available.
- The USB upgrade and on-device clock were checked on build **2026122101**. Build **2026122102** uses the same clock code and a separate build number for GitHub Actions.
- [Clock behavior and verification in Chinese](firmware/notes/0.4.11.md)

## [0.4.10](https://github.com/jackerjay/fovea-adv-firmware/releases/tag/v0.4.10) · 2026-12-18

- Made live display preview more reliable by allocating memory in small chunks as the frame is encoded. The device retries incomplete frames.
- Added companion expressions, selection highlights and menu transitions that respond to the next key press.
- Public build **2026121803** uses the GitHub update channel by default and preserves custom sources. Automatic Wi-Fi checks remain off by default.
- Hardware checks for preview, navigation, typing and dictation used **2026121802**. The public CI build went through separate package and signature checks. [Build notes in Chinese](firmware/notes/0.4.10.md)

## 0.4.9 · 2026-12-18

Added Wi-Fi setup on the device and Mac, paired local networking, and microSD file management over USB and Wi-Fi. Joining a network works without a card. [Build 2026121801](firmware/notes/0.4.9.md)

## 0.4.8 · 2026-12-17

Holding Fn can now lead into layers L2 and L3. Releasing a layer key returns to the previous held layer. Viewing a custom shortcut on the device preserves its mapping. [Build 2026121704](firmware/notes/0.4.8.md)

## 0.4.7 · 2026-12-17

Added optional signed Wi-Fi updates staged on a writable microSD card, with an installation countdown and startup checks. [Build 2026121703](firmware/notes/0.4.7.md)

## 0.4.6 · 2026-12-17

Added opt-in copies of dictation text on microSD. The Mac requests separate permission before copying any text. [Build 2026121702](firmware/notes/0.4.6.md)

## 0.4.5 · 2026-12-17

Extended each companion’s colors to settings, connection details and voice controls. Added a recording timer and level display. [Build 2026121701](firmware/notes/0.4.5.md)

## 0.4.4 · 2026-12-16

Reduced the application image by 148,720 bytes while keeping the full font and all 13 companions. Improved USB preview retries. [Build 2026121607](firmware/notes/0.4.4.md)

## 0.4.3 · 2026-12-16

The Mac can verify the running application partition after a USB update. The update from 0.4.2 retained pairing and keyboard settings on hardware. [Build 2026121606](firmware/notes/0.4.3.md)

## Earlier milestones

- **0.4.2** introduced signed USB updates, an on-device progress display and the Fovea startup animation.
- **0.4.1** added live screen sharing and direct access to the companion with **Fn + Enter**.
- **0.4.0** added USB device communication, four keyboard layers, companion themes and agent status.
- **0.3.x** introduced on-device language settings and firmware version reporting.
