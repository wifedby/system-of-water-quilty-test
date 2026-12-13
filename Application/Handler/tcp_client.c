#include "tcp_client.h"

#include "aht21_sensor.h"
#include "cmsis_os.h"
#include "hcsr_sensor.h"
#include "sec_sensor.h"
#include "lwip/errno.h"
#include "lwip/inet.h"
#include "lwip/netif.h"
#include "lwip/sockets.h"

#include <stdio.h>
#include <string.h>

extern struct netif gnetif;

volatile TCP_ClientStateTypeDef TCP_ClientState = TCP_CLIENT_STATE_WAIT_LINK;

static int tcp_client_link_is_ready(void)
{
  return netif_is_up(&gnetif) &&
         netif_is_link_up(&gnetif) &&
         !ip4_addr_isany_val(*netif_ip4_addr(&gnetif));
}

static int tcp_client_send_all(int socket_fd, const void *data, size_t length)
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

static void tcp_client_configure_socket(int socket_fd)
{
  int timeout_ms;
  int keepalive;

  timeout_ms = (int)TCP_CLIENT_SOCKET_TIMEOUT_MS;
  keepalive = 1;
  /* A bounded send timeout prevents a dead peer from wedging the telemetry
     task indefinitely. Keepalive lets the TCP stack eventually detect a
     peer that disappeared without a clean FIN. */
  (void)lwip_setsockopt(socket_fd,
                        SOL_SOCKET,
                        SO_SNDTIMEO,
                        &timeout_ms,
                        (socklen_t)sizeof(timeout_ms));
  (void)lwip_setsockopt(socket_fd,
                        SOL_SOCKET,
                        SO_KEEPALIVE,
                        &keepalive,
                        (socklen_t)sizeof(keepalive));
}

static void tcp_client_wait_before_retry(uint32_t *delay_ms)
{
  uint32_t next_delay;

  if (delay_ms == NULL)
  {
    return;
  }

  printf("[TCP-CLIENT] retry in %lu ms\r\n",
         (unsigned long)*delay_ms);
  osDelay(*delay_ms);

  next_delay = *delay_ms * 2U;
  if (next_delay < *delay_ms || next_delay > TCP_CLIENT_RETRY_MAX_MS)
  {
    next_delay = TCP_CLIENT_RETRY_MAX_MS;
  }
  *delay_ms = next_delay;
}

static const char *tcp_client_value_text(float value,
                                         SEC_StatusTypeDef status,
                                         char *buffer)
{
  switch (status)
  {
    case SEC_STATUS_VALID:
      SEC_FormatValue(value, buffer);
      return buffer;
    case SEC_STATUS_TIMEOUT:
      return "TIMEOUT";
    case SEC_STATUS_FRAME_ERROR:
      return "FRAME_ERR";
    case SEC_STATUS_CRC_ERROR:
      return "CRC_ERR";
    case SEC_STATUS_VALUE_ERROR:
      return "VALUE_ERR";
    case SEC_STATUS_UART_ERROR:
      return "UART_ERR";
    default:
      return "--";
  }
}

static const char *tcp_client_hcsr_value_text(float value,
                                               HCSR_StatusTypeDef status,
                                               char *buffer)
{
  if (status == HCSR_STATUS_VALID)
  {
    HCSR_FormatValue(value, buffer);
    return buffer;
  }

  switch (status)
  {
    case HCSR_STATUS_FRAME_ERROR:
      return "FRAME_ERR";
    case HCSR_STATUS_CRC_ERROR:
      return "CRC_ERR";
    case HCSR_STATUS_TIMEOUT:
      return "TIMEOUT";
    case HCSR_STATUS_UART_ERROR:
      return "UART_ERR";
    default:
      return "--";
  }
}

static const char *tcp_client_aht21_value_text(float value,
                                                AHT21_StatusTypeDef status,
                                                char *buffer)
{
  if (status == AHT21_STATUS_VALID)
  {
    AHT21_FormatValue(value, buffer);
    return buffer;
  }

  switch (status)
  {
    case AHT21_STATUS_I2C_ERROR:
      return "I2C_ERR";
    case AHT21_STATUS_CRC_ERROR:
      return "CRC_ERR";
    case AHT21_STATUS_BUSY:
      return "BUSY";
    case AHT21_STATUS_CAL_ERROR:
      return "CAL_ERR";
    case AHT21_STATUS_INIT_ERROR:
      return "INIT_ERR";
    default:
      return "--";
  }
}

static int tcp_client_build_sensor_message(char *message, size_t message_size)
{
  SEC_DataSnapshotTypeDef snapshot;
  HCSR_DataSnapshotTypeDef hcsr_snapshot;
  AHT21_DataSnapshotTypeDef aht21_snapshot;
  char value_text[SEC_QUERY_COUNT][12];
  char pressure_text[16];
  char level_text[16];
  char temperature_text[16];
  char humidity_text[16];
  const char *text[SEC_QUERY_COUNT];
  const char *pressure;
  const char *level;
  const char *temperature;
  const char *humidity;
  uint8_t query;

  SEC_GetSnapshot(&snapshot);
  HCSR_GetSnapshot(&hcsr_snapshot);
  AHT21_GetSnapshot(&aht21_snapshot);
  for (query = 0U; query < (uint8_t)SEC_QUERY_COUNT; ++query)
  {
    text[query] = tcp_client_value_text(snapshot.values[query],
                                        snapshot.status[query],
                                        value_text[query]);
  }

  pressure = tcp_client_hcsr_value_text(hcsr_snapshot.pressure_kpa,
                                        hcsr_snapshot.status,
                                        pressure_text);
  level = tcp_client_hcsr_value_text(hcsr_snapshot.level_cm,
                                     hcsr_snapshot.status,
                                     level_text);
  temperature = tcp_client_aht21_value_text(aht21_snapshot.temperature_c,
                                             aht21_snapshot.status,
                                             temperature_text);
  humidity = tcp_client_aht21_value_text(aht21_snapshot.humidity_rh,
                                          aht21_snapshot.status,
                                          humidity_text);

  /* One CRLF-terminated record is convenient to view in a PC network helper
     and also provides an unambiguous message boundary over TCP. */
  return snprintf(message,
                  message_size,
                  "EC=%s MS/CM,RES=%s MOHM CM,TDS=%s MG/L,SAL=%s PPM,"
                  "PRESSURE=%s KPA,LEVEL=%s CM,TEMP=%s C,HUMI=%s RH\r\n",
                  text[SEC_QUERY_EC],
                  text[SEC_QUERY_RES],
                  text[SEC_QUERY_TDS],
                  text[SEC_QUERY_SAL],
                  pressure,
                  level,
                  temperature,
                  humidity);
}

void tcp_client_thread(void *argument)
{
  struct sockaddr_in server_address;
  char sensor_message[256];
  int message_length;
  int socket_fd;
  uint32_t retry_delay_ms;

  (void)argument;
  retry_delay_ms = TCP_CLIENT_RETRY_MIN_MS;

  for (;;)
  {
    TCP_ClientState = TCP_CLIENT_STATE_WAIT_LINK;
    while (!tcp_client_link_is_ready())
    {
      osDelay(500U);
    }

    socket_fd = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd < 0)
    {
      TCP_ClientState = TCP_CLIENT_STATE_ERROR;
      printf("[TCP-CLIENT] socket failed, errno=%d\r\n", errno);
      tcp_client_wait_before_retry(&retry_delay_ms);
      continue;
    }

    tcp_client_configure_socket(socket_fd);

    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons((uint16_t)TCP_CLIENT_SERVER_PORT);
    server_address.sin_addr.s_addr = inet_addr(TCP_CLIENT_SERVER_IP);

    printf("[TCP-CLIENT] connecting to %s:%u...\r\n",
           TCP_CLIENT_SERVER_IP,
           (unsigned int)TCP_CLIENT_SERVER_PORT);
    TCP_ClientState = TCP_CLIENT_STATE_CONNECTING;

    if (lwip_connect(socket_fd,
                     (struct sockaddr *)&server_address,
                     sizeof(server_address)) != 0)
    {
      TCP_ClientState = TCP_CLIENT_STATE_ERROR;
      printf("[TCP-CLIENT] connect failed, errno=%d\r\n", errno);
      lwip_close(socket_fd);
      tcp_client_wait_before_retry(&retry_delay_ms);
      continue;
    }

    printf("[TCP-CLIENT] connected to %s:%u\r\n",
           TCP_CLIENT_SERVER_IP,
           (unsigned int)TCP_CLIENT_SERVER_PORT);
    TCP_ClientState = TCP_CLIENT_STATE_ONLINE;
    retry_delay_ms = TCP_CLIENT_RETRY_MIN_MS;

    while (tcp_client_link_is_ready())
    {
      message_length = tcp_client_build_sensor_message(sensor_message,
                                                       sizeof(sensor_message));
      if ((message_length <= 0) ||
          ((size_t)message_length >= sizeof(sensor_message)))
      {
        printf("[TCP-CLIENT] sensor message format failed\r\n");
        osDelay(TCP_CLIENT_SEND_INTERVAL_MS);
        continue;
      }

      if (tcp_client_send_all(socket_fd,
                              sensor_message,
                              (size_t)message_length) != 0)
      {
        TCP_ClientState = TCP_CLIENT_STATE_ERROR;
        printf("[TCP-CLIENT] send failed, errno=%d\r\n", errno);
        break;
      }

      osDelay(TCP_CLIENT_SEND_INTERVAL_MS);
    }

    lwip_shutdown(socket_fd, SHUT_RDWR);
    lwip_close(socket_fd);
    if (TCP_ClientState != TCP_CLIENT_STATE_ERROR)
    {
      TCP_ClientState = TCP_CLIENT_STATE_WAIT_LINK;
    }
    tcp_client_wait_before_retry(&retry_delay_ms);
  }
}

