#include <iostream>
#include <system_error>
#include <thread>
#include "IocpServer.h"

IocpServer::~IocpServer()
{
	if (this->_completionPort != nullptr)
	{
		CloseHandle(this->_completionPort);
	}
}

DWORD IocpServer::init()
{
	if (this->_completionPort != nullptr)
	{
		return (ERROR_SUCCESS);
	}

	// 소켓 연결에 앞서 완료 포트를 생성합니다.
	this->_completionPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 1);

	if (this->_completionPort == nullptr)
	{
		return (GetLastError());
	}

	return (ERROR_SUCCESS);
}

namespace
{
	constexpr ULONG_PTR TEST_COMPLETION_KEY = 1;
	constexpr ULONG_PTR STOP_COMPLETION_KEY = 2;
	constexpr DWORD WORKER_TEST_TIMEOUT_MS = 5000;
}

DWORD IocpServer::runWorkerTest()
{
	if (this->_completionPort == nullptr)
	{
		return (ERROR_INVALID_HANDLE);
	}

	DWORD worker_result = ERROR_GEN_FAILURE;
	std::thread worker;
	try
	{
		worker = std::thread([this, &worker_result]()
		{
			worker_result = this->workerLoop();
		});
	}
	catch (const std::system_error)
	{
		return (ERROR_NO_SYSTEM_RESOURCES);
	}

	DWORD post_result = ERROR_SUCCESS;
	if (PostQueuedCompletionStatus(
		this->_completionPort, 0, TEST_COMPLETION_KEY, nullptr) == FALSE
		|| PostQueuedCompletionStatus(
			this->_completionPort, 0, STOP_COMPLETION_KEY, nullptr) == FALSE)
	{
		post_result = GetLastError();
	}

	// 워커가 포트 사용을 끝낸 뒤 결과를 읽습니다.
	worker.join();
	if (post_result != ERROR_SUCCESS)
	{
		return (post_result);
	}

	return (worker_result);
}

DWORD IocpServer::workerLoop()
{
	bool test_received = false;
	while (true)
	{
		DWORD transferred_bytes = 0;
		ULONG_PTR completion_key = 0;
		OVERLAPPED* overlapped = nullptr;

		// 종료 패킷을 넣지 못했을 때도 검증이 끝나도록 대기 시간 제한.
		if (GetQueuedCompletionStatus(
			this->_completionPort,
			&transferred_bytes,
			&completion_key,
			&overlapped,
			WORKER_TEST_TIMEOUT_MS) == FALSE
		)
		{
			return (GetLastError());
		}
		
		if (completion_key == TEST_COMPLETION_KEY && !test_received)
		{
			test_received = true;
			std::cout << "IOCP test packet received.\n";
			continue;
		}

		if (completion_key == STOP_COMPLETION_KEY && test_received)
		{
			std::cout << "IOCP stop packet received.\n";
			return (ERROR_SUCCESS);
		}

		return (ERROR_INVALID_DATA);
	}
}
