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

**Mac（推荐）**：装 theos 后
```bash
export THEOS=~/theos
cd plus && make clean && make package
# 产物在 packages/com.ninebot.autocast.plus_1.1.0_iphoneos-arm64.deb
```

**手机端（roothide + NewTerm）**：
```bash
sudo -i
apt install make perl wget   # theos 依赖
git clone --recursive https://github.com/theos/theos.git /opt/theos
export THEOS=/opt/theos PATH=$PATH:$THEOS/bin
cd plus目录 && make clean && make package
```
手机端缺 SDK 时：`make SDK="iphoneos" TARGET=iphone`，或直接把 Mac 编好的 deb 传到手机装。

## 安装

```bash
dpkg -i com.ninebot.autocast.plus_1.1.0_iphoneos-arm64.deb
# postinst 自动 bootout 原版并加载 plus；原版包可保留作回退（卸载 plus 即恢复）
```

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

theos 用 `ent.plist`（platform-application + springboard.launchapplications + 无沙盒）以 adhoc 方式签名，与原版同级别，roothide 下即可用。若装后 `launchctl print` 显示 EXC_RESOURCE/signal 9，是 iOS 更新后信任缓存问题：重装本 deb（postinst 重跑签名链）即可。
