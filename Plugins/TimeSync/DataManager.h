#pragma once
#include <time.h>
#include "resource.h"

/**
 * 配置与运行时共享数据中心（单例）
 * 负责 ini 读写、同步状态保存，供插件各显示项目与同步线程共享。
 */
#define g_data CDataManager::Instance()

// 本地时区偏移（秒，UTC以西为正；东八区为-28800）
static inline double GetTimezoneWestSec()
{
    long tz = 0;
    _get_timezone(&tz);
    return (double)tz;
}

struct ServerEntry
{
    std::wstring host;       // 服务器主机名
    std::wstring remark;     // 备注（如“阿里云”“微软”等）
};

struct SettingData
{
    bool auto_sync{ true };          // 是否启用自动同步
    bool auto_adjust{ true };        // 同步成功后是否自动设置系统时间
    int interval_seconds{ 300 };     // 自动同步间隔（秒）
    std::vector<ServerEntry> servers;         // NTP 服务器列表（带备注）
    std::vector<std::wstring> http_servers;    // HTTP回退服务器列表
};

class CDataManager
{
private:
    CDataManager();
    ~CDataManager();

public:
    static CDataManager& Instance();

    void LoadConfig(const std::wstring& config_dir);
    void SaveConfig() const;
    // 根据资源id获取一个字符串资源（UTF-16）
    std::wstring StringRes(UINT id);
    int DPI(int pixel);
    HICON GetIcon(UINT id);

    // ---- 共享运行时数据（访问时需持锁 m_cs）----
    CRITICAL_SECTION m_cs;

    // 配置（由对话框在OnOK后直接修改，保存时写ini）
    SettingData m_setting_data;

    // 运行时状态
    double m_network_base_unix{ -1.0 };  // 上次同步成功时的网络时间（Unix秒）
    double m_sync_local_unix{ -1.0 };    // 上次同步成功时的本地时钟（Unix秒）
    double m_last_offset{ 0.0 };         // 上次测量到的偏差（网络-系统，秒）
    bool m_last_sync_ok{ false };        // 上次同步是否成功
    bool m_sync_running{ false };        // 同步线程是否在运行
    std::wstring m_last_sync_str;        // 上次同步时间文本
    std::wstring m_last_error;           // 上次同步错误信息（成功时为空）

    // 单调时钟（QueryPerformanceCounter）：追踪真实流逝时间，与系统时钟解耦
    // 手动改系统时间后网络时间展示不受影响
    LARGE_INTEGER m_sync_qpc{};
    LARGE_INTEGER m_qpc_frequency{};
    bool m_qpc_init{ false };

    // 供显示项目使用的当前值（DataRequired中更新）
    std::wstring m_cur_sys_time;
    std::wstring m_cur_net_time;
    std::wstring m_cur_offset;

    // ---- 同步控制 ----
    // 尝试启动一次同步线程；返回false表示已有同步在进行
    bool TryStartSync();

    // 系统时间字符串 HH:mm:ss（同步线程使用）
    static std::wstring FormatSystemTime(const SYSTEMTIME& t);

    // 距上次同步的真实流逝秒数（用QPC单调时钟，不受手动改系统时间影响）
    double ElapsedSinceSyncSec() const;

private:
    static CDataManager m_instance;
    std::wstring m_config_path;
    int m_dpi{ 96 };
    HINSTANCE m_hInst{ nullptr };
    std::map<UINT, HICON> m_icons;
};
