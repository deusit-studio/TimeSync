#pragma once
#include <string>

/**
 * 轻量级时间同步客户端
 * 优先通过 NTP(UDP/123) 获取网络时间；
 * 若 UDP 被网络环境拦截，自动回退到 HTTP HEAD 请求读取服务器 Date 头。
 */
class CNtpClient
{
public:
    CNtpClient();
    ~CNtpClient();

    /**
     * @brief 向服务器查询当前网络时间
     * @param server 服务器主机名（ntp.aliyun.com 等）
     * @param timeout_ms 超时毫秒（每个服务器尝试的总时长）
     * @param unix_time_out 成功时返回的Unix时间（秒，浮点）
     * @param use_http false=仅NTP；true=允许NTP失败后HTTP回退
     * @return true=成功
     */
    bool QueryTime(const std::wstring& server, int timeout_ms, double& unix_time_out, bool use_http = true);

public:
    /**
     * @brief 仅通过HTTP读取服务器 Date 响应头获取时间
     * @param server HTTP服务器主机名
     * @param timeout_ms 超时毫秒
     * @param unix_time_out 成功时返回的Unix时间（秒，浮点）
     * @return true=成功
     */
    bool QueryHttp(const std::wstring& server, int timeout_ms, double& unix_time_out);

private:
    bool QueryNtp(const std::wstring& server, int timeout_ms, double& unix_time_out);
};
