# Fovea ADV 固件发布

日常更新只需要一个 `.fadv` 文件。Mac 可手动检查签名渠道下载更新包，也可从本地选择，ADV 接收时保持正常开机。救援镜像单独维护，更新包不能作为地址 0 的镜像提交给刷机工具。

## 0.4.14 · Agent 任务和导航动效

[操作与兼容性](notes/0.4.14.md)。GitHub Actions 使用构建号 2026122107，配套 Mac Preview 57。实机验证使用本地构建 2026122106 和 Mac Preview 56，已确认 USB 更新、Codex 分组、任务、详情及动效。

## 0.4.13 · 显示与省电

[背光、深睡和唤醒说明](notes/0.4.13.md)。本地构建 2026122104 默认闲置 30 秒变暗、2 分钟熄屏、60 分钟深睡。已通过 USB 从 0.4.12 更新到 0.4.13 并回读版本，尚未公开发布。

## 0.4.12 · 机身语音波形

[波形设置和验证说明](notes/0.4.12.md)。构建 2026122103 默认显示双层流线。可在机身切换到脉冲或细柱。按住 G0 说话时，波形随麦克风音量和当前伙伴配色变化。

## 0.4.11 · 机身时钟

[校时和断电恢复说明](notes/0.4.11.md)。Mac 构建 53 起可同时下发 UTC 和本地偏移。构建 2026122102 用于 GitHub Actions，保留本地已签名的 2026122101。

## 0.4.10 · 预览内存与界面动效

[回传、动画与升级说明](notes/0.4.10.md)。回传完整帧改用 1 KiB 分块，支持伙伴表情、可中断的菜单高亮、滚动和进退过渡。保留原有配对、键位、G0 与 USB 升级协议。

## 0.4.9 候选版 · Wi-Fi 配对与 SD 卡管理

[配网、文件操作、弹出和更新说明](notes/0.4.9.md)。签名构建新增系统设置第六项 Wi-Fi。机身可扫描或在 Mac 经已验证的 USB 配网。蓝牙验证身份，文件数据走 USB 或局域网。原有 C1 听写副本和自动更新开关保持独立。

## 0.4.8 候选版 · 临时键盘层

[使用示例](notes/0.4.8.md)。按下 Fn 和后续切层键时按物理顺序选择当前层。机身查看自定义快捷键后直接确认可保留原值。`sh scripts/check_firmware.sh` 覆盖键位解析、控制器实际输出、菜单保存和取消。配置 v1 不变。

## 0.4.7 候选版 · 插卡 Wi-Fi 更新

默认关闭。旧设备需先通过 Mac 正常更新到带签名接收器的固件。无签名开发镜像没有这个入口。设备端使用与 Mac 相同的签名公钥与 `tested.json`，不读取候选渠道。本地演练[步骤和限制](notes/0.4.7.md)。默认目录为 `https://raw.githubusercontent.com/jackerjay/fovea-adv-firmware/refs/heads/codex/updates`，由固件仓库的 `codex/updates` 分支提供。

- **找入口**　在打字模式按 Fn + Enter，向左进入「系统设置」，按 ↑ 后 Enter。网络名称和密码用机身键盘录入，Shift 输入大写和符号，Del 退格，Esc 取消。仅支持 1–32 位 ASCII 网络名、8–63 位 ASCII 密码。网络设置在机身 NVS 内持久化，应用层未加密。忘记网络移除逻辑记录，不保证擦除闪存历史页。更换网络会清掉已存密码。修改任一网络字段后重新选择更新方式。
- **设置来源**　填写 HTTPS 主机名，可附目录，使用默认 443 端口。输入时省略 `https://` 和结尾斜杠。目录段支持字母、数字、下划线和内部短横线。服务器需提供可信 TLS 证书和确定的 Content-Length，不能要求登录或重定向。设备未校时时会请求 pool.ntp.org 和 time.cloudflare.com。只发送取件请求，不把语音、卡上文字、配对标识或 Wi-Fi 密码放进 URL。
- **运行条件**　仅在启用、设置完整、空闲且 USB 已枚举或电量至少 60% 时允许启动。自动检查先等 30 秒空闲，间隔 6 小时。用户可在设备上立即检查。先试写、读回、清理并核对 FAT 卡，要求剩余至少 3,408,000 字节。无卡、只读或空闲条件不满足时不启动网络。卡槽与 C1 互斥。掉电后可能遗留 `ADVOTA/*.tmp`，这些文件永不作为安装来源。
- **下载与安装**　[网络与卡适配](DotADV/AirPort.hpp)使用 [ESP-IDF HTTPS 客户端](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/api-reference/protocols/esp_http_client.html)和内置证书包。[清单解析](DotADV/AirRelease.hpp)验证域标记、P-256 签名、规范编码、板型、布局、密钥标识、构建号和长度。完整缓存后关 Wi-Fi，读卡校验包头签名和双摘要。询问模式 60 秒超时，自动模式倒数 15 秒，Esc 取消。后台下载期间打字或按 G0 会中断。开始安装后需等更新完成再输入。
- **回退**　[状态机](DotADV/AirUpdate.hpp)再次从原卡校验签名和摘要，仅写非运行分区。按 4 KiB 回读，通过摘要再切换启动分区。切换前记录待验证构建。新机启动时检查屏幕、配置、蓝牙和绘制缓冲后确认，失败时调用 [ESP-IDF 回退流程](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html)。已带此功能的原版启动后会跳过上一次失败的构建。正常启动和回退都不读 SD 卡。

在 macOS 运行 `sh scripts/check_firmware.sh`。有测试渠道目录时还可运行 `python3 tests/air_update.py /path/to/local-channel /path/to/release.der`。临时密钥与 Apple Security 验证器覆盖真实签名、非法清单、卡文件被替换、供电中断、取消、重放、读回不一致和选择启动分区。硬件 Wi-Fi、TLS、SPI 共存、内存峰值、真实超时、掉电和自检回退仍需测试机。不得将主机测试通过等同于实机验证。

## 0.4.6 候选版 · 可选听写副本

默认不挂载 SD 卡。需要 Mac 构建 35 的 Rust 服务、已验证的 USB 和用户单独确认。仅保存新听写文字，文件不加密。见[使用与限制](notes/0.4.6.md)和 [C1 报文约定](../outputs/ADV-Status-Protocol-v1.md#c1--sd-卡文字副本)。

[CardStorage.hpp](DotADV/CardStorage.hpp) 按 [M5Stack Cardputer-Adv 引脚表](https://docs.m5stack.com/en/core/Cardputer-Adv) 使用 SCK 40、MOSI 14、MISO 39、CS 12。工作任务在试写或提交时临时挂载，结束后卸载并释放总线。[ESP-IDF FAT 文件系统接口](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/storage/fatfs.html)设置为挂载失败时禁止格式化。C1 本身不启用网络。

`sh scripts/check_firmware.sh` 在主机临时目录检查读回、同名冲突、授权失效和中断。真实 SPI、可写卡、热拔插、满卡、掉电、音频与屏幕并发仍需测试机验收。

## CI 编译与本机签名

CI 用 `firmware/release.der` 编译接收器。下载同一源码提交的 Actions 附件后，检查 `source.txt` 和 `SHA256SUMS`，核对源码及工作流记录，再在本地运行 `python3 firmware/release.py package /path/to/artifact outputs`。签名过程需要本机的 `FOVEA_SIGNING_KEY`。签名工具检查固定分区、版本和信任公钥，只接受未占用的构建号或字节一致的重跑。按下文生成渠道，只发布生成并校验过的清单与对应版本目录。

## 版本与仓库

Mac 和固件各有独立源码仓库。更新目录由固件仓库独立的 `codex/updates` 分支提供，只放签名包、说明、授权文本、压缩文件及渠道清单。含救援资源的 Mac 0.5.0 本地预览内置的首装及迁移目标仍为已实机验证的 0.4.3。已安装更新器的用户可下载更高构建，用现有客户端安装。

- [Version.hpp](DotADV/Version.hpp) 中的版本文本、INFO 三个版本字节与递增构建号必须一致。每次发版使用新构建号。Mac 应用的版本号独立管理。
- [release.py](release.py) 不依赖 Mac 工程。先固定检查引导、分区表、初始 otadata、芯片、镜像摘要与 INFO。在 `outputs/firmware/<版本>-<构建号>/` 生成签名包、`manifest.json` 和单独的 `application.bin`。不要把私钥、调试目录或设备备份作为发布附件。
- 构建目录的 `manifest.json` 仅供查看。发布仓库的 `tested.json` 和 `preview.json` 各自签名。查版本默认选择实机验证渠道，候选版需显式选择。Mac 构建 20 支持从指定 HTTPS 目录手动检查和下载。0.4.10 公开构建已预填 GitHub 更新源，机身自动检查默认关闭。
- 候选包仅供本地开发验证。当前开发公钥指纹前缀为 `0977714787a6d6a4`。公开发行前单独管理正式发布密钥。已刷入接收器的设备只信任匹配的公钥。丢失私钥后无法继续向它发布签名包，换信任根需要单独的迁移方案。

## 构建

先按[根目录的构建说明](README.md#build-the-firmware)准备 Arduino CLI 与依赖。为签名构建指定受控的 P-256 私钥。命令从项目根目录执行。

```sh
FOVEA_SIGNING_KEY=/path/to/private-key.pem sh scripts/arduino.sh
```

未设置该环境变量时，生成 `outputs/firmware-dev/` 下的无签名开发镜像，关闭 USB 更新接收器。构建脚本不访问串口。公钥随编译参数传入，私钥仅用于本地签名。Mac 端通过独立 Mac 仓库中的 adv_firmware.py 固定信任根和离线救援镜像。日常发布新包无需修改 Mac 安装包。

### 准备独立发布目录

签名构建按版本和构建号保存。对完全相同的镜像再次打包会复用已核验的签名。内容变化时必须升构建号，保留旧包。[渠道工具](channel.py)仅访问本地文件。运行 `stage` 时需设置上面的 `FOVEA_SIGNING_KEY`。下例的公钥取自已信任的 Mac 应用，也可用独立保存的同一份 DER 公钥。

晋级渠道时请复用原始签名包。当前工具链会在镜像中嵌入编译时间和 ELF 摘要。即使源码相同，重新编译也可能产生不同的 SHA-256。0.4.4 的两次独立构建长度一致，仅编译时间、ELF 摘要和末尾校验字段不同。已签名的构建 2026121607 保留首个产物。

```sh
repo=outputs/fovea-adv-firmware
pub="/path/to/trusted/release.der"
python3 firmware/channel.py stage "$repo" --public-key "$pub" --channel preview \
  --package outputs/firmware/0.4.4-2026121607/Fovea-ADV-0.4.4.fadv \
  --notes firmware/notes/0.4.4.md
python3 firmware/channel.py index "$repo" --public-key "$pub"
python3 firmware/channel.py check "$repo" --public-key "$pub" --current 2026121606
python3 firmware/channel.py check "$repo" --public-key "$pub" --channel preview --current 2026121606
```

1. 每次发布先在 `preview` 暂存。脚本先验证更新包签名、芯片、版本、摘要和内置公钥。每版目录先完整写入，再原子替换渠道文件。旧版本保留。已存在的同名目录必须逐文件一致。
2. `check` 从本地可信公钥出发，核对清单签名、渠道、包头、镜像、版本说明、字体许可及 ZIP 全部成员。输出 `newer` 仅代表构建号更高。它不接管串口，也不会刷机。
3. `index` 核验各渠道后生成发布仓库的 README。ZIP 用于分发。安装时先解压，Mac 和设备仍各自核验原始 .fadv。
4. 实机验收后才把同一签名包和版本说明放入 `tested`。工具不自动晋级、不创建远端、不上传。开发公钥、素材授权及恢复测试在公开发布前单独复核。

清单 v1 使用 JSON 对象 `signed` 和 Base64 字段 `signature`。签名输入是 ASCII 前缀 `Fovea ADV firmware channel v1`、一个零字节、再接按键名升序、无额外空白的 `signed` JSON。签名算法为 P-256 ECDSA / SHA-256，DER 编码。渠道名、目标板、布局、协议、构建号、版本、各文件摘要及关键长度都在签名范围内。校验命令只比较本地给出的当前构建。Mac 以签名者和渠道记录已见最高构建号及包摘要，拒收已知旧清单和同号不同包。首次访问、清除偏好后的防重放和密钥轮换仍需在公开发布前处理。

## 更新包 v1

包头 128 字节，多字节整数使用小端格式。签名覆盖前 52 字节，摘要覆盖完整的应用文件。设备只接受比运行版本构建号更高的固件。

| 偏移 | 长度 | 含义 |
| --- | --- | --- |
| 0 | 8 | `FADV8M01`，限定 Cardputer ADV、8 MB 双槽布局及格式 |
| 8 | 4 | 递增构建号 |
| 12 | 4 | 应用字节数，最大 `0x330000` |
| 16 | 32 | 应用 SHA-256 |
| 48 | 4 | 主版本、次版本、修订号、零 |
| 52 | 1 | DER 签名长度 |
| 53 | 75 | P-256 ECDSA / SHA-256 签名，余位补零 |
| 128 | 变长 | ESP32-S3 应用镜像 |

## M5 实机验收

Mac 0.4.3 构建 10 的「安装与迁移」仍固定使用 0.4.2（2026121605）。设备已安装接收器后，在「固件更新」中选择 实机验证渠道的 0.4.3（2026121606）签名包。0.4.3 增加运行分区回读，只有运行分区与启动选择一致且匹配已知布局时才上报。Mac 只有在收到分区信息后才显示 app0 或 app1。

2026-12-16 原机通过 0.4.0 到 0.4.2 的单分区迁移和 0.4.2 到 0.4.3 的直连更新。实机回读确认 0.4.3 从 app1 启动。用户确认机身显示升级进度、重启播放开屏动画，键盘输入和 G0 松手后 Typeless 自动出字正常。后续更新需同一信任根的更高构建，设备会拒绝同版本同构建的包。

### 待测试机验证

1. 分别在确认前、写入中、校验中断开。核对旧版能启动，键位、G0 和配对保持。模拟目标分区自检失败并验证回退。
2. 连续两次升级，核对 app0 → app1 → app0 及每次版本回读。分别确认两种布局上的救援预检选择和实际读回范围。
3. 实测首装、恢复原厂、供电中断、签名错误和听写占用。任一环节的离线测试都不能替代这些实机验收。
