#include "network_handler.h"

#include "ethernetif.h"
#include "tcp_client.h"
#include "tcp_server.h"

void NetworkHandler_EthernetThread(void *argument)
{
  ethernet_link_thread(argument);
}

void NetworkHandler_TcpServerThread(void *argument)
{
  tcp_server_thread(argument);
}

void NetworkHandler_TcpClientThread(void *argument)
{
  tcp_client_thread(argument);
}
