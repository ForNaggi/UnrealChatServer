#pragma once

#include <Windows.h>

class IocpServer
{
public:
	/**
	 * @fn IocpServer::IocpServer()
	 * @brief I/O 완료 포트를 관리할 서버 객체를 생성합니다.
	 * @return 없음.
	 */
	IocpServer() = default;

	/**
	 * @fn IocpServer::~IocpServer()
	 * @brief 이 객체가 소유한 I/O 완료 포트 핸들을 닫습니다.
	 * @return 없음.
	 */
	~IocpServer();

	/**
	 * @fn IocpServer::IocpServer(const IocpServer& other)
	 * @brief 핸들 소유권이 중복되지 않도록 복사 생성을 금지합니다.
	 * @param[IN] other 복사 원본 객체입니다.
	 * @return 없음.
	 */
	IocpServer(const IocpServer& other) = delete;

	/**
	 *IocpServer& IocpServer::operator=(const IospServer& other)
	 * @brief 핸들 소유권이 중복되지 않도록 복사 대입을 금지합니다.
	 * @param[IN] other 복사 원복 객체입니다.
	 * @return 호출할 수 없는 함수입니다.
	 */
	IocpServer& operator=(const IocpServer& other) = delete;

	/**
	 * @fn DWORD IocpServer::init()
	 * @brief 소켓을 연결하기 전에 I/O 완료 포트를 생성합니다.
	 * @return 성공하면 0, 실패하면 win32 오류 코드를 반환합니다.
	 */
	DWORD init();

	/**
	 * @fn DWORD IocpServer::runWorkerTest()
	 * @brief 단일 워커를 시작하고 테스트 패킷과 종료 패킷을 전달합니다.
	 * @return 두 패킷을 순서대로 처리하면 0, 실패하면 오류 코드를 반환합니다.
	 * @note init() 성공 후 소켓을 등록하기 전에 호출합니다.
	 */
	DWORD runWorkerTest();

private:
	/**
	 * @fn DWORD IocpServer::workerLoop()
	 * @brief I/O 완료 포트에서 테스트 패킷을 읽고 종료 패킷을 받으면 끝냅니다.
	 * @return 정상 종료하면 0, 대가나 패킷 처리에 실패하면 오류 코드를 반환합니다,
	 */
	DWORD workerLoop();

private:
	HANDLE _completionPort = nullptr;
};