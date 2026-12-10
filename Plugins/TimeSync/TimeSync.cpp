#include "pch.h"
#include "TimeSync.h"
#include "DataManager.h"
#include "PluginItems.h"
#include "OptionsDlg.h"
#include <time.h>

CTimeSync CTimeSync::m_instance;

CTimeSync::CTimeSync()
{
}

CTimeSync& CTimeSync::Instance()
{
    return m_instance;
}

IPluginItem* CTimeSync::GetItem(int index)
{
    static CPluginItemSystemTime item_sys_time;
    static CPluginItemNetworkTime item_net_time;
    static CPluginItemOffset item_offset;
    switch (index)
    {
    case 0:
        return &item_sys_time;
    case 1:
        return &item_net_time;
    case 2:
        return &item_offset;
    default:
        break;
    }
    return nullptr;
}

void CTimeSync::DataRequired()
{
    SYSTEMTIME st{};
    GetLocalTime(&st);

    double local_unix = 0.0;
    {
        FILETIME ft{};
        GetSystemTimePreciseAsFileTime(&ft);
        ULARGE_INTEGER li{};
        li.LowPart = ft.dwLowDateTime;
        li.HighPart = ft.dwHighDateTime;
        local_unix = (double)li.QuadPart / 10000000.0 - 11644473600.0;
    }

    // 线程安全快照
    double net_base = -1.0, sync_local = -1.0, last_offset = 0.0;
    bool last_ok = false;
    bool sync_running = false;
    bool auto_sync = false;
    int interval = 300;
    {
        EnterCriticalSection(&g_data.m_cs);
        net_base = g_data.m_network_base_unix;
        sync_local = g_data.m_sync_local_unix;
        last_offset = g_data.m_last_offset;
        last_ok = g_data.m_last_sync_ok;
        sync_running = g_data.m_sync_running;
        auto_sync = g_data.m_setting_data.auto_sync;
        interval = g_data.m_setting_data.interval_seconds;
        LeaveCriticalSection(&g_data.m_cs);
    }

    // 自动同步：到达间隔（或首次）时启动同步线程
    if (auto_sync)
    {
        static double last_check_unix = -1.0;
        if (last_check_unix < 0.0 || (local_unix - last_check_unix) >= 1.0)
        {
            last_check_unix = local_unix;
            bool need_sync = (sync_local < 0.0) ||              // 从未同步
                ((local_unix - sync_local) >= interval);       // 到达间隔
            if (need_sync && !sync_running)
            {
                g_data.TryStartSync();
            }
        }
    }

    // 系统时间
    g_data.m_cur_sys_time = CDataManager::FormatSystemTime(st);

    // 网络时间 = 同步基线 + 单调流逝（QPC，手动改系统时间不影响）
    if (net_base >= 0.0)
    {
        double elapsed = g_data.ElapsedSinceSyncSec();
        double net_now = net_base + elapsed;
        // Unix秒 → UTC FILETIME → 本地FILETIME → SYSTEMTIME
        long long utc_ticks = (long long)(net_now * 10000000.0) + 116444736000000000LL;
        FILETIME ft_utc{};
        ft_utc.dwLowDateTime = (DWORD)(utc_ticks & 0xFFFFFFFF);
        ft_utc.dwHighDateTime = (DWORD)(utc_ticks >> 32);
        FILETIME ft_local{};
        FileTimeToLocalFileTime(&ft_utc, &ft_local);
        SYSTEMTIME net_st{};
        FileTimeToSystemTime(&ft_local, &net_st);
        g_data.m_cur_net_time = CDataManager::FormatSystemTime(net_st);
    }
    else
    {
        g_data.m_cur_net_time = L"--:--:--";
    }

    // 偏差显示
    if (last_ok)
    {
        wchar_t buf[64];
        if (last_offset >= 0)
        {
            swprintf_s(buf, L"+%.2fs", last_offset);
        }
        else
        {
            swprintf_s(buf, L"%.2fs", last_offset);
        }
        g_data.m_cur_offset = buf;
    }
    else
    {
        g_data.m_cur_offset = L"--";
    }
}

const wchar_t* CTimeSync::GetInfo(PluginInfoIndex index)
{
    static std::wstring str;
    switch (index)
    {
    case TMI_NAME:
        str = g_data.StringRes(IDS_PLUGIN_NAME);
        return str.c_str();
    case TMI_DESCRIPTION:
        str = g_data.StringRes(IDS_PLUGIN_DESCRIPTION);
        return str.c_str();
    case TMI_AUTHOR:
        return L"deusit";
    case TMI_COPYRIGHT:
        return L"Copyright (C) 2026";
    case TMI_VERSION:
        return L"1.00";
    case ITMPlugin::TMI_URL:
        return L"https://gitee.com/zhongyang219/TrafficMonitorPlugins";
    default:
        break;
    }
    return L"";
}

ITMPlugin::OptionReturn CTimeSync::ShowOptionsDialog(void* hParent)
{
    SettingData data = g_data.m_setting_data;
    if (COptionsDlg::ShowModal(hParent, data) == IDOK)
    {
        EnterCriticalSection(&g_data.m_cs);
        g_data.m_setting_data = data;
        LeaveCriticalSection(&g_data.m_cs);
        g_data.SaveConfig();
        return ITMPlugin::OR_OPTION_CHANGED;
    }
    return ITMPlugin::OR_OPTION_UNCHANGED;
}

void CTimeSync::OnExtenedInfo(ExtendedInfoIndex index, const wchar_t* data)
{
    switch (index)
    {
    case ITMPlugin::EI_CONFIG_DIR:
        g_data.LoadConfig(std::wstring(data));
        break;
    default:
        break;
    }
}

void* CTimeSync::GetPluginIcon()
{
    return g_data.GetIcon(IDI_ICON1);
}

// ------------------------------------------------------------ 插件命令
int CTimeSync::GetCommandCount()
{
    return 1;
}

const wchar_t* CTimeSync::GetCommandName(int command_index)
{
    if (command_index == 0)
    {
        static std::wstring name = g_data.StringRes(IDS_CMD_SYNC_NOW);
        return name.c_str();
    }
    return nullptr;
}

int CTimeSync::IsCommandChecked(int command_index)
{
    return 0;
}

void CTimeSync::OnPluginCommand(int command_index, void* hWnd, void* para)
{
    if (command_index == 0)
    {
        TriggerManualSync();
    }
}

void CTimeSync::TriggerManualSync()
{
    g_data.TryStartSync();
}

ITMPlugin* TMPluginGetInstance()
{
    return &CTimeSync::Instance();
}
