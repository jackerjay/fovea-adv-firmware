# Fovea ADV Firmware changelog

[Product overview](README.md) · [Published releases](https://github.com/jackerjay/fovea-adv-firmware/releases) · [Mac app history](https://github.com/jackerjay/fovea-adv-mac/blob/codex/main/CHANGELOG.md)

The version describes the feature set. The device compares build numbers when installing signed updates. Earlier development builds are included here for reference.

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
