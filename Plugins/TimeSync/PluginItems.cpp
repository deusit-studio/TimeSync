#include "pch.h"
#include "PluginItems.h"
#include "DataManager.h"

// ---------------------------------------------------------------- 系统时间
CPluginItemSystemTime::CPluginItemSystemTime()
{
}

const wchar_t* CPluginItemSystemTime::GetItemName() const
{
    static std::wstring name = g_data.StringRes(IDS_ITEM_SYS_TIME);
    return name.c_str();
}

const wchar_t* CPluginItemSystemTime::GetItemId() const
{
    return L"sys_time";
}

const wchar_t* CPluginItemSystemTime::GetItemLableText() const
{
    static std::wstring label = g_data.StringRes(IDS_ITEM_SYS_TIME);
    return label.c_str();
}

const wchar_t* CPluginItemSystemTime::GetItemValueText() const
{
    static std::wstring value;
    value = g_data.m_cur_sys_time;
    return value.c_str();
}

const wchar_t* CPluginItemSystemTime::GetItemValueSampleText() const
{
    return L"00:00:00";
}

// ---------------------------------------------------------------- 网络时间
CPluginItemNetworkTime::CPluginItemNetworkTime()
{
}

const wchar_t* CPluginItemNetworkTime::GetItemName() const
{
    static std::wstring name = g_data.StringRes(IDS_ITEM_NET_TIME);
    return name.c_str();
}

const wchar_t* CPluginItemNetworkTime::GetItemId() const
{
    return L"net_time";
}

const wchar_t* CPluginItemNetworkTime::GetItemLableText() const
{
    static std::wstring label = g_data.StringRes(IDS_ITEM_NET_TIME);
    return label.c_str();
}

const wchar_t* CPluginItemNetworkTime::GetItemValueText() const
{
    static std::wstring value;
    value = g_data.m_cur_net_time;
    return value.c_str();
}

const wchar_t* CPluginItemNetworkTime::GetItemValueSampleText() const
{
    return L"00:00:00";
}

// ---------------------------------------------------------------- 偏差
CPluginItemOffset::CPluginItemOffset()
{
}

const wchar_t* CPluginItemOffset::GetItemName() const
{
    static std::wstring name = g_data.StringRes(IDS_ITEM_OFFSET);
    return name.c_str();
}

const wchar_t* CPluginItemOffset::GetItemId() const
{
    return L"offset";
}

const wchar_t* CPluginItemOffset::GetItemLableText() const
{
    static std::wstring label = g_data.StringRes(IDS_ITEM_OFFSET);
    return label.c_str();
}

const wchar_t* CPluginItemOffset::GetItemValueText() const
{
    static std::wstring value;
    value = g_data.m_cur_offset;
    return value.c_str();
}

const wchar_t* CPluginItemOffset::GetItemValueSampleText() const
{
    return L"+0.00s";
}
