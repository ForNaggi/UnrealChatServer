#pragma once

class SocketIniter
{
public:
	/**
	 * @fn SocketIniter::SocketIniter()
	 * @brief Winsock 초기화를 맡을 객체를 생성합니다.
	 * @return 없음.
	 */
	SocketIniter() = default;

	/**
	 * @fn SocketIniter::~SocketIniter()
	 * @brief 이 객체가 초기화한 Winsock을 정리하니다.
	 * @return 없음.
	 * @note 모든 소켓과 I/O작업을 정리한 뒤 이 객체가 소멸해야 합니다.
	 */
	~SocketIniter();

	/**
	 * @fn SocketIniter::SocketIniter(const SocketIniter& other)
	 * @brief Winsock 정리 책임이 중복되지 않도록 복사 생성을 금지합니다.
	 * @param[IN] other 복사 원복 객체입니다.
	 * @return 없음.
	 */
	SocketIniter(const SocketIniter& other) = delete;

	/**
	 * @fn SocketIniter& SocketIniter::operator=(const SocketIniter& other)
	 * @brief Winsock 정리 책임이 중복되지 않도록 복사 대입을 금지합니다.
	 * @param[IN] other 복사 원본 객체입니다.
	 * @return 없음.
	 */
	SocketIniter& operator=(const SocketIniter& other) = delete;

	/**
	 * @fn int SocketIniter::init()
	 * @brief Winsock 2.2를 초기화합니다.
	 * @return 성공하면 0, 실패하면 Winsock 오류 코드를 반환합니다.
	 */
	int init();

private:
	bool _initalize = false;
};