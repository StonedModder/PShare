# PShare 简体中文分支

这是基于 StonedModder/PShare 的简体中文适配。

## 已适配

- PS5 端主导航、捕获、自动上传、上传目标、历史记录、设置与视频播放器。
- 常见状态、错误与提示。
- 手机 / PC 浏览器图库与设置页。
- 中文字体：构建时下载固定版本 Noto Sans CJK SC Regular / Medium，只烘焙本界面实际需要的字形。
- GitHub Actions：推送到 `zh-CN` 后自动测试、构建并上传安装包。

## 构建

```bash
make deps
make app
```

产物：

- `dist/PPSA99773.zip`
- `dist/pshared.elf`

## 上游

上游：StonedModder/PShare

本分支最初基于上游提交：

`45c1cc5f4e220a2328640bd478999edb70ae0cff`

PShare 与本适配遵循 GPL-3.0-or-later。
Noto Sans CJK 遵循 SIL Open Font License 1.1。
