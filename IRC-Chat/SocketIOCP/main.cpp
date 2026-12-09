#include "SocketIniter.h"

#include <iostream>

/**
 * @fn int main()
 * @brief IOCP 서버 프로젝트의 프로그램 진입점입니다.
 * @return 정상 종료 시 0을 반환합니다.
 */
int main()
{
    SocketIniter socket_initer;
    const int result = socket_initer.init();

    if (result != 0)
    {
        std::cerr << "Winsock initialzation failed: " << result << '\n';
        return (false);
    }

    std::cout << "Winsock2.2 initalized.\n";

    return (0);
}
