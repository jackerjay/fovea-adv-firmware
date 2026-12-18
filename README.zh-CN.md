<p align="center">
  <img src="docs/images/fovea-adv.png" width="132" height="132" alt="Fovea ADV">
</p>

<h1 align="center">Fovea ADV 固件</h1>

<p align="center">用 Cardputer ADV 打字、按住 G0 说话，让小屏上的 Fovea 帮你留意 Codex 的进度。</p>

<p align="center">
  <a href="https://github.com/jackerjay/fovea-adv-firmware/releases/download/v0.4.10/Fovea-ADV-0.4.10.zip">下载固件 0.4.10</a> &nbsp;·&nbsp; <a href="https://github.com/jackerjay/fovea-adv-mac">Mac 应用</a> &nbsp;·&nbsp; <a href="CHANGELOG.md">更新记录</a> &nbsp;·&nbsp; <a href="README.md">English</a>
  <br>
  M5Stack Cardputer ADV · 8 MB 闪存 · 适用于已安装 Fovea 更新器的设备
</p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/cardputer-adv-dark.zh-CN.png">
  <img src="docs/images/cardputer-adv.zh-CN.png" width="100%" alt="Cardputer ADV 伙伴桌面，Fovea 正在显示 Codex 任务进度">
</picture>

## 打字和听写，随时切换

通过 USB 或蓝牙连接后就能打字。四个键盘层可以分别配置。比如把 **Fn + Q** 设成临时切层键，在那一层把 **5** 设成粘贴。按住 **Fn + Q** 再按 **5** 就能粘贴，松开后单按 **5** 仍然输入数字。

Mac 语音桥就绪后，按住 **G0** 说话，松开结束。按一次开始、再按一次停止的听写软件可选 **Typeless** 模式。需要持续按住快捷键时，选 **普通长按**。打字和实时听写都不需要 microSD 卡。

## 在小屏上看 Codex 进度

接入 Codex 后，不用切出编辑器，看一眼小伙伴的表情，就知道任务正在运行、等你确认，还是已经完成。

| 运行中 | 等待确认 | 已完成 |
| :---: | :---: | :---: |
| ![Fovea 正在关注任务进度](docs/images/running.zh-CN.png) | ![Fovea 等待你回答](docs/images/needs-input.zh-CN.png) | ![Fovea 提示任务已完成](docs/images/done.zh-CN.png) |

按 **Fn + Enter** 进入伙伴桌面。用**左右方向键**翻页，**上下方向键**切换 13 个伙伴。进入菜单后，上下选择，按 **Enter** 打开，按 **Esc** 返回。

| 快捷键 | 功能 |
| --- | --- |
| **Fn + P** | 开启蓝牙配对。键盘已配对时，用它发起与 Mac 应用的匹配。 |
| **Fn + G** | 设置触发按键、听写快捷键和语音模式。 |
| **Fn + I** | 查看设备编号、匹配编号和固件版本。 |
| **Fn + Enter** | 在打字和机身导航之间切换。 |

## 更新固件

**已经在用 Fovea ADV？** 可以使用 [0.4.10 签名更新包](https://github.com/jackerjay/fovea-adv-firmware/releases/tag/v0.4.10)。设备需为配备 8 MB 闪存的 Cardputer ADV，已安装兼容的更新器，且验证公钥相同。

1. 将已匹配的设备用 USB 数据线接到 Mac，保持打字模式。
2. 在 Mac 应用的「固件管理 → 固件更新」里检查更新。离线更新时，解压 ZIP，选择其中的 `.fadv` 文件。
3. 核对机身显示的目标构建号，按 **Enter** 确认。保持连接直到设备重启，再按 **Fn + I** 核对版本。

Wi-Fi 自动更新默认关闭。插入可写的 microSD 卡后，设备可以把下载的更新包暂存到卡上。Mac 应用也能通过 USB 或已配对的 Wi-Fi 连接管理卡上的文件。

**设备还在运行原厂演示固件？** 首次安装需要完整刷机镜像。日常更新用的 ZIP 无法完成首装或救援。[固件开发指南](firmware/README.md)介绍了不同镜像的用途和源码构建方法。

## 项目资料

[从源码构建](firmware/README.md) · [构建状态](https://github.com/jackerjay/fovea-adv-firmware/actions/workflows/firmware.yml) · [设备协议](outputs/ADV-Status-Protocol-v1.md) · [签名更新目录](https://github.com/jackerjay/fovea-adv-firmware/tree/codex/updates)

原创代码采用 [MIT 许可](LICENSE)。[主题素材](outputs/ADV-Theme-Credits.md)、[字体](prototype/references/ADV-FONT-LICENSE.txt)和第三方作品各自保留原许可，部分角色仅限非商业用途。产品图使用 [M5Stack 的机身照片](https://docs.m5stack.com/en/core/Cardputer-Adv)，屏幕由固件绘制，任务状态为示例数据。
