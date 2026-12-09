#pragma execution_character_set("utf-8")

/**
 * @file MultiServer.cpp
 * @brief MultiServer.h 구현부.
 * @author 최성락
 * @date 2025-06-17
 */

#include "MultiServer.h"
#include "DebugHelper.h"
#include <iostream>

namespace
{
    /// @brief 완성된 줄을 처리한 뒤 연결별 버퍼에 남길 수 있는 최대 바이트 수입니다.
    constexpr std::size_t MAX_PENDING_RECEIVE_BYTES = 4096;
}

MultiServer::MultiServer(int port)
    : _port(port), _tcpSocket(), _clientManager(), _selectManager(), _messageSender(), _isRunning(false)
{
    LOG_INFO("MultiServer 객체가 생성되었습니다.\n포트번호: " + std::to_string(port));
}

MultiServer::~MultiServer()
{
    this->stop();
    LOG_INFO("MultiServer 객체가 소멸되었습니다.");
}

MultiServer::Result MultiServer::startServer()
{
    LOG_INFO("멀티클라이언트 서버를 시작합니다");

    // TCP 소켓 생성
    if (this->_tcpSocket.createTCPSocket() != TCPSocket::Result::SUCCESS)
    {
        return (MultiServer::Result::FAIL_START);
    }

    // 포트에 바인딩
    if (this->_tcpSocket.bindTCPSocket(_port) != TCPSocket::Result::SUCCESS)
    {
        return (MultiServer::Result::FAIL_START);
    }

    // 리슨 시작
    if (this->_tcpSocket.startListen() != TCPSocket::Result::SUCCESS)
    {
        return (MultiServer::Result::FAIL_START);
    }

    this->_isRunning = true;
    LOG_INFO("멀티클라이언트 서버가 성공적으로 시작되었습니다");

    return (MultiServer::Result::SUCCESS);
}

MultiServer::Result MultiServer::runServerLoop()
{
    LOG_INFO("서버 메인 루프를 시작합니다");

    while (this->_isRunning)
    {
        // 이전 회차에서 송신 대기열 한도를 초과한 연결을 정리합니다.
        this->closeOverflowedClients();

        // SelectManager를 사용해 fd_set 설정
        this->_selectManager.setupFdSet();

        // 서버 소켓 추가
        this->_selectManager.addSocket(this->_tcpSocket.getSocket());

        this->registerClientSockets();

        // select 실행
        SelectManager::Result select_result = this->_selectManager.executeSelect(1);

        // select 결과 처리
        switch (select_result)
        {
            case SelectManager::Result::SUCCESS:
                // 활성 소켓 처리
                break;

            case SelectManager::Result::TIMEOUT:
                // 타임아웃 - 다음 루프로 계속
                continue;

            case SelectManager::Result::FAIL_SELECT:
                LOG_ERROR("select 실행 실패");
                return (MultiServer::Result::FAIL_LOOP);

            case SelectManager::Result::NO_SOCKETS:
                // 소켓이 없으면 잠시 대기
                Sleep(100);
                continue;
        }

        // 서버 소켓 확인 (새로운 연결)
        if (this->_selectManager.isSocketReady(this->_tcpSocket.getSocket()))
        {
            if (this->handleNewConnection() == false)
            {
                LOG_WARN("새로운 연결 처리 실패");
            }
        }

        // 각 클라이언트 소켓 확인
        for (int i = 0; i < ClientManager::MAX_CLIENTS; ++i)
        {
            if (this->_clientManager.getClientSocket(i) == INVALID_SOCKET)
            {
                continue;
            }

            if (this->handleClientEvents(i) == false)
            {
                this->closeClient(i);
            }
        }
    }

    LOG_INFO("서버 메인 루프가 종료되었습니다");
    return (MultiServer::Result::SUCCESS);
}

void MultiServer::stop()
{
    if (this->_isRunning)
    {
        this->_isRunning = false;
        LOG_INFO("멀티 클라이언트 서버를 중지합니다");
    }
}

bool MultiServer::isRunning() const
{
    return (this->_isRunning);
}

bool MultiServer::handleNewConnection()
{
    // 새로운 클라이언트 연결 수락
    SOCKET client_socket = this->_tcpSocket.acceptConnection();
    if (client_socket == INVALID_SOCKET)
    {
        return (false);
    }

    // 클라이언트 추가
    int client_index = this->_clientManager.addClient(client_socket);
    if (client_index == -1)
    {
        // 최대 클라이언트 수 초과
        std::string reject_message = "서버가 가득 찼습니다. 나중에 다시 시도해주세요.";
        this->_messageSender.unicast(reject_message, client_socket);
        closesocket(client_socket);
        return (false);
    }

    u_long nonblocking_mode = 1;
    if (ioctlsocket(client_socket, FIONBIO, &nonblocking_mode) == SOCKET_ERROR)
    {
        LOG_WARN("클라이언트 논블로킹 설정 실패 - 오류" + std::to_string(WSAGetLastError()));

        // 등록된 슬롯을 반환하고, 슬롯이 소유한 소켓을 닫습니다.
        this->_clientManager.removeClient(client_index);
        return (false);
    }

    // 환영 메시지 전송
    this->sendWelcomeMessage(client_index);

    // 다른 클라이언트들에게 참여 알림
    this->announceJoin(client_index);

    LOG_INFO("새로운 클라이언트 연결 완료 - 인덱스: " + std::to_string(client_index));
    return (true);
}

void MultiServer::registerClientSockets()
{
    for (int i = 0; i < ClientManager::MAX_CLIENTS; ++i)
    {
        const SOCKET client_socket = this->_clientManager.getClientSocket(i);
        if (client_socket == INVALID_SOCKET || this->_sendQueueOverflowed[i])
        {
            continue;
        }

        if (this->_closeAfterSend[i] == false)
        {
            this->_selectManager.addSocket(client_socket);
        }

        const std::deque<ClientManager::PendingSend>* send_queue = this->_clientManager.getSendQueue(i);
        if (send_queue != nullptr && send_queue->empty() == false)
        {
            // 보낼 데이터가 있는 동안에만 같은 소켓을 쓰기 집합에도 등록합니다.
            this->_selectManager.addWriteSocket(client_socket);
        }
    }
}

bool MultiServer::handleClientEvents(int client_index)
{
    // 다른 슬롯의 방송에서 이미 한도를 초과했으면 연결을 정리합니다.
    if (this->_sendQueueOverflowed[client_index])
    {
        return (false);
    }

    SOCKET client_socket = this->_clientManager.getClientSocket(client_index);
    if (this->_closeAfterSend[client_index] == false
        && this->_selectManager.isSocketReady(client_socket)
        && this->handleClientMessage(client_index) == false)
    {
        return (false);
    }

    // 읽기 처리 중 한도를 초과했으면 쓰기 전에 연결을 정리합니다.
    if (this->_sendQueueOverflowed[client_index])
    {
        return (false);
    }

    std::deque<ClientManager::PendingSend>* send_queue = this->_clientManager.getSendQueue(client_index);
    if (send_queue == nullptr)
    {
        return (false);
    }

    if (this->_selectManager.isSocketWriteReady(client_socket)
        && this->_messageSender.sendNextQueueMessage
        (client_socket, *send_queue, this->_queuedSendBytes[client_index]) == false)
    {
        return (false);
    }

    // quit 를 처리할 마지막 대기 항목까지 보낸 뒤 정리합니다.
    return (this->_closeAfterSend[client_index] == false || send_queue->empty() == false);
}

bool MultiServer::handleClientMessage(int client_index)
{
    std::string* receive_buffer = this->_clientManager.getReceiveBuffer(client_index);
    if (receive_buffer == nullptr)
    {
        return (false);
    }

    // 이번에 읽은 바이트를 이전 수신에서 남은 조각 뒤에 붙입니다.
    MessageReceiver receiver(this->_clientManager.getClientSocket(client_index));
    const MessageReceiver::Result receive_result = receiver.receiveBytes(*receive_buffer);

    if (receive_result == MessageReceiver::Result::WOULD_BLOCK)
    {
        return (true);
    }

    if (receive_result != MessageReceiver::Result::SUCCESS)
    {
        return (false);
    }

    // 수신 한 번에 여러 줄이 들어올 수 있으므로 완성된 줄을 모두 꺼냅니다.
    std::string line;
    while (receiver.tryPopLine(*receive_buffer, line))
    {
        // false를 반환하면 서버 루프가 퇴장 알림을 보내고 연결을 정리합니다.
        // quit 뒤에 도착한 데이터는 슬롯이 정리될 때 함께 지워집니다.
        if (receiver.isQuitCommand(line))
        {
            // 발신자도 퇴장 알림을 받록 종료 대기 전환 전에 대기열에 넣습니다.
            this->announceLeave(client_index);
            this->_closeAfterSend[client_index] = true;
            return (true);
        }

        this->broadcastChatMessage(client_index, line);

        // 발신자의 대기열이 한도를 초과하면 남은 줄 처리를 중단합니다.
        if (this->_sendQueueOverflowed[client_index])
        {
            return (false);
        }
    }

    return (receive_buffer->size() <= MAX_PENDING_RECEIVE_BYTES);
}

void MultiServer::enqueueForClient(int client_index, const std::string& message)
{
    if (this->_closeAfterSend[client_index] || this->_sendQueueOverflowed[client_index])
    {
        return;
    }

    std::deque<ClientManager::PendingSend>* send_queue = this->_clientManager.getSendQueue(client_index);
    if (send_queue == nullptr)
    {
        return;
    }

    if (this->_messageSender.tryEnqueueMessage(
        message, *send_queue, this->_queuedSendBytes[client_index]) == false)
    {
        // 방송 순회 중에는 소켓을 닫지 않고 서버 루프에서 정리합니다.
        this->_sendQueueOverflowed[client_index] = true;
    }
}

void MultiServer::closeClient(int client_index)
{
    if (this->_closeAfterSend[client_index] == false)
    {
        // 닫는 슬롯을 방송 대상에서 제외한 뒤 다른 연결에 퇴장을 알립니다.
        this->_closeAfterSend[client_index] = true;
        this->announceLeave(client_index);
    }

    this->_clientManager.removeClient(client_index);
    this->_queuedSendBytes[client_index] = 0;
    this->_sendQueueOverflowed[client_index] = false;
    this->_closeAfterSend[client_index] = false;
}

void MultiServer::closeOverflowedClients()
{
    bool closed_client;

    do
    {
        closed_client = false;
        for (int client_index = 0; client_index < ClientManager::MAX_CLIENTS; ++client_index)
        {
            if (this->_sendQueueOverflowed[client_index])
            {
                this->closeClient(client_index);
                closed_client = true;
            }
        }
        // 퇴장 방송으로 이미 지나간 슬롯이 한도를 넘었을 수 있습니다.
    } while (closed_client);
}

void MultiServer::broadcastChatMessage(int client_index, const std::string& line)
{
    const std::string nickname = this->_clientManager.getClientNickname(client_index);
    const std::string broadcast_message = "[" + nickname + "]: " + line;
    this->enqueueForActiveClients(broadcast_message);
}

void MultiServer::enqueueForActiveClients(const std::string& message, int excluded_index)
{
    for (int target_index = 0; target_index < ClientManager::MAX_CLIENTS; ++target_index)
    {
        if (target_index != excluded_index)
        {
            this->enqueueForClient(target_index, message);
        }
    }
}

void MultiServer::sendWelcomeMessage(int client_index)
{
    // 해당 클라이언트의 닉네임을 가져옵니다.
    const std::string nickname = this->_clientManager.getClientNickname(client_index);
    // 현재 접속 중인 유저의 수를 반환합니다.
    const int connected_client_count = this->_clientManager.getConnectedClientCount();
    // 환영 메세지를 생성합니다.
    const std::string welcome_message = makeWecomeMessage(nickname, connected_client_count);

    this->enqueueForClient(client_index, welcome_message);
}

void MultiServer::announceJoin(int client_index)
{
    const std::string nickname = this->_clientManager.getClientNickname(client_index);
    // 클라이언트가 채팅방을 참여했다는 메세지 생성.
    const std::string join_message = "[시스템] " + nickname + "님이 채팅방에 참여했습니다.";
    this->enqueueForActiveClients(join_message, client_index);
}

void MultiServer::announceLeave(int client_index)
{
    const std::string nickname = this->_clientManager.getClientNickname(client_index);
    // 클라이언트가 채팅방을 떠났다는 메세지 생성.
    const std::string leave_message = "[시스템] " + nickname + "님이 채팅방을 떠났습니다.";
    this->enqueueForActiveClients(leave_message);
}

std::string MultiServer::makeWecomeMessage(const std::string& nickname, int connectedClientCount)
{
    std::string welcome_message = "";
    welcome_message = welcome_message + "=== 채팅 서버에 오신 것을 환영합니다! ===\n";
    welcome_message = welcome_message + "현재 접속자 수: " + std::to_string(connectedClientCount) + "명\n";
    welcome_message = welcome_message + "'quit'를 입력하면 종료됩니다.\n";
    welcome_message = welcome_message + "==========================================\n";

    return (welcome_message);
}
