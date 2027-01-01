#include "bridge.h"
#include "call.h"
#include "kernel.h"

int debug_main(void);

int main(void)
{
    return debug_main();
}

int bridge_main(void)
{
    write(0, "%s", "bridge main\n");

    uint8_t bridge_setup_buf = 0;

    kernel_setup(&bridge_setup_buf, 1);

    write(0, "%s", "\nbridge inf loop\n");

    while (1)
    {
        uint8_t buf[64];

        /*
            나중에 함수로 뺄거
            프로토콜 핸들 이란 이름을 붙일 예정
        */

#pragma region protocol_handle
        uint8_t mode = 0;

        switch (bridge_setup_buf & 0b1111)
        {
        case 1:
            /* code */
            break;
        case 2:
            /* code */
            break;
        case 3:
            ipc_rece(buf);
            bridge_setup_buf = 0;
            break;
        case 4:
            /* code */
            break;
        case 5:
            /* code */
            break;
        case 6:
            /* code */
            break;
        default:
            break;
        }

        bridge_setup_buf = 0;

#pragma endregion

        // 직접 통신
        if (mode == 1 || mode == 2)
        {
            // 가상화 된 통신
            if (mode == 2)
            {
            }
        }
        // 라우터
        else if (mode == 3)
        {
        }
        // 미정의 된 기능
        else if (mode == 4)
        {
        }
        else
        {
            // Undefined func
        }
    }

    return 0;
}

#define BRIDGE_TCP_SERVER_PORT 7000
#define BRIDGE_TCP_CLIENT_PORT 7777
#define BRIDGE_TCP_HOST_IP 0x0102000AU
#define BRIDGE_TCP_POLL_LIMIT 30000U

static void bridge_tcp_poll_pause(void)
{
    for (volatile uint32_t i = 0; i < 1000; i++)
    {
    }
    axlib_yield();
}

static int bridge_tcp_send_retry(
    uint8_t handle,
    const void *buf,
    uint16_t len)
{
    for (uint32_t attempt = 0; attempt < BRIDGE_TCP_POLL_LIMIT; attempt++)
    {
        long result = axlib_tcp_send(handle, buf, len);
        if (result == axLIB_NET_RESULT_SUCCESS)
        {
            return 0;
        }
        if (result != axLIB_NET_TCP_SEND_BUSY)
        {
            return 1;
        }
        bridge_tcp_poll_pause();
    }

    return 1;
}

int bridge_tcp_server_test(void)
{
    long listener = axlib_net_open(
        axLIB_NET_TCP,
        BRIDGE_TCP_SERVER_PORT);
    if (listener < 0)
    {
        write(0, "%s", "TCP server open failed\n");
        return 1;
    }

    if (axlib_net_listen((uint8_t)listener) != axLIB_NET_RESULT_SUCCESS)
    {
        write(0, "%s", "TCP listen failed\n");
        axlib_net_close((uint8_t)listener);
        return 1;
    }
    if (axlib_net_state((uint8_t)listener) != axLIB_TCP_LISTEN)
    {
        write(0, "%s", "TCP listener state check failed\n");
        axlib_net_close((uint8_t)listener);
        return 1;
    }

    write(0, "%s", "TCP server listening on port 7000\n");
    long connection = axLIB_NET_ACCEPT_EMPTY;
    while (1)
    {
        connection = axlib_net_accept((uint8_t)listener);
        if (connection > 0)
        {
            break;
        }
        if (connection < 0)
        {
            write(0, "%s", "TCP accept failed\n");
            axlib_net_close((uint8_t)listener);
            return 1;
        }
        bridge_tcp_poll_pause();
    }

    write(0, "%s", "TCP client accepted\n");
    if (axlib_net_state((uint8_t)connection) != axLIB_TCP_ESTABLISHED)
    {
        write(0, "%s", "Accepted TCP state check failed\n");
        axlib_net_close((uint8_t)connection);
        axlib_net_close((uint8_t)listener);
        return 1;
    }

    uint8_t buffer[64];
    while (1)
    {
        uint16_t received_len = sizeof(buffer) - 1;
        long receive_result = axlib_tcp_rece(
            (uint8_t)connection,
            buffer,
            &received_len);

        if (receive_result == axLIB_NET_RECEIVE_DATA)
        {
            if (bridge_tcp_send_retry(
                    (uint8_t)connection,
                    buffer,
                    received_len) != 0)
            {
                write(0, "%s", "TCP server echo send failed\n");
                axlib_net_close((uint8_t)connection);
                axlib_net_close((uint8_t)listener);
                return 1;
            }
            write(0, "%s", "TCP SERVER ECHO OK\n");
        }
        else if (receive_result == axLIB_NET_TCP_RECEIVE_CLOSED)
        {
            long connection_close =
                axlib_net_close((uint8_t)connection);
            long listener_close =
                axlib_net_close((uint8_t)listener);
            if (connection_close != axLIB_NET_RESULT_SUCCESS ||
                listener_close != axLIB_NET_RESULT_SUCCESS)
            {
                write(0, "%s", "TCP server close failed\n");
                return 1;
            }
            write(0, "%s", "TCP SERVER TEST OK\n");
            return 0;
        }
        else if (receive_result < 0)
        {
            write(0, "%s", "TCP server receive failed\n");
            axlib_net_close((uint8_t)connection);
            axlib_net_close((uint8_t)listener);
            return 1;
        }

        bridge_tcp_poll_pause();
    }
}

int bridge_tcp_client_test(void)
{
    static const uint8_t test_message[] = "axBridge TCP client echo\n";
    uint8_t received[sizeof(test_message) - 1];
    uint8_t chunk[64];
    uint16_t received_total = 0;

    long handle = axlib_net_open(axLIB_NET_TCP, 0);
    if (handle < 0)
    {
        write(0, "%s", "TCP client open failed\n");
        return 1;
    }

    if (axlib_net_connect(
            (uint8_t)handle,
            BRIDGE_TCP_HOST_IP,
            BRIDGE_TCP_CLIENT_PORT) != axLIB_NET_RESULT_SUCCESS)
    {
        write(0, "%s", "TCP connect failed\n");
        axlib_net_close((uint8_t)handle);
        return 1;
    }

    write(0, "%s", "TCP connecting to 10.0.2.1:7777\n");
    uint8_t connected = FALSE;
    for (uint32_t attempt = 0; attempt < BRIDGE_TCP_POLL_LIMIT; attempt++)
    {
        long state = axlib_net_state((uint8_t)handle);
        if (state == axLIB_TCP_ESTABLISHED)
        {
            connected = TRUE;
            break;
        }
        if (state == axLIB_TCP_CLOSED || state < 0)
        {
            break;
        }
        bridge_tcp_poll_pause();
    }

    if (!connected)
    {
        write(0, "%s", "TCP connect did not reach ESTABLISHED\n");
        axlib_net_close((uint8_t)handle);
        return 1;
    }

    if (bridge_tcp_send_retry(
            (uint8_t)handle,
            test_message,
            sizeof(test_message) - 1) != 0)
    {
        write(0, "%s", "TCP client send failed\n");
        axlib_net_close((uint8_t)handle);
        return 1;
    }

    write(0, "%s", "TCP client sent echo test; waiting for reply\n");
    for (uint32_t attempt = 0; attempt < BRIDGE_TCP_POLL_LIMIT; attempt++)
    {
        uint16_t chunk_len = sizeof(chunk);
        long receive_result = axlib_tcp_rece(
            (uint8_t)handle,
            chunk,
            &chunk_len);

        if (receive_result == axLIB_NET_RECEIVE_DATA)
        {
            if (chunk_len > sizeof(received) - received_total)
            {
                write(0, "%s", "TCP client received unexpected data length\n");
                axlib_net_close((uint8_t)handle);
                return 1;
            }

            for (uint16_t i = 0; i < chunk_len; i++)
            {
                received[received_total + i] = chunk[i];
            }
            received_total += chunk_len;

            if (received_total == sizeof(test_message) - 1)
            {
                uint8_t matches = TRUE;
                for (uint16_t i = 0; i < received_total; i++)
                {
                    if (received[i] != test_message[i])
                    {
                        matches = FALSE;
                        break;
                    }
                }

                if (matches)
                {
                    if (axlib_net_close((uint8_t)handle) !=
                        axLIB_NET_RESULT_SUCCESS)
                    {
                        write(0, "%s", "TCP client close failed\n");
                        return 1;
                    }
                    write(0, "%s", "TCP CLIENT ECHO OK\n");
                    return 0;
                }

                write(0, "%s", "TCP client echo content mismatch\n");
                axlib_net_close((uint8_t)handle);
                return 1;
            }
        }
        else if (receive_result == axLIB_NET_TCP_RECEIVE_CLOSED)
        {
            write(0, "%s", "TCP server closed before echo completed\n");
            axlib_net_close((uint8_t)handle);
            return 1;
        }
        else if (receive_result < 0)
        {
            write(0, "%s", "TCP client receive failed\n");
            axlib_net_close((uint8_t)handle);
            return 1;
        }

        bridge_tcp_poll_pause();
    }

    write(0, "%s", "TCP client receive timed out\n");
    axlib_net_close((uint8_t)handle);
    return 1;
}

static int debug_udp_echo_test(void)
{
    long handle = axlib_net_open(axLIB_NET_UDP, 7000);
    if (handle < 0)
    {
        write(0, "%s", "UDP open failed\n");
        return 1;
    }

    write(0, "%s", "UDP echo listening on port 7000\n");
    while (1)
    {
        uint8_t buffer[512];
        uint32_t src_ip;
        uint16_t src_port;
        uint16_t len = sizeof(buffer);
        long receive_result = axlib_net_rece(
            (uint8_t)handle,
            &src_ip,
            &src_port,
            buffer,
            &len);

        if (receive_result == axLIB_NET_RECEIVE_DATA)
        {
            if (axlib_net_send(
                    (uint8_t)handle,
                    src_ip,
                    src_port,
                    buffer,
                    len) != axLIB_NET_RESULT_SUCCESS)
            {
                write(0, "%s", "UDP echo send failed\n");
                axlib_net_close((uint8_t)handle);
                return 1;
            }
            write(0, "%s", "UDP echo sent\n");
        }
        else if (receive_result < 0 &&
                 receive_result != axLIB_NET_UDP_RECEIVE_BUFFER_SMALL)
        {
            write(0, "%s", "UDP receive failed\n");
            axlib_net_close((uint8_t)handle);
            return 1;
        }

        bridge_tcp_poll_pause();
    }

    return 0;
}

int debug_main(void)
{
    while (1)
    {
        char selection[8];
        write(0, "%s", "Network test: s=TCP server, c=TCP client, u=UDP echo\n");
        write(0, "%s", "Select test: ");

        long input_len = read(0, selection, sizeof(selection));
        if (input_len <= 0)
        {
            write(0, "%s", "Test selection input failed\n");
            return 1;
        }

        int result;
        if (selection[0] == 's')
        {
            result = bridge_tcp_server_test();
        }
        else if (selection[0] == 'c')
        {
            result = bridge_tcp_client_test();
        }
        else if (selection[0] == 'u')
        {
            result = debug_udp_echo_test();
        }
        else
        {
            write(0, "%s", "Unknown test selection\n");
            continue;
        }

        if (result == 0)
        {
            write(0, "%s", "Network test returned success\n");
        }
        else
        {
            write(0, "%s", "Network test returned failure\n");
        }
    }
}

void bridge_skeleton()
{
    /*
        딱히 시작 소개 문구는 없음
    */

    while (1)
    {
        // setup 처리
        // 처리중에 mode 변수를 설정함
        uint8_t mode = 0;

        // 다이렉터 통신 기능
        if (mode < 3)
        {
            /*
                패킷을 받아서 단계적으로 까기
            */

            // 가상화 있는 통신 기능
            if (mode == 2)
            {
                // 가상화 된 외부 출력
            }

            /*
                ip 처리 로직
            */

            /*
                tcp 처리 로직
            */

            // 그외 등등의 처리로직
        }
        // 라우터 기능
        else if (mode == 3)
        {
        }
        // 미정의 된 기능
        else if (mode == 4)
        {
        }
    }
}