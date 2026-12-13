#include "app_freertos.h"

#include "aht21_handler.h"
#include "cmsis_os.h"
#include "display_handler.h"
#include "four_g_handler.h"
#include "hcsr_handler.h"
#include "network_handler.h"
#include "sec_handler.h"
#include "storage_handler.h"
#include "tcp_client.h"
#include "tcp_server.h"

extern struct netif gnetif;

static osThreadId_t eth_link_task_handle;
#if TCP_SERVER_ENABLE
static osThreadId_t tcp_server_task_handle;
#endif
static osThreadId_t tcp_client_task_handle;
static osThreadId_t sec_task_handle;
static osThreadId_t hcsr_task_handle;
static osThreadId_t aht21_task_handle;
static osThreadId_t display_task_handle;
static osThreadId_t four_g_task_handle;
static osThreadId_t storage_task_handle;

static const osThreadAttr_t eth_link_task_attributes = {
  .name = "EthLink",
  .stack_size = 1024U * 2U,
  .priority = (osPriority_t)osPriorityBelowNormal,
};

#if TCP_SERVER_ENABLE
static const osThreadAttr_t tcp_server_task_attributes = {
  .name = "TcpServer",
  .stack_size = 1024U * 2U,
  .priority = (osPriority_t)osPriorityAboveNormal,
};
#endif

static const osThreadAttr_t tcp_client_task_attributes = {
  .name = "TcpClient",
  .stack_size = 1024U * 4U,
  .priority = (osPriority_t)osPriorityAboveNormal,
};

static const osThreadAttr_t sec_task_attributes = {
  .name = "SecCollect",
  .stack_size = 1024U * 2U,
  .priority = (osPriority_t)osPriorityAboveNormal,
};

static const osThreadAttr_t hcsr_task_attributes = {
  .name = "HcsrCollect",
  .stack_size = 1024U * 2U,
  .priority = (osPriority_t)osPriorityAboveNormal,
};

static const osThreadAttr_t aht21_task_attributes = {
  .name = "Aht21Collect",
  .stack_size = 1024U,
  .priority = (osPriority_t)osPriorityNormal,
};

static const osThreadAttr_t display_task_attributes = {
  .name = "LcdDisplay",
  .stack_size = 1024U * 2U,
  .priority = (osPriority_t)osPriorityNormal,
};

static const osThreadAttr_t four_g_task_attributes = {
  .name = "4gHandler",
  .stack_size = 1024U * 2U,
  .priority = (osPriority_t)osPriorityNormal,
};

static const osThreadAttr_t storage_task_attributes = {
  .name = "SdStorage",
  .stack_size = 1024U * 4U,
  .priority = (osPriority_t)osPriorityBelowNormal,
};

void AppRtos_CreateTasks(osThreadId_t bootstrap_task_handle)
{
  sec_task_handle = osThreadNew(SecHandler_Thread,
                                   NULL,
                                   &sec_task_attributes);
  hcsr_task_handle = osThreadNew(HCSRHandler_Thread,
                                 NULL,
                                 &hcsr_task_attributes);
  aht21_task_handle = osThreadNew(AHT21Handler_Thread,
                                  NULL,
                                  &aht21_task_attributes);
  display_task_handle = osThreadNew(DisplayHandler_Thread,
                                    NULL,
                                    &display_task_attributes);
  four_g_task_handle = osThreadNew(FourGHandler_Thread,
                                   NULL,
                                   &four_g_task_attributes);
  storage_task_handle = osThreadNew(StorageHandler_Thread,
                                    NULL,
                                    &storage_task_attributes);

  if ((bootstrap_task_handle == NULL) ||
      (sec_task_handle == NULL) ||
      (hcsr_task_handle == NULL) ||
      (aht21_task_handle == NULL) ||
      (display_task_handle == NULL) ||
      (four_g_task_handle == NULL) ||
      (storage_task_handle == NULL))
  {
    /* The scheduler is not running yet, so direct LCD access is safe here. */
    DisplayHandler_ShowTaskCreationError();
  }
}

void AppRtos_DefaultTask(void *argument)
{
  (void)argument;

  eth_link_task_handle = osThreadNew(NetworkHandler_EthernetThread,
                                     &gnetif,
                                     &eth_link_task_attributes);
  (void)eth_link_task_handle;

#if TCP_SERVER_ENABLE
  tcp_server_task_handle = osThreadNew(NetworkHandler_TcpServerThread,
                                       NULL,
                                       &tcp_server_task_attributes);
  (void)tcp_server_task_handle;
#endif

#if TCP_CLIENT_ENABLE
  tcp_client_task_handle = osThreadNew(NetworkHandler_TcpClientThread,
                                       NULL,
                                       &tcp_client_task_attributes);
  if (tcp_client_task_handle == NULL)
  {
    TCP_ClientState = TCP_CLIENT_STATE_TASK_ERROR;
  }
#endif

  for (;;)
  {
    osDelay(1000U);
  }
}
