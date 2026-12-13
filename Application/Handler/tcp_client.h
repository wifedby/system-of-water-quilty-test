#ifndef __TCP_CLIENT_H__
#define __TCP_CLIENT_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Enable the outgoing STM32 TCP Client. */
#define TCP_CLIENT_ENABLE             1

/* The PC must be in the same subnet as STM32 (192.168.2.5/24), because the
   current gateway is 0.0.0.0. Change this address to the actual PC address. */
#define TCP_CLIENT_SERVER_IP          "192.168.2.4"
#define TCP_CLIENT_SERVER_PORT       1030U
#define TCP_CLIENT_SEND_INTERVAL_MS   1000U
#define TCP_CLIENT_SOCKET_TIMEOUT_MS  2000U
#define TCP_CLIENT_RETRY_MIN_MS       1000U
#define TCP_CLIENT_RETRY_MAX_MS      30000U

typedef enum
{
  TCP_CLIENT_STATE_WAIT_LINK = 0,
  TCP_CLIENT_STATE_CONNECTING,
  TCP_CLIENT_STATE_ONLINE,
  TCP_CLIENT_STATE_ERROR,
  TCP_CLIENT_STATE_TASK_ERROR
} TCP_ClientStateTypeDef;

extern volatile TCP_ClientStateTypeDef TCP_ClientState;

void tcp_client_thread(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* __TCP_CLIENT_H__ */
