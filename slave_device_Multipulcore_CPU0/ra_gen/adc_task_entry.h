/* generated thread header file - do not edit */
#ifndef ADC_TASK_ENTRY_H_
#define ADC_TASK_ENTRY_H_
#include "bsp_api.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "hal_data.h"
#ifdef __cplusplus
                extern "C" void adc_task_entry_entry(void * pvParameters);
                #else
extern void adc_task_entry_entry(void *pvParameters);
#endif
#include "r_adc_b.h"
#include "r_adc_api.h"
FSP_HEADER
/** ADC on ADC_B instance. */
extern const adc_instance_t g_adc0;

/** Access the ADC_B instance using these structures when calling API functions directly (::p_api is not used). */
extern adc_b_instance_ctrl_t g_adc0_ctrl;
extern const adc_cfg_t g_adc0_cfg;
extern const adc_b_scan_cfg_t g_adc0_scan_cfg;

#ifndef NULL
void NULL(adc_callback_args_t *p_args);
#endif
FSP_FOOTER
#endif /* ADC_TASK_ENTRY_H_ */
