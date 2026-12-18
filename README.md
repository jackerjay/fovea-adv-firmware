# Fovea ADV Firmware

独立构建原装 Cardputer ADV 的固件与签名更新渠道。无需 Mac 客户端源码或已安装的应用。版本与构建号在 [Version.hpp](firmware/DotADV/Version.hpp) 中管理。协议与 [Mac 端](outputs/ADV-Status-Protocol-v1.md)以 DOT2、配置 v1 和签名包 v1 对接。

[桌面客户端](https://github.com/jackerjay/fovea-adv-mac) · [签名更新目录](https://github.com/jackerjay/fovea-adv-firmware/tree/codex/updates) · [构建记录](https://github.com/jackerjay/fovea-adv-firmware/actions/workflows/firmware.yml)

## 获取更新

正常开机的 ADV 用 Mac 应用的「固件管理 → 固件更新」手动检查，按机身 Enter 确认。已配网的设备可以在系统设置中另行启用 SD 卡下载。自动下载默认关闭。更新源为 `https://raw.githubusercontent.com/jackerjay/fovea-adv-firmware/refs/heads/codex/updates`。机身手动填写时去掉 `https://`。

GitHub Actions 仅编译、校验并保存构建输入，不持有签名私钥。CI 附件不能直接作为更新包。应用和设备会验证签名清单与 `.fadv` 文件，拒绝相同或更低的构建号。

## 版本记录

[0.4.10](firmware/notes/0.4.10.md)调整了实机回传缓冲，增加伙伴表情、设置高亮和可中断的页面过渡。

[0.4.9 候选版](firmware/notes/0.4.9.md)新增机身和 Mac 配网、已匹配设备的局域网连接，以及 USB 和 Wi-Fi 下的 SD 卡文件管理。支持无卡联网。

[0.4.8 候选版](firmware/notes/0.4.8.md)支持 Fn 层继续临时切换到 L2、L3。机身编辑器保留自定义组合键。

[0.4.7 候选版](firmware/notes/0.4.7.md)新增独立的 Wi-Fi 签名更新。仅在启用且 SD 卡可写时联网。实机 Wi-Fi 和断电回退仍需独立验证。

[0.4.6 候选版](firmware/notes/0.4.6.md)支持 C1 可选听写文字副本。无卡、未授权时不启动 SD 任务。实卡验收待完成。

## 构建和验证

在 macOS 上使用 Python 3.11 或更高版本、Clang、OpenSSL 和 Arduino CLI 1.6.0。将 CLI 放在 PATH 或 .tools/bin。首次运行使用 setup 获取锁定版本的开发板和库。已有工具目录可通过 FOVEA_ARDUINO_TOOLS 指定。

```sh
sh scripts/arduino.sh setup
sh scripts/check.sh
sh scripts/arduino.sh
```

未指定密钥时只生成无签名开发镜像，关闭 USB 更新接收器。设置 `FOVEA_VERIFY_KEY=firmware/release.der` 可以只用公钥编译带接收器的镜像。正式签名在仓库外管理密钥。修改 [小屏配色表](themes/companions.json) 或伙伴素材后，在有 Playwright 和 Chrome 的开发环境运行 `python3 scripts/tiles.py`。图像及字体许可见 [主题署名](outputs/ADV-Theme-Credits.md)及 [字体许可](prototype/references/ADV-FONT-LICENSE.txt)。

[固件打包和发布渠道](firmware/README.md)中，仓库目录和 DER 公钥使用独立的本地路径。可从已信任的构建取得公钥。签名、渠道生成和检查均不上传，也不写入设备。

历史协议、署名及接入说明保留了原工程的演示路径。独立检出不包含已生成的 HTML 演示、旧版安装包、演示动图和实机备份。

## 许可与署名

原创代码采用 [MIT](LICENSE)。[第三方主题](outputs/ADV-Theme-Credits.md)、[字库](prototype/references/ADV-FONT-LICENSE.txt)、品牌与商标分别遵循各自的使用条件。部分角色素材仅限非商业使用。分发时请一并保留相应的署名及许可。
