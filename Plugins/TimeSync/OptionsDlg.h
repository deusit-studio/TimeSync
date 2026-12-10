#pragma once
#include "DataManager.h"

/**
 * 设置对话框（纯Win32实现）：
 *  - 自动同步开关
 *  - 同步间隔选择
 *  - NTP/HTTP服务器列表（可增删）
 *  - 立即同步按钮
 *  - 系统时间 / 网络时间 / 偏差 对比显示
 */
class COptionsDlg
{
public:
    // 模态显示对话框；IDOK表示用户确认
    static INT_PTR ShowModal(void* hParent, SettingData& data);

    // 打开服务器配置弹窗（编辑/添加/删除服务器含备注）
    static INT_PTR ShowServerConfigDialog(HWND hParent, SettingData& data);

private:
    COptionsDlg();
    static INT_PTR DialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam);

    static void LoadServers(HWND hCombo, const SettingData& data);
    static void RefreshComparison(HWND hDlg);
    static void InitControls(HWND hDlg, SettingData& data);
    static void SaveControls(HWND hDlg, SettingData& data);
};
