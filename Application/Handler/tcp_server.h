#ifndef __TCP_SERVER_H__
#define __TCP_SERVER_H__

#ifdef __cplusplus
extern "C" {
#endif

#define TCP_SERVER_ENABLE             0
#define TCP_SERVER_LISTEN_PORT       1031U
#define TCP_SERVER_BACKLOG           5
#define TCP_SERVER_RECV_BUFFER_SIZE  1024U

void tcp_server_thread(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* __TCP_SERVER_H__ */
