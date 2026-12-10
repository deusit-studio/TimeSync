#include "pch.h"
#include "OptionsDlg.h"
#include "TimeSync.h"
#include <time.h>

// 同步间隔选项（秒）
static const int g_intervals[] = { 10, 30, 60, 300, 600, 1800, 3600 };
static const wchar_t* g_interval_labels[] = { L"10秒", L"30秒", L"1分钟", L"5分钟", L"10分钟", L"30分钟", L"1小时" };

COptionsDlg::COptionsDlg()
{
}

// 把服务器列表写入组合框（显示 备注（host））
void COptionsDlg::LoadServers(HWND hCombo, const SettingData& data)
{
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < data.servers.size(); ++i)
    {
        std::wstring display;
        if (!data.servers[i].remark.empty())
        {
            display = data.servers[i].remark + L"（" + data.servers[i].host + L"）";
        }
        else
        {
            display = data.servers[i].host;
        }
        int idx = (int)SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)display.c_str());
        SendMessage(hCombo, CB_SETITEMDATA, idx, (LPARAM)i);
    }
}

INT_PTR COptionsDlg::ShowModal(void* hParent, SettingData& data)
{
    // 资源在插件DLL内，必须解析DLL自身句柄
    HMODULE hModule = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
        (LPCWSTR)reinterpret_cast<uintptr_t>(&ShowModal), &hModule);
    HINSTANCE inst = reinterpret_cast<HINSTANCE>(hModule);

    SettingData* pData = new SettingData(data);
    INT_PTR ret = DialogBoxParam(inst, MAKEINTRESOURCE(IDD_OPTIONS_DIALOG),
        (HWND)hParent, (DLGPROC)DialogProc, (LPARAM)pData);
    if (ret == IDOK)
    {
        data = *pData;
    }
    delete pData;
    if (ret >= 0)
    {
        return ret;
    }
    return IDCANCEL;
}

INT_PTR COptionsDlg::DialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_INITDIALOG:
    {
        SetProp(hDlg, L"Data", (HANDLE)lParam);
        InitControls(hDlg, *(SettingData*)lParam);
        RefreshComparison(hDlg);
        SetTimer(hDlg, 1, 1000, nullptr);
        return TRUE;
    }

    case WM_TIMER:
        if (wParam == 1)
        {
            RefreshComparison(hDlg);
        }
        return FALSE;

    case WM_COMMAND:
    {
        HWND hData = (HWND)GetProp(hDlg, L"Data");
        int notify = HIWORD(wParam);
        int ctrl_id = LOWORD(wParam);
        if (notify == BN_CLICKED)
        {
            if (ctrl_id == IDC_SYNC_NOW_BUTTON)
            {
                g_data.TryStartSync();
            }
            else if (ctrl_id == IDC_SERVER_CONFIG_BUTTON)
            {
                // 打开服务器配置弹窗
                SettingData* data = (SettingData*)hData;
                INT_PTR cfgRet = ShowServerConfigDialog(hDlg, *data);
                if (cfgRet == IDOK)
                {
                    // 刷新服务器列表
                    HWND hCombo = GetDlgItem(hDlg, IDC_SERVER_COMBO);
                    LoadServers(hCombo, *data);
                    int count = (int)SendMessage(hCombo, CB_GETCOUNT, 0, 0);
                    if (count > 0)
                    {
                        SendMessage(hCombo, CB_SETCURSEL, 0, 0);
                    }
                }
            }
            else if (ctrl_id == IDC_HELP_BUTTON)
            {
                MessageBox(hDlg, g_data.StringRes(IDS_HELP_TEXT).c_str(),
                    g_data.StringRes(IDS_HELP).c_str(), MB_OK | MB_ICONINFORMATION);
            }
            else if (ctrl_id == IDOK || ctrl_id == IDCANCEL)
            {
                KillTimer(hDlg, 1);
                RemoveProp(hDlg, L"Data");
                if (ctrl_id == IDOK)
                {
                    SaveControls(hDlg, *(SettingData*)hData);
                }
                EndDialog(hDlg, ctrl_id);
                return TRUE;
            }
        }
        break;
    }

    case WM_DESTROY:
        KillTimer(hDlg, 1);
        RemoveProp(hDlg, L"Data");
        break;
    }
    return FALSE;
}

void COptionsDlg::InitControls(HWND hDlg, SettingData& data)
{
    CheckDlgButton(hDlg, IDC_AUTO_SYNC_CHECK, data.auto_sync ? BST_CHECKED : BST_UNCHECKED);

    HWND hCombo = GetDlgItem(hDlg, IDC_INTERVAL_COMBO);
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);
    int select = -1;
    for (int i = 0; i < 7; ++i)
    {
        SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)g_interval_labels[i]);
        SendMessage(hCombo, CB_SETITEMDATA, i, (LPARAM)g_intervals[i]);
        if (g_intervals[i] == data.interval_seconds)
        {
            select = i;
        }
    }
    if (select < 0)
    {
        select = 3;
        data.interval_seconds = g_intervals[select];
    }
    SendMessage(hCombo, CB_SETCURSEL, select, 0);

    LoadServers(GetDlgItem(hDlg, IDC_SERVER_COMBO), data);
    int count = (int)SendMessage(GetDlgItem(hDlg, IDC_SERVER_COMBO), CB_GETCOUNT, 0, 0);
    if (count > 0)
    {
        SendMessage(GetDlgItem(hDlg, IDC_SERVER_COMBO), CB_SETCURSEL, 0, 0);
    }
}

void COptionsDlg::SaveControls(HWND hDlg, SettingData& data)
{
    data.auto_sync = (IsDlgButtonChecked(hDlg, IDC_AUTO_SYNC_CHECK) == BST_CHECKED);

    HWND hCombo = GetDlgItem(hDlg, IDC_INTERVAL_COMBO);
    int sel = (int)SendMessage(hCombo, CB_GETCURSEL, 0, 0);
    if (sel >= 0)
    {
        data.interval_seconds = (int)SendMessage(hCombo, CB_GETITEMDATA, sel, 0);
    }
    if (data.interval_seconds < 10)
    {
        data.interval_seconds = 10;
    }

    // 服务器列表从组合框读回（已含备注，通过ConfigDialog编辑）
    HWND hServer = GetDlgItem(hDlg, IDC_SERVER_COMBO);
    int count = (int)SendMessage(hServer, CB_GETCOUNT, 0, 0);
    if (count == 0)
    {
        return; // 保留原列表不变
    }
    // 组合框的ItemData存的是原servers索引，列表内容已在ConfigDialog中更新到data
    // 这里不需要再读，因为ConfigDialog直接修改了data->servers
    // 但如果用户没打开ConfigDialog，列表内容就是InitControls加载的，不需要回写
}

// ------------------------------------------------------------ 对比显示
void COptionsDlg::RefreshComparison(HWND hDlg)
{
    SYSTEMTIME st{};
    GetLocalTime(&st);
    SetDlgItemText(hDlg, IDC_SYS_TIME_STATIC, CDataManager::FormatSystemTime(st).c_str());

    double net_base = -1.0, last_offset = 0.0;
    bool last_ok = false, sync_running = false;
    std::wstring last_sync_str, last_error;
    {
        EnterCriticalSection(&g_data.m_cs);
        net_base = g_data.m_network_base_unix;
        last_offset = g_data.m_last_offset;
        last_ok = g_data.m_last_sync_ok;
        last_sync_str = g_data.m_last_sync_str;
        last_error = g_data.m_last_error;
        sync_running = g_data.m_sync_running;
        LeaveCriticalSection(&g_data.m_cs);
    }

    std::wstring net_time = L"--:--:--";
    if (net_base >= 0.0)
    {
        // 用QPC单调时钟算流逝，手动改系统时间不影响网络时间展示
        double elapsed = g_data.ElapsedSinceSyncSec();
        double net_now = net_base + elapsed;
        long long utc_ticks = (long long)(net_now * 10000000.0) + 116444736000000000LL;
        FILETIME ft_utc{};
        ft_utc.dwLowDateTime = (DWORD)(utc_ticks & 0xFFFFFFFF);
        ft_utc.dwHighDateTime = (DWORD)(utc_ticks >> 32);
        FILETIME ft_net_local{};
        FileTimeToLocalFileTime(&ft_utc, &ft_net_local);
        SYSTEMTIME net_st{};
        FileTimeToSystemTime(&ft_net_local, &net_st);
        net_time = CDataManager::FormatSystemTime(net_st);
    }
    SetDlgItemText(hDlg, IDC_NET_TIME_STATIC, net_time.c_str());

    std::wstring offset_text;
    if (last_ok)
    {
        wchar_t buf[64];
        if (last_offset >= 0)
        {
            swprintf_s(buf, L"+%.2f秒", last_offset);
        }
        else
        {
            swprintf_s(buf, L"%.2f秒", last_offset);
        }
        offset_text = buf;
    }
    else
    {
        offset_text = L"--";
    }
    SetDlgItemText(hDlg, IDC_OFFSET_STATIC, offset_text.c_str());

    std::wstring sync_info;
    if (sync_running)
    {
        sync_info = L"正在同步...";
    }
    else if (!last_sync_str.empty())
    {
        sync_info = last_sync_str;
        if (!last_error.empty())
        {
            sync_info += L"\r\n" + last_error;
        }
    }
    else if (!last_error.empty())
    {
        sync_info = last_error;
    }
    else
    {
        sync_info = L"尚未同步";
    }
    SetDlgItemText(hDlg, IDC_LAST_SYNC_STATIC, sync_info.c_str());

    EnableWindow(GetDlgItem(hDlg, IDC_SYNC_NOW_BUTTON), !sync_running);
}

// ============================================================ 服务器配置弹窗

// 前置声明
static INT_PTR CALLBACK ServerConfigProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);

// 服务器配置弹窗：编辑/添加/删除服务器（含备注）
INT_PTR COptionsDlg::ShowServerConfigDialog(HWND hParent, SettingData& data)
{
    HMODULE hModule = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
        (LPCWSTR)reinterpret_cast<uintptr_t>(&ShowServerConfigDialog), &hModule);
    HINSTANCE inst = reinterpret_cast<HINSTANCE>(hModule);

    SettingData* pData = new SettingData(data);
    INT_PTR ret = DialogBoxParam(inst, MAKEINTRESOURCE(IDD_SERVER_CONFIG_DIALOG),
        hParent, (DLGPROC)ServerConfigProc, (LPARAM)pData);
    if (ret == IDOK)
    {
        data = *pData;
    }
    delete pData;
    return ret >= 0 ? ret : IDCANCEL;
}

static void ScLoadList(HWND hList, const SettingData& data)
{
    SendMessage(hList, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < data.servers.size(); ++i)
    {
        std::wstring display;
        if (!data.servers[i].remark.empty())
        {
            display = data.servers[i].remark + L"（" + data.servers[i].host + L"）";
        }
        else
        {
            display = data.servers[i].host;
        }
        int idx = (int)SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)display.c_str());
        SendMessage(hList, LB_SETITEMDATA, idx, (LPARAM)i);
    }
}

static void ScFillFields(HWND hList, SettingData& data)
{
    int sel = (int)SendMessage(hList, LB_GETCURSEL, 0, 0);
    if (sel < 0) return;
    int idx = (int)SendMessage(hList, LB_GETITEMDATA, sel, 0);
    if (idx < 0 || (size_t)idx >= data.servers.size()) return;
    SetDlgItemText(GetParent(hList), IDC_SC_HOST_EDIT, data.servers[idx].host.c_str());
    SetDlgItemText(GetParent(hList), IDC_SC_REMARK_EDIT, data.servers[idx].remark.c_str());
}

static INT_PTR CALLBACK ServerConfigProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_INITDIALOG:
    {
        SetProp(hDlg, L"Data", (HANDLE)lParam);
        HWND hList = GetDlgItem(hDlg, IDC_SC_LIST);
        ScLoadList(hList, *(SettingData*)lParam);
        SendMessage(hList, LB_SETCURSEL, 0, 0);
        ScFillFields(hList, *(SettingData*)lParam);
        return TRUE;
    }

    case WM_COMMAND:
    {
        int ctrl_id = LOWORD(wParam);
        int notify = HIWORD(wParam);
        SettingData* data = (SettingData*)GetProp(hDlg, L"Data");

        if (notify == LBN_SELCHANGE && ctrl_id == IDC_SC_LIST)
        {
            ScFillFields(GetDlgItem(hDlg, IDC_SC_LIST), *data);
            return FALSE;
        }

        if (notify == BN_CLICKED)
        {
            if (ctrl_id == IDC_SC_ADD_BUTTON)
            {
                wchar_t host[256] = {}, remark[256] = {};
                GetDlgItemText(hDlg, IDC_SC_HOST_EDIT, host, 255);
                GetDlgItemText(hDlg, IDC_SC_REMARK_EDIT, remark, 255);
                // 去协议前缀/端口
                std::wstring h = host;
                size_t pos = h.find(L"://");
                if (pos != std::wstring::npos) h = h.substr(pos + 3);
                pos = h.find(L":");
                if (pos != std::wstring::npos) h = h.substr(0, pos);
                while (!h.empty() && (h.front()==L' '||h.front()==L'\t')) h.erase(h.begin());
                while (!h.empty() && (h.back()==L' '||h.back()==L'\t')) h.pop_back();
                if (h.empty())
                {
                    MessageBox(hDlg, L"请输入主机名", L"提示", MB_OK | MB_ICONINFORMATION);
                    return FALSE;
                }
                // 去重
                for (size_t i = 0; i < data->servers.size(); ++i)
                {
                    if (_wcsicmp(data->servers[i].host.c_str(), h.c_str()) == 0)
                    {
                        MessageBox(hDlg, L"该服务器已存在", L"提示", MB_OK | MB_ICONINFORMATION);
                        return FALSE;
                    }
                }
                ServerEntry entry;
                entry.host = h;
                entry.remark = remark;
                data->servers.push_back(entry);
                HWND hList = GetDlgItem(hDlg, IDC_SC_LIST);
                ScLoadList(hList, *data);
                int cnt = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
                SendMessage(hList, LB_SETCURSEL, cnt - 1, 0);
                ScFillFields(hList, *data);
                SetDlgItemText(hDlg, IDC_SC_HOST_EDIT, L"");
                SetDlgItemText(hDlg, IDC_SC_REMARK_EDIT, L"");
                SetFocus(GetDlgItem(hDlg, IDC_SC_HOST_EDIT));
                return FALSE;
            }

            if (ctrl_id == IDC_SC_MODIFY_BUTTON)
            {
                HWND hList = GetDlgItem(hDlg, IDC_SC_LIST);
                int sel = (int)SendMessage(hList, LB_GETCURSEL, 0, 0);
                if (sel < 0) return FALSE;
                int idx = (int)SendMessage(hList, LB_GETITEMDATA, sel, 0);
                if (idx < 0 || (size_t)idx >= data->servers.size()) return FALSE;
                wchar_t host[256] = {}, remark[256] = {};
                GetDlgItemText(hDlg, IDC_SC_HOST_EDIT, host, 255);
                GetDlgItemText(hDlg, IDC_SC_REMARK_EDIT, remark, 255);
                std::wstring h = host;
                size_t pos = h.find(L"://");
                if (pos != std::wstring::npos) h = h.substr(pos + 3);
                pos = h.find(L":");
                if (pos != std::wstring::npos) h = h.substr(0, pos);
                while (!h.empty() && (h.front()==L' '||h.front()==L'\t')) h.erase(h.begin());
                while (!h.empty() && (h.back()==L' '||h.back()==L'\t')) h.pop_back();
                if (h.empty())
                {
                    MessageBox(hDlg, L"请输入主机名", L"提示", MB_OK | MB_ICONINFORMATION);
                    return FALSE;
                }
                data->servers[idx].host = h;
                data->servers[idx].remark = remark;
                ScLoadList(hList, *data);
                SendMessage(hList, LB_SETCURSEL, idx, 0);
                ScFillFields(hList, *data);
                return FALSE;
            }

            if (ctrl_id == IDC_SC_DELETE_BUTTON)
            {
                HWND hList = GetDlgItem(hDlg, IDC_SC_LIST);
                int sel = (int)SendMessage(hList, LB_GETCURSEL, 0, 0);
                if (sel < 0) return FALSE;
                int idx = (int)SendMessage(hList, LB_GETITEMDATA, sel, 0);
                if (idx >= 0 && (size_t)idx < data->servers.size())
                {
                    data->servers.erase(data->servers.begin() + idx);
                    ScLoadList(hList, *data);
                    int cnt = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
                    if (cnt > 0) SendMessage(hList, LB_SETCURSEL, 0, 0);
                    ScFillFields(hList, *data);
                }
                return FALSE;
            }

            if (ctrl_id == IDOK || ctrl_id == IDCANCEL)
            {
                RemoveProp(hDlg, L"Data");
                EndDialog(hDlg, ctrl_id);
                return TRUE;
            }
        }
        break;
    }
    }
    return FALSE;
}
