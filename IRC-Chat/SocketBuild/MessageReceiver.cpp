#pragma execution_character_set("utf-8")

/**
 * @file MessageReceiver.cpp
 * @brief MessageReceiver.h 구현부.
 * @author 최성락
 * @date 2025-06-17
 */

#include "MessageReceiver.h"
#include "DebugHelper.h"

MessageReceiver::MessageReceiver(SOCKET client_socket)
    : _clientSocket(client_socket), _lastMessage("")
{
    LOG_DEBUG("MessageReceiver 객체를 생성합니다.");
}

MessageReceiver::~MessageReceiver()
{
    LOG_DEBUG("MessageManager 객체를 삭제합니다.");
}

MessageReceiver::Result MessageReceiver::receiveMessage()
{
    // 이번 recv()에서 읽은 데이터를 담을 빈 문자열을 준비합니다.
    std::string received_bytes;
    Result result = this->receiveBytes(received_bytes);

    // 연결이 끊기거나 수신에 실패하면 메시지를 처리하지 않고
    // 수신 결과를 그대로 호출자에 전달합니다.
    if (result != Result::SUCCESS)
    {
        return (result);
    }

    // 두 문자열의 내용을 교환합니다.
    // 이번에 읽은 데이터가 _LastMessage에 들어가고,
    // 이전 값은 지역 변수 received_bytes에 들어가 함수가 끝날 때 사라집니다.
    this->_lastMessage.swap(received_bytes);
    LOG_INFO("수신 : " + this->_lastMessage);

    // 수신할 문자열 끝의 줄바꿈 문자(\r, \n)를 제거합니다.
    this->cleanMessage(this->_lastMessage);

    // 줄바꿈을 제거한 뒤 문자열 전체가 "quit"인지 확인합니다.
    if (this->isQuitCommand(this->_lastMessage))
    {
        return (Result::CLIENT_QUIT);
    }

    return (Result::SUCCESS);
}

MessageReceiver::Result MessageReceiver::receiveBytes(std::string& receive_buffer)
{
    // recv() 가 이번에 읽은 바이트를 써 넣을 임시 배열입니다.
    char buffer[MessageReceiver::BUFFER_SIZE];

    //recv 함수는 클라이언트 소켓의 수신 버퍼에서 데이터를 읽어옵니다.
    //  인자 설명:.
    //      첫 번째 인자: 데이터를 읽을 대상 소켓 (_clientSocket).
    //      두 번째 인자: 수신 데이터를 저장할 버퍼 (buffer).
    //      세 번째 인자: 최대 읽을 바이트 수 (BUFFER_SIZE - 1).
    //      네 번째 인자: 플래그 (일반적으로 0 사용).
    //          MSG_PEEK : 데이터를 읽더라도 버퍼를 안지움 (헤더 확인 시 사용할 수 있음).
    //          MSG_OOB : 대역 외 데이터 수신.
    //          MSG_WAITALL : 전체 버퍼가 채워질 때까지 대기.
    //  반환값인 receive_result는 다음을 의미합니다:.
    //      > 0: 실제로 읽은 바이트 수.
    //      == 0: 연결이 정상적으로 종료됨.
    //      < 0: 오류 발생 (예: 연결 끊김 또는 네트워크 오류).
    int receive_result = recv(this->_clientSocket, buffer, BUFFER_SIZE - 1, 0);

    // 수신이 제대로 이루어진 경우.
    if (receive_result > 0)
    {
        // 임시 배열에서 실제로 읽은 바이트 수만큼 복사해
        // 호출자가 넘긴 문자열의 기존 내용 뒤에 붙입니다.
        receive_buffer.append(buffer, static_cast<std::size_t>(receive_result));
        return (MessageReceiver::Result::SUCCESS);
    }
    // 연결이 정상적으로 종료.
    else if (receive_result == 0)
    {
        // 상대가 정상적으로 송신을 종료했고 더 읽을 데이터가 없습니다.
        LOG_INFO("클라이언트가 연결을 종료했습니다.");
        return (MessageReceiver::Result::CLIENT_DISCONNECTED);
    }
    // 오류 발생.
    else
    {
        // 수신 오류가 발생하면 Winsock 오류 코드를 기록합니다.
        LOG_ERROR("메시지 수신을 실패했습니다.\n에러 코드: " + std::to_string(WSAGetLastError()));
        return (MessageReceiver::Result::FAIL_RECEIVE);
    }
}

bool MessageReceiver::tryPopLine(std::string& receive_buffer, std::string& line)
{
    // '\n' 이 도착해야 채팅 한 줄이 완성됩니다.
    std::string::size_type newline_pos = receive_buffer.find('\n');
    if (newline_pos == std::string::npos)
    {
        return (false);
    }

    // '\n' 까지 복사해 기존 cleanMessage() 에서 LF 또는 CRLF를 제거합니다.
    line.assign(receive_buffer, 0, newline_pos + 1);
    this->cleanMessage(line);

    // 방금 꺼낸 줄만 버퍼에서 지웁니다.
    // 뒤에 이어진 줄이나 아직 미완성인 조각은 버퍼에 남습니다.
    receive_buffer.erase(0, newline_pos + 1);
    return (true);

}

const std::string& MessageReceiver::getLastMessage() const
{
    // 마지막 문자열을 반환합니다.
    return (this->_lastMessage);
}

bool MessageReceiver::isQuitCommand(const std::string& message) const
{
    // quit가 맞으면 true, 틀리면 false.
    return (message == "quit");
}

void MessageReceiver::cleanMessage(std::string& message)
{
    // 캐리지 리턴을 제거합니다.
    if (!message.empty() && message.back() == '\n')
    {
        message.pop_back();
    }
    if (!message.empty() && message.back() == '\r')
    {
        message.pop_back();
    }
}
