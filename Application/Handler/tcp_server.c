#include "tcp_server.h"

#include "FreeRTOS.h"
#include "cmsis_os.h"
#include "usart.h"
#include "lwip/errno.h"
#include "lwip/inet.h"
#include "lwip/netif.h"
#include "lwip/sockets.h"

#include <stdio.h>
#include <string.h>

extern struct netif gnetif;

static int tcp_server_link_is_ready(void)
{
  return netif_is_up(&gnetif) &&
         netif_is_link_up(&gnetif) &&
         !ip4_addr_isany_val(*netif_ip4_addr(&gnetif));
}

static int tcp_server_send_all(int socket_fd, const void *data, size_t length)
{
  const uint8_t *bytes = (const uint8_t *)data;
  size_t sent = 0U;

  while (sent < length)
  {
    int result = lwip_send(socket_fd, bytes + sent, length - sent, 0);

    if (result <= 0)
    {
      return -1;
    }

    sent += (size_t)result;
  }

  return 0;
}

static void tcp_server_print_received_data(const uint8_t *data, size_t length)
{
  static const uint8_t data_prefix[] = "[TCP-SERVER] UART1 data: ";
  static const uint8_t line_end[] = "\r\n";

  printf("[TCP-SERVER] received %u bytes\r\n", (unsigned int)length);

  (void)HAL_UART_Transmit(&huart1,
                          (uint8_t *)data_prefix,
                          (uint16_t)(sizeof(data_prefix) - 1U),
                          200U);

  /* Transmit by the exact recv() length. The received TCP data does not need
     to contain a trailing '\0', and embedded spaces are preserved. */
  if ((data != NULL) && (length > 0U))
  {
    (void)HAL_UART_Transmit(&huart1,
                            (uint8_t *)data,
                            (uint16_t)length,
                            1000U);
  }

  (void)HAL_UART_Transmit(&huart1,
                          (uint8_t *)line_end,
                          (uint16_t)(sizeof(line_end) - 1U),
                          200U);
}

void tcp_server_thread(void *argument)
{
  struct sockaddr_in server_address;
  struct sockaddr_in client_address;
  socklen_t client_address_length;
  uint8_t *receive_buffer;
  int listen_socket;
  int client_socket;
  int received_length;
  int no_delay;

  (void)argument;

  receive_buffer = (uint8_t *)pvPortMalloc(TCP_SERVER_RECV_BUFFER_SIZE);
  if (receive_buffer == NULL)
  {
    printf("[TCP-SERVER] receive buffer allocation failed\r\n");
    return;
  }

  for (;;)
  {
    while (!tcp_server_link_is_ready())
    {
      osDelay(500U);
    }

    listen_socket = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_socket < 0)
    {
      printf("[TCP-SERVER] socket failed, errno=%d\r\n", errno);
      osDelay(3000U);
      continue;
    }

    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons((uint16_t)TCP_SERVER_LISTEN_PORT);
    server_address.sin_addr.s_addr = PP_HTONL(INADDR_ANY);

    if (lwip_bind(listen_socket,
                  (struct sockaddr *)&server_address,
                  sizeof(server_address)) != 0)
    {
      printf("[TCP-SERVER] bind port %u failed, errno=%d\r\n",
             (unsigned int)TCP_SERVER_LISTEN_PORT,
             errno);
      lwip_close(listen_socket);
      osDelay(3000U);
      continue;
    }

    if (lwip_listen(listen_socket, TCP_SERVER_BACKLOG) != 0)
    {
      printf("[TCP-SERVER] listen failed, errno=%d\r\n", errno);
      lwip_close(listen_socket);
      osDelay(3000U);
      continue;
    }

    printf("[TCP-SERVER] listening on 0.0.0.0:%u\r\n",
           (unsigned int)TCP_SERVER_LISTEN_PORT);

    while (tcp_server_link_is_ready())
    {
      client_address_length = (socklen_t)sizeof(client_address);
      client_socket = lwip_accept(listen_socket,
                                  (struct sockaddr *)&client_address,
                                  &client_address_length);
      if (client_socket < 0)
      {
        printf("[TCP-SERVER] accept failed, errno=%d\r\n", errno);
        break;
      }

      printf("[TCP-SERVER] client connected from %s:%u\r\n",
             inet_ntoa(client_address.sin_addr),
             (unsigned int)ntohs(client_address.sin_port));

      no_delay = 1;
      (void)lwip_setsockopt(client_socket,
                            IPPROTO_TCP,
                            TCP_NODELAY,
                            &no_delay,
                            (socklen_t)sizeof(no_delay));

      while (tcp_server_link_is_ready())
      {
        received_length = lwip_recv(client_socket,
                                    receive_buffer,
                                    TCP_SERVER_RECV_BUFFER_SIZE,
                                    0);
        if (received_length <= 0)
        {
          if (received_length < 0)
          {
            printf("[TCP-SERVER] receive failed, errno=%d\r\n", errno);
          }
          break;
        }

        tcp_server_print_received_data(receive_buffer,
                                       (size_t)received_length);

        /* Echo the exact received bytes back to the network debug client. */
        if (tcp_server_send_all(client_socket,
                                receive_buffer,
                                (size_t)received_length) != 0)
        {
          printf("[TCP-SERVER] echo failed, errno=%d\r\n", errno);
          break;
        }
      }

      lwip_shutdown(client_socket, SHUT_RDWR);
      lwip_close(client_socket);
      printf("[TCP-SERVER] client disconnected\r\n");
    }

    lwip_close(listen_socket);
    printf("[TCP-SERVER] listener stopped; retry in 3 s\r\n");
    osDelay(3000U);
  }
}

