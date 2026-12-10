#ifndef PCH_H
#define PCH_H

// 添加要在此处预编译的标头
// winsock2.h 必须在 windows.h 之前引入（MFC的afxwin.h会拉入windows.h）
#include <winsock2.h>
#include "framework.h"

#include "resource.h"

#endif //PCH_H
