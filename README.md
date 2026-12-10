# TimeSync —— TrafficMonitor 时间同步插件

自动通过 NTP/HTTP 同步电脑时间的 TrafficMonitor 插件。

## 功能

- **自动同步**：按设置的间隔（10秒~1小时）自动校时，偏差超过 1 秒才校正系统时间（可在设置里关闭自动校时，只做显示）
- **手动同步**：设置对话框内"立即同步"按钮，或在 TrafficMonitor 主窗口右键菜单中选择"立即同步时间"
- **时间对比**：设置对话框实时显示 *系统时间 / 网络时间 / 偏差 / 上次同步状态*
- **服务器管理**：默认内置 `ntp.aliyun.com`（NTP 优先，UDP 123 不可达时自动 HTTP 回退），可自行添加/删除服务器（如 `time.windows.com`、`cn.ntp.org.cn`）
- **仪表盘显示**：提供三个显示项目 —— 系统时间、网络时间、时间偏差

## 使用

1. 用 Visual Studio 打开 `TimeSync.sln`，生成 `TimeSync.dll`（x64/x86 均可）
2. 将生成的 `TimeSync.dll` 复制到 TrafficMonitor 安装目录的 `Plugins` 文件夹
3. 在 TrafficMonitor 的插件设置中启用本插件，在任务栏/主窗口添加显示项目：
   - 系统时间 / 网络时间 / 时间偏差

> 自动校时需要管理员权限，请以管理员身份运行 TrafficMonitor。

## 配置文件

插件首次运行时在 TrafficMonitor 配置目录生成 `TimeSync.ini`：

```ini
[config]
auto_sync=1
auto_adjust=1
interval_seconds=300
ntp_servers=ntp.aliyun.com
http_servers=www.baidu.com

[status]
last_ok=1
last_offset_x100=8372
last_sync=19:37:40 ntp.aliyun.com
last_error=
```

- `ntp_servers`：逗号分隔的 NTP 服务器列表
- `http_servers`：NTP 全部失败时的 HTTP 回退服务器（读取服务器 `Date` 响应头，所有网站都支持）
- `auto_adjust=0` 可关闭自动校时（仅显示偏差，手动校正）

## 编译

依赖：MSVC v143 工具集 + Windows SDK 10（无需 MFC，纯 Win32 实现）。

```
MSBuild TimeSync.sln -p:Configuration=Release -p:Platform=x64
```

输出：`Bin\<Platform>\<Configuration>\TimeSync.dll`
