<p align="center">
  <img src="docs/images/fovea-adv.png" width="132" height="132" alt="Fovea ADV">
</p>

<h1 align="center">Fovea ADV Firmware</h1>

<p align="center">Turn your Cardputer ADV into a pocket keyboard, a push-to-talk mic and a home for Fovea.</p>

<p align="center">
  <a href="https://github.com/jackerjay/fovea-adv-firmware/releases/download/v0.4.10/Fovea-ADV-0.4.10.zip">Download firmware 0.4.10</a> &nbsp;·&nbsp; <a href="https://github.com/jackerjay/fovea-adv-mac">Mac app</a> &nbsp;·&nbsp; <a href="CHANGELOG.md">Changelog</a> &nbsp;·&nbsp; <a href="README.zh-CN.md">简体中文</a>
  <br>
  M5Stack Cardputer ADV · 8 MB flash · Requires the Fovea updater
</p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/cardputer-adv-dark.png">
  <img src="docs/images/cardputer-adv.png" width="100%" alt="Cardputer ADV with the Fovea companion showing a running Codex task">
</picture>

## From typing to talking

Start typing over USB or Bluetooth. Keep letters on the base layer and put shortcuts on the other three layers. For example, you can set **Fn + Q** to open a layer where **5** pastes from the clipboard. Release the keys and **5** types a number again.

With the Mac voice bridge ready, hold **G0** to dictate. Release it to finish. Choose **Typeless** for apps that toggle dictation or **Hold** for apps that listen while a shortcut is pressed. The keyboard and live voice input both work without a microSD card.

## Check Codex at a glance

Leave your editor in front. With the optional Codex integration, the companion shows when a task is running, waiting for you, or finished.

| Running | Needs input | Done |
| :---: | :---: | :---: |
| ![Fovea watching a running task](docs/images/running.png) | ![Fovea waiting for your response](docs/images/needs-input.png) | ![Fovea celebrating a completed task](docs/images/done.png) |

Press **Fn + Enter** to explore the device. Use **Left / Right** to switch pages. On the companion page, **Up / Down** cycles through 13 companions. In menus, use **Up / Down** to select, **Enter** to open and **Esc** to go back.

| Shortcut | What it does |
| --- | --- |
| **Fn + P** | Open Bluetooth pairing or link the paired keyboard to the Mac app. |
| **Fn + G** | Set the voice trigger, shortcut and dictation mode. |
| **Fn + I** | Check the device ID, pairing ID and firmware version. |
| **Fn + Enter** | Switch between typing and device navigation. |

## Update your ADV

**Already running Fovea ADV?** The [signed 0.4.10 release](https://github.com/jackerjay/fovea-adv-firmware/releases/tag/v0.4.10) is an application update for the 8 MB Cardputer ADV with a compatible updater and matching verification key.

1. Connect the paired device over USB and leave it in typing mode.
2. In the Mac app, open **Firmware → Update** and check for updates. For an offline update, extract the ZIP and choose the `.fadv` file.
3. Check the build number on the device, press **Enter** and keep it connected until it restarts. Press **Fn + I** to check the installed version.

Wi-Fi updates are optional and off by default. A writable microSD card lets the device stage downloads. You can also manage files from the Mac over USB or a paired local network.

**Still on the factory demo?** First installation requires a full flash image. The update ZIP cannot initialize or recover a device. The [firmware guide](firmware/README.md) covers building from source and explains the package formats.

## Project

[Build from source](firmware/README.md) · [Build status](https://github.com/jackerjay/fovea-adv-firmware/actions/workflows/firmware.yml) · [Device protocol](outputs/ADV-Status-Protocol-v1.md) · [Signed update channels](https://github.com/jackerjay/fovea-adv-firmware/tree/codex/updates)

Original code is [MIT licensed](LICENSE). [Themes](outputs/ADV-Theme-Credits.md), [fonts](prototype/references/ADV-FONT-LICENSE.txt) and third-party artwork retain their own terms. Some characters are for noncommercial use only. The product preview uses [M5Stack’s device photo](https://docs.m5stack.com/en/core/Cardputer-Adv) and screens rendered by the firmware with sample data.
