#ifndef VOLT_MONITOR_H
#define	VOLT_MONITOR_H

#include "common/libdef.h"
#include "project_cfg.h"

#define NUM_OF_VOLT_CHANNEL 4
#define CHANNEL_VBUS_DET    0
#define CHANNEL_VPP_SEN     1
#define CHANNEL_VDDTG_SEN   2
#define CHANNEL_VDD_MCU     3
uint16_t VOLT_MONI_GetVolt(uint8_t channel);

void VOLT_MONI_Init(void);
void VOLT_MONI_Tasks(void);

#endif
