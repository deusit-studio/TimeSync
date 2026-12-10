#pragma once
#include "PluginInterface.h"

/**
 * 三个显示项目：
 *  系统时间 —— 本地系统当前时间 HH:mm:ss
 *  网络时间 —— 网络对时时间，未同步时显示 --
 *  偏差     —— 网络时间与系统时间之差，未同步时显示 --
 */
class CPluginItemSystemTime : public IPluginItem
{
public:
    CPluginItemSystemTime();
    virtual const wchar_t* GetItemName() const override;
    virtual const wchar_t* GetItemId() const override;
    virtual const wchar_t* GetItemLableText() const override;
    virtual const wchar_t* GetItemValueText() const override;
    virtual const wchar_t* GetItemValueSampleText() const override;
};

class CPluginItemNetworkTime : public IPluginItem
{
public:
    CPluginItemNetworkTime();
    virtual const wchar_t* GetItemName() const override;
    virtual const wchar_t* GetItemId() const override;
    virtual const wchar_t* GetItemLableText() const override;
    virtual const wchar_t* GetItemValueText() const override;
    virtual const wchar_t* GetItemValueSampleText() const override;
};

class CPluginItemOffset : public IPluginItem
{
public:
    CPluginItemOffset();
    virtual const wchar_t* GetItemName() const override;
    virtual const wchar_t* GetItemId() const override;
    virtual const wchar_t* GetItemLableText() const override;
    virtual const wchar_t* GetItemValueText() const override;
    virtual const wchar_t* GetItemValueSampleText() const override;
};
