# ninebot-autocast-plus

九号仪表（Ninebot 智能车机）CarPlay 式无感自动投屏的 iOS 后台拉起守护进程，加固版。

配套 App：[NinebotDash](https://github.com/zyfzsi/NinebotDash)。原版 `ninebot-autocast-roothide.deb` 的 7 处缺陷（详见 [BUILD.md](BUILD.md) 对照表）在本仓库全部修复。

## 功能

- 监听本机 IPv4 是否落入仪表热点网段（可配置多段）→ 后台拉起 NinebotDash → App 完成 BLE 直连 + H.264 推流
- **看门狗补拉**：在仪表网段内且 App 进程消失，每 90s 自动再拉（原版触发一次就哑）
- bundle id / 进程名 / 网段 / 轮询 / 日志路径全部 plist 参数化，零二进制 patch
- syslog + 带时间戳文件双通道日志，roothide 下日志在 `/var/jb/var/log/`

## 拿 deb（不用装 Mac）

1. 本仓库 **Actions** 页 → 最新一次 run → 下载 `ninebot-autocast-plus-deb`
2. 传到 iPhone → Installer/Sileo `dpkg -i` 安装，postinst 自动接管

## 装后自检 / 调参

见 [BUILD.md](BUILD.md)。核心一条：

```
tail -5 /var/log/ninebotautocast.log
# daemon started v1.1.1 bundle=com.zyfzsi.ninebotdash ... sbs=1
```

## 锁屏全自动的完整前提（App 侧，缺一条就不动）

1. App 内配对并成功连接过一次 BLE（解锁自动联动）
2. 「连上仪表 Wi-Fi 自动投屏」开
3. **「省电模式」关（默认开！开着它后台永远不检测 Wi-Fi）**
4. iOS：热点「自动加入」+ 关「私有无线局域网地址」+ 后台 App 刷新开 + 低电量模式关

## 许可

GPL-3.0（与 NinebotDash 一致）
