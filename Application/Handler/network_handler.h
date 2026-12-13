#ifndef NETWORK_HANDLER_H
#define NETWORK_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

void NetworkHandler_EthernetThread(void *argument);
void NetworkHandler_TcpServerThread(void *argument);
void NetworkHandler_TcpClientThread(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* NETWORK_HANDLER_H */
