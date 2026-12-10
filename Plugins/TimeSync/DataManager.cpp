#include "pch.h"
#include "DataManager.h"
#include "NTPClient.h"
#include <process.h>
#include <time.h>
#include <math.h>

// 内置公共NTP服务器默认列表
static void LoadDefaultServers(std::vector<ServerEntry>& out)
{
    out.clear();
    struct DefaultServer { const wchar_t* host; const wchar_t* remark; };
    static const DefaultServer defaults[] = {
        { L"ntp.ntsc.ac.cn",        L"中国科学院国家授时中心" },
        { L"ntp.aliyun.com",        L"阿里云" },
        { L"ntp.tencent.com",       L"腾讯云" },
        { L"time.myhuaweicloud.com", L"华为云" },
        { L"ntp1.edu.cn",           L"教育网1" },
        { L"ntp2.edu.cn",           L"教育网2" },
        { L"ntp1.cernet.edu.cn",    L"CERNET1" },
        { L"ntp2.cernet.edu.cn",    L"CERNET2" },
        { L"time.google.com",       L"Google" },
        { L"time.windows.com",      L"微软" },
        { L"time.apple.com",        L"苹果" },
    };
    for (const auto& d : defaults)
    {
        ServerEntry entry;
        entry.host = d.host;
        entry.remark = d.remark;
        out.push_back(entry);
    }
}

CDataManager CDataManager::m_instance;

CDataManager::CDataManager()
{
    // 插件DLL自身的模块句柄（资源所在模块，而非主程序）
    // 必须传模块内任意数据/函数的地址，不能传成员函数指针
    HMODULE hModule = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
        (LPCWSTR)reinterpret_cast<uintptr_t>(&m_instance), &hModule);
    m_hInst = reinterpret_cast<HINSTANCE>(hModule);
    InitializeCriticalSection(&m_cs);

    // 初始化单调时钟频率
    QueryPerformanceFrequency(&m_qpc_frequency);

    LoadDefaultServers(m_setting_data.servers);
    if (m_setting_data.http_servers.empty())
    {
        m_setting_data.http_servers.push_back(L"www.baidu.com");
    }
}

CDataManager::~CDataManager()
{
    DeleteCriticalSection(&m_cs);
    SaveConfig();
}

CDataManager& CDataManager::Instance()
{
    return m_instance;
}

void CDataManager::LoadConfig(const std::wstring& config_dir)
{
    // 配置文件放在TrafficMonitor配置目录下
    m_config_path = L"TimeSync.ini";
    if (!config_dir.empty())
    {
        std::wstring dir = config_dir;
        // 确保目录以分隔符结尾
        if (dir.back() != L'\\' && dir.back() != L'/')
        {
            dir += L"\\";
        }
        m_config_path = dir + L"TimeSync.ini";
    }

    wchar_t buf[512] = {};

    m_setting_data.auto_sync = (GetPrivateProfileInt(L"config", L"auto_sync", 1, m_config_path.c_str()) != 0);
    m_setting_data.auto_adjust = (GetPrivateProfileInt(L"config", L"auto_adjust", 1, m_config_path.c_str()) != 0);
    m_setting_data.interval_seconds = GetPrivateProfileInt(L"config", L"interval_seconds", 300, m_config_path.c_str());
    if (m_setting_data.interval_seconds < 10)
    {
        m_setting_data.interval_seconds = 10;
    }

    // NTP服务器列表（格式：host|备注,host|备注）
    GetPrivateProfileString(L"config", L"ntp_servers", L"", buf, 1023, m_config_path.c_str());
    std::wstring s(buf);
    m_setting_data.servers.clear();
    if (!s.empty())
    {
        size_t pos = 0;
        while (pos <= s.length())
        {
            size_t comma = s.find(L',', pos);
            std::wstring item = (comma == std::wstring::npos) ? s.substr(pos) : s.substr(pos, comma - pos);
            if (!item.empty())
            {
                ServerEntry entry;
                size_t pipe = item.find(L'|');
                if (pipe != std::wstring::npos)
                {
                    entry.host = item.substr(0, pipe);
                    entry.remark = item.substr(pipe + 1);
                }
                else
                {
                    entry.host = item;
                }
                if (!entry.host.empty())
                {
                    m_setting_data.servers.push_back(entry);
                }
            }
            if (comma == std::wstring::npos)
            {
                break;
            }
            pos = comma + 1;
        }
    }
    // 旧格式（所有条目都无备注的遗留配置）或空列表 → 用默认服务器列表
    bool all_legacy = !m_setting_data.servers.empty();
    for (const auto& e : m_setting_data.servers)
    {
        if (!e.remark.empty())
        {
            all_legacy = false; // 任一条目有备注说明是新格式，尊重用户配置
            break;
        }
    }
    if (m_setting_data.servers.empty() || all_legacy)
    {
        LoadDefaultServers(m_setting_data.servers);
    }

    // HTTP回退服务器列表
    GetPrivateProfileString(L"config", L"http_servers", L"", buf, 511, m_config_path.c_str());
    s = buf;
    m_setting_data.http_servers.clear();
    if (!s.empty())
    {
        size_t pos = 0;
        while (pos <= s.length())
        {
            size_t comma = s.find(L',', pos);
            std::wstring item = (comma == std::wstring::npos) ? s.substr(pos) : s.substr(pos, comma - pos);
            if (!item.empty())
            {
                m_setting_data.http_servers.push_back(item);
            }
            if (comma == std::wstring::npos)
            {
                break;
            }
            pos = comma + 1;
        }
    }
    if (m_setting_data.http_servers.empty())
    {
        m_setting_data.http_servers.push_back(L"www.baidu.com");
    }

    m_last_sync_ok = (GetPrivateProfileInt(L"status", L"last_ok", 0, m_config_path.c_str()) != 0);
    m_last_offset = GetPrivateProfileInt(L"status", L"last_offset_x100", 0, m_config_path.c_str()) / 100.0;
    GetPrivateProfileString(L"status", L"last_sync", L"", buf, 511, m_config_path.c_str());
    m_last_sync_str = buf;
    GetPrivateProfileString(L"status", L"last_error", L"", buf, 511, m_config_path.c_str());
    m_last_error = buf;
}

static void WritePrivateProfileDouble(const wchar_t* app, const wchar_t* key, double value, const std::wstring& path)
{
    wchar_t buff[64];
    swprintf_s(buff, 64, L"%.2f", value);
    WritePrivateProfileString(app, key, buff, path.c_str());
}

void CDataManager::SaveConfig() const
{
    // 服务器列表（格式：host|备注,host|备注）
    std::wstring ntp_list, http_list;
    for (size_t i = 0; i < m_setting_data.servers.size(); ++i)
    {
        if (i > 0) ntp_list += L",";
        ntp_list += m_setting_data.servers[i].host;
        if (!m_setting_data.servers[i].remark.empty())
        {
            ntp_list += L"|" + m_setting_data.servers[i].remark;
        }
    }
    for (size_t i = 0; i < m_setting_data.http_servers.size(); ++i)
    {
        if (i > 0) http_list += L",";
        http_list += m_setting_data.http_servers[i];
    }
    WritePrivateProfileString(L"config", L"auto_sync", m_setting_data.auto_sync ? L"1" : L"0", m_config_path.c_str());
    WritePrivateProfileString(L"config", L"auto_adjust", m_setting_data.auto_adjust ? L"1" : L"0", m_config_path.c_str());
    wchar_t buff[16];
    swprintf_s(buff, L"%d", m_setting_data.interval_seconds);
    WritePrivateProfileString(L"config", L"interval_seconds", buff, m_config_path.c_str());
    WritePrivateProfileString(L"config", L"ntp_servers", ntp_list.c_str(), m_config_path.c_str());
    WritePrivateProfileString(L"config", L"http_servers", http_list.c_str(), m_config_path.c_str());

    WritePrivateProfileString(L"status", L"last_ok", m_last_sync_ok ? L"1" : L"0", m_config_path.c_str());
    WritePrivateProfileDouble(L"status", L"last_offset_x100", m_last_offset * 100.0, m_config_path.c_str());
    WritePrivateProfileString(L"status", L"last_sync", m_last_sync_str.c_str(), m_config_path.c_str());
    WritePrivateProfileString(L"status", L"last_error", m_last_error.c_str(), m_config_path.c_str());
}

std::wstring CDataManager::StringRes(UINT id)
{
    wchar_t buffer[256] = {};
    int len = LoadStringW(m_hInst, id, buffer, 255);
    if (len <= 0)
    {
        return L"";
    }
    return std::wstring(buffer);
}

int CDataManager::DPI(int pixel)
{
    return m_dpi * pixel / 96;
}

HICON CDataManager::GetIcon(UINT id)
{
    auto iter = m_icons.find(id);
    if (iter != m_icons.end())
    {
        return iter->second;
    }
    // 资源在插件DLL内，必须使用DLL自身模块句柄
    HICON hIcon = (HICON)LoadImage(m_hInst, MAKEINTRESOURCE(id), IMAGE_ICON, DPI(16), DPI(16), 0);
    m_icons[id] = hIcon;
    return hIcon;
}

std::wstring CDataManager::FormatSystemTime(const SYSTEMTIME& t)
{
    wchar_t buf[32];
    swprintf_s(buf, L"%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);
    return std::wstring(buf);
}

double CDataManager::ElapsedSinceSyncSec() const
{
    if (!m_qpc_init || m_qpc_frequency.QuadPart == 0)
    {
        return 0.0;
    }
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return (double)(now.QuadPart - m_sync_qpc.QuadPart) / (double)m_qpc_frequency.QuadPart;
}

// ------------------------------------------------------- 同步线程

// SYSTEMTIME 的秒/分加偏移后做借位/进位规范化
static void normalise_systemtime(SYSTEMTIME& t)
{
    int carry = t.wSecond / 60;
    t.wSecond -= carry * 60;
    t.wMinute += carry;
    carry = t.wMinute / 60;
    t.wMinute -= carry * 60;
    t.wHour += carry;
    while (t.wHour < 0) t.wHour += 24;
    while (t.wHour >= 24) t.wHour -= 24;
}

static
unsigned __stdcall SyncThreadEntry(void* param)
{
    CDataManager* data = static_cast<CDataManager*>(param);
    CNtpClient client;

    double unix_time = -1.0;
    bool ok = false;
    std::wstring used_server;

    std::vector<ServerEntry> ntp_servers;
    std::vector<std::wstring> http_servers;
    bool allow_adjust = false;
    {
        EnterCriticalSection(&data->m_cs);
        ntp_servers = data->m_setting_data.servers;
        http_servers = data->m_setting_data.http_servers;
        allow_adjust = data->m_setting_data.auto_adjust;
        LeaveCriticalSection(&data->m_cs);
    }

    // NTP服务器逐个尝试（失败自动回退HTTP）
    for (size_t i = 0; i < ntp_servers.size() && !ok; ++i)
    {
        if (client.QueryTime(ntp_servers[i].host, 2500, unix_time))
        {
            ok = true;
            used_server = ntp_servers[i].host;
            break;
        }
    }
    // NTP全失败且配置了HTTP回退服务器时逐个尝试
    if (!ok && !http_servers.empty())
    {
        for (size_t i = 0; i < http_servers.size() && !ok; ++i)
        {
            if (client.QueryHttp(http_servers[i], 2500, unix_time))
            {
                ok = true;
                used_server = http_servers[i];
                break;
            }
        }
    }

    double local_unix = -1.0;
    {
        FILETIME ft{};
        GetSystemTimePreciseAsFileTime(&ft);
        ULARGE_INTEGER li{};
        li.LowPart = ft.dwLowDateTime;
        li.HighPart = ft.dwHighDateTime;
        local_unix = (double)li.QuadPart / 10000000.0 - 11644473600.0;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::wstring sync_str = CDataManager::FormatSystemTime(st) + L" " + used_server;

    if (ok)
    {
        double offset = unix_time - local_unix;

        // 自动校时：仅当偏差超过阈值（1秒）才调整系统时间，避免频繁微调
        if (allow_adjust && fabs(offset) >= 1.0)
        {
            // 需要管理员权限；失败不致命
            HANDLE token = nullptr;
            if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
            {
                TOKEN_PRIVILEGES tp{};
                tp.PrivilegeCount = 1;
                if (LookupPrivilegeValue(nullptr, SE_SYSTEMTIME_NAME, &tp.Privileges[0].Luid))
                {
                    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
                    AdjustTokenPrivileges(token, FALSE, &tp, 0, nullptr, nullptr);
                }
                CloseHandle(token);
            }

            SYSTEMTIME local{};
            GetLocalTime(&local);
            local.wSecond += (int)floor(offset + 0.5);
            normalise_systemtime(local);
            SetLocalTime(&local);
        }
    }

    // 同步完成时刻的单调时钟（用于计算真实流逝，与系统时钟解耦）
    LARGE_INTEGER qpc_now{};
    QueryPerformanceCounter(&qpc_now);

    EnterCriticalSection(&data->m_cs);
    if (ok)
    {
        data->m_network_base_unix = unix_time;
        data->m_sync_local_unix = local_unix;
        data->m_last_offset = unix_time - local_unix;
        data->m_last_sync_ok = true;
        data->m_last_sync_str = sync_str;
        data->m_last_error.clear();
        data->m_sync_qpc = qpc_now;
        data->m_qpc_init = true;
    }
    else
    {
        data->m_last_sync_ok = false;
        data->m_last_error = L"所有服务器均不可用，请检查网络或更换服务器";
        data->m_last_sync_str = L"";
    }
    data->m_sync_running = false;
    LeaveCriticalSection(&data->m_cs);

    return 0;
}

bool CDataManager::TryStartSync()
{
    bool started = false;
    EnterCriticalSection(&m_cs);
    if (!m_sync_running)
    {
        m_sync_running = true;
        started = true;
    }
    LeaveCriticalSection(&m_cs);

    if (started)
    {
        // 线程句柄无需等待即可关闭，线程会继续运行
        uintptr_t handle = _beginthreadex(nullptr, 0, SyncThreadEntry, this, 0, nullptr);
        if (handle != 0)
        {
            CloseHandle((HANDLE)handle);
        }
    }
    return started;
}
