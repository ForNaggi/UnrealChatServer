#include "SocketIniter.h"
#include "IocpServer.h"

#include <iostream>

/**
 * @fn int main()
 * @brief Winsock과 IOCP 완료 포트를 초기화합니다.
 * @return 정상 종료 시 0, 실패 시 오류 코드를 반환합니다.
 */
int main()
{
    SocketIniter socket_initer;
    const int result = socket_initer.init();

    if (result != 0)
    {
        std::cerr << "Winsock initialization failed: " << result << '\n';
        // 초기화 오류를 프로세스 종료 코드로 전달합니다.
        return (result);
    }

    std::cout << "Winsock 2.2 initialized.\n";

    IocpServer iocp_server;
    DWORD iocp_result = iocp_server.init();

    if (iocp_result != ERROR_SUCCESS)
    {
        std::cerr << "IOCP initialization failed: " << iocp_result << '\n';
        return (static_cast<int>(iocp_result));
    }

    std::cout << "IOCP completion port created.\n";

    iocp_result = iocp_server.runWorkerTest();
    if (iocp_result != ERROR_SUCCESS)
    {
        std::cerr << "IOCP worker test failed: " << iocp_result << '\n';
        return (static_cast<int>(iocp_result));
    }

    std::cout << "IOCP worker joined.\n";

    return (0);
}
