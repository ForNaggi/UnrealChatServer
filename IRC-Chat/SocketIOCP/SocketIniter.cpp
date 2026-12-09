#include "SocketIniter.h"

#include <WinSock2.h>

SocketIniter::~SocketIniter()
{
	if (this->_initalize)
	{
		WSACleanup();
	}
}

int SocketIniter::init()
{
	if (this->_initalize)
	{
		return (0);
	}

	constexpr WORD REQUESTED_WINSOCK_VERSION = MAKEWORD(2, 2);
	WSADATA wsa_data{};
	const int result = WSAStartup(REQUESTED_WINSOCK_VERSION, &wsa_data);

	if (result != 0)
	{
		return (result);
	}

	if (wsa_data.wVersion != REQUESTED_WINSOCK_VERSION)
	{
		// WSAStartup()은 성공했지만, 반환된 버전이 2.2와 달라 정리합니다.
		WSACleanup();
		return (WSAVERNOTSUPPORTED);
	}

	this->_initalize = true;
	return (0);
}