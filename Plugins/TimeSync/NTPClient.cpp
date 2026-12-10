#include "pch.h"
#include "NTPClient.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <winhttp.h>
#include <cmath>
#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Winhttp.lib")

// NTP 纪元(1900)与 Unix 纪元(1970)相差秒数
static const unsigned long NTP_UNIX_OFFSET = 2208988800UL;

// Unix秒浮点 <- FILETIME
static double FileTimeToUnix(const FILETIME& ft)
{
    ULARGE_INTEGER li{};
    li.LowPart = ft.dwLowDateTime;
    li.HighPart = ft.dwHighDateTime;
    return (double)li.QuadPart / 10000000.0 - 11644473600.0;
}

CNtpClient::CNtpClient()
{
}

CNtpClient::~CNtpClient()
{
}

bool CNtpClient::QueryTime(const std::wstring& server, int timeout_ms, double& unix_time_out, bool use_http)
{
    // 先尝试NTP
    if (QueryNtp(server, timeout_ms, unix_time_out))
    {
        return true;
    }
    // UDP不可达时回退HTTP（读取服务器 Date 响应头）
    if (use_http && QueryHttp(server, timeout_ms, unix_time_out))
    {
        return true;
    }
    return false;
}

bool CNtpClient::QueryNtp(const std::wstring& server, int timeout_ms, double& unix_time_out)
{
    WSADATA wsaData{};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        return false;
    }

    addrinfoW hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    addrinfoW* result = nullptr;
    if (GetAddrInfoW(server.c_str(), L"123", &hints, &result) != 0)
    {
        WSACleanup();
        return false;
    }

    SOCKET sock = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (sock == INVALID_SOCKET)
    {
        FreeAddrInfoW(result);
        WSACleanup();
        return false;
    }

    // 设置收发超时
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout_ms, sizeof(timeout_ms));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout_ms, sizeof(timeout_ms));

    bool success = false;

    // NTP 客户端请求包：LI=0, VN=3, Mode=3 -> 0x23
    unsigned char packet[48] = {};
    packet[0] = 0x23;

    // 发出时刻 t1 填入 Originate Timestamp（字节24-31，服务器会回显做校准）
    FILETIME ft_send{};
    GetSystemTimePreciseAsFileTime(&ft_send);
    double send_unix = FileTimeToUnix(ft_send);
    unsigned long send_sec = (unsigned long)send_unix;
    unsigned long send_frac = (unsigned long)((send_unix - (double)send_sec) * 4294967296.0);
    packet[24] = (unsigned char)(send_sec >> 24);
    packet[25] = (unsigned char)(send_sec >> 16);
    packet[26] = (unsigned char)(send_sec >> 8);
    packet[27] = (unsigned char)(send_sec);
    packet[28] = (unsigned char)(send_frac >> 24);
    packet[29] = (unsigned char)(send_frac >> 16);
    packet[30] = (unsigned char)(send_frac >> 8);
    packet[31] = (unsigned char)(send_frac);

    if (sendto(sock, (const char*)packet, 48, 0, result->ai_addr, (int)result->ai_addrlen) == 48)
    {
        unsigned char reply[1500] = {};
        int reply_len = recv(sock, (char*)reply, sizeof(reply), 0);
        if (reply_len >= 48)
        {
            // Transmit Timestamp（字节40-47）为服务器发送的当前时间
            unsigned long transmit = 0;
            transmit |= ((unsigned long)reply[40] << 24);
            transmit |= ((unsigned long)reply[41] << 16);
            transmit |= ((unsigned long)reply[42] << 8);
            transmit |= (unsigned long)reply[43];
            unsigned long transmit_frac = 0;
            transmit_frac |= ((unsigned long)reply[44] << 24);
            transmit_frac |= ((unsigned long)reply[45] << 16);
            transmit_frac |= ((unsigned long)reply[46] << 8);
            transmit_frac |= (unsigned long)reply[47];

            if (transmit != 0)
            {
                double unix_seconds = (double)transmit + (double)transmit_frac / 4294967296.0 - (double)NTP_UNIX_OFFSET;
                unix_time_out = unix_seconds;
                success = true;
            }
        }
    }

    closesocket(sock);
    FreeAddrInfoW(result);
    WSACleanup();
    return success;
}

bool CNtpClient::QueryHttp(const std::wstring& server, int timeout_ms, double& unix_time_out)
{
    // HTTP回退：向服务器发送HEAD请求，读取 Date 响应头（所有HTTP服务器都会带此头）
    HINTERNET hSession = WinHttpOpen(L"TimeSyncPlugin/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (hSession == nullptr)
    {
        return false;
    }

    const std::wstring url = L"https://" + server + L"/";
    URL_COMPONENTS urlComp{};
    wchar_t host[256] = {};
    urlComp.dwStructSize = sizeof(urlComp);
    urlComp.lpszHostName = host;
    urlComp.dwHostNameLength = 255;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &urlComp))
    {
        WinHttpCloseHandle(hSession);
        return false;
    }

    INTERNET_PORT port = (urlComp.nPort != 0) ? urlComp.nPort : INTERNET_DEFAULT_HTTPS_PORT;
    HINTERNET hConnect = WinHttpConnect(hSession, host, port, 0);
    if (hConnect == nullptr)
    {
        WinHttpCloseHandle(hSession);
        return false;
    }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"HEAD", L"/",
        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (hRequest == nullptr)
    {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    // 设置总超时，与NTP超时保持一致
    WinHttpSetTimeouts(hRequest, timeout_ms, timeout_ms, timeout_ms, timeout_ms);

    bool success = false;
    if (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
    {
        if (WinHttpReceiveResponse(hRequest, nullptr))
        {
            DWORD date_size = 0;
            if (WinHttpQueryHeaders(hRequest,
                WINHTTP_QUERY_DATE | WINHTTP_QUERY_FLAG_SYSTEMTIME,
                WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &date_size, WINHTTP_NO_HEADER_INDEX))
            {
                SYSTEMTIME st{};
                if (WinHttpQueryHeaders(hRequest,
                    WINHTTP_QUERY_DATE | WINHTTP_QUERY_FLAG_SYSTEMTIME,
                    WINHTTP_HEADER_NAME_BY_INDEX, &st, &date_size, WINHTTP_NO_HEADER_INDEX))
                {
                    // Date 头为 UTC 时间
                    FILETIME ft_utc{};
                    SystemTimeToFileTime(&st, &ft_utc);
                    unix_time_out = FileTimeToUnix(ft_utc);
                    success = true;
                }
            }
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return success;
}
