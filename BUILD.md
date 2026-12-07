# Ninebot AutoCast Plus 构建与安装

修复版守护进程源码包。相对原版 deb 的改动：

| 原版缺陷 | plus 修复 |
|---|---|
| `--include-ambiguous` 有开关但 plist 不传 | 网段全部生效，`--nets` 任意增删 |
| 网段/bundle id 写死二进制 | 全部 plist 参数化，改配置零 patch |
| 触发一次闩锁，App 被杀不再拉 | `--relaunch=90`：在仪表网段内且 App 进程不在，每 90s 补拉 |
| 日志只在 syslog，"没有日志"假象 | syslog + `--logfile` 文件双通道带时间戳 |
| SBS 单一入口 | 优先 `...AndLaunchOptions`，回退老接口 |

## 构建（任选其一）

**GitHub Actions（零环境，推荐）**：仓库页 → Actions → "build-deb" → Run workflow，
约 2 分钟出 artifact `ninebot-autocast-plus-deb`，下载解压即得
`com.ninebot.autocast.plus_1.1.1_iphoneos-arm64e.deb`（arm64e Mach-O，adhoc 签名含 entitlements，已验证）。
CI 在 ubuntu runner 上交叉编译：clang + lld + xybp888 iOS SDK + ProcursusTeam/ldid。

**Mac（theos）**：
```bash
export THEOS=~/theos
make clean && make package
# 产物在 packages/ 下的 .deb
```

**手机端（roothide + NewTerm，理论可行，缺 SDK 时别折腾，直接用 CI 产物）**：
```bash
sudo -i
apt install make perl wget git
git clone --recursive https://github.com/theos/theos.git /opt/theos
export THEOS=/opt/theos PATH=$PATH:$THEOS/bin
cd 仓库目录 && make clean && make package
```

## 安装

```bash
dpkg -i com.ninebot.autocast.plus_1.1.1_iphoneos-arm64e.deb
# postinst 自动 bootout 原版并加载 plus；原版包可保留作回退（卸载 plus 即恢复）
```

> **roothide 注意**：包内必须保持 `Library/`、`usr/` 平铺（dpkg 自动映射进 /var/jb）。
> 不要给包内容套 `rootfs/` 前缀——/rootfs 是只读真实系统分区，会报
> `unable to create '/rootfs/...': Read-only file system`。
> 若之前装过半成品：`dpkg -r com.ninebot.autocast.plus` 后再装。

## 装后自检

```bash
pgrep -fl ninebotautocast
tail -5 /var/log/ninebotautocast.log
# 应看到: daemon started v1.1.0 bundle=com.zyfzsi.ninebotdash ... sbs=1
```

## 常用调参（改 plist 后 `launchctl kickstart -k system/com.ninebot.autocast.plus`）

- 新仪表换了网段：`--nets=192.168.49.,192.168.169.,192.168.1.,10.66.66.`
- 重签 IPA 换了 id：`--bundle-id=io.yourname.ninebotdash`
- App 可执行名不同（sysctl 进程名 ≤16 字符）：`--app-name=NinebotDash`
- 不想要补拉：`--relaunch=0`

## 签名说明

二进制在打包时已用 `ent.plist`（platform-application + springboard.launchapplications + 无沙盒）adhoc 签名（CI 里 ldid 完成，已校验签名 blob 含 entitlements），与原版同级别，roothide 下即可用。本 deb 自带授权文件于 `/usr/share/ninebot-autocast-plus/ent.plist`。若 iOS 大版本更新后进程被 signal 9：手机 NewTerm 里 `sudo` 执行一次
```bash
ldid -S/usr/share/ninebot-autocast-plus/ent.plist /usr/bin/ninebotautocast
launchctl kickstart -k system/com.ninebot.autocast.plus
```
或重新 dpkg -i 本 deb 亦可。
