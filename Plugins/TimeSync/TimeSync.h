#pragma once

#include "PluginInterface.h"

/**
 * TimeSync 插件主类
 * 提供三个显示项目：
 *   0 - 系统时间
 *   1 - 网络时间（最近一次NTP/HTTP校时结果，期间按本地时钟走动）
 *   2 - 时间偏差（网络时间 - 系统时间）
 * 同时提供一个"立即同步"命令，可在主程序右键菜单中触发手动同步。
 */
class CTimeSync : public ITMPlugin
{
private:
    CTimeSync();

public:
    static CTimeSync& Instance();

    // 通过 ITMPlugin 继承
    virtual IPluginItem* GetItem(int index) override;
    virtual void DataRequired() override;
    virtual const wchar_t* GetInfo(PluginInfoIndex index) override;
    virtual OptionReturn ShowOptionsDialog(void* hParent) override;
    virtual void OnExtenedInfo(ExtendedInfoIndex index, const wchar_t* data) override;
    void* GetPluginIcon() override;

    // 插件命令
    virtual int GetCommandCount() override;
    virtual const wchar_t* GetCommandName(int command_index) override;
    virtual void OnPluginCommand(int command_index, void* hWnd, void* para) override;
    virtual int IsCommandChecked(int command_index) override;

    // 触发一次手动同步（供对话框按钮调用）
    void TriggerManualSync();

private:
    static CTimeSync m_instance;
};

#ifdef __cplusplus
extern "C" {
#endif
    __declspec(dllexport) ITMPlugin* TMPluginGetInstance();

#ifdef __cplusplus
}
#endif
