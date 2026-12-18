# Fovea ADV 0.4.10

Cardputer ADV · 公开构建 2026121803 · Mac 0.5.0

公开构建由 GitHub Actions 编译。沿用 0.4.10，使用新构建号，默认填写 GitHub 固件目录。Wi-Fi 自动检查仍默认关闭。已有自定义地址会保留。本机先前验证的是构建 2026121802，公开构建需单独做硬件复验。

## 屏幕预览

固件按实际压缩长度分配 1 KiB 的内存块。过去即使只需要几千字节，也必须先找到连续的 32,654 字节。分配失败会释放本帧占用的块，在下一次采样时重试。只有编码完成才发送，保留原来的帧序号、像素哈希、USB 和 BLE 协议。

Mac 打开「屏幕预览 → 实机画面」后才需要回传。配对、听写、Wi-Fi 私密页面和机身更新过程仍会暂停回传。离开预览页会释放帧缓存。若要管理网络或卡上的文件，先在机身退出导航，确认底部显示 Fn + Enter。

## 伙伴和菜单

- Fovea 会眨眼、追踪黄点。运行时轻轻起伏，等待确认时看向提示，完成时连跳两次，失败时摇头。六个像素伙伴增加眨眼，其他主题保留原画。
- 系统设置显示四行和当前滚动位置。列表和高亮条分开移动，方向反转时从当前位置继续。选择语言、语音快捷键、网络和固件更新时沿用伙伴配色。
- 操作仍按当前选项立即执行，无需等动画结束。Fn + Enter 进入导航，左右切换页面，上下选择，Enter 确认，Esc 返回。G0 保留原激活方式。

## 升级与复验

使用 Mac「固件管理 → 固件更新」选择同版本签名包。保持 USB 连接，在机身按 Enter 确认。重启后检查新分区、版本和原配置。原有 Wi-Fi 配对与 SD 卡操作见 [0.4.9](0.4.9.md)。

离线回归覆盖受限内存、分配失败恢复、跨块拼帧、13 个主题的 6 种状态、中英文、快速反向选择和毫秒计时回绕。

## 来源和许可

[对应源码](https://github.com/jackerjay/fovea-adv-firmware/tree/9dc905d751fc23f84bc1b5c0457768e0eee917ac) · [GitHub Actions 构建记录](https://github.com/jackerjay/fovea-adv-firmware/actions/runs/50273954295) · [字体和主题署名](https://github.com/jackerjay/fovea-adv-firmware/blob/9dc905d751fc23f84bc1b5c0457768e0eee917ac/outputs/ADV-Theme-Credits.md)

原创代码采用 MIT 许可。第三方图形、字体和商标遵循各自的使用条件。角色素材含仅允许非商业使用的作品。

MIT License

Copyright (c) 2026 jackerjay

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
MIT License

Copyright (c) 2023 LobeHub

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

maid-atelier (深海女仆工坊 · Abyssal Maid Atelier)
====================================================

Third-party derivative notice (CC BY-NC-SA 4.0 attribution chain)

This skin's artwork is a tertiary derivative. Per the ShareAlike and
Attribution requirements of CC BY-NC-SA 4.0, every upstream author in the
chain is credited:

1. 一创 (initial creation): 上善 —— 鲸鱼娘 (whale-girl) 角色形象的原作者。
   个人主页 (profile): https://www.pixiv.net/users/62155430
   The original whale-girl character design.

2. 二创 (secondary creation): ZipZipPipe —— 在上善的鲸鱼娘形象基础上加入
   DeepSeek 元素的女仆鲸鱼娘 (maid whale-girl) 二次设计（生成模型：GPT Image 2）。
   个人主页 (profile): https://www.pixiv.net/users/18604994
   The maid whale-girl redesign adding DeepSeek elements, based on 上善's
   whale-girl (generated with GPT Image 2).

3. 三创 (this skin): Small-tailqwq (dsh-external/dsh-deep-whale) —— 本皮肤
   使用的素材为该形象的 DeepSeek 元素再设计。
   The DeepSeek-element secondary design used in this skin.

   启动错误页立绘（assets/boot-error/，2026-09-06）：根据用户提供的上述
   双角色参考图，使用 OpenAI imagegen 重新生成，采用本地洋红抠图制作透明层。
   角色设计沿用以上署名链；生成提示词与处理方式见该目录 PROMPTS.md。

   网页与应用图标（assets/icons/，2026-09-07）：由 Small-tailqwq 提供三张
   鲸鱼娘表情原图；保留原图，通过本地脚本抠除浅色背景并处理边缘，等比缩放及
   透明留边生成 PNG / ICO，沿用以上署名链。处理脚本为 scripts/build-maid-icons.py。
   插件菜单图标 assets/plugin-icon.png 为其中 delighted-192.png 的原字节副本。

Artwork usage terms (LICENSE-ARTWORK): CC BY-NC-SA 4.0 —— 署名 (attribution) 必须保留以上完整创作链；
非商业性使用 (non-commercial only)；衍生作品必须以相同方式共享 (share-alike)。

Software code is covered by LICENSE (MIT). Artwork copyright remains with the
respective authors above, including embedded and transformed copies.

