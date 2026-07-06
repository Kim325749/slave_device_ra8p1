/* generated common source file - do not edit */
#include "common_data.h"
ioport_instance_ctrl_t g_ioport_ctrl;
const ioport_instance_t g_ioport = { .p_api = &g_ioport_on_ioport, .p_ctrl =
		&g_ioport_ctrl, .p_cfg = &g_bsp_pin_cfg, };
SemaphoreHandle_t g_uart_semaphore;
#if 1
StaticSemaphore_t g_uart_semaphore_memory;
#endif
void rtos_startup_err_callback(void *p_instance, void *p_data);
QueueHandle_t g_tx_queue;
#if 1
StaticQueue_t g_tx_queue_memory;
uint8_t g_tx_queue_queue_memory[1 * 64];
#endif
void rtos_startup_err_callback(void *p_instance, void *p_data);
QueueHandle_t g_motor_queue;
#if 1
StaticQueue_t g_motor_queue_memory;
uint8_t g_motor_queue_queue_memory[16 * 1];
#endif
void rtos_startup_err_callback(void *p_instance, void *p_data);
QueueHandle_t g_arm_queue;
#if 1
StaticQueue_t g_arm_queue_memory;
uint8_t g_arm_queue_queue_memory[16 * 10];
#endif
void rtos_startup_err_callback(void *p_instance, void *p_data);
QueueHandle_t g_light_queue;
#if 1
StaticQueue_t g_light_queue_memory;
uint8_t g_light_queue_queue_memory[16 * 1];
#endif
void rtos_startup_err_callback(void *p_instance, void *p_data);
void g_common_init(void) {
	g_uart_semaphore =
#if 1
			xSemaphoreCreateBinaryStatic(&g_uart_semaphore_memory);
#else
                xSemaphoreCreateBinary();
                #endif
	if (NULL == g_uart_semaphore) {
		rtos_startup_err_callback(g_uart_semaphore, 0);
	}
	g_tx_queue =
#if 1
			xQueueCreateStatic(
#else
                xQueueCreate(
                #endif
					64, 1
#if 1
					, &g_tx_queue_queue_memory[0], &g_tx_queue_memory
#endif
					);
	if (NULL == g_tx_queue) {
		rtos_startup_err_callback(g_tx_queue, 0);
	}
	g_motor_queue =
#if 1
			xQueueCreateStatic(
#else
                xQueueCreate(
                #endif
					1, 16
#if 1
					, &g_motor_queue_queue_memory[0], &g_motor_queue_memory
#endif
					);
	if (NULL == g_motor_queue) {
		rtos_startup_err_callback(g_motor_queue, 0);
	}
	g_arm_queue =
#if 1
			xQueueCreateStatic(
#else
                xQueueCreate(
                #endif
					10, 16
#if 1
					, &g_arm_queue_queue_memory[0], &g_arm_queue_memory
#endif
					);
	if (NULL == g_arm_queue) {
		rtos_startup_err_callback(g_arm_queue, 0);
	}
	g_light_queue =
#if 1
			xQueueCreateStatic(
#else
                xQueueCreate(
                #endif
					1, 16
#if 1
					, &g_light_queue_queue_memory[0], &g_light_queue_memory
#endif
					);
	if (NULL == g_light_queue) {
		rtos_startup_err_callback(g_light_queue, 0);
	}
}
